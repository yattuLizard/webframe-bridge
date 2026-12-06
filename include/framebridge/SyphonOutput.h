#pragma once

#include "framebridge/IOutputSink.h"

#include <QString>

#include <memory>

namespace framebridge {

// Publishes video frames to other macOS applications (for example OBS) through
// Syphon. Frames rendered by libmpv are published straight from the OpenGL
// texture of the render widget; CPU frames are uploaded to a texture in an
// offscreen context owned by this output first. Audio is not carried by Syphon.
class SyphonOutput final : public IOutputSink {
    Q_OBJECT

public:
    explicit SyphonOutput(QObject* parent = nullptr);
    ~SyphonOutput() override;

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
    struct Impl;

    void stopServer();
    void warnOnce(const QString& message);

    std::unique_ptr<Impl> m_impl;
    QString m_sourceName;
    bool m_started = false;
    bool m_warned = false;
    bool m_loggedFirstVideoFrame = false;
};

} // namespace framebridge
