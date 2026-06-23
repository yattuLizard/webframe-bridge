#include "framebridge/LocalAudioOutput.h"

#include <QAudioFormat>
#include <QAudioSink>
#include <QIODevice>

#include <algorithm>
#include <cstring>

namespace framebridge {

namespace {

float volumeGain(int volumePercent, bool muted)
{
    if (muted) {
        return 0.0F;
    }
    return static_cast<float>(std::clamp(volumePercent, 0, 100)) / 100.0F;
}

} // namespace

LocalAudioOutput::LocalAudioOutput(QObject* parent)
    : QObject(parent)
{
}

LocalAudioOutput::~LocalAudioOutput()
{
    stop();
}

void LocalAudioOutput::setEnabled(bool enabled)
{
    if (m_enabled == enabled) {
        return;
    }

    m_enabled = enabled;
    if (!m_enabled) {
        stop();
    }
}

void LocalAudioOutput::setVolume(int volumePercent)
{
    m_volumePercent = std::clamp(volumePercent, 0, 100);
}

void LocalAudioOutput::setMuted(bool muted)
{
    m_muted = muted;
}

bool LocalAudioOutput::isEnabled() const
{
    return m_enabled;
}

int LocalAudioOutput::volume() const
{
    return m_volumePercent;
}

bool LocalAudioOutput::isMuted() const
{
    return m_muted;
}

void LocalAudioOutput::submitAudioFrame(const AudioFrame& frame)
{
    if (!m_enabled || frame.sampleRate <= 0 || frame.channels <= 0 || frame.interleavedFloat32.isEmpty()) {
        return;
    }

    if (!ensureSink(frame.sampleRate, frame.channels)) {
        return;
    }

    const AudioFrame scaled = scaledFrame(frame, m_volumePercent, m_muted);
    if (m_sink && m_sink->bytesFree() < scaled.interleavedFloat32.size()) {
        if (!m_loggedDrop) {
            emit statusChanged(QStringLiteral("Local audio output is dropping audio chunks to keep latency low."));
            m_loggedDrop = true;
        }
        return;
    }

    if (m_device) {
        m_device->write(scaled.interleavedFloat32);
    }
}

void LocalAudioOutput::stop()
{
    resetSink();
}

AudioFrame LocalAudioOutput::scaledFrame(const AudioFrame& frame, int volumePercent, bool muted)
{
    AudioFrame scaled = frame;
    const float gain = volumeGain(volumePercent, muted);
    if (gain == 1.0F) {
        return scaled;
    }

    char* data = scaled.interleavedFloat32.data();
    const char* end = data + scaled.interleavedFloat32.size();
    for (char* cursor = data; cursor + static_cast<qsizetype>(sizeof(float)) <= end; cursor += sizeof(float)) {
        float sample = 0.0F;
        std::memcpy(&sample, cursor, sizeof(float));
        sample *= gain;
        std::memcpy(cursor, &sample, sizeof(float));
    }
    return scaled;
}

bool LocalAudioOutput::ensureSink(int sampleRate, int channels)
{
    if (m_sink && m_sampleRate == sampleRate && m_channels == channels) {
        return true;
    }

    resetSink();

    QAudioFormat format;
    format.setSampleRate(sampleRate);
    format.setChannelCount(channels);
    format.setSampleFormat(QAudioFormat::Float);

    m_sink = std::make_unique<QAudioSink>(format);
    m_sink->setBufferSize(std::max(sampleRate * channels * static_cast<int>(sizeof(float)) / 20, 4096));
    m_sink->setVolume(1.0);
    m_device = m_sink->start();
    if (!m_device) {
        resetSink();
        if (!m_warnedUnavailable) {
            emit warningRaised(QStringLiteral("Local audio output could not be started. Video and external output will continue."));
            m_warnedUnavailable = true;
        }
        return false;
    }

    m_sampleRate = sampleRate;
    m_channels = channels;
    m_loggedDrop = false;
    emit statusChanged(QStringLiteral("Local audio output started."));
    return true;
}

void LocalAudioOutput::resetSink()
{
    if (m_sink) {
        m_sink->stop();
    }
    m_sink.reset();
    m_device = nullptr;
    m_sampleRate = 0;
    m_channels = 0;
}

} // namespace framebridge
