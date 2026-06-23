#pragma once

#include "framebridge/IOutputSink.h"

#include <QByteArray>
#include <QLibrary>

#include <memory>

class QOffscreenSurface;
class QOpenGLContext;

namespace framebridge {

class SpoutOutput final : public IOutputSink {
    Q_OBJECT

public:
    explicit SpoutOutput(QObject* parent = nullptr);
    ~SpoutOutput() override;

    QString id() const override;
    QString displayName() const override;
    bool start(const OutputConfig& config) override;
    void stop() override;
    void submitVideoFrame(const VideoFrame& frame) override;
    void submitGpuVideoFrame(const GpuVideoFrame& frame) override;
    void submitAudioFrame(const AudioFrame& frame) override;
    bool wantsInitialVideoFrame() const override;
    void releaseGpuResources() override;

private:
    bool loadLibrary();
    bool resolveSymbols();
    bool ensureSpoutInterface();
    bool ensureOpenGlContext();
    bool releaseSpoutInterface();

    using GetSpoutFn = void* (*)();

    QLibrary m_library;
    QByteArray m_sourceNameUtf8;
    std::unique_ptr<QOpenGLContext> m_context;
    std::unique_ptr<QOffscreenSurface> m_surface;
    void* m_spout = nullptr;
    int m_width = 0;
    int m_height = 0;
    bool m_senderCreated = false;
    bool m_warnedSendFailure = false;
    bool m_loggedFirstVideoFrame = false;
    GetSpoutFn m_getSpout = nullptr;
};

} // namespace framebridge
