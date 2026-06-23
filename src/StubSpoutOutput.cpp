#include "framebridge/StubSpoutOutput.h"

namespace framebridge {

StubSpoutOutput::StubSpoutOutput(QObject* parent)
    : IOutputSink(parent)
{
}

QString StubSpoutOutput::id() const
{
    return QStringLiteral("spout-stub");
}

QString StubSpoutOutput::displayName() const
{
    return QStringLiteral("Spout2 Stub");
}

bool StubSpoutOutput::start(const OutputConfig& config)
{
    const QString message = QStringLiteral("Spout2 SDK is disabled or unavailable. Stub output '%1' is active; no Spout2 texture is emitted.")
                                .arg(config.sourceName);
    emit warningRaised(message);
    emit statusChanged(QStringLiteral("Spout2 stub active: %1").arg(config.sourceName));
    return true;
}

void StubSpoutOutput::stop()
{
    emit statusChanged(QStringLiteral("Spout2 stub stopped."));
}

void StubSpoutOutput::submitVideoFrame(const VideoFrame& frame)
{
    Q_UNUSED(frame)
}

void StubSpoutOutput::submitAudioFrame(const AudioFrame& frame)
{
    Q_UNUSED(frame)
}

} // namespace framebridge
