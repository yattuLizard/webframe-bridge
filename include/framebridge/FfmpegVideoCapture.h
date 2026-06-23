#pragma once

#include "framebridge/OutputTypes.h"

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QStringList>

class QProcess;

namespace framebridge {

class FfmpegVideoCapture final : public QObject {
    Q_OBJECT

public:
    explicit FfmpegVideoCapture(QObject* parent = nullptr);
    ~FfmpegVideoCapture() override;

    bool start(const QString& url, int width, int height, double fps, bool loop = false, double startSeconds = 0.0);
    void stop();
    bool isRunning() const;

signals:
    void videoFrameReady(const VideoFrame& frame);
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
    int m_width = 1920;
    int m_height = 1080;
    int m_youtubeExtractorArgIndex = 0;
    double m_fps = 30.0;
    qint64 m_framesSent = 0;
    qint64 m_framesDropped = 0;
    qint64 m_ptsOffsetUsec = 0;
    double m_pendingStartSeconds = 0.0;
    bool m_loop = false;
    bool m_stopping = false;
    bool m_sawStderr = false;
    bool m_sawResolverStderr = false;
    bool m_loggedFrameDrop = false;
};

} // namespace framebridge
