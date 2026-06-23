#pragma once

#include "framebridge/OutputTypes.h"

#include <QObject>
#include <QString>

#include <memory>

class QAudioSink;
class QIODevice;

namespace framebridge {

class LocalAudioOutput final : public QObject {
    Q_OBJECT

public:
    explicit LocalAudioOutput(QObject* parent = nullptr);
    ~LocalAudioOutput() override;

    void setEnabled(bool enabled);
    void setVolume(int volumePercent);
    void setMuted(bool muted);
    bool isEnabled() const;
    int volume() const;
    bool isMuted() const;

    void submitAudioFrame(const AudioFrame& frame);
    void stop();

    static AudioFrame scaledFrame(const AudioFrame& frame, int volumePercent, bool muted);

signals:
    void warningRaised(const QString& message);
    void statusChanged(const QString& message);

private:
    bool ensureSink(int sampleRate, int channels);
    void resetSink();

    std::unique_ptr<QAudioSink> m_sink;
    QIODevice* m_device = nullptr;
    int m_sampleRate = 0;
    int m_channels = 0;
    int m_volumePercent = 80;
    bool m_enabled = true;
    bool m_muted = false;
    bool m_warnedUnavailable = false;
    bool m_loggedDrop = false;
};

} // namespace framebridge
