#include "framebridge/StubNdiOutput.h"

namespace framebridge {

StubNdiOutput::StubNdiOutput(QObject* parent)
    : IOutputSink(parent)
{
}

QString StubNdiOutput::id() const
{
    return QStringLiteral("ndi-stub");
}

QString StubNdiOutput::displayName() const
{
    return QStringLiteral("NDI Stub");
}

bool StubNdiOutput::start(const OutputConfig& config)
{
    const QString message = QStringLiteral("NDI SDK is disabled or unavailable. Stub output '%1' is active; no NDI signal is emitted.")
                                .arg(config.sourceName);
    emit warningRaised(message);
    emit statusChanged(QStringLiteral("NDI stub active: %1").arg(config.sourceName));
    return true;
}

void StubNdiOutput::stop()
{
    emit statusChanged(QStringLiteral("NDI stub stopped."));
}

void StubNdiOutput::submitVideoFrame(const VideoFrame& frame)
{
    Q_UNUSED(frame)
}

void StubNdiOutput::submitAudioFrame(const AudioFrame& frame)
{
    Q_UNUSED(frame)
}

} // namespace framebridge
