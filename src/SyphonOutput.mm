#include "framebridge/SyphonOutput.h"

#include <QGuiApplication>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QSurface>
#include <QSurfaceFormat>

#import <AppKit/AppKit.h>
#import <OpenGL/OpenGL.h>
#import <Syphon/Syphon.h>

#include <algorithm>

#if !__has_feature(objc_arc)
#error "SyphonOutput.mm must be compiled with -fobjc-arc"
#endif

namespace framebridge {

namespace {

// GL_RGBA8 and the other constants used here are part of OpenGL 3.2 core, which
// QOpenGLFunctions exposes on macOS. Spelled out so that this file does not
// depend on which OpenGL header Qt happens to include.
constexpr GLenum kTexture2D = 0x0DE1;
constexpr GLenum kTextureBinding2D = 0x8069;
constexpr GLenum kRgba = 0x1908;
constexpr GLint kRgba8 = 0x8058;
constexpr GLenum kUnsignedByte = 0x1401;
constexpr GLenum kTextureMinFilter = 0x2801;
constexpr GLenum kTextureMagFilter = 0x2800;
constexpr GLint kLinear = 0x2601;
constexpr GLenum kUnpackAlignment = 0x0CF5;

CGLContextObj cglContextOf(QOpenGLContext* context)
{
    if (!context) {
        return nullptr;
    }
    auto* cocoaContext = context->nativeInterface<QNativeInterface::QCocoaGLContext>();
    if (!cocoaContext) {
        return nullptr;
    }
    // Qt's OpenGL backend on macOS is built on NSOpenGLContext, which Apple marks
    // deprecated along with OpenGL itself; Syphon's OpenGL server needs its CGL context.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    NSOpenGLContext* nativeContext = cocoaContext->nativeContext();
    return nativeContext ? static_cast<CGLContextObj>([nativeContext CGLContextObj]) : nullptr;
#pragma clang diagnostic pop
}

} // namespace

struct SyphonOutput::Impl {
    SyphonOpenGLServer* server = nil;
    CGLContextObj serverContext = nullptr;

    // Used only for frames that arrive as CPU memory (VideoFrame).
    std::unique_ptr<QOffscreenSurface> surface;
    std::unique_ptr<QOpenGLContext> context;
    GLuint uploadTexture = 0;
    int uploadWidth = 0;
    int uploadHeight = 0;
};

SyphonOutput::SyphonOutput(QObject* parent)
    : IOutputSink(parent)
    , m_impl(std::make_unique<Impl>())
{
}

SyphonOutput::~SyphonOutput()
{
    stop();
}

QString SyphonOutput::id() const
{
    return QStringLiteral("syphon");
}

QString SyphonOutput::displayName() const
{
    return QStringLiteral("Syphon");
}

bool SyphonOutput::start(const OutputConfig& config)
{
    stop();
    m_sourceName = config.sourceName;
    m_started = true;
    m_warned = false;
    m_loggedFirstVideoFrame = false;
    // The Syphon server is created on the first frame, because it has to be
    // bound to the OpenGL context that owns the published texture.
    emit statusChanged(QStringLiteral("Syphon server ready: %1").arg(m_sourceName));
    return true;
}

void SyphonOutput::stop()
{
    const bool hadServer = m_impl->server != nil;
    stopServer();

    if (m_impl->context) {
        if (m_impl->uploadTexture != 0 && m_impl->context->makeCurrent(m_impl->surface.get())) {
            m_impl->context->functions()->glDeleteTextures(1, &m_impl->uploadTexture);
            m_impl->context->doneCurrent();
        }
        m_impl->uploadTexture = 0;
        m_impl->uploadWidth = 0;
        m_impl->uploadHeight = 0;
        m_impl->context.reset();
        m_impl->surface.reset();
    }

    if (m_started && hadServer) {
        emit statusChanged(QStringLiteral("Syphon server stopped: %1").arg(m_sourceName));
    }
    m_started = false;
}

void SyphonOutput::stopServer()
{
    if (m_impl->server) {
        // The core-profile renderer of SyphonOpenGLServer switches to its own
        // shared context for cleanup and restores the current one afterwards.
        [m_impl->server stop];
        m_impl->server = nil;
    }
    m_impl->serverContext = nullptr;
}

void SyphonOutput::warnOnce(const QString& message)
{
    if (!m_warned) {
        emit warningRaised(message);
        m_warned = true;
    }
}

void SyphonOutput::submitGpuVideoFrame(const GpuVideoFrame& frame)
{
    if (!m_started || frame.textureId == 0 || frame.width <= 0 || frame.height <= 0) {
        return;
    }

    const CGLContextObj currentContext = cglContextOf(QOpenGLContext::currentContext());
    if (!currentContext) {
        warnOnce(QStringLiteral("Syphon GPU texture publishing requires the source OpenGL context to be current for '%1'.")
                     .arg(m_sourceName));
        return;
    }

    if (m_impl->server && m_impl->serverContext != currentContext) {
        stopServer();
    }
    if (!m_impl->server) {
        @autoreleasepool {
            m_impl->server = [[SyphonOpenGLServer alloc] initWithName:m_sourceName.toNSString()
                                                              context:currentContext
                                                              options:nil];
        }
        if (!m_impl->server) {
            warnOnce(QStringLiteral("Failed to create Syphon server '%1'.").arg(m_sourceName));
            return;
        }
        m_impl->serverContext = currentContext;
        emit statusChanged(QStringLiteral("Syphon server active: %1").arg(m_sourceName));
    }

    if (!m_impl->server.hasClients) {
        return;
    }

    // GpuVideoFrame::invert follows Spout2, whose textures are top-down: it is
    // true for textures in OpenGL's bottom-up orientation, such as the libmpv
    // output (rendered with FLIP_Y into an FBO). Syphon expects bottom-up
    // textures, and its "flipped" flag marks the top-down ones.
    const BOOL flipped = frame.invert ? NO : YES;
    @autoreleasepool {
        [m_impl->server publishFrameTexture:frame.textureId
                              textureTarget:frame.textureTarget
                                imageRegion:NSMakeRect(0, 0, frame.width, frame.height)
                          textureDimensions:NSMakeSize(frame.width, frame.height)
                                    flipped:flipped];
    }

    m_warned = false;
    if (!m_loggedFirstVideoFrame) {
        emit statusChanged(QStringLiteral("Syphon GPU texture frames publishing: %1").arg(m_sourceName));
        m_loggedFirstVideoFrame = true;
    }
}

void SyphonOutput::submitVideoFrame(const VideoFrame& frame)
{
    if (!m_started || frame.width <= 0 || frame.height <= 0) {
        return;
    }
    const qsizetype requiredBytes = static_cast<qsizetype>(frame.width) * frame.height * 4;
    if (frame.rgba.size() < requiredBytes) {
        return;
    }

    if (!m_impl->context) {
        if (!qobject_cast<QGuiApplication*>(QCoreApplication::instance())) {
            warnOnce(QStringLiteral("Syphon output requires a QGuiApplication/QApplication instance."));
            return;
        }
        m_impl->surface = std::make_unique<QOffscreenSurface>();
        m_impl->surface->setFormat(QSurfaceFormat::defaultFormat());
        m_impl->surface->create();
        m_impl->context = std::make_unique<QOpenGLContext>();
        m_impl->context->setFormat(m_impl->surface->format());
        if (!m_impl->surface->isValid() || !m_impl->context->create()) {
            warnOnce(QStringLiteral("Failed to create the Syphon OpenGL context for '%1'.").arg(m_sourceName));
            m_impl->context.reset();
            m_impl->surface.reset();
            return;
        }
    }

    // Keep whatever context the caller had current (for example a widget's).
    QOpenGLContext* previousContext = QOpenGLContext::currentContext();
    QSurface* previousSurface = previousContext ? previousContext->surface() : nullptr;

    if (!m_impl->context->makeCurrent(m_impl->surface.get())) {
        warnOnce(QStringLiteral("Failed to make the Syphon OpenGL context current for '%1'.").arg(m_sourceName));
        return;
    }

    QOpenGLFunctions* functions = m_impl->context->functions();
    GLint previousTexture = 0;
    functions->glGetIntegerv(kTextureBinding2D, &previousTexture);
    if (m_impl->uploadTexture == 0) {
        functions->glGenTextures(1, &m_impl->uploadTexture);
    }
    functions->glBindTexture(kTexture2D, m_impl->uploadTexture);
    functions->glPixelStorei(kUnpackAlignment, 4);
    if (frame.width != m_impl->uploadWidth || frame.height != m_impl->uploadHeight) {
        functions->glTexParameteri(kTexture2D, kTextureMinFilter, kLinear);
        functions->glTexParameteri(kTexture2D, kTextureMagFilter, kLinear);
        functions->glTexImage2D(kTexture2D, 0, kRgba8, frame.width, frame.height, 0, kRgba, kUnsignedByte, frame.rgba.constData());
        m_impl->uploadWidth = frame.width;
        m_impl->uploadHeight = frame.height;
    } else {
        functions->glTexSubImage2D(kTexture2D, 0, 0, 0, frame.width, frame.height, kRgba, kUnsignedByte, frame.rgba.constData());
    }
    functions->glBindTexture(kTexture2D, static_cast<GLuint>(previousTexture));

    // CPU frames start with the top row, so the uploaded texture is top-down.
    GpuVideoFrame gpuFrame;
    gpuFrame.textureId = m_impl->uploadTexture;
    gpuFrame.textureTarget = kTexture2D;
    gpuFrame.width = frame.width;
    gpuFrame.height = frame.height;
    gpuFrame.invert = false;
    gpuFrame.ptsUsec = frame.ptsUsec;
    submitGpuVideoFrame(gpuFrame);

    m_impl->context->doneCurrent();
    if (previousContext && previousSurface) {
        previousContext->makeCurrent(previousSurface);
    }
}

void SyphonOutput::submitAudioFrame(const AudioFrame& frame)
{
    Q_UNUSED(frame)
    // Syphon carries video frames only.
}

bool SyphonOutput::wantsInitialVideoFrame() const
{
    // A black start frame would bind the server to the private upload context,
    // and the first libmpv frame would then replace it with a new server, which
    // receivers see as the source disappearing and coming back.
    return false;
}

void SyphonOutput::releaseGpuResources()
{
    // The OpenGL context the server is bound to is about to go away.
    stopServer();
}

} // namespace framebridge
