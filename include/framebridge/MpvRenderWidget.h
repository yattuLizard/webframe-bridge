#pragma once

#include "framebridge/OutputTypes.h"

#include <array>
#include <memory>

#include <QByteArray>
#include <QElapsedTimer>
#include <QLibrary>
#include <QOpenGLWidget>
#include <QSize>
#include <QStringList>
#include <QTimer>

class QOpenGLExtraFunctions;
class QOpenGLFramebufferObject;

namespace framebridge {

class MpvRenderWidget final : public QOpenGLWidget {
    Q_OBJECT

public:
    explicit MpvRenderWidget(QWidget* parent = nullptr);
    ~MpvRenderWidget() override;

    bool isAvailable() const;
    bool isLoaded() const;
    QString loadedUrl() const;
    double playbackPositionSeconds() const;
    double durationSeconds() const;

public slots:
    bool load(const QString& url, bool autoplay);
    void play();
    void pause();
    void stop();
    void seek(double seconds);
    void setOutputFormat(int width, int height, double fps);
    void setGpuFrameOutputEnabled(bool enabled);
    void setReadbackOutputEnabled(bool enabled);
    void releaseExternalOutputResources();
    void setVolume(int volume);
    void setMuted(bool muted);
    void setAudioEnabled(bool enabled);
    void setLooping(bool looping);

signals:
    void warningRaised(const QString& message);
    void statusChanged(const QString& message);
    void videoFrameReady(const VideoFrame& frame);
    void gpuFrameReady(const GpuVideoFrame& frame);
    void releaseGpuResourcesRequested();
    void positionChanged(double seconds);
    void durationChanged(double seconds);
    void playbackFinished();

protected:
    void initializeGL() override;
    void paintGL() override;

private:
    using MpvHandle = void;
    using MpvRenderContext = void;
    using MpvCreateFn = MpvHandle* (*)();
    using MpvInitializeFn = int (*)(MpvHandle*);
    using MpvTerminateDestroyFn = void (*)(MpvHandle*);
    using MpvSetOptionFn = int (*)(MpvHandle*, const char*, int, void*);
    using MpvSetOptionStringFn = int (*)(MpvHandle*, const char*, const char*);
    using MpvGetPropertyFn = int (*)(MpvHandle*, const char*, int, void*);
    using MpvSetPropertyFn = int (*)(MpvHandle*, const char*, int, void*);
    using MpvSetPropertyStringFn = int (*)(MpvHandle*, const char*, const char*);
    using MpvCommandFn = int (*)(MpvHandle*, const char**);
    using MpvErrorStringFn = const char* (*)(int);
    using MpvRenderUpdateFn = void (*)(void*);
    using MpvRenderContextCreateFn = int (*)(MpvRenderContext**, MpvHandle*, void*);
    using MpvRenderContextSetUpdateCallbackFn = void (*)(MpvRenderContext*, MpvRenderUpdateFn, void*);
    using MpvRenderContextUpdateFn = quint64 (*)(MpvRenderContext*);
    using MpvRenderContextRenderFn = int (*)(MpvRenderContext*, void*);
    using MpvRenderContextFreeFn = void (*)(MpvRenderContext*);
    using MpvRequestLogMessagesFn = int (*)(MpvHandle*, const char*);
    using MpvWaitEventFn = void* (*)(MpvHandle*, double);

    enum MpvFormat {
        MpvFormatNone = 0,
        MpvFormatString = 1,
        MpvFormatFlag = 3,
        MpvFormatDouble = 5,
        MpvFormatNode = 6,
        MpvFormatNodeMap = 8
    };

    struct MpvNodeList;
    struct MpvNode {
        union {
            char* string;
            int flag;
            qint64 int64;
            double doubleValue;
            MpvNodeList* list;
            void* byteArray;
        } u;
        MpvFormat format;
    };

    struct MpvNodeList {
        int num;
        MpvNode* values;
        char** keys;
    };

    enum MpvRenderParamType {
        MpvRenderParamInvalid = 0,
        MpvRenderParamApiType = 1,
        MpvRenderParamOpenGlInitParams = 2,
        MpvRenderParamOpenGlFbo = 3,
        MpvRenderParamFlipY = 4
    };

    struct MpvRenderParam {
        MpvRenderParamType type;
        void* data;
    };

    using GetProcAddressFn = void* (*)(void*, const char*);
    struct MpvOpenGlInitParams {
        GetProcAddressFn getProcAddress;
        void* getProcAddressContext;
        const char* extraExts;
    };

    struct MpvOpenGlFbo {
        int fbo;
        int w;
        int h;
        int internalFormat;
    };

    bool ensureMpvHandle();
    bool ensureRenderContext();
    bool ensureRenderContextForPlayback();
    bool loadLibrary();
    bool resolveSymbols();
    bool command(std::initializer_list<QByteArray> arguments);
    bool setMpvYtdlRawOptions(const QString& extractorArgs);
    void retryYoutubeWithNextClient();
    bool setFlagProperty(const char* name, bool value);
    bool getFlagProperty(const char* name, bool* value) const;
    bool setDoubleProperty(const char* name, double value);
    bool setStringProperty(const char* name, const QByteArray& value);
    bool getDoubleProperty(const char* name, double* value) const;
    QString errorText(int code) const;
    void drainMpvEvents();
    void handleMpvEvent(void* event);
    QSize renderTargetSize() const;
    bool shouldSubmitExternalFrame();
    bool ensureOutputFramebuffer();
    void blitOutputFramebuffer(QOpenGLExtraFunctions* functions);
    // Renders the current mpv frame into the output framebuffer and hands it to the
    // NDI/Spout2/Syphon outputs. Requires the widget's GL context to be current.
    bool renderOutputFrame(QOpenGLExtraFunctions* functions);
    // True while the preview is not shown (for example when the window is
    // minimized), so paintGL() is not called and outputs must be fed directly.
    bool previewIsHidden() const;
    void renderHiddenOutputFrame();
    void submitGpuFrame();
    void readbackOutputFramebuffer(QOpenGLExtraFunctions* functions);
    bool ensureReadbackBuffers(QOpenGLExtraFunctions* functions, int width, int height);
    void emitMappedReadbackFrame(QOpenGLExtraFunctions* functions, int pboIndex, int width, int height);
    void releaseOutputResources();
    void releaseReadbackBuffers(QOpenGLExtraFunctions* functions);
    void pollPlaybackState();
    void freeRenderContext();
    void destroyMpvHandle();

    static void onMpvRenderUpdate(void* context);
    static void* getProcAddress(void* context, const char* name);

    QLibrary m_library;
    QTimer m_pollTimer;
    std::unique_ptr<QOpenGLFramebufferObject> m_outputFbo;
    std::array<unsigned int, 2> m_readbackPbos { 0, 0 };
    QSize m_readbackSize;
    QByteArray m_readbackScratch;
    MpvHandle* m_handle = nullptr;
    MpvRenderContext* m_renderContext = nullptr;
    bool m_symbolsResolved = false;
    bool m_mpvInitialized = false;
    bool m_glInitialized = false;
    bool m_muted = false;
    bool m_audioEnabled = true;
    bool m_looping = false;
    bool m_loaded = false;
    bool m_gpuFrameOutputEnabled = false;
    bool m_readbackOutputEnabled = false;
    bool m_hasPendingReadback = false;
    bool m_warnedReadbackFailure = false;
    bool m_eofReached = false;
    int m_volume = 80;
    int m_outputWidth = 1280;
    int m_outputHeight = 720;
    double m_outputFps = 30.0;
    int m_readbackPboIndex = 0;
    qint64 m_lastExternalFrameMsec = -1;
    double m_lastPositionSeconds = -1.0;
    double m_lastDurationSeconds = -1.0;
    QString m_loadedUrl;
    QStringList m_youtubeAttempts;
    int m_youtubeAttemptIndex = 0;
    bool m_youtubeRetryQueued = false;
    bool m_youtubeAwaitingStartFile = false;
    QElapsedTimer m_externalFrameTimer;

    MpvCreateFn m_mpvCreate = nullptr;
    MpvInitializeFn m_mpvInitialize = nullptr;
    MpvTerminateDestroyFn m_mpvTerminateDestroy = nullptr;
    MpvSetOptionFn m_mpvSetOption = nullptr;
    MpvSetOptionStringFn m_mpvSetOptionString = nullptr;
    MpvGetPropertyFn m_mpvGetProperty = nullptr;
    MpvSetPropertyFn m_mpvSetProperty = nullptr;
    MpvSetPropertyStringFn m_mpvSetPropertyString = nullptr;
    MpvCommandFn m_mpvCommand = nullptr;
    MpvErrorStringFn m_mpvErrorString = nullptr;
    MpvRenderContextCreateFn m_mpvRenderContextCreate = nullptr;
    MpvRenderContextSetUpdateCallbackFn m_mpvRenderContextSetUpdateCallback = nullptr;
    MpvRenderContextUpdateFn m_mpvRenderContextUpdate = nullptr;
    MpvRenderContextRenderFn m_mpvRenderContextRender = nullptr;
    MpvRenderContextFreeFn m_mpvRenderContextFree = nullptr;
    MpvRequestLogMessagesFn m_mpvRequestLogMessages = nullptr;
    MpvWaitEventFn m_mpvWaitEvent = nullptr;
};

} // namespace framebridge
