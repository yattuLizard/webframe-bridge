#include "framebridge/PreviewOutput.h"

namespace framebridge {

IOutputSink::IOutputSink(QObject* parent)
    : QObject(parent)
{
}

IOutputSink::~IOutputSink() = default;

void IOutputSink::submitGpuVideoFrame(const GpuVideoFrame& frame)
{
    Q_UNUSED(frame)
}

bool IOutputSink::wantsReadbackVideoFrame() const
{
    return false;
}

bool IOutputSink::wantsInitialVideoFrame() const
{
    return true;
}

void IOutputSink::releaseGpuResources()
{
}

PreviewOutput::PreviewOutput(QObject* parent)
    : IOutputSink(parent)
{
}

QString PreviewOutput::id() const
{
    return QStringLiteral("preview");
}

QString PreviewOutput::displayName() const
{
    return QStringLiteral("Preview");
}

bool PreviewOutput::start(const OutputConfig& config)
{
    const QString message = QStringLiteral("Preview output active as '%1' (%2x%3 @ %4 fps).")
                                .arg(config.sourceName)
                                .arg(config.width)
                                .arg(config.height)
                                .arg(config.fps);
    emit statusChanged(message);
    return true;
}

void PreviewOutput::stop()
{
    emit statusChanged(QStringLiteral("Preview output stopped."));
}

void PreviewOutput::submitVideoFrame(const VideoFrame& frame)
{
    Q_UNUSED(frame)
}

void PreviewOutput::submitAudioFrame(const AudioFrame& frame)
{
    Q_UNUSED(frame)
}

} // namespace framebridge
