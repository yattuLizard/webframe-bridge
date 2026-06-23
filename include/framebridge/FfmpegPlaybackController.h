#pragma once

#include "framebridge/AudioVideoSynchronizer.h"
#include "framebridge/FfmpegAudioCapture.h"
#include "framebridge/FfmpegVideoCapture.h"

#include <QObject>
#include <QString>
#include <QThread>

class QProcess;

namespace framebridge {

struct FfmpegPlaybackOptions {
    QString url;
    int width = 1920;
    int height = 1080;
    double fps = 30.0;
    bool loop = false;
    bool audioEnabled = true;
    int audioSampleRate = 48000;
    int audioChannels = 2;
};

class FfmpegPlaybackController final : public QObject {
    Q_OBJECT

public:
    explicit FfmpegPlaybackController(QObject* parent = nullptr);
    ~FfmpegPlaybackController() override;

    bool load(const QString& url, const FfmpegPlaybackOptions& options);
    bool play(double startSeconds = -1.0);
    void pause();
    void stop();
    bool seek(double seconds);

    void setLoop(bool looping);
    void setAudioEnabled(bool enabled);
    void setFormat(int width, int height, double fps);

    bool isLoaded() const;
    bool isPlaying() const;
    QString url() const;
    double currentPositionSeconds() const;
    double durationSeconds() const;
    FfmpegPlaybackOptions options() const;

signals:
    void videoFrameReady(const VideoFrame& frame);
    void audioFrameReady(const AudioFrame& frame);
    void positionChanged(double seconds);
    void durationChanged(double seconds);
    void warningRaised(const QString& message);
    void statusChanged(const QString& message);

private:
    enum class DurationProbeKind {
        None,
        Ffmpeg,
        YoutubeResolver
    };

    bool startCaptures(double startSeconds);
    void stopCaptures();
    void restartCapturesAtCurrentPosition();
    void startDurationProbe();
    void stopDurationProbe();
    void readDurationProbeOutput();
    void durationProbeFinished(int exitCode, int exitStatus);
    QString resolveFfmpegExecutable() const;
    QString resolveYoutubeResolverExecutable() const;
    void handleVideoFrame(const VideoFrame& frame);
    void handleAudioFrame(const AudioFrame& frame);
    void updatePositionFromUsec(qint64 ptsUsec);
    static FfmpegPlaybackOptions normalizedOptions(FfmpegPlaybackOptions options);
    static bool looksLikeYouTubeUrl(const QString& url);
    static double parseFfmpegDurationSeconds(const QString& output);
    static double parseYoutubeDurationSeconds(const QString& output);

    bool startVideoCapture(double startSeconds);
    bool startAudioCapture(double startSeconds);
    void stopVideoCapture();
    void stopAudioCapture();
    bool videoCaptureIsRunning() const;

    QThread m_captureThread;
    FfmpegVideoCapture* m_videoCapture = nullptr;
    FfmpegAudioCapture* m_audioCapture = nullptr;
    AudioVideoSynchronizer m_audioVideoSynchronizer;
    QProcess* m_durationProcess = nullptr;
    FfmpegPlaybackOptions m_options;
    QByteArray m_durationProbeOutput;
    QByteArray m_durationProbeErrorOutput;
    DurationProbeKind m_durationProbeKind = DurationProbeKind::None;
    bool m_loaded = false;
    bool m_playing = false;
    double m_currentPositionSeconds = 0.0;
    double m_durationSeconds = 0.0;
};

} // namespace framebridge
