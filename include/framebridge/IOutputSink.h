#pragma once

#include "framebridge/OutputTypes.h"

#include <QObject>
#include <QString>

namespace framebridge {

class IOutputSink : public QObject {
    Q_OBJECT

public:
    explicit IOutputSink(QObject* parent = nullptr);
    ~IOutputSink() override;

    virtual QString id() const = 0;
    virtual QString displayName() const = 0;
    virtual bool start(const OutputConfig& config) = 0;
    virtual void stop() = 0;
    virtual void submitVideoFrame(const VideoFrame& frame) = 0;
    virtual void submitGpuVideoFrame(const GpuVideoFrame& frame);
    virtual void submitAudioFrame(const AudioFrame& frame) = 0;
    virtual bool wantsReadbackVideoFrame() const;
    virtual bool wantsInitialVideoFrame() const;
    virtual void releaseGpuResources();

signals:
    void warningRaised(const QString& message);
    void statusChanged(const QString& message);
};

} // namespace framebridge
