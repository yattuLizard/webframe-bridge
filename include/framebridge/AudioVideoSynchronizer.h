#pragma once

#include "framebridge/OutputTypes.h"

#include <QList>

namespace framebridge {

class AudioVideoSynchronizer final {
public:
    static constexpr qint64 AudioLeadUsec = 80000;
    static constexpr qint64 MaxPendingAudioFrames = 256;

    void reset(bool enabled);
    bool isEnabled() const;

    QList<AudioFrame> submitVideoFrame(const VideoFrame& frame);
    QList<AudioFrame> submitAudioFrame(const AudioFrame& frame);
    qsizetype pendingAudioFrameCount() const;

private:
    QList<AudioFrame> takeReadyAudioFrames();
    void trimPendingAudioFrames();

    QList<AudioFrame> m_pendingAudioFrames;
    qint64 m_latestVideoPtsUsec = -1;
    bool m_enabled = false;
};

} // namespace framebridge
