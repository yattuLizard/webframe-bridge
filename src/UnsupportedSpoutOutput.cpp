#include "framebridge/UnsupportedSpoutOutput.h"

namespace framebridge {

UnsupportedSpoutOutput::UnsupportedSpoutOutput(QObject* parent)
    : IOutputSink(parent)
{
}

QString UnsupportedSpoutOutput::id() const
{
    return QStringLiteral("spout-unsupported");
}

QString UnsupportedSpoutOutput::displayName() const
{
    return QStringLiteral("Spout2 Unsupported");
}

bool UnsupportedSpoutOutput::start(const OutputConfig& config)
{
    const QString message = QStringLiteral("Spout2 output is available only on Windows. Continuing safely without Spout2 for '%1'.")
                                .arg(config.sourceName);
    emit warningRaised(message);
    emit statusChanged(QStringLiteral("Spout2 unsupported on this OS: %1").arg(config.sourceName));
    return true;
}

void UnsupportedSpoutOutput::stop()
{
    emit statusChanged(QStringLiteral("Unsupported Spout2 output stopped."));
}

void UnsupportedSpoutOutput::submitVideoFrame(const VideoFrame& frame)
{
    Q_UNUSED(frame)
}

void UnsupportedSpoutOutput::submitAudioFrame(const AudioFrame& frame)
{
    Q_UNUSED(frame)
}

} // namespace framebridge
