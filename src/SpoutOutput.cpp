#include "framebridge/SpoutOutput.h"

#include <SpoutLibrary.h>

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QSurfaceFormat>

namespace framebridge {

namespace {

QStringList spoutLibraryNames()
{
    return {
        QStringLiteral("SpoutLibrary.dll"),
        QStringLiteral("Spout.dll"),
    };
}

void appendAbsoluteLibrary(QStringList& candidates, const QString& path)
{
    if (path.trimmed().isEmpty()) {
        return;
    }

    const QFileInfo fileInfo(path);
    if (fileInfo.isAbsolute() && fileInfo.exists() && fileInfo.isFile()) {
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

    for (const QString& libraryName : spoutLibraryNames()) {
        appendAbsoluteLibrary(candidates, directory.filePath(libraryName));
    }
}

QStringList spoutLibraryCandidates()
{
    QStringList candidates;
    appendAbsoluteLibrary(candidates, qEnvironmentVariable("FRAMEBRIDGE_SPOUT2_LIBRARY"));

    const QStringList roots = {
#ifdef FRAMEBRIDGE_SPOUT2_ROOT_HINT
        QStringLiteral(FRAMEBRIDGE_SPOUT2_ROOT_HINT),
#endif
        qEnvironmentVariable("FRAMEBRIDGE_SPOUT2_ROOT"),
        qEnvironmentVariable("SPOUT2_ROOT"),
        qEnvironmentVariable("SPOUT2_SDK_DIR"),
        qEnvironmentVariable("SPOUT2_SDK"),
    };
    for (const QString& root : roots) {
        appendLibraryDirectory(candidates, root);
        appendLibraryDirectory(candidates, QDir(root).filePath(QStringLiteral("MD/bin")));
        appendLibraryDirectory(candidates, QDir(root).filePath(QStringLiteral("MT/bin")));
        appendLibraryDirectory(candidates, QDir(root).filePath(QStringLiteral("bin")));
        appendLibraryDirectory(candidates, QDir(root).filePath(QStringLiteral("sdk/Spout-SDK-binaries/Libs_2-007-017/MD/bin")));
        appendLibraryDirectory(candidates, QDir(root).filePath(QStringLiteral("sdk/Spout-SDK-binaries/Libs_2-007-017/MT/bin")));
    }

    appendLibraryDirectory(candidates, QCoreApplication::applicationDirPath());
    candidates.append(QStringLiteral("SpoutLibrary"));
    candidates.removeDuplicates();
    return candidates;
}

SPOUTHANDLE toSpout(void* spout)
{
    return static_cast<SPOUTHANDLE>(spout);
}

} // namespace

SpoutOutput::SpoutOutput(QObject* parent)
    : IOutputSink(parent)
{
}

SpoutOutput::~SpoutOutput()
{
    stop();
}

QString SpoutOutput::id() const
{
    return QStringLiteral("spout");
}

QString SpoutOutput::displayName() const
{
    return QStringLiteral("Spout2");
}

bool SpoutOutput::start(const OutputConfig& config)
{
    stop();

    if (!resolveSymbols()) {
        return false;
    }

    m_sourceNameUtf8 = config.sourceName.toUtf8();
    m_width = config.width;
    m_height = config.height;
    m_senderCreated = false;
    m_warnedSendFailure = false;
    m_loggedFirstVideoFrame = false;

    emit statusChanged(QStringLiteral("Spout2 sender ready: %1").arg(config.sourceName));
    return true;
}

void SpoutOutput::stop()
{
    releaseSpoutInterface();
    if (m_context) {
        m_context->doneCurrent();
    }
}

void SpoutOutput::submitVideoFrame(const VideoFrame& frame)
{
    if (frame.width <= 0 || frame.height <= 0) {
        return;
    }

    const qsizetype requiredBytes = static_cast<qsizetype>(frame.width) * frame.height * 4;
    if (frame.rgba.size() < requiredBytes) {
        return;
    }

    if (!ensureOpenGlContext()) {
        return;
    }
    if (!m_context->makeCurrent(m_surface.get())) {
        if (!m_warnedSendFailure) {
            emit warningRaised(QStringLiteral("Failed to make Spout2 OpenGL context current for '%1'.").arg(QString::fromUtf8(m_sourceNameUtf8)));
            m_warnedSendFailure = true;
        }
        return;
    }
    if (!ensureSpoutInterface()) {
        return;
    }

    SPOUTHANDLE spout = toSpout(m_spout);

    if (frame.width != m_width || frame.height != m_height) {
        if (m_senderCreated) {
            spout->ReleaseSender();
        }
        m_width = frame.width;
        m_height = frame.height;
        m_senderCreated = false;
    }

    if (!spout->SendImage(reinterpret_cast<const unsigned char*>(frame.rgba.constData()),
            static_cast<unsigned int>(frame.width),
            static_cast<unsigned int>(frame.height),
            GL_RGBA,
            false)) {
        if (!m_warnedSendFailure) {
            emit warningRaised(QStringLiteral("Spout2 SendImage failed for '%1'.").arg(QString::fromUtf8(m_sourceNameUtf8)));
            m_warnedSendFailure = true;
        }
        return;
    }

    m_senderCreated = true;
    m_warnedSendFailure = false;
    if (!m_loggedFirstVideoFrame) {
        emit statusChanged(QStringLiteral("Spout2 video frames sending: %1").arg(QString::fromUtf8(m_sourceNameUtf8)));
        m_loggedFirstVideoFrame = true;
    }
}

void SpoutOutput::submitGpuVideoFrame(const GpuVideoFrame& frame)
{
    if (frame.textureId == 0 || frame.width <= 0 || frame.height <= 0) {
        return;
    }

    if (!QOpenGLContext::currentContext()) {
        if (!m_warnedSendFailure) {
            emit warningRaised(QStringLiteral("Spout2 GPU texture send requires the source OpenGL context to be current for '%1'.")
                                   .arg(QString::fromUtf8(m_sourceNameUtf8)));
            m_warnedSendFailure = true;
        }
        return;
    }
    if (!ensureSpoutInterface()) {
        return;
    }

    SPOUTHANDLE spout = toSpout(m_spout);
    if (frame.width != m_width || frame.height != m_height) {
        if (m_senderCreated) {
            spout->ReleaseSender();
        }
        m_width = frame.width;
        m_height = frame.height;
        m_senderCreated = false;
    }

    if (!spout->SendTexture(
            frame.textureId,
            frame.textureTarget,
            static_cast<unsigned int>(frame.width),
            static_cast<unsigned int>(frame.height),
            frame.invert,
            frame.hostFramebufferId)) {
        if (!m_warnedSendFailure) {
            emit warningRaised(QStringLiteral("Spout2 SendTexture failed for '%1'.").arg(QString::fromUtf8(m_sourceNameUtf8)));
            m_warnedSendFailure = true;
        }
        return;
    }

    m_senderCreated = true;
    m_warnedSendFailure = false;
    if (!m_loggedFirstVideoFrame) {
        emit statusChanged(QStringLiteral("Spout2 GPU texture frames sending: %1").arg(QString::fromUtf8(m_sourceNameUtf8)));
        m_loggedFirstVideoFrame = true;
    }
}

void SpoutOutput::submitAudioFrame(const AudioFrame& frame)
{
    Q_UNUSED(frame)
    // Spout2 transports video textures only.
}

bool SpoutOutput::wantsInitialVideoFrame() const
{
    return false;
}

void SpoutOutput::releaseGpuResources()
{
    releaseSpoutInterface();
}

bool SpoutOutput::loadLibrary()
{
    if (m_library.isLoaded()) {
        return true;
    }

    const QStringList candidates = spoutLibraryCandidates();
    for (const QString& candidate : candidates) {
        m_library.setFileName(candidate);
        if (m_library.load()) {
            emit statusChanged(QStringLiteral("Loaded Spout2 runtime: %1").arg(candidate));
            return true;
        }
    }

    emit warningRaised(QStringLiteral("Failed to load Spout2 runtime. Tried: %1").arg(candidates.join(QStringLiteral(", "))));
    return false;
}

bool SpoutOutput::resolveSymbols()
{
    if (m_getSpout) {
        return true;
    }

    if (!loadLibrary()) {
        return false;
    }

    m_getSpout = reinterpret_cast<GetSpoutFn>(m_library.resolve("GetSpout"));
    if (!m_getSpout) {
        emit warningRaised(QStringLiteral("Spout2 runtime symbol not found: GetSpout"));
        return false;
    }

    return true;
}

bool SpoutOutput::ensureSpoutInterface()
{
    if (m_spout) {
        return true;
    }

    m_spout = m_getSpout();
    if (!m_spout) {
        emit warningRaised(QStringLiteral("Failed to create Spout2 interface."));
        return false;
    }

    SPOUTHANDLE spout = toSpout(m_spout);
    spout->SetSenderName(m_sourceNameUtf8.constData());
    return true;
}

bool SpoutOutput::releaseSpoutInterface()
{
    if (!m_spout) {
        return true;
    }

    if (!QOpenGLContext::currentContext()) {
        if (m_context && m_surface && m_context->makeCurrent(m_surface.get())) {
            // The CPU fallback path owns an offscreen context; releasing there is safe.
        } else {
            emit warningRaised(QStringLiteral("Spout2 sender '%1' could not be released because no OpenGL context is current.")
                                   .arg(QString::fromUtf8(m_sourceNameUtf8)));
            return false;
        }
    }

    SPOUTHANDLE spout = toSpout(m_spout);
    if (m_senderCreated) {
        spout->ReleaseSender();
        m_senderCreated = false;
    }
    spout->Release();
    m_spout = nullptr;
    emit statusChanged(QStringLiteral("Spout2 sender stopped."));
    return true;
}

bool SpoutOutput::ensureOpenGlContext()
{
    if (m_context && m_surface && m_surface->isValid()) {
        return true;
    }

    if (!qobject_cast<QGuiApplication*>(QCoreApplication::instance())) {
        emit warningRaised(QStringLiteral("Spout2 output requires a QGuiApplication/QApplication instance."));
        return false;
    }

    m_surface = std::make_unique<QOffscreenSurface>();
    m_surface->setFormat(QSurfaceFormat::defaultFormat());
    m_surface->create();
    if (!m_surface->isValid()) {
        emit warningRaised(QStringLiteral("Failed to create Spout2 offscreen OpenGL surface."));
        m_surface.reset();
        return false;
    }

    m_context = std::make_unique<QOpenGLContext>();
    m_context->setFormat(m_surface->format());
    if (!m_context->create()) {
        emit warningRaised(QStringLiteral("Failed to create Spout2 OpenGL context."));
        m_context.reset();
        m_surface.reset();
        return false;
    }

    if (!m_context->makeCurrent(m_surface.get())) {
        emit warningRaised(QStringLiteral("Failed to make Spout2 OpenGL context current."));
        m_context.reset();
        m_surface.reset();
        return false;
    }

    return true;
}

} // namespace framebridge
