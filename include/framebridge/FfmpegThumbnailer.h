#pragma once

#include <QImage>
#include <QObject>
#include <QSize>
#include <QString>
#include <QStringList>

class QProcess;

namespace framebridge {

class FfmpegThumbnailer final : public QObject {
    Q_OBJECT

public:
    explicit FfmpegThumbnailer(QObject* parent = nullptr);
    ~FfmpegThumbnailer() override;

    void requestThumbnail(const QString& url, double seconds, const QSize& maxSize);
    void requestThumbnailSeries(const QString& url, double durationSeconds, double intervalSeconds, int maxFrames, const QSize& maxSize);
    void cancel();

signals:
    void thumbnailReady(const QString& url, double seconds, const QImage& image);
    void thumbnailSeriesFinished(const QString& url, int frameCount);
    void thumbnailUnavailable(const QString& message);

private:
    enum class Stage {
        None,
        YoutubeResolver,
        Ffmpeg,
        FfmpegSeries
    };

    enum class RequestKind {
        Single,
        Series
    };

    void startYoutubeResolver();
    void startFfmpeg(const QString& inputUrl);
    void startFfmpegSeries(const QString& inputUrl);
    void startProcess(const QString& program, const QStringList& arguments, int timeoutMs);
    void readProcessOutput();
    void processFinished(int exitCode, int exitStatus);
    void emitAvailableSeriesFrames();
    void finishFfmpegSeries();
    void stopProcess();
    QString resolveFfmpegExecutable() const;
    QString resolveYoutubeResolverExecutable() const;
    static bool looksLikeYouTubeUrl(const QString& url);

    QProcess* m_process = nullptr;
    QByteArray m_standardOutput;
    QByteArray m_standardError;
    Stage m_stage = Stage::None;
    RequestKind m_requestKind = RequestKind::Single;
    QString m_url;
    QString m_cachedSourceUrl;
    QString m_cachedInputUrl;
    QStringList m_youtubeExtractorArgAttempts;
    double m_seconds = 0.0;
    double m_seriesDurationSeconds = 0.0;
    double m_seriesIntervalSeconds = 2.0;
    QSize m_maxSize = QSize(240, 135);
    QSize m_outputSize = QSize(240, 135);
    int m_seriesMaxFrames = 0;
    int m_seriesEmittedFrames = 0;
    int m_youtubeExtractorArgIndex = 0;
};

} // namespace framebridge
