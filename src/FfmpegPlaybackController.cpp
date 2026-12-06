#include "framebridge/FfmpegPlaybackController.h"

#include "framebridge/YoutubeResolverOptions.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QMetaObject>
#include <QMetaType>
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

QString youtubeExtractorArgs()
{
    const QString configured = qEnvironmentVariable("FRAMEBRIDGE_YTDLP_EXTRACTOR_ARGS").trimmed();
    return configured.isEmpty()
        ? QStringLiteral("youtube:player_client=android_vr,web_embedded,tv")
        : configured;
}

QString secondsArgument(double seconds)
{
    return QString::number(std::max(0.0, seconds), 'f', 3);
}

} // namespace

FfmpegPlaybackController::FfmpegPlaybackController(QObject* parent)
    : QObject(parent)
{
    qRegisterMetaType<VideoFrame>("framebridge::VideoFrame");
    qRegisterMetaType<AudioFrame>("framebridge::AudioFrame");

    m_captureThread.setObjectName(QStringLiteral("ffmpeg-capture"));
    m_videoCapture = new FfmpegVideoCapture();
    m_audioCapture = new FfmpegAudioCapture();
    m_videoCapture->moveToThread(&m_captureThread);
    m_audioCapture->moveToThread(&m_captureThread);

    connect(m_videoCapture, &FfmpegVideoCapture::videoFrameReady, this, &FfmpegPlaybackController::handleVideoFrame);
    connect(m_videoCapture, &FfmpegVideoCapture::warningRaised, this, &FfmpegPlaybackController::warningRaised);
    connect(m_videoCapture, &FfmpegVideoCapture::statusChanged, this, &FfmpegPlaybackController::statusChanged);
    connect(m_audioCapture, &FfmpegAudioCapture::audioFrameReady, this, &FfmpegPlaybackController::handleAudioFrame);
    connect(m_audioCapture, &FfmpegAudioCapture::warningRaised, this, &FfmpegPlaybackController::warningRaised);
    connect(m_audioCapture, &FfmpegAudioCapture::statusChanged, this, &FfmpegPlaybackController::statusChanged);

    m_captureThread.start();
}

FfmpegPlaybackController::~FfmpegPlaybackController()
{
    stopDurationProbe();
    stopCaptures();
    if (m_captureThread.isRunning()) {
        if (m_videoCapture) {
            FfmpegVideoCapture* capture = m_videoCapture;
            QMetaObject::invokeMethod(capture, [capture]() {
                delete capture;
            }, Qt::BlockingQueuedConnection);
            m_videoCapture = nullptr;
        }
        if (m_audioCapture) {
            FfmpegAudioCapture* capture = m_audioCapture;
            QMetaObject::invokeMethod(capture, [capture]() {
                delete capture;
            }, Qt::BlockingQueuedConnection);
            m_audioCapture = nullptr;
        }
        m_captureThread.quit();
        m_captureThread.wait();
    } else {
        delete m_videoCapture;
        delete m_audioCapture;
        m_videoCapture = nullptr;
        m_audioCapture = nullptr;
    }
}

bool FfmpegPlaybackController::load(const QString& url, const FfmpegPlaybackOptions& options)
{
    stopCaptures();
    stopDurationProbe();

    FfmpegPlaybackOptions resolvedOptions = normalizedOptions(options);
    resolvedOptions.url = url.trimmed();
    if (resolvedOptions.url.isEmpty()) {
        m_loaded = false;
        m_playing = false;
        emit warningRaised(QStringLiteral("URL is empty."));
        return false;
    }

    m_options = resolvedOptions;
    m_loaded = true;
    m_playing = false;
    m_currentPositionSeconds = 0.0;
    m_durationSeconds = 0.0;
    emit positionChanged(m_currentPositionSeconds);
    emit durationChanged(m_durationSeconds);
    emit statusChanged(QStringLiteral("Loaded: %1").arg(m_options.url));
    startDurationProbe();
    return true;
}

bool FfmpegPlaybackController::play(double startSeconds)
{
    if (!m_loaded) {
        emit warningRaised(QStringLiteral("Playback skipped because no URL is loaded."));
        return false;
    }

    const double position = startSeconds >= 0.0 ? startSeconds : m_currentPositionSeconds;
    m_currentPositionSeconds = std::max(0.0, position);
    const bool started = startCaptures(m_currentPositionSeconds);
    m_playing = started;
    if (started) {
        emit statusChanged(QStringLiteral("Playback started."));
    } else {
        emit warningRaised(QStringLiteral("Playback could not start because ffmpeg capture did not start."));
    }
    return started;
}

void FfmpegPlaybackController::pause()
{
    if (!m_loaded) {
        return;
    }

    stopCaptures();
    m_playing = false;
    emit statusChanged(QStringLiteral("Playback paused."));
}

void FfmpegPlaybackController::stop()
{
    stopCaptures();
    m_playing = false;
    m_currentPositionSeconds = 0.0;
    emit positionChanged(m_currentPositionSeconds);
    if (m_loaded) {
        emit statusChanged(QStringLiteral("Playback stopped."));
    }
}

bool FfmpegPlaybackController::seek(double seconds)
{
    if (!m_loaded) {
        emit warningRaised(QStringLiteral("Seek skipped because no URL is loaded."));
        return false;
    }

    const double maximum = m_durationSeconds > 0.0 ? m_durationSeconds : seconds;
    m_currentPositionSeconds = std::clamp(seconds, 0.0, std::max(0.0, maximum));
    emit positionChanged(m_currentPositionSeconds);

    if (!m_playing) {
        emit statusChanged(QStringLiteral("Playback position set to %1 seconds.").arg(secondsArgument(m_currentPositionSeconds)));
        return true;
    }

    m_playing = startCaptures(m_currentPositionSeconds);
    if (m_playing) {
        emit statusChanged(QStringLiteral("Playback seeked to %1 seconds.").arg(secondsArgument(m_currentPositionSeconds)));
    } else {
        emit warningRaised(QStringLiteral("Playback seek failed because ffmpeg capture did not restart."));
    }
    return m_playing;
}

void FfmpegPlaybackController::setLoop(bool looping)
{
    if (m_options.loop == looping) {
        return;
    }

    m_options.loop = looping;
    if (m_playing) {
        restartCapturesAtCurrentPosition();
    }
}

void FfmpegPlaybackController::setAudioEnabled(bool enabled)
{
    if (m_options.audioEnabled == enabled) {
        return;
    }

    m_options.audioEnabled = enabled;
    if (!m_playing) {
        if (!enabled) {
            stopAudioCapture();
        }
        return;
    }

    if (enabled) {
        const bool audioStarted = startAudioCapture(m_currentPositionSeconds);
        m_audioVideoSynchronizer.reset(videoCaptureIsRunning() && audioStarted);
    } else {
        stopAudioCapture();
        m_audioVideoSynchronizer.reset(false);
    }
}

void FfmpegPlaybackController::setFormat(int width, int height, double fps)
{
    const int resolvedWidth = std::max(1, width);
    const int resolvedHeight = std::max(1, height);
    const double resolvedFps = fps > 0.0 ? fps : 30.0;
    if (m_options.width == resolvedWidth && m_options.height == resolvedHeight && m_options.fps == resolvedFps) {
        return;
    }

    m_options.width = resolvedWidth;
    m_options.height = resolvedHeight;
    m_options.fps = resolvedFps;
    if (m_playing) {
        restartCapturesAtCurrentPosition();
    }
}

bool FfmpegPlaybackController::isLoaded() const
{
    return m_loaded;
}

bool FfmpegPlaybackController::isPlaying() const
{
    return m_playing;
}

QString FfmpegPlaybackController::url() const
{
    return m_options.url;
}

double FfmpegPlaybackController::currentPositionSeconds() const
{
    return m_currentPositionSeconds;
}

double FfmpegPlaybackController::durationSeconds() const
{
    return m_durationSeconds;
}

FfmpegPlaybackOptions FfmpegPlaybackController::options() const
{
    return m_options;
}

bool FfmpegPlaybackController::startCaptures(double startSeconds)
{
    stopCaptures();

    const bool videoStarted = startVideoCapture(startSeconds);

    bool audioStarted = false;
    if (m_options.audioEnabled) {
        audioStarted = startAudioCapture(startSeconds);
    }

    m_audioVideoSynchronizer.reset(videoStarted && audioStarted);
    return videoStarted || audioStarted;
}

void FfmpegPlaybackController::stopCaptures()
{
    stopVideoCapture();
    stopAudioCapture();
    m_audioVideoSynchronizer.reset(false);
}

void FfmpegPlaybackController::restartCapturesAtCurrentPosition()
{
    if (!m_loaded || !m_playing) {
        return;
    }

    m_playing = startCaptures(m_currentPositionSeconds);
}

void FfmpegPlaybackController::startDurationProbe()
{
    stopDurationProbe();
    if (!m_loaded || m_options.url.isEmpty()) {
        return;
    }

    QString program;
    QStringList arguments;
    if (looksLikeYouTubeUrl(m_options.url)) {
        program = resolveYoutubeResolverExecutable();
        if (program.isEmpty()) {
            emit statusChanged(QStringLiteral("Duration unavailable because yt-dlp/youtube-dl was not found."));
            return;
        }
        m_durationProbeKind = DurationProbeKind::YoutubeResolver;
        arguments << QStringLiteral("--no-cookies")
                  << QStringLiteral("--no-cookies-from-browser")
                  << QStringLiteral("--no-playlist")
                  << QStringLiteral("--no-warnings")
                  << QStringLiteral("--print")
                  << QStringLiteral("duration")
                  << QStringLiteral("--extractor-args")
                  << youtubeExtractorArgs();
        arguments += youtubeJsRuntimeArguments();
        arguments << m_options.url;
    } else {
        program = resolveFfmpegExecutable();
        if (program.isEmpty()) {
            emit statusChanged(QStringLiteral("Duration unavailable because ffmpeg was not found."));
            return;
        }
        m_durationProbeKind = DurationProbeKind::Ffmpeg;
        arguments << QStringLiteral("-hide_banner")
                  << QStringLiteral("-i")
                  << m_options.url;
    }

    m_durationProbeOutput.clear();
    m_durationProbeErrorOutput.clear();
    m_durationProcess = new QProcess(this);
    m_durationProcess->setProcessChannelMode(QProcess::SeparateChannels);
    connect(m_durationProcess, &QProcess::readyReadStandardOutput, this, &FfmpegPlaybackController::readDurationProbeOutput);
    connect(m_durationProcess, &QProcess::readyReadStandardError, this, &FfmpegPlaybackController::readDurationProbeOutput);
    connect(m_durationProcess, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this, [this](int exitCode, QProcess::ExitStatus exitStatus) {
        durationProbeFinished(exitCode, static_cast<int>(exitStatus));
    });
    connect(m_durationProcess, &QProcess::errorOccurred, this, [this]() {
        emit statusChanged(QStringLiteral("Duration probe failed: %1").arg(m_durationProcess ? m_durationProcess->errorString() : QString()));
        stopDurationProbe();
    });

    m_durationProcess->start(program, arguments, QIODevice::ReadOnly);
    if (!m_durationProcess->waitForStarted(1000)) {
        emit statusChanged(QStringLiteral("Duration probe could not be started."));
        stopDurationProbe();
        return;
    }

    QTimer::singleShot(8000, this, [this, process = m_durationProcess]() {
        if (m_durationProcess != process || !m_durationProcess || m_durationProcess->state() == QProcess::NotRunning) {
            return;
        }
        emit statusChanged(QStringLiteral("Duration probe timed out."));
        stopDurationProbe();
    });
}

void FfmpegPlaybackController::stopDurationProbe()
{
    m_durationProbeKind = DurationProbeKind::None;
    m_durationProbeOutput.clear();
    m_durationProbeErrorOutput.clear();
    if (!m_durationProcess) {
        return;
    }

    QProcess* process = m_durationProcess;
    m_durationProcess = nullptr;
    process->disconnect(this);
    if (process->state() != QProcess::NotRunning) {
        process->terminate();
        if (!process->waitForFinished(500)) {
            process->kill();
            process->waitForFinished(500);
        }
    }
    process->deleteLater();
}

void FfmpegPlaybackController::readDurationProbeOutput()
{
    if (!m_durationProcess) {
        return;
    }

    m_durationProbeOutput.append(m_durationProcess->readAllStandardOutput());
    m_durationProbeErrorOutput.append(m_durationProcess->readAllStandardError());
}

void FfmpegPlaybackController::durationProbeFinished(int exitCode, int exitStatus)
{
    Q_UNUSED(exitCode)
    Q_UNUSED(exitStatus)

    QProcess* process = m_durationProcess;
    m_durationProcess = nullptr;
    if (process) {
        process->deleteLater();
    }

    const QString output = QString::fromLocal8Bit(m_durationProbeOutput);
    const QString errorOutput = QString::fromLocal8Bit(m_durationProbeErrorOutput);
    const double duration = m_durationProbeKind == DurationProbeKind::YoutubeResolver
        ? parseYoutubeDurationSeconds(output)
        : parseFfmpegDurationSeconds(output + QLatin1Char('\n') + errorOutput);

    m_durationProbeKind = DurationProbeKind::None;
    m_durationProbeOutput.clear();
    m_durationProbeErrorOutput.clear();

    if (duration <= 0.0) {
        emit statusChanged(QStringLiteral("Duration unavailable for this URL."));
        return;
    }

    m_durationSeconds = duration;
    emit durationChanged(m_durationSeconds);
    emit statusChanged(QStringLiteral("Duration detected: %1 seconds.").arg(secondsArgument(m_durationSeconds)));
}

QString FfmpegPlaybackController::resolveFfmpegExecutable() const
{
    const QStringList candidates = ffmpegExecutableCandidates();
    return candidates.isEmpty() ? QString() : candidates.first();
}

QString FfmpegPlaybackController::resolveYoutubeResolverExecutable() const
{
    const QStringList candidates = youtubeResolverCandidates();
    return candidates.isEmpty() ? QString() : candidates.first();
}

void FfmpegPlaybackController::handleVideoFrame(const VideoFrame& frame)
{
    updatePositionFromUsec(frame.ptsUsec);
    emit videoFrameReady(frame);
    for (const AudioFrame& audioFrame : m_audioVideoSynchronizer.submitVideoFrame(frame)) {
        emit audioFrameReady(audioFrame);
    }
}

void FfmpegPlaybackController::handleAudioFrame(const AudioFrame& frame)
{
    for (const AudioFrame& audioFrame : m_audioVideoSynchronizer.submitAudioFrame(frame)) {
        emit audioFrameReady(audioFrame);
    }
}

bool FfmpegPlaybackController::startVideoCapture(double startSeconds)
{
    if (!m_videoCapture) {
        return false;
    }

    bool started = false;
    QMetaObject::invokeMethod(m_videoCapture, [this, startSeconds, &started]() {
        started = m_videoCapture->start(
            m_options.url,
            m_options.width,
            m_options.height,
            m_options.fps,
            m_options.loop,
            startSeconds);
    }, Qt::BlockingQueuedConnection);
    return started;
}

bool FfmpegPlaybackController::startAudioCapture(double startSeconds)
{
    if (!m_audioCapture) {
        return false;
    }

    bool started = false;
    QMetaObject::invokeMethod(m_audioCapture, [this, startSeconds, &started]() {
        started = m_audioCapture->start(
            m_options.url,
            m_options.audioSampleRate,
            m_options.audioChannels,
            m_options.loop,
            startSeconds);
    }, Qt::BlockingQueuedConnection);
    return started;
}

void FfmpegPlaybackController::stopVideoCapture()
{
    if (!m_videoCapture) {
        return;
    }

    QMetaObject::invokeMethod(m_videoCapture, [this]() {
        m_videoCapture->stop();
    }, Qt::BlockingQueuedConnection);
}

void FfmpegPlaybackController::stopAudioCapture()
{
    if (!m_audioCapture) {
        return;
    }

    QMetaObject::invokeMethod(m_audioCapture, [this]() {
        m_audioCapture->stop();
    }, Qt::BlockingQueuedConnection);
}

bool FfmpegPlaybackController::videoCaptureIsRunning() const
{
    if (!m_videoCapture) {
        return false;
    }

    bool running = false;
    QMetaObject::invokeMethod(m_videoCapture, [this, &running]() {
        running = m_videoCapture->isRunning();
    }, Qt::BlockingQueuedConnection);
    return running;
}

void FfmpegPlaybackController::updatePositionFromUsec(qint64 ptsUsec)
{
    const double seconds = std::max(0.0, static_cast<double>(ptsUsec) / 1000000.0);
    if (seconds == m_currentPositionSeconds) {
        return;
    }

    m_currentPositionSeconds = seconds;
    emit positionChanged(m_currentPositionSeconds);
}

FfmpegPlaybackOptions FfmpegPlaybackController::normalizedOptions(FfmpegPlaybackOptions options)
{
    options.url = options.url.trimmed();
    options.width = std::max(1, options.width);
    options.height = std::max(1, options.height);
    if (options.fps <= 0.0) {
        options.fps = 30.0;
    }
    options.audioSampleRate = std::max(1, options.audioSampleRate);
    options.audioChannels = std::max(1, options.audioChannels);
    return options;
}

bool FfmpegPlaybackController::looksLikeYouTubeUrl(const QString& url)
{
    const QUrl parsed(url);
    const QString host = parsed.host().toLower();
    return host == QStringLiteral("youtu.be")
        || host.endsWith(QStringLiteral(".youtube.com"))
        || host == QStringLiteral("youtube.com")
        || host == QStringLiteral("www.youtube.com");
}

double FfmpegPlaybackController::parseFfmpegDurationSeconds(const QString& output)
{
    const QRegularExpression durationPattern(QStringLiteral(R"(Duration:\s*(\d+):(\d+):(\d+(?:\.\d+)?))"));
    const QRegularExpressionMatch match = durationPattern.match(output);
    if (!match.hasMatch()) {
        return 0.0;
    }

    bool hoursOk = false;
    bool minutesOk = false;
    bool secondsOk = false;
    const int hours = match.captured(1).toInt(&hoursOk);
    const int minutes = match.captured(2).toInt(&minutesOk);
    const double seconds = match.captured(3).toDouble(&secondsOk);
    if (!hoursOk || !minutesOk || !secondsOk) {
        return 0.0;
    }
    return static_cast<double>(hours * 3600 + minutes * 60) + seconds;
}

double FfmpegPlaybackController::parseYoutubeDurationSeconds(const QString& output)
{
    const QStringList lines = output.split(QLatin1Char('\n'));
    for (const QString& line : lines) {
        bool ok = false;
        const double seconds = line.trimmed().toDouble(&ok);
        if (ok && seconds > 0.0) {
            return seconds;
        }
    }
    return 0.0;
}

} // namespace framebridge
