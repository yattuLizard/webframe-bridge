#include "framebridge/FfmpegThumbnailer.h"

#include "framebridge/YoutubeResolverOptions.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <cmath>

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

void appendExecutableDirectory(QStringList& candidates, const QString& directoryPath, const QStringList& executableNames)
{
    if (directoryPath.trimmed().isEmpty()) {
        return;
    }

    const QDir directory(directoryPath);
    if (!directory.isAbsolute()) {
        return;
    }

    for (const QString& executableName : executableNames) {
        appendAbsoluteExecutable(candidates, directory.filePath(executableName));
    }
}

QStringList ffmpegExecutableCandidates()
{
    QStringList candidates;
    appendAbsoluteExecutable(candidates, qEnvironmentVariable("FRAMEBRIDGE_FFMPEG"));
    appendExecutableDirectory(candidates, qEnvironmentVariable("FRAMEBRIDGE_FFMPEG_ROOT"), ffmpegExecutableNames());

    const QDir appDir(QCoreApplication::applicationDirPath());
    appendExecutableDirectory(candidates, appDir.absolutePath(), ffmpegExecutableNames());
    appendExecutableDirectory(candidates, appDir.filePath(QStringLiteral("ffmpeg")), ffmpegExecutableNames());
    appendExecutableDirectory(candidates, appDir.filePath(QStringLiteral("../.deps/ffmpeg")), ffmpegExecutableNames());
    appendExecutableDirectory(candidates, appDir.filePath(QStringLiteral("../ffmpeg")), ffmpegExecutableNames());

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
    appendExecutableDirectory(candidates, qEnvironmentVariable("FRAMEBRIDGE_YTDLP_ROOT"), youtubeResolverNames());

    const QDir appDir(QCoreApplication::applicationDirPath());
    appendExecutableDirectory(candidates, appDir.absolutePath(), youtubeResolverNames());
    appendExecutableDirectory(candidates, appDir.filePath(QStringLiteral("yt-dlp")), youtubeResolverNames());
    appendExecutableDirectory(candidates, appDir.filePath(QStringLiteral("../.deps/yt-dlp")), youtubeResolverNames());
    appendExecutableDirectory(candidates, appDir.filePath(QStringLiteral("../yt-dlp")), youtubeResolverNames());

    for (const QString& executableName : youtubeResolverNames()) {
        appendAbsoluteExecutable(candidates, QStandardPaths::findExecutable(executableName));
    }

    candidates.removeDuplicates();
    return candidates;
}

QString currentExtractorArgs(const QStringList& attempts, int index)
{
    if (attempts.isEmpty()) {
        return youtubeExtractorArgAttempts().first();
    }
    return attempts.at(std::clamp(index, 0, static_cast<int>(attempts.size()) - 1));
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

QString firstNonEmptyLine(const QByteArray& output)
{
    const QStringList lines = QString::fromUtf8(output).split(QLatin1Char('\n'));
    for (const QString& line : lines) {
        const QString trimmed = line.trimmed();
        if (!trimmed.isEmpty()) {
            return trimmed;
        }
    }
    return QString();
}

QString stderrSummary(const QByteArray& data)
{
    QString summary = QString::fromLocal8Bit(data).trimmed();
    if (summary.size() > 240) {
        summary = summary.left(240) + QStringLiteral("...");
    }
    return summary;
}

QSize thumbnailOutputSize(const QSize& maxSize)
{
    return QSize(
        std::clamp(maxSize.width(), 64, 640),
        std::clamp(maxSize.height(), 36, 360));
}

QString rgbaScaleFilter(const QSize& outputSize)
{
    return QStringLiteral(
        "scale=%1:%2:force_original_aspect_ratio=decrease:flags=fast_bilinear,"
        "pad=%1:%2:(ow-iw)/2:(oh-ih)/2:black,"
        "format=rgba")
        .arg(outputSize.width())
        .arg(outputSize.height());
}

QHash<QString, QString>& youtubeInputUrlCache()
{
    static QHash<QString, QString> cache;
    return cache;
}

void cacheYoutubeInputUrl(const QString& sourceUrl, const QString& inputUrl)
{
    auto& cache = youtubeInputUrlCache();
    cache.insert(sourceUrl, inputUrl);
    while (cache.size() > 16) {
        cache.erase(cache.begin());
    }
}

} // namespace

FfmpegThumbnailer::FfmpegThumbnailer(QObject* parent)
    : QObject(parent)
{
}

FfmpegThumbnailer::~FfmpegThumbnailer()
{
    cancel();
}

void FfmpegThumbnailer::requestThumbnail(const QString& url, double seconds, const QSize& maxSize)
{
    cancel();

    m_requestKind = RequestKind::Single;
    m_url = url.trimmed();
    m_seconds = std::max(0.0, seconds);
    m_maxSize = maxSize.isValid() ? maxSize : QSize(240, 135);
    m_outputSize = thumbnailOutputSize(m_maxSize);
    if (m_url.isEmpty()) {
        emit thumbnailUnavailable(QStringLiteral("Thumbnail preview unavailable because URL is empty."));
        return;
    }

    if (looksLikeYouTubeUrl(m_url)) {
        const QString sharedInputUrl = youtubeInputUrlCache().value(m_url);
        if (!sharedInputUrl.isEmpty()) {
            m_cachedSourceUrl = m_url;
            m_cachedInputUrl = sharedInputUrl;
            startFfmpeg(sharedInputUrl);
        } else if (m_cachedSourceUrl == m_url && !m_cachedInputUrl.isEmpty()) {
            startFfmpeg(m_cachedInputUrl);
        } else {
            m_youtubeExtractorArgAttempts = youtubeExtractorArgAttempts();
            m_youtubeExtractorArgIndex = 0;
            startYoutubeResolver();
        }
        return;
    }

    startFfmpeg(m_url);
}

void FfmpegThumbnailer::requestThumbnailSeries(
    const QString& url,
    double durationSeconds,
    double intervalSeconds,
    int maxFrames,
    const QSize& maxSize)
{
    cancel();

    m_requestKind = RequestKind::Series;
    m_url = url.trimmed();
    m_seconds = 0.0;
    m_seriesDurationSeconds = std::max(0.0, durationSeconds);
    m_seriesIntervalSeconds = std::clamp(intervalSeconds, 0.5, 60.0);
    m_seriesMaxFrames = std::clamp(maxFrames, 1, 240);
    m_seriesEmittedFrames = 0;
    if (m_seriesDurationSeconds > 0.0) {
        const int durationLimitedFrames = static_cast<int>(std::floor(m_seriesDurationSeconds / m_seriesIntervalSeconds)) + 1;
        m_seriesMaxFrames = std::clamp(std::min(m_seriesMaxFrames, durationLimitedFrames), 1, 240);
    }
    m_maxSize = maxSize.isValid() ? maxSize : QSize(160, 90);
    m_outputSize = thumbnailOutputSize(m_maxSize);
    if (m_url.isEmpty()) {
        emit thumbnailUnavailable(QStringLiteral("Thumbnail preview unavailable because URL is empty."));
        return;
    }

    if (looksLikeYouTubeUrl(m_url)) {
        const QString sharedInputUrl = youtubeInputUrlCache().value(m_url);
        if (!sharedInputUrl.isEmpty()) {
            m_cachedSourceUrl = m_url;
            m_cachedInputUrl = sharedInputUrl;
            startFfmpegSeries(sharedInputUrl);
        } else if (m_cachedSourceUrl == m_url && !m_cachedInputUrl.isEmpty()) {
            startFfmpegSeries(m_cachedInputUrl);
        } else {
            m_youtubeExtractorArgAttempts = youtubeExtractorArgAttempts();
            m_youtubeExtractorArgIndex = 0;
            startYoutubeResolver();
        }
        return;
    }

    startFfmpegSeries(m_url);
}

void FfmpegThumbnailer::cancel()
{
    stopProcess();
    m_standardOutput.clear();
    m_standardError.clear();
    m_stage = Stage::None;
    m_seriesEmittedFrames = 0;
}

void FfmpegThumbnailer::startYoutubeResolver()
{
    const QString program = resolveYoutubeResolverExecutable();
    if (program.isEmpty()) {
        emit thumbnailUnavailable(QStringLiteral("Thumbnail preview unavailable because yt-dlp/youtube-dl was not found."));
        return;
    }

    QStringList arguments;
    arguments << QStringLiteral("--no-cookies")
              << QStringLiteral("--no-cookies-from-browser")
              << QStringLiteral("--no-playlist")
              << QStringLiteral("--no-warnings")
              << QStringLiteral("-f")
              << youtubeMpvFormatSelector()
              << QStringLiteral("--get-url")
              << QStringLiteral("--extractor-args")
              << currentExtractorArgs(m_youtubeExtractorArgAttempts, m_youtubeExtractorArgIndex);
    arguments += youtubeJsRuntimeArguments();
    arguments << m_url;

    m_stage = Stage::YoutubeResolver;
    startProcess(program, arguments, 12000);
}

void FfmpegThumbnailer::startFfmpeg(const QString& inputUrl)
{
    const QString program = resolveFfmpegExecutable();
    if (program.isEmpty()) {
        emit thumbnailUnavailable(QStringLiteral("Thumbnail preview unavailable because ffmpeg was not found."));
        return;
    }

    const QString videoFilter = rgbaScaleFilter(m_outputSize);
    QStringList arguments;
    arguments << QStringLiteral("-hide_banner")
              << QStringLiteral("-nostdin")
              << QStringLiteral("-loglevel") << QStringLiteral("error")
              << QStringLiteral("-probesize") << QStringLiteral("32768")
              << QStringLiteral("-analyzeduration") << QStringLiteral("500000")
              << QStringLiteral("-noaccurate_seek")
              << QStringLiteral("-ss") << secondsArgument(m_seconds)
              << QStringLiteral("-i") << inputUrl
              << QStringLiteral("-map") << QStringLiteral("0:v:0")
              << QStringLiteral("-frames:v") << QStringLiteral("1")
              << QStringLiteral("-an")
              << QStringLiteral("-sn")
              << QStringLiteral("-dn")
              << QStringLiteral("-vf") << videoFilter
              << QStringLiteral("-pix_fmt") << QStringLiteral("rgba")
              << QStringLiteral("-f") << QStringLiteral("rawvideo")
              << QStringLiteral("pipe:1");

    m_stage = Stage::Ffmpeg;
    startProcess(program, arguments, 12000);
}

void FfmpegThumbnailer::startFfmpegSeries(const QString& inputUrl)
{
    const QString program = resolveFfmpegExecutable();
    if (program.isEmpty()) {
        emit thumbnailUnavailable(QStringLiteral("Thumbnail preview unavailable because ffmpeg was not found."));
        return;
    }

    const double fps = 1.0 / std::max(0.5, m_seriesIntervalSeconds);
    const QString videoFilter = QStringLiteral("fps=%1,%2")
                                    .arg(QString::number(fps, 'f', 6))
                                    .arg(rgbaScaleFilter(m_outputSize));
    QStringList arguments;
    arguments << QStringLiteral("-hide_banner")
              << QStringLiteral("-nostdin")
              << QStringLiteral("-loglevel") << QStringLiteral("error")
              << QStringLiteral("-probesize") << QStringLiteral("32768")
              << QStringLiteral("-analyzeduration") << QStringLiteral("500000")
              << QStringLiteral("-threads") << QStringLiteral("1")
              << QStringLiteral("-i") << inputUrl
              << QStringLiteral("-map") << QStringLiteral("0:v:0")
              << QStringLiteral("-frames:v") << QString::number(std::max(1, m_seriesMaxFrames))
              << QStringLiteral("-an")
              << QStringLiteral("-sn")
              << QStringLiteral("-dn")
              << QStringLiteral("-vf") << videoFilter
              << QStringLiteral("-pix_fmt") << QStringLiteral("rgba")
              << QStringLiteral("-f") << QStringLiteral("rawvideo")
              << QStringLiteral("pipe:1");

    const int timeoutMs = std::clamp(10000 + (std::max(1, m_seriesMaxFrames) * 500), 15000, 90000);
    m_stage = Stage::FfmpegSeries;
    startProcess(program, arguments, timeoutMs);
}

void FfmpegThumbnailer::startProcess(const QString& program, const QStringList& arguments, int timeoutMs)
{
    stopProcess();
    m_standardOutput.clear();
    m_standardError.clear();

    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::SeparateChannels);
    connect(m_process, &QProcess::readyReadStandardOutput, this, &FfmpegThumbnailer::readProcessOutput);
    connect(m_process, &QProcess::readyReadStandardError, this, &FfmpegThumbnailer::readProcessOutput);
    connect(m_process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this, [this](int exitCode, QProcess::ExitStatus exitStatus) {
        processFinished(exitCode, static_cast<int>(exitStatus));
    });
    connect(m_process, &QProcess::errorOccurred, this, [this]() {
        const QString error = m_process ? m_process->errorString() : QString();
        emit thumbnailUnavailable(QStringLiteral("Thumbnail preview process failed: %1").arg(error));
        cancel();
    });

    m_process->start(program, arguments, QIODevice::ReadOnly);
    if (!m_process->waitForStarted(1000)) {
        emit thumbnailUnavailable(QStringLiteral("Thumbnail preview process could not be started."));
        cancel();
        return;
    }

    QTimer::singleShot(timeoutMs, this, [this, process = m_process]() {
        if (m_process != process || !m_process || m_process->state() == QProcess::NotRunning) {
            return;
        }
        emit thumbnailUnavailable(QStringLiteral("Thumbnail preview timed out."));
        cancel();
    });
}

void FfmpegThumbnailer::readProcessOutput()
{
    if (!m_process) {
        return;
    }

    m_standardOutput.append(m_process->readAllStandardOutput());
    appendLimited(m_standardError, m_process->readAllStandardError());
    if (m_stage == Stage::FfmpegSeries) {
        emitAvailableSeriesFrames();
    }
}

void FfmpegThumbnailer::processFinished(int exitCode, int exitStatus)
{
    Q_UNUSED(exitCode)
    Q_UNUSED(exitStatus)

    QProcess* process = m_process;
    if (process) {
        m_standardOutput.append(process->readAllStandardOutput());
        appendLimited(m_standardError, process->readAllStandardError());
    }
    m_process = nullptr;
    if (process) {
        process->deleteLater();
    }

    const Stage finishedStage = m_stage;
    m_stage = Stage::None;
    if (finishedStage == Stage::YoutubeResolver) {
        const QString resolvedUrl = firstNonEmptyLine(m_standardOutput);
        if (resolvedUrl.isEmpty()) {
            const QString details = stderrSummary(m_standardError);
            m_standardOutput.clear();
            m_standardError.clear();
            if (m_youtubeExtractorArgIndex + 1 < m_youtubeExtractorArgAttempts.size()
                && youtubeErrorLooksRetryableNoCookie(details)) {
                ++m_youtubeExtractorArgIndex;
                startYoutubeResolver();
                return;
            }
            emit thumbnailUnavailable(QStringLiteral("Thumbnail preview unavailable because the YouTube resolver returned no video URL."));
            return;
        }
        m_standardOutput.clear();
        m_standardError.clear();
        m_cachedSourceUrl = m_url;
        m_cachedInputUrl = resolvedUrl;
        cacheYoutubeInputUrl(m_url, resolvedUrl);
        if (m_requestKind == RequestKind::Series) {
            startFfmpegSeries(resolvedUrl);
        } else {
            startFfmpeg(resolvedUrl);
        }
        return;
    }

    if (finishedStage == Stage::FfmpegSeries) {
        finishFfmpegSeries();
        return;
    }

    const qsizetype requiredBytes = static_cast<qsizetype>(m_outputSize.width()) * m_outputSize.height() * 4;
    if (m_standardOutput.size() < requiredBytes) {
        const QString details = stderrSummary(m_standardError);
        const QString suffix = details.isEmpty() ? QString() : QStringLiteral(" Details: %1").arg(details);
        emit thumbnailUnavailable(QStringLiteral("Thumbnail preview unavailable for this position.%1").arg(suffix));
    } else {
        const QImage image(
            reinterpret_cast<const uchar*>(m_standardOutput.constData()),
            m_outputSize.width(),
            m_outputSize.height(),
            QImage::Format_RGBA8888);
        emit thumbnailReady(m_url, m_seconds, image.copy());
    }

    m_standardOutput.clear();
    m_standardError.clear();
}

void FfmpegThumbnailer::finishFfmpegSeries()
{
    emitAvailableSeriesFrames();
    if (m_seriesEmittedFrames > 0) {
        emit thumbnailSeriesFinished(m_url, m_seriesEmittedFrames);
        m_standardOutput.clear();
        m_standardError.clear();
        return;
    }

    const QString details = stderrSummary(m_standardError);
    const QString suffix = details.isEmpty() ? QString() : QStringLiteral(" Details: %1").arg(details);
    emit thumbnailUnavailable(QStringLiteral("Thumbnail preview warmup unavailable.%1").arg(suffix));
    m_standardOutput.clear();
    m_standardError.clear();
}

void FfmpegThumbnailer::emitAvailableSeriesFrames()
{
    const qsizetype frameBytes = static_cast<qsizetype>(m_outputSize.width()) * m_outputSize.height() * 4;
    if (frameBytes <= 0) {
        return;
    }

    while (m_standardOutput.size() >= frameBytes && m_seriesEmittedFrames < m_seriesMaxFrames) {
        const QImage image(
            reinterpret_cast<const uchar*>(m_standardOutput.constData()),
            m_outputSize.width(),
            m_outputSize.height(),
            QImage::Format_RGBA8888);
        emit thumbnailReady(m_url, static_cast<double>(m_seriesEmittedFrames) * m_seriesIntervalSeconds, image.copy());
        ++m_seriesEmittedFrames;
        m_standardOutput.remove(0, frameBytes);
    }
}

void FfmpegThumbnailer::stopProcess()
{
    if (!m_process) {
        return;
    }

    QProcess* process = m_process;
    m_process = nullptr;
    process->disconnect(this);
    if (process->state() != QProcess::NotRunning) {
        process->terminate();
        if (!process->waitForFinished(300)) {
            process->kill();
            process->waitForFinished(300);
        }
    }
    process->deleteLater();
}

QString FfmpegThumbnailer::resolveFfmpegExecutable() const
{
    const QStringList candidates = ffmpegExecutableCandidates();
    return candidates.isEmpty() ? QString() : candidates.first();
}

QString FfmpegThumbnailer::resolveYoutubeResolverExecutable() const
{
    const QStringList candidates = youtubeResolverCandidates();
    return candidates.isEmpty() ? QString() : candidates.first();
}

bool FfmpegThumbnailer::looksLikeYouTubeUrl(const QString& url)
{
    const QUrl parsed(url);
    const QString host = parsed.host().toLower();
    return host == QStringLiteral("youtu.be")
        || host.endsWith(QStringLiteral(".youtube.com"))
        || host == QStringLiteral("youtube.com")
        || host == QStringLiteral("www.youtube.com");
}

} // namespace framebridge
