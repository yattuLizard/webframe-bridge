#pragma once

#include "framebridge/OutputTypes.h"

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QStringList>

class QProcess;

namespace framebridge {

class FfmpegAudioCapture final : public QObject {
    Q_OBJECT

public:
    explicit FfmpegAudioCapture(QObject* parent = nullptr);
    ~FfmpegAudioCapture() override;

    bool start(const QString& url, int sampleRate = 48000, int channels = 2, bool loop = false, double startSeconds = 0.0);
    void stop();
    bool isRunning() const;

signals:
    void audioFrameReady(const AudioFrame& frame);
    void warningRaised(const QString& message);
    void statusChanged(const QString& message);

private:
    QString resolveFfmpegExecutable() const;
    QString resolveYoutubeResolverExecutable() const;
    bool startYoutubeResolver(double startSeconds);
    void startProcess(double startSeconds);
    void resolverFinished(int exitCode, int exitStatus);
    void readStandardOutput();
    void readStandardError();
    void processFinished(int exitCode, int exitStatus);
    void processError();
    static bool looksLikeYouTubeUrl(const QString& url);

    QProcess* m_resolverProcess = nullptr;
    QProcess* m_process = nullptr;
    QString m_program;
    QString m_sourceUrl;
    QString m_inputUrl;
    QString m_cachedSourceUrl;
    QString m_cachedInputUrl;
    QByteArray m_buffer;
    QByteArray m_resolverOutput;
    QByteArray m_resolverErrorOutput;
    QByteArray m_processErrorOutput;
    QStringList m_youtubeExtractorArgAttempts;
    int m_sampleRate = 48000;
    int m_channels = 2;
    int m_frameSamples = 1024;
    int m_youtubeExtractorArgIndex = 0;
    qint64 m_samplesSent = 0;
    qint64 m_audioChunksDropped = 0;
    qint64 m_ptsOffsetUsec = 0;
    double m_pendingStartSeconds = 0.0;
    bool m_loop = false;
    bool m_stopping = false;
    bool m_sawStderr = false;
    bool m_sawResolverStderr = false;
    bool m_loggedAudioDrop = false;
};

} // namespace framebridge
