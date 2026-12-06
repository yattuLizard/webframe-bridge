#include "framebridge/MpvRenderWidget.h"

#include "framebridge/Logger.h"
#include "framebridge/YoutubeResolverOptions.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QList>
#include <QMetaObject>
#include <QOpenGLContext>
#include <QOpenGLExtraFunctions>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions>
#include <QRect>
#include <QStandardPaths>
#include <QSurfaceFormat>
#include <QUrl>
#include <QVector>
#include <QWindow>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

#if defined(Q_OS_WIN)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace framebridge {

namespace {

constexpr const char* mpvOpenGlApiType = "opengl";
constexpr quint64 mpvRenderUpdateFrame = 1;

enum MpvEventId {
    MpvEventIdNone = 0,
    MpvEventIdLogMessage = 2,
    MpvEventIdStartFile = 6,
    MpvEventIdEndFile = 7,
    MpvEventIdFileLoaded = 8,
    MpvEventIdVideoReconfig = 17,
    MpvEventIdAudioReconfig = 18,
    MpvEventIdSeek = 20,
    MpvEventIdPlaybackRestart = 21,
    MpvEventIdQueueOverflow = 24
};

enum MpvEndFileReason {
    MpvEndFileReasonEof = 0,
    MpvEndFileReasonStop = 2,
    MpvEndFileReasonQuit = 3,
    MpvEndFileReasonError = 4,
    MpvEndFileReasonRedirect = 5
};

struct MpvEventLogMessage {
    const char* prefix;
    const char* level;
    const char* text;
    int logLevel;
};

struct MpvEventEndFile {
    MpvEndFileReason reason;
    int error;
    qint64 playlistEntryId;
    qint64 playlistInsertId;
    int playlistInsertNumEntries;
};

struct MpvEvent {
    MpvEventId eventId;
    int error;
    quint64 replyUserData;
    void* data;
};

QStringList mpvLibraryNames()
{
    return {
#if defined(Q_OS_WIN)
        QStringLiteral("mpv-2.dll"),
        QStringLiteral("libmpv-2.dll"),
        QStringLiteral("mpv.dll"),
        QStringLiteral("libmpv.dll"),
#elif defined(Q_OS_MACOS)
        QStringLiteral("libmpv.2.dylib"),
        QStringLiteral("libmpv.dylib"),
#else
        QStringLiteral("libmpv.so.2"),
        QStringLiteral("libmpv.so.1"),
        QStringLiteral("libmpv.so"),
#endif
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

void appendAbsoluteLibrary(QStringList& candidates, const QString& path)
{
    if (path.trimmed().isEmpty()) {
        return;
    }

    const QFileInfo fileInfo(path);
    if (fileInfo.isAbsolute()) {
        candidates.append(QDir::toNativeSeparators(fileInfo.absoluteFilePath()));
    }
}

void appendLibraryDirectory(QStringList& candidates, const QString& directoryPath)
{
    if (directoryPath.trimmed().isEmpty()) {
        return;
    }

    const QDir directory(directoryPath);
    if (!directory.isAbsolute()) {
        return;
    }

    for (const QString& libraryName : mpvLibraryNames()) {
        appendAbsoluteLibrary(candidates, directory.filePath(libraryName));
    }
}

QStringList mpvLibraryCandidates()
{
    QStringList candidates;
    appendAbsoluteLibrary(candidates, qEnvironmentVariable("FRAMEBRIDGE_MPV_LIBRARY"));
    appendLibraryDirectory(candidates, qEnvironmentVariable("FRAMEBRIDGE_MPV_ROOT"));

    const QDir appDir(QCoreApplication::applicationDirPath());
    appendLibraryDirectory(candidates, appDir.absolutePath());
    appendLibraryDirectory(candidates, appDir.filePath(QStringLiteral("mpv")));
    appendLibraryDirectory(candidates, appDir.filePath(QStringLiteral("../.deps/mpvnet")));
    appendLibraryDirectory(candidates, appDir.filePath(QStringLiteral("../.deps/mpv")));
    appendLibraryDirectory(candidates, appDir.filePath(QStringLiteral("../mpvnet")));
    appendLibraryDirectory(candidates, appDir.filePath(QStringLiteral("../mpv")));

#if defined(Q_OS_WIN)
    appendLibraryDirectory(candidates, QDir(qEnvironmentVariable("ProgramFiles")).filePath(QStringLiteral("mpv")));
    appendLibraryDirectory(candidates, QDir(qEnvironmentVariable("ProgramFiles(x86)")).filePath(QStringLiteral("mpv")));
#elif defined(Q_OS_MACOS)
    appendLibraryDirectory(candidates, appDir.filePath(QStringLiteral("../Frameworks")));
    appendLibraryDirectory(candidates, appDir.filePath(QStringLiteral("../Libraries")));
    appendLibraryDirectory(candidates, QStringLiteral("/opt/homebrew/lib"));
    appendLibraryDirectory(candidates, QStringLiteral("/usr/local/lib"));
#else
    candidates.append(QStringLiteral("libmpv.so.2"));
    candidates.append(QStringLiteral("libmpv.so.1"));
    candidates.append(QStringLiteral("libmpv.so"));
#endif

    candidates.removeDuplicates();
    return candidates;
}

#if defined(Q_OS_WIN)
void addDllSearchDirectoryForLibrary(const QString& libraryPath)
{
    const QFileInfo libraryInfo(libraryPath);
    const QString directoryPath = libraryInfo.absolutePath();
    if (directoryPath.isEmpty()) {
        return;
    }

    const std::wstring nativePath = QDir::toNativeSeparators(directoryPath).toStdWString();
    if (!SetDllDirectoryW(nativePath.c_str())) {
        Logger::instance().warning(QStringLiteral("Failed to add libmpv DLL search path: %1").arg(directoryPath));
    }
}

#endif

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

    for (const QString& executableName : youtubeResolverNames()) {
        appendAbsoluteExecutable(candidates, directory.filePath(executableName));
    }
}

QString resolvedYoutubeResolver()
{
    QStringList candidates;
    appendAbsoluteExecutable(candidates, qEnvironmentVariable("FRAMEBRIDGE_YTDLP"));
    appendExecutableDirectory(candidates, qEnvironmentVariable("FRAMEBRIDGE_YTDLP_ROOT"));

    const QDir appDir(QCoreApplication::applicationDirPath());
    appendExecutableDirectory(candidates, appDir.absolutePath());
    appendExecutableDirectory(candidates, appDir.filePath(QStringLiteral("yt-dlp")));
    appendExecutableDirectory(candidates, appDir.filePath(QStringLiteral("../.deps/yt-dlp")));
    appendExecutableDirectory(candidates, appDir.filePath(QStringLiteral("../yt-dlp")));

    for (const QString& executableName : youtubeResolverNames()) {
        appendAbsoluteExecutable(candidates, QStandardPaths::findExecutable(executableName));
    }

    candidates.removeDuplicates();
    return candidates.isEmpty() ? QString() : candidates.first();
}

bool looksLikeYouTubeUrl(const QString& url)
{
    const QUrl parsed(url);
    const QString host = parsed.host().toLower();
    return host == QStringLiteral("youtu.be")
        || host.endsWith(QStringLiteral(".youtube.com"))
        || host == QStringLiteral("youtube.com")
        || host == QStringLiteral("www.youtube.com");
}

QString endFileReasonText(MpvEndFileReason reason)
{
    switch (reason) {
    case MpvEndFileReasonEof:
        return QStringLiteral("eof");
    case MpvEndFileReasonStop:
        return QStringLiteral("stop");
    case MpvEndFileReasonQuit:
        return QStringLiteral("quit");
    case MpvEndFileReasonError:
        return QStringLiteral("error");
    case MpvEndFileReasonRedirect:
        return QStringLiteral("redirect");
    }
    return QStringLiteral("unknown");
}

QRect aspectFitRect(const QSize& source, const QSize& target)
{
    if (source.isEmpty() || target.isEmpty()) {
        return QRect(QPoint(0, 0), target);
    }

    const double scale = std::min(
        static_cast<double>(target.width()) / static_cast<double>(source.width()),
        static_cast<double>(target.height()) / static_cast<double>(source.height()));
    const int width = std::max(1, static_cast<int>(std::llround(source.width() * scale)));
    const int height = std::max(1, static_cast<int>(std::llround(source.height() * scale)));
    return QRect(
        (target.width() - width) / 2,
        (target.height() - height) / 2,
        width,
        height);
}

} // namespace

MpvRenderWidget::MpvRenderWidget(QWidget* parent)
    : QOpenGLWidget(parent)
{
    setMinimumSize(640, 360);
    setAutoFillBackground(false);

    m_pollTimer.setInterval(250);
    connect(&m_pollTimer, &QTimer::timeout, this, &MpvRenderWidget::pollPlaybackState);
}

MpvRenderWidget::~MpvRenderWidget()
{
    makeCurrent();
    freeRenderContext();
    releaseOutputResources();
    doneCurrent();
    destroyMpvHandle();
    if (m_library.isLoaded()) {
        m_library.unload();
    }
}

bool MpvRenderWidget::isAvailable() const
{
    return m_mpvInitialized;
}

bool MpvRenderWidget::isLoaded() const
{
    return m_loaded;
}

QString MpvRenderWidget::loadedUrl() const
{
    return m_loadedUrl;
}

double MpvRenderWidget::playbackPositionSeconds() const
{
    double value = 0.0;
    return getDoubleProperty("time-pos", &value) ? value : 0.0;
}

double MpvRenderWidget::durationSeconds() const
{
    double value = 0.0;
    return getDoubleProperty("duration", &value) ? value : 0.0;
}

bool MpvRenderWidget::load(const QString& url, bool autoplay)
{
    if (url.trimmed().isEmpty()) {
        emit warningRaised(QStringLiteral("URL is empty."));
        return false;
    }

    if (!ensureMpvHandle()) {
        emit warningRaised(QStringLiteral("libmpv render preview is unavailable. Set FRAMEBRIDGE_MPV_LIBRARY or FRAMEBRIDGE_MPV_ROOT."));
        return false;
    }

    if (looksLikeYouTubeUrl(url) && resolvedYoutubeResolver().isEmpty()) {
        emit warningRaised(QStringLiteral("YouTube URL detected, but yt-dlp/youtube-dl was not found for mpv."));
    }

    ensureRenderContextForPlayback();
    setFlagProperty("pause", !autoplay);
    m_youtubeAttempts.clear();
    m_youtubeAttemptIndex = 0;
    m_youtubeRetryQueued = false;
    m_youtubeAwaitingStartFile = false;
    if (looksLikeYouTubeUrl(url) && !resolvedYoutubeResolver().isEmpty()) {
        // A retry for an earlier URL may have left a later client in place.
        m_youtubeAttempts = youtubeExtractorArgAttempts();
        setMpvYtdlRawOptions(m_youtubeAttempts.first());
    }
    const bool loaded = command({ QByteArrayLiteral("loadfile"), url.toUtf8(), QByteArrayLiteral("replace") });
    if (loaded) {
        m_loaded = true;
        m_loadedUrl = url.trimmed();
        m_lastExternalFrameMsec = -1;
        m_externalFrameTimer.restart();
        m_lastPositionSeconds = -1.0;
        m_lastDurationSeconds = -1.0;
        m_eofReached = false;
        m_pollTimer.start();
        emit statusChanged(QStringLiteral("mpv render preview loaded."));
        update();
    }
    return loaded;
}

void MpvRenderWidget::retryYoutubeWithNextClient()
{
    m_youtubeRetryQueued = false;
    if (!m_loaded || m_loadedUrl.isEmpty() || m_youtubeAttemptIndex + 1 >= m_youtubeAttempts.size()) {
        return;
    }

    ++m_youtubeAttemptIndex;
    const QString extractorArgs = m_youtubeAttempts.at(m_youtubeAttemptIndex);
    Logger::instance().info(QStringLiteral("Retrying YouTube playback with yt-dlp %1 (attempt %2/%3).")
                                .arg(extractorArgs)
                                .arg(m_youtubeAttemptIndex + 1)
                                .arg(m_youtubeAttempts.size()));
    setMpvYtdlRawOptions(extractorArgs);
    // Messages from the failed load can still be queued; ignore them until the new file starts.
    m_youtubeAwaitingStartFile = true;
    if (command({ QByteArrayLiteral("loadfile"), m_loadedUrl.toUtf8(), QByteArrayLiteral("replace") })) {
        m_lastExternalFrameMsec = -1;
        m_externalFrameTimer.restart();
        m_lastPositionSeconds = -1.0;
        m_lastDurationSeconds = -1.0;
        m_eofReached = false;
        m_pollTimer.start();
    } else {
        m_youtubeAwaitingStartFile = false;
    }
}

void MpvRenderWidget::play()
{
    ensureRenderContextForPlayback();
    if (setFlagProperty("pause", false)) {
        m_eofReached = false;
        m_pollTimer.start();
        update();
        emit statusChanged(QStringLiteral("mpv render preview playing."));
    }
}

void MpvRenderWidget::pause()
{
    setFlagProperty("pause", true);
}

void MpvRenderWidget::stop()
{
    command({ QByteArrayLiteral("stop") });
    m_pollTimer.stop();
    m_loaded = false;
    m_loadedUrl.clear();
    m_lastExternalFrameMsec = -1;
    m_externalFrameTimer.invalidate();
    m_lastPositionSeconds = -1.0;
    m_lastDurationSeconds = -1.0;
    m_eofReached = false;
    emit positionChanged(0.0);
    update();
}

void MpvRenderWidget::seek(double seconds)
{
    m_eofReached = false;
    command({ QByteArrayLiteral("seek"), QByteArray::number(std::max(0.0, seconds), 'f', 3), QByteArrayLiteral("absolute") });
}

void MpvRenderWidget::setOutputFormat(int width, int height, double fps)
{
    const int safeWidth = std::max(1, width);
    const int safeHeight = std::max(1, height);
    const double safeFps = std::max(0.001, fps);
    if (m_outputWidth == safeWidth && m_outputHeight == safeHeight && std::abs(m_outputFps - safeFps) < 0.0001) {
        return;
    }

    m_outputWidth = safeWidth;
    m_outputHeight = safeHeight;
    m_outputFps = safeFps;
    m_lastExternalFrameMsec = -1;
    if (m_glInitialized) {
        makeCurrent();
        releaseOutputResources();
        doneCurrent();
    }
    update();
}

void MpvRenderWidget::setGpuFrameOutputEnabled(bool enabled)
{
    m_gpuFrameOutputEnabled = enabled;
}

void MpvRenderWidget::setReadbackOutputEnabled(bool enabled)
{
    m_readbackOutputEnabled = enabled;
    if (!enabled) {
        m_hasPendingReadback = false;
    }
}

void MpvRenderWidget::releaseExternalOutputResources()
{
    if (!m_glInitialized) {
        emit releaseGpuResourcesRequested();
        return;
    }

    makeCurrent();
    emit releaseGpuResourcesRequested();
    doneCurrent();
}

void MpvRenderWidget::setVolume(int volume)
{
    m_volume = std::clamp(volume, 0, 100);
    if (m_mpvInitialized) {
        setDoubleProperty("volume", static_cast<double>(m_volume));
    }
}

void MpvRenderWidget::setMuted(bool muted)
{
    m_muted = muted;
    if (m_mpvInitialized) {
        setFlagProperty("mute", m_muted || !m_audioEnabled);
    }
}

void MpvRenderWidget::setAudioEnabled(bool enabled)
{
    m_audioEnabled = enabled;
    if (m_mpvInitialized) {
        setFlagProperty("mute", m_muted || !m_audioEnabled);
    }
}

void MpvRenderWidget::setLooping(bool looping)
{
    m_looping = looping;
    if (m_mpvInitialized) {
        setStringProperty("loop-file", looping ? QByteArrayLiteral("inf") : QByteArrayLiteral("no"));
    }
}

void MpvRenderWidget::initializeGL()
{
    m_glInitialized = true;
    if (const QOpenGLContext* glContext = context()) {
        const QSurfaceFormat format = glContext->format();
        QString profile = QStringLiteral("no profile");
        if (format.profile() == QSurfaceFormat::CoreProfile) {
            profile = QStringLiteral("core profile");
        } else if (format.profile() == QSurfaceFormat::CompatibilityProfile) {
            profile = QStringLiteral("compatibility profile");
        }
        Logger::instance().info(QStringLiteral("OpenGL context for mpv render preview: %1.%2 (%3%4).")
                                    .arg(format.majorVersion())
                                    .arg(format.minorVersion())
                                    .arg(profile, glContext->isOpenGLES() ? QStringLiteral(", OpenGL ES") : QString()));
    }
    if (m_mpvInitialized) {
        ensureRenderContext();
    }
}

void MpvRenderWidget::paintGL()
{
    QOpenGLExtraFunctions* functions = context() ? context()->extraFunctions() : nullptr;
    const auto clearDefaultFramebuffer = [this, functions]() {
        if (!functions) {
            return;
        }
        functions->glBindFramebuffer(GL_DRAW_FRAMEBUFFER, defaultFramebufferObject());
        functions->glViewport(
            0,
            0,
            std::max(1, static_cast<int>(width() * devicePixelRatioF())),
            std::max(1, static_cast<int>(height() * devicePixelRatioF())));
        functions->glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
        functions->glClear(GL_COLOR_BUFFER_BIT);
    };

    if (!m_loaded && !m_renderContext) {
        clearDefaultFramebuffer();
        return;
    }

    if (!renderOutputFrame(functions)) {
        clearDefaultFramebuffer();
        return;
    }
    blitOutputFramebuffer(functions);
}

bool MpvRenderWidget::renderOutputFrame(QOpenGLExtraFunctions* functions)
{
    if (!functions || !ensureRenderContext() || !ensureOutputFramebuffer()) {
        return false;
    }

    m_mpvRenderContextUpdate(m_renderContext);
    m_outputFbo->bind();
    MpvOpenGlFbo fbo {
        static_cast<int>(m_outputFbo->handle()),
        m_outputFbo->width(),
        m_outputFbo->height(),
        0
    };
    int flipY = 1;
    MpvRenderParam params[] = {
        { MpvRenderParamOpenGlFbo, &fbo },
        { MpvRenderParamFlipY, &flipY },
        { MpvRenderParamInvalid, nullptr },
    };
    m_mpvRenderContextRender(m_renderContext, params);
    m_outputFbo->release();

    if ((m_gpuFrameOutputEnabled || m_readbackOutputEnabled) && shouldSubmitExternalFrame()) {
        if (m_gpuFrameOutputEnabled) {
            submitGpuFrame();
        }
        if (m_readbackOutputEnabled) {
            readbackOutputFramebuffer(functions);
        }
    }
    return true;
}

bool MpvRenderWidget::previewIsHidden() const
{
    const QWidget* topLevel = window();
    if (!isVisible() || !topLevel || topLevel->isMinimized()) {
        return true;
    }
    const QWindow* handle = topLevel->windowHandle();
    return handle && !handle->isExposed();
}

void MpvRenderWidget::renderHiddenOutputFrame()
{
    // Qt does not call paintGL() while the window is minimized or otherwise not
    // exposed, which used to freeze NDI/Spout2/Syphon. Render the output frame
    // directly with the widget's context instead; the preview itself is skipped.
    if (!m_glInitialized || !context() || !(m_gpuFrameOutputEnabled || m_readbackOutputEnabled)) {
        return;
    }
    makeCurrent();
    renderOutputFrame(context()->extraFunctions());
    doneCurrent();
}

bool MpvRenderWidget::ensureMpvHandle()
{
    if (m_mpvInitialized) {
        return true;
    }
    if (!resolveSymbols()) {
        return false;
    }

    Logger::instance().info(QStringLiteral("Creating libmpv render handle."));
    m_handle = m_mpvCreate();
    if (!m_handle) {
        emit warningRaised(QStringLiteral("mpv_create failed."));
        return false;
    }

    Logger::instance().info(QStringLiteral("Configuring libmpv render options."));
    const auto setMpvOption = [this](const char* name, const char* value) {
        const int optionResult = m_mpvSetOptionString(m_handle, name, value);
        if (optionResult < 0) {
            Logger::instance().warning(QStringLiteral("libmpv option failed: %1=%2 (%3)")
                                           .arg(QString::fromLatin1(name),
                                                QString::fromLatin1(value),
                                                errorText(optionResult)));
        }
        return optionResult >= 0;
    };

    setMpvOption("terminal", "no");
    setMpvOption("config", "no");
    setMpvOption("msg-level", "all=v");
    setMpvOption("load-scripts", "yes");
    setMpvOption("ytdl", "yes");
    setMpvOption("keep-open", "yes");
    setMpvOption("force-window", "no");
    setMpvOption("vo", "libmpv");
    setMpvOption("hwdec", "no");

    const QString youtubeResolver = resolvedYoutubeResolver();
    if (!youtubeResolver.isEmpty()) {
        const QByteArray scriptOptions = QByteArrayLiteral("ytdl_hook-ytdl_path=")
            + QDir::toNativeSeparators(youtubeResolver).toUtf8();
        setMpvOption("script-opts", scriptOptions.constData());
        const QByteArray formatSelector = youtubeMpvFormatSelector().toUtf8();
        setMpvOption("ytdl-format", formatSelector.constData());

        const QString extractorArgs = youtubeExtractorArgAttempts().first();
        setMpvYtdlRawOptions(extractorArgs);
        Logger::instance().info(QStringLiteral("Using YouTube resolver for mpv without cookies: %1 (%2, format=%3)")
                                    .arg(youtubeResolver, extractorArgs, youtubeMpvFormatSelector()));
    }

    Logger::instance().info(QStringLiteral("Initializing libmpv render runtime."));
    const int result = m_mpvInitialize(m_handle);
    if (result < 0) {
        emit warningRaised(QStringLiteral("mpv_initialize failed: %1").arg(errorText(result)));
        destroyMpvHandle();
        return false;
    }

    if (m_mpvRequestLogMessages) {
        const int logResult = m_mpvRequestLogMessages(m_handle, "info");
        if (logResult < 0) {
            Logger::instance().warning(QStringLiteral("libmpv log subscription failed: %1").arg(errorText(logResult)));
        }
    }

    m_mpvInitialized = true;
    setVolume(m_volume);
    setMuted(m_muted);
    setAudioEnabled(m_audioEnabled);
    setLooping(m_looping);
    emit statusChanged(QStringLiteral("libmpv render preview initialized."));
    return true;
}

bool MpvRenderWidget::ensureRenderContext()
{
    if (m_renderContext) {
        return true;
    }
    if (!m_glInitialized || !ensureMpvHandle()) {
        return false;
    }

    const char* apiType = mpvOpenGlApiType;
    MpvOpenGlInitParams glInit {
        &MpvRenderWidget::getProcAddress,
        this,
        nullptr,
    };
    MpvRenderParam params[] = {
        { MpvRenderParamApiType, const_cast<char*>(apiType) },
        { MpvRenderParamOpenGlInitParams, &glInit },
        { MpvRenderParamInvalid, nullptr },
    };

    const int result = m_mpvRenderContextCreate(&m_renderContext, m_handle, params);
    if (result < 0) {
        emit warningRaised(QStringLiteral("mpv_render_context_create failed: %1").arg(errorText(result)));
        m_renderContext = nullptr;
        return false;
    }

    m_mpvRenderContextSetUpdateCallback(m_renderContext, &MpvRenderWidget::onMpvRenderUpdate, this);
    return true;
}

bool MpvRenderWidget::ensureRenderContextForPlayback()
{
    if (!m_glInitialized || !context()) {
        update();
        return false;
    }

    makeCurrent();
    const bool ready = ensureRenderContext();
    doneCurrent();
    if (!ready) {
        emit warningRaised(QStringLiteral("libmpv render context is not ready; playback may not show video yet."));
    }
    return ready;
}

bool MpvRenderWidget::loadLibrary()
{
    if (m_library.isLoaded()) {
        return true;
    }

    const QStringList candidates = mpvLibraryCandidates();
    QStringList failures;
    for (const QString& candidate : candidates) {
#if defined(Q_OS_WIN)
        addDllSearchDirectoryForLibrary(candidate);
#endif
        m_library.setFileName(candidate);
        if (m_library.load()) {
            Logger::instance().info(QStringLiteral("Loaded libmpv render runtime: %1").arg(candidate));
            return true;
        }
        failures.append(QStringLiteral("%1 (%2)").arg(candidate, m_library.errorString()));
    }

    emit warningRaised(QStringLiteral("Failed to load libmpv render runtime. Tried: %1").arg(failures.join(QStringLiteral(", "))));
    return false;
}

bool MpvRenderWidget::resolveSymbols()
{
    if (m_symbolsResolved) {
        return true;
    }
    if (!loadLibrary()) {
        return false;
    }

#define FRAMEBRIDGE_RESOLVE_MPV(name, member) \
    member = reinterpret_cast<decltype(member)>(m_library.resolve(name)); \
    if (!(member)) { \
        emit warningRaised(QStringLiteral("libmpv symbol not found: %1").arg(QStringLiteral(name))); \
        return false; \
    }

    FRAMEBRIDGE_RESOLVE_MPV("mpv_create", m_mpvCreate)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_initialize", m_mpvInitialize)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_terminate_destroy", m_mpvTerminateDestroy)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_set_option", m_mpvSetOption)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_set_option_string", m_mpvSetOptionString)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_get_property", m_mpvGetProperty)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_set_property", m_mpvSetProperty)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_set_property_string", m_mpvSetPropertyString)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_command", m_mpvCommand)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_error_string", m_mpvErrorString)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_render_context_create", m_mpvRenderContextCreate)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_render_context_set_update_callback", m_mpvRenderContextSetUpdateCallback)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_render_context_update", m_mpvRenderContextUpdate)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_render_context_render", m_mpvRenderContextRender)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_render_context_free", m_mpvRenderContextFree)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_request_log_messages", m_mpvRequestLogMessages)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_wait_event", m_mpvWaitEvent)

#undef FRAMEBRIDGE_RESOLVE_MPV

    m_symbolsResolved = true;
    return true;
}

bool MpvRenderWidget::command(std::initializer_list<QByteArray> arguments)
{
    if (!ensureMpvHandle()) {
        return false;
    }

    QList<QByteArray> owned;
    owned.reserve(static_cast<int>(arguments.size()));
    for (const QByteArray& argument : arguments) {
        owned.append(argument);
    }

    QList<const char*> raw;
    raw.reserve(owned.size() + 1);
    for (const QByteArray& argument : std::as_const(owned)) {
        raw.append(argument.constData());
    }
    raw.append(nullptr);

    const int result = m_mpvCommand(m_handle, raw.data());
    if (result < 0) {
        emit warningRaised(QStringLiteral("mpv command failed: %1").arg(errorText(result)));
        return false;
    }
    return true;
}

bool MpvRenderWidget::setMpvYtdlRawOptions(const QString& extractorArgs)
{
    if (!m_handle || !m_mpvSetOption) {
        return false;
    }

    const QStringList rawOptions = youtubeNoCookieMpvRawOptions(extractorArgs);
    QVector<QByteArray> keyStorage;
    QVector<QByteArray> valueStorage;
    QVector<MpvNode> values;
    QVector<char*> keys;
    keyStorage.reserve(rawOptions.size());
    valueStorage.reserve(rawOptions.size());
    values.resize(rawOptions.size());
    keys.resize(rawOptions.size());

    for (qsizetype i = 0; i < rawOptions.size(); ++i) {
        const QString& rawOption = rawOptions.at(i);
        const qsizetype separator = rawOption.indexOf(QLatin1Char('='));
        const QString key = separator >= 0 ? rawOption.left(separator) : rawOption;
        const QString value = separator >= 0 ? rawOption.mid(separator + 1) : QString();

        keyStorage.append(key.toUtf8());
        valueStorage.append(value.toUtf8());
        values[i].u.string = valueStorage[i].data();
        values[i].format = MpvFormatString;
        keys[i] = keyStorage[i].data();
    }

    MpvNodeList optionList {
        static_cast<int>(rawOptions.size()),
        values.data(),
        keys.data(),
    };
    MpvNode optionNode {};
    optionNode.u.list = &optionList;
    optionNode.format = MpvFormatNodeMap;

    const int result = m_mpvSetOption(m_handle, "ytdl-raw-options", MpvFormatNode, &optionNode);
    if (result < 0) {
        Logger::instance().warning(QStringLiteral("Failed to set structured yt-dlp raw options for mpv: %1")
                                       .arg(errorText(result)));
        return false;
    }

    return true;
}

bool MpvRenderWidget::setFlagProperty(const char* name, bool value)
{
    if (!ensureMpvHandle()) {
        return false;
    }
    int flag = value ? 1 : 0;
    return m_mpvSetProperty(m_handle, name, MpvFormatFlag, &flag) >= 0;
}

bool MpvRenderWidget::getFlagProperty(const char* name, bool* value) const
{
    if (!m_mpvInitialized || !m_handle || !m_mpvGetProperty || !value) {
        return false;
    }
    int flag = 0;
    if (m_mpvGetProperty(m_handle, name, MpvFormatFlag, &flag) < 0) {
        return false;
    }
    *value = flag != 0;
    return true;
}

bool MpvRenderWidget::setDoubleProperty(const char* name, double value)
{
    if (!ensureMpvHandle()) {
        return false;
    }
    return m_mpvSetProperty(m_handle, name, MpvFormatDouble, &value) >= 0;
}

bool MpvRenderWidget::setStringProperty(const char* name, const QByteArray& value)
{
    if (!ensureMpvHandle()) {
        return false;
    }
    return m_mpvSetPropertyString(m_handle, name, value.constData()) >= 0;
}

bool MpvRenderWidget::getDoubleProperty(const char* name, double* value) const
{
    if (!m_mpvInitialized || !m_handle || !m_mpvGetProperty || !value) {
        return false;
    }
    return m_mpvGetProperty(m_handle, name, MpvFormatDouble, value) >= 0;
}

QString MpvRenderWidget::errorText(int code) const
{
    if (m_mpvErrorString) {
        return QString::fromUtf8(m_mpvErrorString(code));
    }
    return QStringLiteral("mpv error %1").arg(code);
}

bool MpvRenderWidget::ensureOutputFramebuffer()
{
    const QSize targetSize = renderTargetSize();
    if (m_outputFbo && m_outputFbo->isValid() && m_outputFbo->size() == targetSize) {
        return true;
    }

    releaseOutputResources();
    m_outputFbo = std::make_unique<QOpenGLFramebufferObject>(targetSize);
    if (!m_outputFbo->isValid()) {
        emit warningRaised(QStringLiteral("Failed to create mpv output framebuffer %1x%2.")
                               .arg(targetSize.width())
                               .arg(targetSize.height()));
        m_outputFbo.reset();
        return false;
    }
    return true;
}

QSize MpvRenderWidget::renderTargetSize() const
{
    if (m_gpuFrameOutputEnabled || m_readbackOutputEnabled) {
        return QSize(std::max(1, m_outputWidth), std::max(1, m_outputHeight));
    }

    return QSize(
        std::max(1, static_cast<int>(width() * devicePixelRatioF())),
        std::max(1, static_cast<int>(height() * devicePixelRatioF())));
}

bool MpvRenderWidget::shouldSubmitExternalFrame()
{
    const qint64 intervalMsec = std::max<qint64>(1, static_cast<qint64>(std::llround(1000.0 / std::max(0.001, m_outputFps))));
    if (!m_externalFrameTimer.isValid()) {
        m_externalFrameTimer.start();
        m_lastExternalFrameMsec = -1;
    }

    const qint64 now = m_externalFrameTimer.elapsed();
    if (m_lastExternalFrameMsec >= 0 && now - m_lastExternalFrameMsec < intervalMsec) {
        return false;
    }

    m_lastExternalFrameMsec = now;
    return true;
}

void MpvRenderWidget::blitOutputFramebuffer(QOpenGLExtraFunctions* functions)
{
    if (!functions || !m_outputFbo) {
        return;
    }

    const QSize targetSize(
        std::max(1, static_cast<int>(width() * devicePixelRatioF())),
        std::max(1, static_cast<int>(height() * devicePixelRatioF())));
    const QRect targetRect = aspectFitRect(m_outputFbo->size(), targetSize);

    functions->glBindFramebuffer(GL_READ_FRAMEBUFFER, m_outputFbo->handle());
    functions->glBindFramebuffer(GL_DRAW_FRAMEBUFFER, defaultFramebufferObject());
    functions->glViewport(0, 0, targetSize.width(), targetSize.height());
    functions->glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
    functions->glClear(GL_COLOR_BUFFER_BIT);
    functions->glBlitFramebuffer(
        0,
        0,
        m_outputFbo->width(),
        m_outputFbo->height(),
        targetRect.left(),
        targetRect.top(),
        targetRect.right() + 1,
        targetRect.bottom() + 1,
        GL_COLOR_BUFFER_BIT,
        GL_LINEAR);
    functions->glBindFramebuffer(GL_FRAMEBUFFER, defaultFramebufferObject());
}

void MpvRenderWidget::submitGpuFrame()
{
    if (!m_outputFbo || !m_outputFbo->isValid()) {
        return;
    }

    GpuVideoFrame frame;
    frame.textureId = m_outputFbo->texture();
    frame.textureTarget = GL_TEXTURE_2D;
    frame.hostFramebufferId = defaultFramebufferObject();
    frame.width = m_outputFbo->width();
    frame.height = m_outputFbo->height();
    frame.invert = true;
    frame.ptsUsec = static_cast<qint64>(playbackPositionSeconds() * 1000000.0);
    emit gpuFrameReady(frame);
}

void MpvRenderWidget::readbackOutputFramebuffer(QOpenGLExtraFunctions* functions)
{
    if (!functions || !m_outputFbo || !m_outputFbo->isValid()) {
        return;
    }

    const int width = m_outputFbo->width();
    const int height = m_outputFbo->height();
    if (!ensureReadbackBuffers(functions, width, height)) {
        return;
    }

    const int readIndex = m_readbackPboIndex;
    const int mapIndex = 1 - m_readbackPboIndex;
    if (m_hasPendingReadback) {
        emitMappedReadbackFrame(functions, mapIndex, width, height);
    }

    functions->glBindFramebuffer(GL_READ_FRAMEBUFFER, m_outputFbo->handle());
    functions->glReadBuffer(GL_COLOR_ATTACHMENT0);
    functions->glBindBuffer(GL_PIXEL_PACK_BUFFER, m_readbackPbos[readIndex]);
    functions->glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    functions->glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    functions->glBindFramebuffer(GL_FRAMEBUFFER, defaultFramebufferObject());

    m_readbackPboIndex = mapIndex;
    m_hasPendingReadback = true;
}

bool MpvRenderWidget::ensureReadbackBuffers(QOpenGLExtraFunctions* functions, int width, int height)
{
    if (!functions || width <= 0 || height <= 0) {
        return false;
    }

    const QSize size(width, height);
    if (m_readbackPbos[0] != 0 && m_readbackPbos[1] != 0 && m_readbackSize == size) {
        return true;
    }

    releaseReadbackBuffers(functions);
    functions->glGenBuffers(2, m_readbackPbos.data());
    const qsizetype requiredBytes = static_cast<qsizetype>(width) * height * 4;
    for (unsigned int pbo : m_readbackPbos) {
        functions->glBindBuffer(GL_PIXEL_PACK_BUFFER, pbo);
        functions->glBufferData(GL_PIXEL_PACK_BUFFER, requiredBytes, nullptr, GL_STREAM_READ);
    }
    functions->glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    m_readbackSize = size;
    m_readbackPboIndex = 0;
    m_hasPendingReadback = false;
    m_warnedReadbackFailure = false;
    return m_readbackPbos[0] != 0 && m_readbackPbos[1] != 0;
}

void MpvRenderWidget::emitMappedReadbackFrame(QOpenGLExtraFunctions* functions, int pboIndex, int width, int height)
{
    if (!functions || pboIndex < 0 || pboIndex >= static_cast<int>(m_readbackPbos.size()) || m_readbackPbos[pboIndex] == 0) {
        return;
    }

    const qsizetype rowBytes = static_cast<qsizetype>(width) * 4;
    const qsizetype requiredBytes = rowBytes * height;
    functions->glBindBuffer(GL_PIXEL_PACK_BUFFER, m_readbackPbos[pboIndex]);
    void* data = functions->glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, requiredBytes, GL_MAP_READ_BIT);
    if (!data) {
        functions->glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        if (!m_warnedReadbackFailure) {
            emit warningRaised(QStringLiteral("OpenGL PBO readback failed; NDI video frame was skipped."));
            m_warnedReadbackFailure = true;
        }
        return;
    }

    m_readbackScratch.resize(requiredBytes);
    const auto* source = static_cast<const char*>(data);
    char* destination = m_readbackScratch.data();
    for (int row = 0; row < height; ++row) {
        std::memcpy(
            destination + static_cast<qsizetype>(row) * rowBytes,
            source + static_cast<qsizetype>(height - 1 - row) * rowBytes,
            static_cast<size_t>(rowBytes));
    }

    functions->glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
    functions->glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    m_warnedReadbackFailure = false;

    VideoFrame frame;
    frame.width = width;
    frame.height = height;
    frame.rgba = m_readbackScratch;
    frame.ptsUsec = static_cast<qint64>(playbackPositionSeconds() * 1000000.0);
    emit videoFrameReady(frame);
}

void MpvRenderWidget::releaseOutputResources()
{
    QOpenGLExtraFunctions* functions = context() ? context()->extraFunctions() : nullptr;
    if (functions) {
        releaseReadbackBuffers(functions);
    }
    m_outputFbo.reset();
}

void MpvRenderWidget::releaseReadbackBuffers(QOpenGLExtraFunctions* functions)
{
    if (functions && (m_readbackPbos[0] != 0 || m_readbackPbos[1] != 0)) {
        functions->glDeleteBuffers(2, m_readbackPbos.data());
    }
    m_readbackPbos = { 0, 0 };
    m_readbackSize = QSize();
    m_hasPendingReadback = false;
}

void MpvRenderWidget::pollPlaybackState()
{
    drainMpvEvents();

    const double position = playbackPositionSeconds();
    if (std::abs(position - m_lastPositionSeconds) > 0.05) {
        m_lastPositionSeconds = position;
        emit positionChanged(position);
    }

    const double duration = durationSeconds();
    if (duration > 0.0 && std::abs(duration - m_lastDurationSeconds) > 0.05) {
        m_lastDurationSeconds = duration;
        emit durationChanged(duration);
    }

    bool eofReached = false;
    if (m_loaded && getFlagProperty("eof-reached", &eofReached)) {
        if (eofReached && !m_eofReached) {
            m_eofReached = true;
            emit playbackFinished();
        } else if (!eofReached) {
            m_eofReached = false;
        }
    }
}

void MpvRenderWidget::drainMpvEvents()
{
    if (!m_mpvInitialized || !m_handle || !m_mpvWaitEvent) {
        return;
    }

    for (;;) {
        auto* event = static_cast<MpvEvent*>(m_mpvWaitEvent(m_handle, 0.0));
        if (!event || event->eventId == MpvEventIdNone) {
            break;
        }
        handleMpvEvent(event);
    }
}

void MpvRenderWidget::handleMpvEvent(void* rawEvent)
{
    auto* event = static_cast<MpvEvent*>(rawEvent);
    if (!event) {
        return;
    }

    switch (event->eventId) {
    case MpvEventIdLogMessage: {
        auto* message = static_cast<MpvEventLogMessage*>(event->data);
        if (!message || !message->text) {
            return;
        }
        const QString prefix = QString::fromUtf8(message->prefix ? message->prefix : "mpv");
        const QString level = QString::fromUtf8(message->level ? message->level : "info");
        const QString text = QString::fromUtf8(message->text).trimmed();
        if (text.isEmpty()) {
            return;
        }
        const QString formatted = QStringLiteral("mpv[%1/%2] %3").arg(prefix, level, text);
        if (!m_youtubeAttempts.isEmpty() && !m_youtubeRetryQueued && !m_youtubeAwaitingStartFile
            && youtubeMpvLogLooksRetryable(text)) {
            if (m_youtubeAttemptIndex + 1 < m_youtubeAttempts.size()) {
                m_youtubeRetryQueued = true;
                QTimer::singleShot(0, this, &MpvRenderWidget::retryYoutubeWithNextClient);
            } else if (m_youtubeAttempts.size() > 1) {
                m_youtubeRetryQueued = true;
                emit warningRaised(QStringLiteral(
                    "YouTube playback failed with every yt-dlp client. Update yt-dlp from Tools > Check yt-dlp Updates..."));
            }
        }
        if (level == QStringLiteral("fatal") || level == QStringLiteral("error") || level == QStringLiteral("warn")) {
            Logger::instance().warning(formatted);
        } else {
            Logger::instance().info(formatted);
        }
        break;
    }
    case MpvEventIdStartFile:
        m_youtubeAwaitingStartFile = false;
        Logger::instance().info(QStringLiteral("mpv playback start-file."));
        break;
    case MpvEventIdFileLoaded:
        emit statusChanged(QStringLiteral("mpv file loaded; playback can start."));
        update();
        break;
    case MpvEventIdPlaybackRestart:
        emit statusChanged(QStringLiteral("mpv playback restarted."));
        update();
        break;
    case MpvEventIdSeek:
        Logger::instance().info(QStringLiteral("mpv playback seek."));
        break;
    case MpvEventIdVideoReconfig:
        Logger::instance().info(QStringLiteral("mpv video reconfigured."));
        update();
        break;
    case MpvEventIdAudioReconfig:
        Logger::instance().info(QStringLiteral("mpv audio reconfigured."));
        break;
    case MpvEventIdEndFile: {
        auto* endFile = static_cast<MpvEventEndFile*>(event->data);
        const QString reason = endFile ? endFileReasonText(endFile->reason) : QStringLiteral("unknown");
        const int error = endFile ? endFile->error : 0;
        const QString message = QStringLiteral("mpv end-file: reason=%1 error=%2 (%3)")
                                    .arg(reason)
                                    .arg(error)
                                    .arg(errorText(error));
        if (endFile && endFile->reason == MpvEndFileReasonError) {
            emit warningRaised(message);
        } else {
            Logger::instance().info(message);
        }
        break;
    }
    case MpvEventIdQueueOverflow:
        emit warningRaised(QStringLiteral("mpv event queue overflow; playback diagnostics may be incomplete."));
        break;
    case MpvEventIdNone:
        break;
    }
}

void MpvRenderWidget::freeRenderContext()
{
    if (m_renderContext && m_mpvRenderContextFree) {
        m_mpvRenderContextSetUpdateCallback(m_renderContext, nullptr, nullptr);
        m_mpvRenderContextFree(m_renderContext);
    }
    m_renderContext = nullptr;
}

void MpvRenderWidget::destroyMpvHandle()
{
    if (m_handle && m_mpvTerminateDestroy) {
        m_mpvTerminateDestroy(m_handle);
    }
    m_handle = nullptr;
    m_mpvInitialized = false;
}

void MpvRenderWidget::onMpvRenderUpdate(void* context)
{
    auto* widget = static_cast<MpvRenderWidget*>(context);
    if (!widget) {
        return;
    }
    QMetaObject::invokeMethod(widget, [widget]() {
        if (widget->m_renderContext
            && (widget->m_mpvRenderContextUpdate(widget->m_renderContext) & mpvRenderUpdateFrame) != 0) {
            if (widget->previewIsHidden()) {
                widget->renderHiddenOutputFrame();
            } else {
                widget->update();
            }
        }
    }, Qt::QueuedConnection);
}

void* MpvRenderWidget::getProcAddress(void* context, const char* name)
{
    auto* widget = static_cast<MpvRenderWidget*>(context);
    QOpenGLContext* glContext = widget ? widget->context() : QOpenGLContext::currentContext();
    if (!glContext) {
        return nullptr;
    }
    return reinterpret_cast<void*>(glContext->getProcAddress(QByteArray(name)));
}

} // namespace framebridge
