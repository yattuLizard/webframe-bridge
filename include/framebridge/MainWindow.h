#pragma once

#include "framebridge/AppOptions.h"
#include "framebridge/ConfigStore.h"
#include "framebridge/FfmpegPlaybackController.h"
#include "framebridge/FfmpegThumbnailer.h"
#include "framebridge/LocalAudioOutput.h"
#include "framebridge/MpvRenderWidget.h"
#include "framebridge/OutputManager.h"
#include "framebridge/VideoPreviewWidget.h"

#include <QHash>
#include <QImage>
#include <QList>
#include <QMainWindow>
#include <QPoint>
#include <QString>

class QCheckBox;
class QCloseEvent;
class QComboBox;
class QDoubleSpinBox;
class QEvent;
class QFrame;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSlider;
class QSpinBox;
class QStackedWidget;
class QTimer;
class QWidget;

namespace framebridge {

class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(const AppOptions& options, bool autoSaveEnabled = true, QWidget* parent = nullptr);

protected:
    void closeEvent(QCloseEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    void loadUrl();
    void play();
    void pause();
    void stop();
    void addQueueUrl();
    void playNextQueuedUrl();
    void removeSelectedQueueUrls();
    void clearQueueUrls();
    void saveSettings();
    void showWarning(const QString& message);
    void showPlaybackWarning(const QString& message);
    void showStatus(const QString& message);
    void showOutputStatus(const QString& message);
    void showOutputWarning(const QString& message);
    void showLicenses();

private:
    void buildUi();
    void applyOptionsToUi();
    void updateOptionsFromUi();
    void updateNdiNoticeVisibility();
    OutputConfig currentOutputConfig() const;
    FfmpegPlaybackOptions currentPlaybackOptions() const;
    OutputType currentOutputType() const;
    bool usingMpvPreview() const;
    void updatePreviewBackendVisibility();
    bool shouldDisplayPreviewFrame(const VideoFrame& frame);
    void configureOutput();
    void connectSignals();
    bool loadCurrentUrl(bool shouldStartPlayback);
    void applyPlaybackOptions();
    void startPlayback(double startSeconds = -1.0);
    void handlePlaybackVideoFrame(const VideoFrame& frame);
    void handlePlaybackAudioFrame(const AudioFrame& frame);
    void handlePlaybackPositionChanged(double seconds);
    void handlePlaybackDurationChanged(double seconds);
    void seekToSliderPosition();
    void updatePositionLabel(double positionSeconds);
    void handlePlaybackFinished();
    bool loadQueuedUrl(const QString& url, bool shouldStartPlayback);
    void updateQueueControls();
    void handlePositionHover(int sliderValue, const QPoint& globalPosition);
    void requestHoverThumbnail();
    void handleHoverThumbnailReady(const QString& url, double seconds, const QImage& image);
    void handleHoverThumbnailUnavailable(const QString& message);
    void startTimelineThumbnailWarmup();
    void handleTimelineThumbnailReady(const QString& url, double seconds, const QImage& image);
    void handleTimelineThumbnailFinished(const QString& url, int frameCount);
    void handleTimelineThumbnailUnavailable(const QString& message);
    void queueHoverThumbnailPrefetch(double seconds);
    void requestNextHoverThumbnailPrefetch();
    void handlePrefetchThumbnailReady(const QString& url, double seconds, const QImage& image);
    void handlePrefetchThumbnailUnavailable(const QString& message);
    void hideHoverPreview();
    void ensureHoverPreviewPopup();
    void moveHoverPreviewPopup(const QPoint& globalPosition);
    bool showCachedHoverThumbnail(double seconds, bool allowNearest);
    void insertHoverThumbnail(double seconds, const QImage& image);
    void trimHoverThumbnailCache();
    void displayHoverThumbnail(const QImage& image, double seconds);
    QString hoverThumbnailCacheKey(double seconds) const;

    AppOptions m_options;
    ConfigStore m_configStore;
    OutputManager m_outputManager;
    FfmpegPlaybackController m_playbackController;
    FfmpegThumbnailer m_thumbnailer;
    FfmpegThumbnailer m_hoverPrefetchThumbnailer;
    FfmpegThumbnailer m_timelineThumbnailer;
    LocalAudioOutput m_localAudioOutput;
    OutputConfig m_configuredOutputConfig;
    OutputType m_configuredOutputType = OutputType::Preview;
    bool m_autoSaveEnabled = true;
    bool m_outputConfigured = false;
    bool m_hasLoadedUrl = false;
    bool m_isPlaying = false;
    bool m_userSeeking = false;
    bool m_hoverPreviewHasImage = false;
    bool m_timelineThumbnailWarmupStarted = false;
    qint64 m_lastPreviewFramePtsUsec = -1;
    double m_durationSeconds = 0.0;
    double m_hoverThumbnailSeconds = -1.0;
    double m_timelineThumbnailIntervalSeconds = 2.0;
    QString m_loadedUrl;
    QString m_pendingHoverThumbnailKey;
    QString m_pendingHoverPrefetchKey;
    QList<double> m_hoverPrefetchQueue;
    QPoint m_hoverPreviewGlobalPosition;
    QHash<QString, QImage> m_hoverThumbnailCache;
    QHash<QString, double> m_hoverThumbnailCacheSeconds;

    VideoPreviewWidget* m_videoWidget = nullptr;
    MpvRenderWidget* m_mpvWidget = nullptr;
    QStackedWidget* m_previewStack = nullptr;
    QLineEdit* m_urlEdit = nullptr;
    QLineEdit* m_nameEdit = nullptr;
    QComboBox* m_outputCombo = nullptr;
    QSpinBox* m_widthSpin = nullptr;
    QSpinBox* m_heightSpin = nullptr;
    QDoubleSpinBox* m_fpsSpin = nullptr;
    QPushButton* m_loadButton = nullptr;
    QPushButton* m_playButton = nullptr;
    QPushButton* m_pauseButton = nullptr;
    QPushButton* m_stopButton = nullptr;
    QLineEdit* m_queueUrlEdit = nullptr;
    QListWidget* m_queueList = nullptr;
    QPushButton* m_addQueueButton = nullptr;
    QPushButton* m_playNextButton = nullptr;
    QPushButton* m_removeQueueButton = nullptr;
    QPushButton* m_clearQueueButton = nullptr;
    QSlider* m_positionSlider = nullptr;
    QLabel* m_positionLabel = nullptr;
    QSlider* m_volumeSlider = nullptr;
    QCheckBox* m_muteCheck = nullptr;
    QCheckBox* m_loopCheck = nullptr;
    QCheckBox* m_audioCheck = nullptr;
    QLabel* m_outputStatusLabel = nullptr;
    QLabel* m_ndiNoticeLabel = nullptr;
    QTimer* m_hoverPreviewTimer = nullptr;
    QFrame* m_hoverPreviewPopup = nullptr;
    QLabel* m_hoverPreviewImage = nullptr;
    QLabel* m_hoverPreviewTimeLabel = nullptr;
};

} // namespace framebridge
