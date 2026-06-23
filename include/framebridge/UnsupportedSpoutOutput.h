#pragma once

#include "framebridge/IOutputSink.h"

namespace framebridge {

class UnsupportedSpoutOutput final : public IOutputSink {
    Q_OBJECT

public:
    explicit UnsupportedSpoutOutput(QObject* parent = nullptr);

    QString id() const override;
    QString displayName() const override;
    bool start(const OutputConfig& config) override;
    void stop() override;
    void submitVideoFrame(const VideoFrame& frame) override;
    void submitAudioFrame(const AudioFrame& frame) override;
};

} // namespace framebridge
