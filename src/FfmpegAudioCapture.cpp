#include "framebridge/FfmpegAudioCapture.h"

#include "framebridge/Logger.h"
#include "framebridge/YoutubeResolverOptions.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

#include <algorithm>

namespace framebridge {

namespace {

QStringList ffmpegExecutableNames()
{
    return {
#if defined(Q_OS_WIN)
        QStringLiteral("ffmpeg.exe"),
#endif
        QStringLiteral("ffmpeg"),
    };
}

QStringList youtubeResolverNames()
{
    return {
#if defined(Q_OS_WIN)
        QStringLiteral("yt-dlp.exe"),
        QStringLiteral("youtube-dl.exe"),
#endif
        QStringLiteral("yt-dlp"),
        QStringLiteral("youtube-dl"),
    };
}

void appendAbsoluteExecutable(QStringList& candidates, const QString& path)
{
    if (path.trimmed().isEmpty()) {
        return;
    }

    const QFileInfo fileInfo(path);
    if (fileInfo.isAbsolute() && fileInfo.exists() && fileInfo.isFile()) {
        candidates.append(QDir::toNativeSeparators(fileInfo.absoluteFilePath()));
    }
}

void appendExecutableDirectory(QStringList& candidates, const QString& directoryPath)
{
    if (directoryPath.trimmed().isEmpty()) {
        return;
    }

    const QDir directory(directoryPath);
    if (!directory.isAbsolute()) {
        return;
    }

    for (const QString& executableName : ffmpegExecutableNames()) {
        appendAbsoluteExecutable(candidates, directory.filePath(executableName));
    }
}

void appendYoutubeResolverDirectory(QStringList& candidates, const QString& directoryPath)
{
    if (directoryPath.trimmed().isEmpty()) {
        return;
    }

    const QDir directory(directoryPath);
    if (!directory.isAbsolute()) {
        return;
    }

    for (const QString& executableName : youtubeResolverNames()) {
        appendAbsoluteExecutable(candidates, directory.filePath(executableName));
    }
}

QStringList ffmpegExecutableCandidates()
{
    QStringList candidates;
    appendAbsoluteExecutable(candidates, qEnvironmentVariable("FRAMEBRIDGE_FFMPEG"));
    appendExecutableDirectory(candidates, qEnvironmentVariable("FRAMEBRIDGE_FFMPEG_ROOT"));

    const QDir appDir(QCoreApplication::applicationDirPath());
    appendExecutableDirectory(candidates, appDir.absolutePath());
    appendExecutableDirectory(candidates, appDir.filePath(QStringLiteral("ffmpeg")));
    appendExecutableDirectory(candidates, appDir.filePath(QStringLiteral("../.deps/ffmpeg")));
    appendExecutableDirectory(candidates, appDir.filePath(QStringLiteral("../ffmpeg")));

    for (const QString& executableName : ffmpegExecutableNames()) {
        appendAbsoluteExecutable(candidates, QStandardPaths::findExecutable(executableName));
    }

    candidates.removeDuplicates();
    return candidates;
}

QStringList youtubeResolverCandidates()
{
    QStringList candidates;
    appendAbsoluteExecutable(candidates, qEnvironmentVariable("FRAMEBRIDGE_YTDLP"));
    appendYoutubeResolverDirectory(candidates, qEnvironmentVariable("FRAMEBRIDGE_YTDLP_ROOT"));

    const QDir appDir(QCoreApplication::applicationDirPath());
    appendYoutubeResolverDirectory(candidates, appDir.absolutePath());
    appendYoutubeResolverDirectory(candidates, appDir.filePath(QStringLiteral("yt-dlp")));
    appendYoutubeResolverDirectory(candidates, appDir.filePath(QStringLiteral("../.deps/yt-dlp")));
    appendYoutubeResolverDirectory(candidates, appDir.filePath(QStringLiteral("../yt-dlp")));

    for (const QString& executableName : youtubeResolverNames()) {
        appendAbsoluteExecutable(candidates, QStandardPaths::findExecutable(executableName));
    }

    candidates.removeDuplicates();
    return candidates;
}

QString secondsArgument(double seconds)
{
    return QString::number(std::max(0.0, seconds), 'f', 3);
}

void appendLimited(QByteArray& buffer, const QByteArray& data)
{
    constexpr qsizetype maxBytes = 4096;
    buffer.append(data);
    if (buffer.size() > maxBytes) {
        buffer.remove(0, buffer.size() - maxBytes);
    }
}

QString stderrSummary(const QByteArray& data)
{
    QString summary = QString::fromLocal8Bit(data).trimmed();
    summary.replace(QRegularExpression(QStringLiteral(R"(\s+)")), QStringLiteral(" "));
    if (summary.size() > 500) {
        summary = summary.left(500) + QStringLiteral("...");
    }
    return summary;
}

QString ytDlpTroubleshootingHint(const QString& details)
{
    return youtubeNoCookieTroubleshootingHint(details);
}

QString withDetails(const QString& message, const QByteArray& errorOutput)
{
    const QString details = stderrSummary(errorOutput);
    if (details.isEmpty()) {
        return message;
    }
    return QStringLiteral("%1 Details: %2%3").arg(message, details, ytDlpTroubleshootingHint(details));
}

QString currentExtractorArgs(const QStringList& attempts, int index)
{
    if (attempts.isEmpty()) {
        return youtubeExtractorArgAttempts().first();
    }
    return attempts.at(std::clamp(index, 0, static_cast<int>(attempts.size()) - 1));
}

} // namespace

FfmpegAudioCapture::FfmpegAudioCapture(QObject* parent)
    : QObject(parent)
{
}

FfmpegAudioCapture::~FfmpegAudioCapture()
{
    stop();
}

bool FfmpegAudioCapture::start(const QString& url, int sampleRate, int channels, bool loop, double startSeconds)
{
    stop();

    if (url.trimmed().isEmpty()) {
        emit warningRaised(QStringLiteral("ffmpeg audio capture skipped because URL is empty."));
        return false;
    }

    m_program = resolveFfmpegExecutable();
    if (m_program.isEmpty()) {
        emit warningRaised(QStringLiteral("ffmpeg was not found. Audio playback capture is disabled. Set FRAMEBRIDGE_FFMPEG or FRAMEBRIDGE_FFMPEG_ROOT."));
        return false;
    }

    m_sourceUrl = url;
    m_inputUrl = url;
    m_sampleRate = std::max(1, sampleRate);
    m_channels = std::max(1, channels);
    m_loop = loop;
    m_pendingStartSeconds = std::max(0.0, startSeconds);
    m_samplesSent = 0;
    m_audioChunksDropped = 0;
    m_ptsOffsetUsec = static_cast<qint64>(m_pendingStartSeconds * 1000000.0);
    m_buffer.clear();
    m_resolverOutput.clear();
    m_resolverErrorOutput.clear();
    m_processErrorOutput.clear();
    m_youtubeExtractorArgAttempts = youtubeExtractorArgAttempts();
    m_youtubeExtractorArgIndex = 0;
    m_stopping = false;
    m_sawStderr = false;
    m_sawResolverStderr = false;
    m_loggedAudioDrop = false;

    if (looksLikeYouTubeUrl(m_sourceUrl) && m_cachedSourceUrl == m_sourceUrl && !m_cachedInputUrl.isEmpty()) {
        m_inputUrl = m_cachedInputUrl;
        emit statusChanged(QStringLiteral("Using cached YouTube audio URL for ffmpeg audio capture."));
        startProcess(m_pendingStartSeconds);
    } else if (looksLikeYouTubeUrl(m_sourceUrl)) {
        startYoutubeResolver(m_pendingStartSeconds);
    } else {
        startProcess(m_pendingStartSeconds);
    }
    return isRunning();
}

void FfmpegAudioCapture::stop()
{
    m_stopping = true;
    m_loop = false;
    m_buffer.clear();

    if (m_resolverProcess) {
        QProcess* resolver = m_resolverProcess;
        m_resolverProcess = nullptr;
        resolver->disconnect(this);
        if (resolver->state() != QProcess::NotRunning) {
            resolver->terminate();
            if (!resolver->waitForFinished(1000)) {
                resolver->kill();
                resolver->waitForFinished(1000);
            }
        }
        resolver->deleteLater();
    }

    if (!m_process) {
        return;
    }

    QProcess* process = m_process;
    m_process = nullptr;
    process->disconnect(this);

    if (process->state() != QProcess::NotRunning) {
        process->terminate();
        if (!process->waitForFinished(1000)) {
            process->kill();
            process->waitForFinished(1000);
        }
    }

    process->deleteLater();
}

bool FfmpegAudioCapture::isRunning() const
{
    const bool resolverRunning = m_resolverProcess && m_resolverProcess->state() != QProcess::NotRunning;
    const bool ffmpegRunning = m_process && m_process->state() != QProcess::NotRunning;
    return resolverRunning || ffmpegRunning;
}

QString FfmpegAudioCapture::resolveFfmpegExecutable() const
{
    const QStringList candidates = ffmpegExecutableCandidates();
    return candidates.isEmpty() ? QString() : candidates.first();
}

QString FfmpegAudioCapture::resolveYoutubeResolverExecutable() const
{
    const QStringList candidates = youtubeResolverCandidates();
    return candidates.isEmpty() ? QString() : candidates.first();
}

bool FfmpegAudioCapture::startYoutubeResolver(double startSeconds)
{
    const QString resolver = resolveYoutubeResolverExecutable();
    if (resolver.isEmpty()) {
        emit warningRaised(QStringLiteral("yt-dlp/youtube-dl was not found. ffmpeg audio capture will try the original YouTube URL."));
        startProcess(startSeconds);
        return isRunning();
    }

    m_resolverProcess = new QProcess(this);
    m_resolverProcess->setProcessChannelMode(QProcess::SeparateChannels);
    connect(m_resolverProcess, &QProcess::readyReadStandardOutput, this, [this]() {
        if (m_resolverProcess) {
            m_resolverOutput.append(m_resolverProcess->readAllStandardOutput());
        }
    });
    connect(m_resolverProcess, &QProcess::readyReadStandardError, this, [this]() {
        if (m_resolverProcess) {
            appendLimited(m_resolverErrorOutput, m_resolverProcess->readAllStandardError());
            m_sawResolverStderr = true;
        }
    });
    connect(m_resolverProcess, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this, [this](int exitCode, QProcess::ExitStatus exitStatus) {
        resolverFinished(exitCode, static_cast<int>(exitStatus));
    });
    QStringList arguments = {
        QStringLiteral("--no-playlist"),
        QStringLiteral("--no-warnings"),
        QStringLiteral("--get-url"),
        QStringLiteral("--format"),
        QStringLiteral("bestaudio/best"),
        m_sourceUrl,
    };
    arguments = arguments.mid(0, 5)
        + youtubeNoCookieArguments(currentExtractorArgs(m_youtubeExtractorArgAttempts, m_youtubeExtractorArgIndex))
        + arguments.mid(5);
    m_resolverProcess->start(resolver, arguments, QIODevice::ReadOnly);
    if (!m_resolverProcess->waitForStarted(3000)) {
        m_resolverProcess->deleteLater();
        m_resolverProcess = nullptr;
        emit warningRaised(QStringLiteral("Failed to start YouTube resolver for ffmpeg audio capture."));
        return isRunning();
    }

    connect(m_resolverProcess, &QProcess::errorOccurred, this, [this]() {
        QProcess* resolver = m_resolverProcess;
        m_resolverProcess = nullptr;
        if (resolver) {
            resolver->disconnect(this);
            resolver->deleteLater();
        }
        const QString details = resolver ? resolver->errorString() : QString();
        const QString message = details.isEmpty()
            ? QStringLiteral("YouTube resolver process error. Audio playback capture is unavailable for this URL. Cookie-based resolution is disabled.")
            : QStringLiteral("YouTube resolver process error: %1. Cookie-based resolution is disabled.").arg(details);
        emit warningRaised(withDetails(message, m_resolverErrorOutput));
    });

    Logger::instance().info(QStringLiteral("YouTube audio resolver started: %1 (no-cookie attempt %2/%3)")
                                .arg(resolver)
                                .arg(m_youtubeExtractorArgIndex + 1)
                                .arg(m_youtubeExtractorArgAttempts.size()));
    emit statusChanged(QStringLiteral("Resolving YouTube audio URL for ffmpeg audio capture."));
    return true;
}

void FfmpegAudioCapture::startProcess(double startSeconds)
{
    if (m_process) {
        m_process->deleteLater();
    }

    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::SeparateChannels);

    connect(m_process, &QProcess::readyReadStandardOutput, this, &FfmpegAudioCapture::readStandardOutput);
    connect(m_process, &QProcess::readyReadStandardError, this, &FfmpegAudioCapture::readStandardError);
    connect(m_process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this, [this](int exitCode, QProcess::ExitStatus exitStatus) {
        processFinished(exitCode, static_cast<int>(exitStatus));
    });
    connect(m_process, &QProcess::errorOccurred, this, [this]() {
        processError();
    });

    QStringList arguments;
    arguments << QStringLiteral("-hide_banner")
              << QStringLiteral("-loglevel") << QStringLiteral("error")
              << QStringLiteral("-nostdin")
              << QStringLiteral("-flags") << QStringLiteral("low_delay")
              << QStringLiteral("-probesize") << QStringLiteral("32768")
              << QStringLiteral("-analyzeduration") << QStringLiteral("0")
              << QStringLiteral("-re");
    if (startSeconds > 0.001) {
        arguments << QStringLiteral("-ss") << secondsArgument(startSeconds);
    }
    arguments << QStringLiteral("-i") << m_inputUrl
              << QStringLiteral("-map") << QStringLiteral("0:a:0?")
              << QStringLiteral("-vn")
              << QStringLiteral("-sn")
              << QStringLiteral("-dn")
              << QStringLiteral("-acodec") << QStringLiteral("pcm_f32le")
              << QStringLiteral("-f") << QStringLiteral("f32le")
              << QStringLiteral("-ac") << QString::number(m_channels)
              << QStringLiteral("-ar") << QString::number(m_sampleRate)
              << QStringLiteral("pipe:1");

    m_process->start(m_program, arguments, QIODevice::ReadOnly);
    if (!m_process->waitForStarted(3000)) {
        emit warningRaised(QStringLiteral("Failed to start ffmpeg for audio playback capture."));
        m_process->deleteLater();
        m_process = nullptr;
        return;
    }

    Logger::instance().info(QStringLiteral("ffmpeg audio capture started: %1").arg(m_program));
    emit statusChanged(QStringLiteral("ffmpeg audio capture started."));
}

void FfmpegAudioCapture::resolverFinished(int exitCode, int exitStatus)
{
    QProcess* resolver = m_resolverProcess;
    m_resolverProcess = nullptr;
    if (resolver) {
        resolver->deleteLater();
    }

    if (m_stopping) {
        return;
    }

    const QList<QByteArray> lines = m_resolverOutput.split('\n');
    QByteArray resolvedUrl;
    for (const QByteArray& line : lines) {
        const QByteArray trimmed = line.trimmed();
        if (!trimmed.isEmpty()) {
            resolvedUrl = trimmed;
            break;
        }
    }

    if (exitCode == 0 && exitStatus == 0 && !resolvedUrl.isEmpty()) {
        m_inputUrl = QString::fromUtf8(resolvedUrl);
        m_cachedSourceUrl = m_sourceUrl;
        m_cachedInputUrl = m_inputUrl;
        emit statusChanged(QStringLiteral("YouTube audio URL resolved for ffmpeg audio capture."));
    } else {
        const QString details = stderrSummary(m_resolverErrorOutput);
        if (m_youtubeExtractorArgIndex + 1 < m_youtubeExtractorArgAttempts.size()
            && (youtubeErrorLooksRetryableNoCookie(details) || !m_sawResolverStderr)) {
            ++m_youtubeExtractorArgIndex;
            m_resolverOutput.clear();
            m_resolverErrorOutput.clear();
            m_sawResolverStderr = false;
            emit statusChanged(QStringLiteral("Retrying YouTube audio resolver with another no-cookie player client."));
            startYoutubeResolver(m_pendingStartSeconds);
            return;
        }

        const QString message = m_sawResolverStderr
            ? QStringLiteral("YouTube audio resolver stopped with errors. Audio playback capture is unavailable for this URL. Cookie-based resolution is disabled.")
            : QStringLiteral("YouTube audio resolver did not return an audio URL. Audio playback capture is unavailable for this URL. Cookie-based resolution is disabled.");
        emit warningRaised(withDetails(message, m_resolverErrorOutput));
        m_resolverOutput.clear();
        m_resolverErrorOutput.clear();
        return;
    }

    m_resolverOutput.clear();
    m_resolverErrorOutput.clear();
    startProcess(m_pendingStartSeconds);
}

void FfmpegAudioCapture::readStandardOutput()
{
    if (!m_process) {
        return;
    }

    m_buffer.append(m_process->readAllStandardOutput());
    const qsizetype bytesPerFrame = static_cast<qsizetype>(m_frameSamples) * m_channels * static_cast<qsizetype>(sizeof(float));
    if (bytesPerFrame <= 0) {
        m_buffer.clear();
        return;
    }

    constexpr qsizetype maxBufferedAudioChunks = 4;
    const qsizetype completeChunks = m_buffer.size() / bytesPerFrame;
    if (completeChunks > maxBufferedAudioChunks) {
        const qsizetype chunksToDrop = completeChunks - maxBufferedAudioChunks;
        m_buffer.remove(0, chunksToDrop * bytesPerFrame);
        m_audioChunksDropped += chunksToDrop;
        m_samplesSent += chunksToDrop * m_frameSamples;
        if (!m_loggedAudioDrop) {
            emit statusChanged(QStringLiteral("ffmpeg audio capture is dropping stale audio chunks to keep latency low."));
            m_loggedAudioDrop = true;
        }
    }

    while (m_buffer.size() >= bytesPerFrame) {
        AudioFrame frame;
        frame.sampleRate = m_sampleRate;
        frame.channels = m_channels;
        frame.ptsUsec = m_ptsOffsetUsec + (m_samplesSent * 1000000LL) / m_sampleRate;
        frame.interleavedFloat32 = m_buffer.left(bytesPerFrame);
        m_buffer.remove(0, bytesPerFrame);
        m_samplesSent += m_frameSamples;
        emit audioFrameReady(frame);
    }
}

void FfmpegAudioCapture::readStandardError()
{
    if (!m_process) {
        return;
    }

    appendLimited(m_processErrorOutput, m_process->readAllStandardError());
    m_sawStderr = true;
}

void FfmpegAudioCapture::processFinished(int exitCode, int exitStatus)
{
    QProcess* finishedProcess = m_process;
    m_process = nullptr;
    if (finishedProcess) {
        finishedProcess->deleteLater();
    }

    if (m_stopping) {
        return;
    }

    if (m_loop && exitCode == 0) {
        m_buffer.clear();
        m_samplesSent = 0;
        m_audioChunksDropped = 0;
        m_ptsOffsetUsec = 0;
        m_loggedAudioDrop = false;
        QTimer::singleShot(0, this, [this]() {
            if (!m_stopping && m_loop) {
                startProcess(0.0);
            }
        });
        return;
    }

    if ((exitCode != 0 || exitStatus != 0 || m_samplesSent == 0) && m_cachedSourceUrl == m_sourceUrl) {
        m_cachedSourceUrl.clear();
        m_cachedInputUrl.clear();
    }

    const QString message = m_sawStderr
        ? QStringLiteral("ffmpeg audio capture stopped with errors. Audio playback may be unavailable for this URL.")
        : QStringLiteral("ffmpeg audio capture stopped.");
    if (exitCode == 0 && exitStatus == 0 && m_samplesSent > 0) {
        emit statusChanged(message);
    } else {
        emit warningRaised(withDetails(message, m_processErrorOutput));
    }
}

void FfmpegAudioCapture::processError()
{
    if (m_stopping) {
        return;
    }

    if (m_cachedSourceUrl == m_sourceUrl) {
        m_cachedSourceUrl.clear();
        m_cachedInputUrl.clear();
    }
    const QString error = m_process ? m_process->errorString() : QString();
    const QString message = error.isEmpty()
        ? QStringLiteral("ffmpeg audio capture process error. Audio playback may be unavailable.")
        : QStringLiteral("ffmpeg audio capture process error: %1").arg(error);
    emit warningRaised(withDetails(message, m_processErrorOutput));
}

bool FfmpegAudioCapture::looksLikeYouTubeUrl(const QString& url)
{
    const QUrl parsed(url);
    const QString host = parsed.host().toLower();
    return host == QStringLiteral("youtu.be")
        || host.endsWith(QStringLiteral(".youtube.com"))
        || host == QStringLiteral("youtube.com")
        || host == QStringLiteral("www.youtube.com");
}

} // namespace framebridge
