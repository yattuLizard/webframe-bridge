#pragma once

#include "framebridge/IOutputSink.h"

namespace framebridge {

// Used on macOS builds made without the Syphon framework
// (FRAMEBRIDGE_WITH_SYPHON=OFF). It starts so that output selection keeps
// working, but publishes nothing.
class StubSyphonOutput final : public IOutputSink {
    Q_OBJECT

public:
    explicit StubSyphonOutput(QObject* parent = nullptr);

    QString id() const override;
    QString displayName() const override;
    bool start(const OutputConfig& config) override;
    void stop() override;
    void submitVideoFrame(const VideoFrame& frame) override;
    void submitAudioFrame(const AudioFrame& frame) override;
};

} // namespace framebridge
