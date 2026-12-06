#include "framebridge/StubSyphonOutput.h"

namespace framebridge {

StubSyphonOutput::StubSyphonOutput(QObject* parent)
    : IOutputSink(parent)
{
}

QString StubSyphonOutput::id() const
{
    return QStringLiteral("syphon-stub");
}

QString StubSyphonOutput::displayName() const
{
    return QStringLiteral("Syphon Stub");
}

bool StubSyphonOutput::start(const OutputConfig& config)
{
    const QString message = QStringLiteral("Syphon framework is disabled or unavailable. Stub output '%1' is active; no Syphon frame is published.")
                                .arg(config.sourceName);
    emit warningRaised(message);
    emit statusChanged(QStringLiteral("Syphon stub active: %1").arg(config.sourceName));
    return true;
}

void StubSyphonOutput::stop()
{
    emit statusChanged(QStringLiteral("Syphon stub stopped."));
}

void StubSyphonOutput::submitVideoFrame(const VideoFrame& frame)
{
    Q_UNUSED(frame)
}

void StubSyphonOutput::submitAudioFrame(const AudioFrame& frame)
{
    Q_UNUSED(frame)
}

} // namespace framebridge
