#include "framebridge/AudioVideoSynchronizer.h"

#include <algorithm>

namespace framebridge {

void AudioVideoSynchronizer::reset(bool enabled)
{
    m_pendingAudioFrames.clear();
    m_latestVideoPtsUsec = -1;
    m_enabled = enabled;
}

bool AudioVideoSynchronizer::isEnabled() const
{
    return m_enabled;
}

QList<AudioFrame> AudioVideoSynchronizer::submitVideoFrame(const VideoFrame& frame)
{
    if (!m_enabled) {
        return {};
    }

    m_latestVideoPtsUsec = std::max(m_latestVideoPtsUsec, frame.ptsUsec);
    return takeReadyAudioFrames();
}

QList<AudioFrame> AudioVideoSynchronizer::submitAudioFrame(const AudioFrame& frame)
{
    if (!m_enabled) {
        return { frame };
    }

    m_pendingAudioFrames.append(frame);
    trimPendingAudioFrames();
    return takeReadyAudioFrames();
}

qsizetype AudioVideoSynchronizer::pendingAudioFrameCount() const
{
    return m_pendingAudioFrames.size();
}

QList<AudioFrame> AudioVideoSynchronizer::takeReadyAudioFrames()
{
    QList<AudioFrame> readyFrames;
    if (m_latestVideoPtsUsec < 0) {
        return readyFrames;
    }

    const qint64 readyThroughUsec = m_latestVideoPtsUsec + AudioLeadUsec;
    while (!m_pendingAudioFrames.isEmpty() && m_pendingAudioFrames.first().ptsUsec <= readyThroughUsec) {
        readyFrames.append(m_pendingAudioFrames.takeFirst());
    }
    return readyFrames;
}

void AudioVideoSynchronizer::trimPendingAudioFrames()
{
    while (m_pendingAudioFrames.size() > MaxPendingAudioFrames) {
        m_pendingAudioFrames.removeFirst();
    }
}

} // namespace framebridge
