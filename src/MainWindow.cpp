#include "framebridge/MainWindow.h"

#include "framebridge/LicenseDialog.h"
#include "framebridge/NdiRuntimeDialog.h"
#include "framebridge/YtDlpUpdateDialog.h"
#include "framebridge/Logger.h"

#include <QAbstractItemView>
#include <QAction>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QFrame>
#include <QGuiApplication>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPixmap>
#include <QPushButton>
#include <QScreen>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QStyleOptionSlider>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace framebridge {

namespace {

QString formatPlaybackTime(double seconds)
{
    if (seconds <= 0.0) {
        return QStringLiteral("00:00");
    }

    const int roundedSeconds = static_cast<int>(seconds + 0.5);
    const int hours = roundedSeconds / 3600;
    const int minutes = (roundedSeconds / 60) % 60;
    const int remainingSeconds = roundedSeconds % 60;
    if (hours > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hours)
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(remainingSeconds, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2")
        .arg(minutes, 2, 10, QLatin1Char('0'))
        .arg(remainingSeconds, 2, 10, QLatin1Char('0'));
}

int sliderValueFromSeconds(double seconds)
{
    return static_cast<int>(std::clamp(seconds, 0.0, static_cast<double>(std::numeric_limits<int>::max()) / 1000.0) * 1000.0);
}

double secondsFromSliderValue(int value)
{
    return static_cast<double>(value) / 1000.0;
}

bool outputConfigEquals(const OutputConfig& lhs, const OutputConfig& rhs)
{
    return lhs.sourceName == rhs.sourceName
        && lhs.width == rhs.width
        && lhs.height == rhs.height
        && std::abs(lhs.fps - rhs.fps) < 0.0001
        && lhs.audioEnabled == rhs.audioEnabled;
}

bool outputNeedsReadbackVideo(OutputType type)
{
    return type == OutputType::Ndi || type == OutputType::NdiAndSpout || type == OutputType::NdiAndSyphon;
}

bool outputNeedsGpuVideo(OutputType type)
{
    return type == OutputType::Spout
        || type == OutputType::NdiAndSpout
        || type == OutputType::Syphon
        || type == OutputType::NdiAndSyphon;
}

QSize previewCaptureSize(int width, int height)
{
    constexpr int maxPreviewEdge = 960;
    const int safeWidth = std::max(1, width);
    const int safeHeight = std::max(1, height);
    const int longestEdge = std::max(safeWidth, safeHeight);
    if (longestEdge <= maxPreviewEdge) {
        return QSize(safeWidth, safeHeight);
    }

    const double scale = static_cast<double>(maxPreviewEdge) / static_cast<double>(longestEdge);
    return QSize(
        std::max(1, static_cast<int>(std::llround(safeWidth * scale))),
        std::max(1, static_cast<int>(std::llround(safeHeight * scale))));
}

double previewCaptureFps(double fps)
{
    constexpr double maxPreviewFps = 24.0;
    return std::clamp(fps, 1.0, maxPreviewFps);
}

int thumbnailCacheBucket(double seconds)
{
    constexpr double bucketSeconds = 2.0;
    return static_cast<int>(std::llround(std::max(0.0, seconds) / bucketSeconds));
}

double thumbnailCacheBucketSeconds()
{
    return 2.0;
}

void populateSliderStyleOption(const QSlider* slider, QStyleOptionSlider* option)
{
    option->initFrom(slider);
    option->orientation = slider->orientation();
    option->minimum = slider->minimum();
    option->maximum = slider->maximum();
    option->singleStep = slider->singleStep();
    option->pageStep = slider->pageStep();
    option->sliderPosition = slider->sliderPosition();
    option->sliderValue = slider->value();
    option->upsideDown = slider->invertedAppearance();
}

int sliderValueFromMousePosition(const QSlider* slider, const QPoint& position)
{
    QStyleOptionSlider option;
    populateSliderStyleOption(slider, &option);

    const QRect grooveRect = slider->style()->subControlRect(
        QStyle::CC_Slider,
        &option,
        QStyle::SC_SliderGroove,
        slider);

    const int pixelPosition = slider->orientation() == Qt::Horizontal
        ? position.x() - grooveRect.x()
        : position.y() - grooveRect.y();
    const int span = slider->orientation() == Qt::Horizontal
        ? grooveRect.width()
        : grooveRect.height();

    return QStyle::sliderValueFromPosition(
        slider->minimum(),
        slider->maximum(),
        std::clamp(pixelPosition, 0, std::max(1, span)),
        std::max(1, span),
        option.upsideDown);
}

} // namespace

MainWindow::MainWindow(const AppOptions& options, bool autoSaveEnabled, QWidget* parent)
    : QMainWindow(parent)
    , m_options(options)
    , m_thumbnailer(this)
    , m_hoverPrefetchThumbnailer(this)
    , m_timelineThumbnailer(this)
    , m_autoSaveEnabled(autoSaveEnabled)
{
    buildUi();
    applyOptionsToUi();
    connectSignals();

    connect(&Logger::instance(), &Logger::messageLogged, this, [this](Logger::Level level, const QString& message) {
        if (level == Logger::Level::Warning || level == Logger::Level::Error) {
            statusBar()->showMessage(message, 8000);
        }
    });

    configureOutput();

    if (!m_options.url.isEmpty()) {
        const bool shouldStartPlayback = m_options.autoplay;
        QTimer::singleShot(0, this, [this, shouldStartPlayback]() {
            loadCurrentUrl(shouldStartPlayback);
        });
    }
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (m_mpvWidget) {
        m_mpvWidget->releaseExternalOutputResources();
    }
    m_outputManager.stop();
    m_playbackController.stop();
    if (m_mpvWidget) {
        m_mpvWidget->stop();
    }
    m_timelineThumbnailer.cancel();
    m_localAudioOutput.stop();
    saveSettings();
    QMainWindow::closeEvent(event);
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_positionSlider && m_positionSlider->isEnabled() && event->type() == QEvent::MouseMove) {
        auto* mouseEvent = static_cast<QMouseEvent*>(event);
        const int value = sliderValueFromMousePosition(m_positionSlider, mouseEvent->position().toPoint());
        handlePositionHover(value, mouseEvent->globalPosition().toPoint());
        return QMainWindow::eventFilter(watched, event);
    }

    if (watched == m_positionSlider && event->type() == QEvent::Leave) {
        hideHoverPreview();
        return QMainWindow::eventFilter(watched, event);
    }

    if (watched == m_positionSlider && event->type() == QEvent::MouseButtonPress && m_positionSlider->isEnabled()) {
        auto* mouseEvent = static_cast<QMouseEvent*>(event);
        if (mouseEvent->button() == Qt::LeftButton) {
            QStyleOptionSlider option;
            populateSliderStyleOption(m_positionSlider, &option);
            const QRect handleRect = m_positionSlider->style()->subControlRect(
                QStyle::CC_Slider,
                &option,
                QStyle::SC_SliderHandle,
                m_positionSlider);
            if (!handleRect.contains(mouseEvent->position().toPoint())) {
                const int value = sliderValueFromMousePosition(m_positionSlider, mouseEvent->position().toPoint());
                {
                    const QSignalBlocker blocker(m_positionSlider);
                    m_positionSlider->setValue(value);
                }
                updatePositionLabel(secondsFromSliderValue(value));
                handlePositionHover(value, mouseEvent->globalPosition().toPoint());
                seekToSliderPosition();
                return true;
            }
        }
    }

    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::loadUrl()
{
    loadCurrentUrl(false);
}

void MainWindow::play()
{
    const QString requestedUrl = m_urlEdit->text().trimmed();
    if (!m_hasLoadedUrl || requestedUrl != m_loadedUrl) {
        loadCurrentUrl(true);
        return;
    }

    if (usingMpvPreview()) {
        applyPlaybackOptions();
        if (m_mpvWidget) {
            if (!m_mpvWidget->isLoaded() || m_mpvWidget->loadedUrl() != m_options.url) {
                if (!m_mpvWidget->load(m_options.url, true)) {
                    return;
                }
            } else {
                m_mpvWidget->play();
            }
        }
        m_isPlaying = true;
        return;
    }

    startPlayback();
}

void MainWindow::pause()
{
    if (usingMpvPreview()) {
        if (m_mpvWidget) {
            m_mpvWidget->pause();
        }
    } else {
        m_playbackController.pause();
    }
    m_isPlaying = false;
}

void MainWindow::stop()
{
    if (usingMpvPreview()) {
        if (m_mpvWidget) {
            m_mpvWidget->stop();
        }
    } else {
        m_playbackController.stop();
    }
    m_localAudioOutput.stop();
    if (m_videoWidget) {
        m_videoWidget->clearFrame();
    }
    m_lastPreviewFramePtsUsec = -1;
    m_isPlaying = false;
}

void MainWindow::addQueueUrl()
{
    QString url = m_queueUrlEdit ? m_queueUrlEdit->text().trimmed() : QString();
    if (url.isEmpty() && m_urlEdit) {
        url = m_urlEdit->text().trimmed();
    }
    if (url.isEmpty()) {
        showStatus(QStringLiteral("Queue URL is empty."));
        return;
    }

    m_queueList->addItem(url);
    if (m_queueUrlEdit) {
        m_queueUrlEdit->clear();
    }
    updateQueueControls();
    showStatus(QStringLiteral("Queued: %1").arg(url));
}

void MainWindow::playNextQueuedUrl()
{
    if (!m_queueList || m_queueList->count() <= 0) {
        showStatus(QStringLiteral("Queue is empty."));
        updateQueueControls();
        return;
    }

    QListWidgetItem* item = m_queueList->takeItem(0);
    const QString url = item ? item->text() : QString();
    delete item;
    updateQueueControls();
    if (!loadQueuedUrl(url, true)) {
        m_queueList->insertItem(0, url);
        updateQueueControls();
    }
}

void MainWindow::removeSelectedQueueUrls()
{
    if (!m_queueList) {
        return;
    }

    const QList<QListWidgetItem*> selectedItems = m_queueList->selectedItems();
    for (QListWidgetItem* item : selectedItems) {
        delete m_queueList->takeItem(m_queueList->row(item));
    }
    updateQueueControls();
    showStatus(QStringLiteral("Removed %1 queued URL(s).").arg(selectedItems.size()));
}

void MainWindow::clearQueueUrls()
{
    if (!m_queueList) {
        return;
    }

    m_queueList->clear();
    updateQueueControls();
    showStatus(QStringLiteral("Queue cleared."));
}

void MainWindow::saveSettings()
{
    if (!m_autoSaveEnabled) {
        const QString message = QStringLiteral("Settings were not saved because the existing settings file failed to load.");
        Logger::instance().warning(message);
        statusBar()->showMessage(message, 8000);
        return;
    }

    updateOptionsFromUi();
    QString errorMessage;
    if (!m_configStore.save(m_options, &errorMessage)) {
        showWarning(errorMessage);
        return;
    }
    statusBar()->showMessage(QStringLiteral("Settings saved: %1").arg(m_configStore.path()), 5000);
}

void MainWindow::showWarning(const QString& message)
{
    Logger::instance().warning(message);
    statusBar()->showMessage(message, 8000);
    QMessageBox::warning(this, QStringLiteral("WebFrameBridge"), message);
}

void MainWindow::showPlaybackWarning(const QString& message)
{
    statusBar()->showMessage(message, 8000);
}

void MainWindow::showStatus(const QString& message)
{
    statusBar()->showMessage(message, 5000);
}

void MainWindow::showOutputStatus(const QString& message)
{
    showStatus(message);
    if (m_outputStatusLabel) {
        m_outputStatusLabel->setText(message);
    }
}

void MainWindow::showOutputWarning(const QString& message)
{
    statusBar()->showMessage(message, 8000);
}

void MainWindow::showLicenses()
{
    LicenseDialog dialog(this);
    dialog.exec();
}

void MainWindow::showYtDlpUpdate()
{
    YtDlpUpdateDialog dialog(this);
    dialog.exec();
}

void MainWindow::showNdiRuntime()
{
    NdiRuntimeDialog dialog(this);
    dialog.exec();
}

void MainWindow::buildUi()
{
    setWindowTitle(QStringLiteral("WebFrameBridge"));
    resize(1120, 720);

    QMenu* toolsMenu = menuBar()->addMenu(QStringLiteral("&Tools"));
    QAction* ytDlpUpdateAction = toolsMenu->addAction(QStringLiteral("Check yt-dlp Updates..."));
    connect(ytDlpUpdateAction, &QAction::triggered, this, &MainWindow::showYtDlpUpdate);
    QAction* ndiRuntimeAction = toolsMenu->addAction(QStringLiteral("NDI Runtime..."));
    connect(ndiRuntimeAction, &QAction::triggered, this, &MainWindow::showNdiRuntime);

    QMenu* helpMenu = menuBar()->addMenu(QStringLiteral("&Help"));
    QAction* licensesAction = helpMenu->addAction(QStringLiteral("Licenses..."));
    connect(licensesAction, &QAction::triggered, this, &MainWindow::showLicenses);

    auto* central = new QWidget(this);
    auto* rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(12, 12, 12, 12);
    rootLayout->setSpacing(10);

    m_mpvWidget = new MpvRenderWidget(central);
    m_videoWidget = new VideoPreviewWidget(central);
    m_previewStack = new QStackedWidget(central);
    m_previewStack->addWidget(m_mpvWidget);
    m_previewStack->addWidget(m_videoWidget);
    rootLayout->addWidget(m_previewStack, 1);

    auto* controlBox = new QGroupBox(QStringLiteral("Controls"), central);
    auto* grid = new QGridLayout(controlBox);

    m_urlEdit = new QLineEdit(controlBox);
    m_urlEdit->setPlaceholderText(QStringLiteral("https://example.com/video.mp4 or HLS/YouTube URL"));
    m_loadButton = new QPushButton(QStringLiteral("Load"), controlBox);
    grid->addWidget(new QLabel(QStringLiteral("URL"), controlBox), 0, 0);
    grid->addWidget(m_urlEdit, 0, 1, 1, 5);
    grid->addWidget(m_loadButton, 0, 6);

    m_playButton = new QPushButton(QStringLiteral("Play"), controlBox);
    m_pauseButton = new QPushButton(QStringLiteral("Pause"), controlBox);
    m_stopButton = new QPushButton(QStringLiteral("Stop"), controlBox);
    m_volumeSlider = new QSlider(Qt::Horizontal, controlBox);
    m_volumeSlider->setRange(0, 100);
    m_volumeSlider->setValue(80);
    m_muteCheck = new QCheckBox(QStringLiteral("Mute"), controlBox);
    m_loopCheck = new QCheckBox(QStringLiteral("Loop"), controlBox);
    m_audioCheck = new QCheckBox(QStringLiteral("Audio output"), controlBox);

    grid->addWidget(m_playButton, 1, 0);
    grid->addWidget(m_pauseButton, 1, 1);
    grid->addWidget(m_stopButton, 1, 2);
    grid->addWidget(new QLabel(QStringLiteral("Volume"), controlBox), 1, 3);
    grid->addWidget(m_volumeSlider, 1, 4);
    grid->addWidget(m_muteCheck, 1, 5);
    grid->addWidget(m_loopCheck, 1, 6);
    grid->addWidget(m_audioCheck, 1, 7);

    m_positionSlider = new QSlider(Qt::Horizontal, controlBox);
    m_positionSlider->setRange(0, 0);
    m_positionSlider->setEnabled(false);
    m_positionSlider->setMouseTracking(true);
    m_positionSlider->installEventFilter(this);
    m_positionLabel = new QLabel(QStringLiteral("00:00 / --:--"), controlBox);
    m_positionLabel->setMinimumWidth(120);
    m_positionLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

    grid->addWidget(new QLabel(QStringLiteral("Position"), controlBox), 2, 0);
    grid->addWidget(m_positionSlider, 2, 1, 1, 5);
    grid->addWidget(m_positionLabel, 2, 6, 1, 2);

    m_nameEdit = new QLineEdit(controlBox);
    m_outputCombo = new QComboBox(controlBox);
    m_outputCombo->addItem(outputTypeToDisplayName(OutputType::Preview), static_cast<int>(OutputType::Preview));
    m_outputCombo->addItem(outputTypeToDisplayName(OutputType::Ndi), static_cast<int>(OutputType::Ndi));
    m_outputCombo->addItem(outputTypeToDisplayName(OutputType::Spout), static_cast<int>(OutputType::Spout));
    m_outputCombo->addItem(outputTypeToDisplayName(OutputType::NdiAndSpout), static_cast<int>(OutputType::NdiAndSpout));
    m_outputCombo->addItem(outputTypeToDisplayName(OutputType::Syphon), static_cast<int>(OutputType::Syphon));
    m_outputCombo->addItem(outputTypeToDisplayName(OutputType::NdiAndSyphon), static_cast<int>(OutputType::NdiAndSyphon));
    m_widthSpin = new QSpinBox(controlBox);
    m_widthSpin->setRange(1, 16384);
    m_heightSpin = new QSpinBox(controlBox);
    m_heightSpin->setRange(1, 16384);
    m_fpsSpin = new QDoubleSpinBox(controlBox);
    m_fpsSpin->setRange(0.001, std::numeric_limits<double>::max());
    m_fpsSpin->setDecimals(3);
    m_fpsSpin->setSingleStep(1.0);
    m_outputStatusLabel = new QLabel(controlBox);
    m_outputStatusLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_hoverPreviewTimer = new QTimer(this);
    m_hoverPreviewTimer->setSingleShot(true);
    m_hoverPreviewTimer->setInterval(60);

    grid->addWidget(new QLabel(QStringLiteral("Name"), controlBox), 3, 0);
    grid->addWidget(m_nameEdit, 3, 1);
    grid->addWidget(new QLabel(QStringLiteral("Output"), controlBox), 3, 2);
    grid->addWidget(m_outputCombo, 3, 3);
    grid->addWidget(new QLabel(QStringLiteral("Width"), controlBox), 3, 4);
    grid->addWidget(m_widthSpin, 3, 5);
    grid->addWidget(new QLabel(QStringLiteral("Height"), controlBox), 3, 6);
    grid->addWidget(m_heightSpin, 3, 7);
    grid->addWidget(new QLabel(QStringLiteral("FPS"), controlBox), 4, 0);
    grid->addWidget(m_fpsSpin, 4, 1);
    auto* ndiInfoLabel = new QLabel(
        QStringLiteral("<a href=\"https://ndi.video/\">NDI&reg;</a> is a registered trademark of Vizrt NDI AB."),
        controlBox);
    ndiInfoLabel->setTextFormat(Qt::RichText);
    ndiInfoLabel->setOpenExternalLinks(true);
    ndiInfoLabel->setWordWrap(true);
    ndiInfoLabel->setToolTip(QStringLiteral("NDI output uses NDI registered trademark technology. Visit ndi.video for NDI tools and information."));
    grid->addWidget(ndiInfoLabel, 4, 2, 1, 2);
    grid->addWidget(m_outputStatusLabel, 4, 4, 1, 4);

    rootLayout->addWidget(controlBox);

    auto* queueBox = new QGroupBox(QStringLiteral("Queue"), central);
    auto* queueLayout = new QVBoxLayout(queueBox);
    queueLayout->setContentsMargins(8, 8, 8, 8);
    queueLayout->setSpacing(6);

    auto* queueInputLayout = new QHBoxLayout();
    m_queueUrlEdit = new QLineEdit(queueBox);
    m_queueUrlEdit->setPlaceholderText(QStringLiteral("Next URL"));
    m_addQueueButton = new QPushButton(QStringLiteral("Add"), queueBox);
    m_playNextButton = new QPushButton(QStringLiteral("Play Next"), queueBox);
    queueInputLayout->addWidget(m_queueUrlEdit, 1);
    queueInputLayout->addWidget(m_addQueueButton);
    queueInputLayout->addWidget(m_playNextButton);

    m_queueList = new QListWidget(queueBox);
    m_queueList->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_queueList->setMaximumHeight(110);

    auto* queueActionLayout = new QHBoxLayout();
    m_removeQueueButton = new QPushButton(QStringLiteral("Remove"), queueBox);
    m_clearQueueButton = new QPushButton(QStringLiteral("Clear"), queueBox);
    queueActionLayout->addWidget(m_removeQueueButton);
    queueActionLayout->addWidget(m_clearQueueButton);
    queueActionLayout->addStretch(1);

    queueLayout->addLayout(queueInputLayout);
    queueLayout->addWidget(m_queueList);
    queueLayout->addLayout(queueActionLayout);
    rootLayout->addWidget(queueBox);

    setCentralWidget(central);
    statusBar()->showMessage(QStringLiteral("Ready"));
    updateQueueControls();
}

void MainWindow::applyOptionsToUi()
{
    m_urlEdit->setText(m_options.url);
    m_nameEdit->setText(m_options.sourceName);
    const int outputIndex = m_outputCombo->findData(static_cast<int>(m_options.outputType));
    m_outputCombo->setCurrentIndex(outputIndex >= 0 ? outputIndex : 0);
    m_widthSpin->setValue(m_options.width);
    m_heightSpin->setValue(m_options.height);
    m_fpsSpin->setValue(m_options.fps);
    m_loopCheck->setChecked(m_options.loop);
    m_audioCheck->setChecked(m_options.audioEnabled);
}

void MainWindow::updateOptionsFromUi()
{
    m_options.url = m_urlEdit->text().trimmed();
    m_options.sourceName = m_nameEdit->text();
    m_options.outputType = currentOutputType();
    m_options.width = m_widthSpin->value();
    m_options.height = m_heightSpin->value();
    m_options.fps = m_fpsSpin->value();
    m_options.loop = m_loopCheck->isChecked();
    m_options.audioEnabled = m_audioCheck->isChecked();
    normalizeAppOptions(m_options);
}

OutputConfig MainWindow::currentOutputConfig() const
{
    OutputConfig config;
    config.sourceName = m_nameEdit->text();
    config.width = m_widthSpin->value();
    config.height = m_heightSpin->value();
    config.fps = m_fpsSpin->value();
    config.audioEnabled = m_audioCheck->isChecked();
    return config;
}

FfmpegPlaybackOptions MainWindow::currentPlaybackOptions() const
{
    FfmpegPlaybackOptions options;
    options.url = m_urlEdit->text().trimmed();
    options.width = m_widthSpin->value();
    options.height = m_heightSpin->value();
    options.fps = m_fpsSpin->value();
    if (currentOutputType() == OutputType::Preview) {
        const QSize previewSize = previewCaptureSize(options.width, options.height);
        options.width = previewSize.width();
        options.height = previewSize.height();
        options.fps = previewCaptureFps(options.fps);
    }
    options.loop = m_loopCheck->isChecked();
    options.audioEnabled = m_audioCheck->isChecked();
    options.audioSampleRate = 48000;
    options.audioChannels = 2;
    return options;
}

OutputType MainWindow::currentOutputType() const
{
    return static_cast<OutputType>(m_outputCombo->currentData().toInt());
}

bool MainWindow::usingMpvPreview() const
{
    return true;
}

void MainWindow::updatePreviewBackendVisibility()
{
    if (!m_previewStack || !m_mpvWidget || !m_videoWidget) {
        return;
    }

    m_previewStack->setCurrentWidget(usingMpvPreview()
            ? static_cast<QWidget*>(m_mpvWidget)
            : static_cast<QWidget*>(m_videoWidget));
}

bool MainWindow::shouldDisplayPreviewFrame(const VideoFrame& frame)
{
    constexpr qint64 previewIntervalUsec = 1000000LL / 24;
    if (m_lastPreviewFramePtsUsec < 0 || frame.ptsUsec < m_lastPreviewFramePtsUsec) {
        m_lastPreviewFramePtsUsec = frame.ptsUsec;
        return true;
    }
    if (frame.ptsUsec - m_lastPreviewFramePtsUsec < previewIntervalUsec) {
        return false;
    }
    m_lastPreviewFramePtsUsec = frame.ptsUsec;
    return true;
}

void MainWindow::configureOutput()
{
    updateOptionsFromUi();
    updatePreviewBackendVisibility();
    if (usingMpvPreview()) {
        m_playbackController.stop();
        m_localAudioOutput.stop();
    } else if (m_mpvWidget) {
        m_mpvWidget->pause();
    }
    const OutputType outputType = currentOutputType();
    const OutputConfig outputConfig = currentOutputConfig();
    if (m_mpvWidget) {
        m_mpvWidget->setOutputFormat(outputConfig.width, outputConfig.height, outputConfig.fps);
        m_mpvWidget->setReadbackOutputEnabled(outputNeedsReadbackVideo(outputType));
        m_mpvWidget->setGpuFrameOutputEnabled(outputNeedsGpuVideo(outputType));
    }
    if (m_outputConfigured
        && m_outputManager.activeSink()
        && outputType == m_configuredOutputType
        && outputConfigEquals(outputConfig, m_configuredOutputConfig)) {
        const QString message = QStringLiteral("%1 as %2")
                                    .arg(m_outputManager.activeSourceName(), outputTypeToDisplayName(m_outputManager.activeOutputType()));
        showOutputStatus(message);
        const FfmpegPlaybackOptions playbackOptions = currentPlaybackOptions();
        m_playbackController.setFormat(playbackOptions.width, playbackOptions.height, playbackOptions.fps);
        m_playbackController.setLoop(m_loopCheck->isChecked());
        m_playbackController.setAudioEnabled(m_audioCheck->isChecked());
        m_localAudioOutput.setEnabled(m_audioCheck->isChecked());
        return;
    }

    if (m_mpvWidget) {
        m_mpvWidget->releaseExternalOutputResources();
    }
    const OutputStartResult result = m_outputManager.start(outputType, outputConfig);
    const QString message = result.started
        ? QStringLiteral("%1 as %2").arg(result.sourceName, outputTypeToDisplayName(result.effectiveType))
        : QStringLiteral("Output not started");
    showOutputStatus(message);
    m_outputConfigured = result.started;
    if (result.started) {
        m_configuredOutputType = outputType;
        m_configuredOutputConfig = outputConfig;
    }
    const FfmpegPlaybackOptions playbackOptions = currentPlaybackOptions();
    m_playbackController.setFormat(playbackOptions.width, playbackOptions.height, playbackOptions.fps);
    m_playbackController.setLoop(m_loopCheck->isChecked());
    m_playbackController.setAudioEnabled(m_audioCheck->isChecked());
    m_localAudioOutput.setEnabled(m_audioCheck->isChecked());
}

void MainWindow::connectSignals()
{
    connect(m_loadButton, &QPushButton::clicked, this, &MainWindow::loadUrl);
    connect(m_playButton, &QPushButton::clicked, this, &MainWindow::play);
    connect(m_pauseButton, &QPushButton::clicked, this, &MainWindow::pause);
    connect(m_stopButton, &QPushButton::clicked, this, &MainWindow::stop);
    connect(m_urlEdit, &QLineEdit::returnPressed, this, &MainWindow::loadUrl);
    connect(m_addQueueButton, &QPushButton::clicked, this, &MainWindow::addQueueUrl);
    connect(m_queueUrlEdit, &QLineEdit::returnPressed, this, &MainWindow::addQueueUrl);
    connect(m_playNextButton, &QPushButton::clicked, this, &MainWindow::playNextQueuedUrl);
    connect(m_removeQueueButton, &QPushButton::clicked, this, &MainWindow::removeSelectedQueueUrls);
    connect(m_clearQueueButton, &QPushButton::clicked, this, &MainWindow::clearQueueUrls);
    connect(m_queueList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        if (!item) {
            return;
        }
        const QString url = item->text();
        const int row = m_queueList->row(item);
        delete m_queueList->takeItem(row);
        updateQueueControls();
        if (!loadQueuedUrl(url, true)) {
            m_queueList->insertItem(std::max(0, row), url);
            updateQueueControls();
        }
    });
    connect(m_queueList, &QListWidget::itemSelectionChanged, this, &MainWindow::updateQueueControls);
    connect(m_hoverPreviewTimer, &QTimer::timeout, this, &MainWindow::requestHoverThumbnail);
    connect(m_positionSlider, &QSlider::sliderPressed, this, [this]() {
        m_userSeeking = true;
    });
    connect(m_positionSlider, &QSlider::sliderReleased, this, [this]() {
        m_userSeeking = false;
        seekToSliderPosition();
    });
    connect(m_positionSlider, &QSlider::valueChanged, this, [this](int value) {
        if (m_userSeeking) {
            updatePositionLabel(secondsFromSliderValue(value));
        }
    });
    connect(m_volumeSlider, &QSlider::valueChanged, this, [this](int volume) {
        m_localAudioOutput.setVolume(volume);
        if (m_mpvWidget) {
            m_mpvWidget->setVolume(volume);
        }
    });
    connect(m_muteCheck, &QCheckBox::toggled, this, [this](bool muted) {
        m_localAudioOutput.setMuted(muted || !m_audioCheck->isChecked());
        if (m_mpvWidget) {
            m_mpvWidget->setMuted(muted);
        }
    });
    connect(m_loopCheck, &QCheckBox::toggled, this, [this](bool looping) {
        m_playbackController.setLoop(looping);
        if (m_mpvWidget) {
            m_mpvWidget->setLooping(looping);
        }
    });
    connect(&m_outputManager, &OutputManager::warningRaised, this, &MainWindow::showOutputWarning);
    connect(&m_outputManager, &OutputManager::statusChanged, this, &MainWindow::showOutputStatus);
    connect(m_mpvWidget, &MpvRenderWidget::warningRaised, this, [this](const QString& message) {
        Logger::instance().warning(message);
        showPlaybackWarning(message);
    });
    connect(m_mpvWidget, &MpvRenderWidget::statusChanged, this, [this](const QString& message) {
        Logger::instance().info(message);
        showStatus(message);
    });
    connect(m_mpvWidget, &MpvRenderWidget::positionChanged, this, [this](double seconds) {
        if (usingMpvPreview()) {
            handlePlaybackPositionChanged(seconds);
        }
    });
    connect(m_mpvWidget, &MpvRenderWidget::durationChanged, this, [this](double seconds) {
        if (usingMpvPreview()) {
            handlePlaybackDurationChanged(seconds);
        }
    });
    connect(m_mpvWidget, &MpvRenderWidget::playbackFinished, this, &MainWindow::handlePlaybackFinished);
    connect(m_mpvWidget, &MpvRenderWidget::videoFrameReady, this, [this](const VideoFrame& frame) {
        m_outputManager.submitReadbackVideoFrame(frame);
    });
    connect(m_mpvWidget, &MpvRenderWidget::gpuFrameReady, this, [this](const GpuVideoFrame& frame) {
        m_outputManager.submitGpuVideoFrame(frame);
    });
    connect(m_mpvWidget, &MpvRenderWidget::releaseGpuResourcesRequested, this, [this]() {
        m_outputManager.releaseGpuResources();
    });
    connect(&m_playbackController, &FfmpegPlaybackController::videoFrameReady, this, [this](const VideoFrame& frame) {
        handlePlaybackVideoFrame(frame);
    });
    connect(&m_playbackController, &FfmpegPlaybackController::audioFrameReady, this, [this](const AudioFrame& frame) {
        handlePlaybackAudioFrame(frame);
    });
    connect(&m_playbackController, &FfmpegPlaybackController::positionChanged, this, [this](double seconds) {
        handlePlaybackPositionChanged(seconds);
    });
    connect(&m_playbackController, &FfmpegPlaybackController::durationChanged, this, [this](double seconds) {
        handlePlaybackDurationChanged(seconds);
    });
    connect(&m_playbackController, &FfmpegPlaybackController::warningRaised, this, [this](const QString& message) {
        Logger::instance().warning(message);
        showPlaybackWarning(message);
    });
    connect(&m_playbackController, &FfmpegPlaybackController::statusChanged, this, [this](const QString& message) {
        Logger::instance().info(message);
        showStatus(message);
    });
    connect(&m_thumbnailer, &FfmpegThumbnailer::thumbnailReady, this, &MainWindow::handleHoverThumbnailReady);
    connect(&m_thumbnailer, &FfmpegThumbnailer::thumbnailUnavailable, this, &MainWindow::handleHoverThumbnailUnavailable);
    connect(&m_hoverPrefetchThumbnailer, &FfmpegThumbnailer::thumbnailReady, this, &MainWindow::handlePrefetchThumbnailReady);
    connect(&m_hoverPrefetchThumbnailer, &FfmpegThumbnailer::thumbnailUnavailable, this, &MainWindow::handlePrefetchThumbnailUnavailable);
    connect(&m_timelineThumbnailer, &FfmpegThumbnailer::thumbnailReady, this, &MainWindow::handleTimelineThumbnailReady);
    connect(&m_timelineThumbnailer, &FfmpegThumbnailer::thumbnailSeriesFinished, this, &MainWindow::handleTimelineThumbnailFinished);
    connect(&m_timelineThumbnailer, &FfmpegThumbnailer::thumbnailUnavailable, this, &MainWindow::handleTimelineThumbnailUnavailable);
    connect(&m_localAudioOutput, &LocalAudioOutput::warningRaised, this, [this](const QString& message) {
        Logger::instance().warning(message);
        showPlaybackWarning(message);
    });
    connect(&m_localAudioOutput, &LocalAudioOutput::statusChanged, this, [this](const QString& message) {
        Logger::instance().info(message);
        showStatus(message);
    });

    connect(m_nameEdit, &QLineEdit::editingFinished, this, &MainWindow::configureOutput);
    connect(m_outputCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, &MainWindow::configureOutput);
    connect(m_widthSpin, &QSpinBox::editingFinished, this, &MainWindow::configureOutput);
    connect(m_heightSpin, &QSpinBox::editingFinished, this, &MainWindow::configureOutput);
    connect(m_fpsSpin, &QDoubleSpinBox::editingFinished, this, &MainWindow::configureOutput);
    connect(m_audioCheck, &QCheckBox::toggled, this, [this](bool enabled) {
        m_localAudioOutput.setEnabled(enabled);
        m_localAudioOutput.setMuted(m_muteCheck->isChecked() || !enabled);
        if (m_mpvWidget) {
            m_mpvWidget->setAudioEnabled(enabled);
        }
        m_playbackController.setAudioEnabled(enabled);
        configureOutput();
    });
}

bool MainWindow::loadCurrentUrl(bool shouldStartPlayback)
{
    updateOptionsFromUi();

    if (m_options.url.isEmpty()) {
        showWarning(QStringLiteral("URL is empty."));
        return false;
    }

    m_isPlaying = false;
    m_hasLoadedUrl = false;
    m_loadedUrl.clear();
    m_playbackController.stop();
    if (m_mpvWidget) {
        m_mpvWidget->stop();
    }
    m_localAudioOutput.stop();
    hideHoverPreview();
    m_timelineThumbnailer.cancel();
    m_hoverThumbnailCache.clear();
    m_hoverThumbnailCacheSeconds.clear();
    m_hoverPrefetchQueue.clear();
    m_pendingHoverPrefetchKey.clear();
    m_timelineThumbnailWarmupStarted = false;
    m_timelineThumbnailIntervalSeconds = thumbnailCacheBucketSeconds();
    m_hoverPreviewHasImage = false;
    m_durationSeconds = 0.0;
    if (m_videoWidget) {
        m_videoWidget->clearFrame();
    }
    m_lastPreviewFramePtsUsec = -1;
    handlePlaybackPositionChanged(0.0);

    applyPlaybackOptions();
    if (usingMpvPreview()) {
        if (!m_mpvWidget || !m_mpvWidget->load(m_options.url, shouldStartPlayback)) {
            return false;
        }
    } else if (!m_playbackController.load(m_options.url, currentPlaybackOptions())) {
        return false;
    }

    m_hasLoadedUrl = true;
    m_loadedUrl = m_options.url;
    startTimelineThumbnailWarmup();
    configureOutput();
    statusBar()->showMessage(QStringLiteral("Loaded: %1").arg(m_options.url), 5000);

    if (shouldStartPlayback && !usingMpvPreview()) {
        startPlayback(0.0);
    } else if (shouldStartPlayback) {
        m_isPlaying = true;
    }

    return true;
}

void MainWindow::applyPlaybackOptions()
{
    m_localAudioOutput.setEnabled(m_audioCheck->isChecked());
    m_localAudioOutput.setVolume(m_volumeSlider->value());
    m_localAudioOutput.setMuted(m_muteCheck->isChecked() || !m_audioCheck->isChecked());
    if (m_mpvWidget) {
        m_mpvWidget->setVolume(m_volumeSlider->value());
        m_mpvWidget->setMuted(m_muteCheck->isChecked());
        m_mpvWidget->setAudioEnabled(m_audioCheck->isChecked());
        m_mpvWidget->setLooping(m_loopCheck->isChecked());
    }
    m_playbackController.setLoop(m_loopCheck->isChecked());
    m_playbackController.setAudioEnabled(m_audioCheck->isChecked());
    const FfmpegPlaybackOptions playbackOptions = currentPlaybackOptions();
    m_playbackController.setFormat(playbackOptions.width, playbackOptions.height, playbackOptions.fps);
}

void MainWindow::startPlayback(double startSeconds)
{
    if (!m_hasLoadedUrl) {
        return;
    }

    updateOptionsFromUi();
    if (m_options.url != m_loadedUrl) {
        loadCurrentUrl(true);
        return;
    }

    configureOutput();
    applyPlaybackOptions();
    if (usingMpvPreview()) {
        if (m_mpvWidget) {
            if (!m_mpvWidget->isLoaded() || m_mpvWidget->loadedUrl() != m_options.url) {
                if (!m_mpvWidget->load(m_options.url, true)) {
                    m_isPlaying = false;
                    return;
                }
            }
            if (startSeconds >= 0.0) {
                m_mpvWidget->seek(startSeconds);
            }
            m_mpvWidget->play();
        }
        m_isPlaying = true;
        return;
    }
    if (!m_playbackController.isLoaded() || m_playbackController.url() != m_options.url) {
        if (!m_playbackController.load(m_options.url, currentPlaybackOptions())) {
            m_isPlaying = false;
            return;
        }
    }
    m_isPlaying = m_playbackController.play(startSeconds);
}

void MainWindow::handlePlaybackVideoFrame(const VideoFrame& frame)
{
    if (m_videoWidget && shouldDisplayPreviewFrame(frame)) {
        m_videoWidget->setFrame(frame);
    }
    m_outputManager.submitVideoFrame(frame);
}

void MainWindow::handlePlaybackAudioFrame(const AudioFrame& frame)
{
    if (!m_audioCheck || !m_audioCheck->isChecked()) {
        return;
    }

    m_localAudioOutput.submitAudioFrame(frame);
    const AudioFrame outputFrame = LocalAudioOutput::scaledFrame(
        frame,
        m_volumeSlider ? m_volumeSlider->value() : 100,
        (m_muteCheck && m_muteCheck->isChecked()) || !m_audioCheck->isChecked());
    m_outputManager.submitAudioFrame(outputFrame);
}

void MainWindow::handlePlaybackPositionChanged(double seconds)
{
    if (m_positionSlider && !m_userSeeking) {
        const QSignalBlocker blocker(m_positionSlider);
        m_positionSlider->setValue(sliderValueFromSeconds(seconds));
    }
    updatePositionLabel(seconds);
}

void MainWindow::handlePlaybackDurationChanged(double seconds)
{
    m_durationSeconds = seconds;
    if (seconds <= 0.0) {
        hideHoverPreview();
    }
    if (m_positionSlider) {
        const QSignalBlocker blocker(m_positionSlider);
        m_positionSlider->setRange(0, seconds > 0.0 ? sliderValueFromSeconds(seconds) : 0);
        m_positionSlider->setEnabled(seconds > 0.0);
    }
    updatePositionLabel(usingMpvPreview()
            ? (m_mpvWidget ? m_mpvWidget->playbackPositionSeconds() : 0.0)
            : m_playbackController.currentPositionSeconds());
    startTimelineThumbnailWarmup();
}

void MainWindow::seekToSliderPosition()
{
    if (!m_positionSlider || !m_positionSlider->isEnabled()) {
        return;
    }

    const bool wasPlaying = usingMpvPreview() ? m_isPlaying : m_playbackController.isPlaying();
    m_localAudioOutput.stop();
    if (usingMpvPreview()) {
        if (m_mpvWidget) {
            m_mpvWidget->seek(secondsFromSliderValue(m_positionSlider->value()));
        }
        m_isPlaying = wasPlaying || m_isPlaying;
        return;
    }
    const bool seekResult = m_playbackController.seek(secondsFromSliderValue(m_positionSlider->value()));
    if (wasPlaying) {
        m_isPlaying = seekResult;
    }
}

void MainWindow::updatePositionLabel(double positionSeconds)
{
    if (!m_positionLabel) {
        return;
    }

    const QString durationText = m_durationSeconds > 0.0 ? formatPlaybackTime(m_durationSeconds) : QStringLiteral("--:--");
    m_positionLabel->setText(QStringLiteral("%1 / %2").arg(formatPlaybackTime(positionSeconds), durationText));
}

void MainWindow::handlePlaybackFinished()
{
    if (m_loopCheck && m_loopCheck->isChecked()) {
        return;
    }

    if (m_queueList && m_queueList->count() > 0) {
        showStatus(QStringLiteral("Playback finished. Loading next queued URL."));
        playNextQueuedUrl();
        return;
    }

    m_isPlaying = false;
    showStatus(QStringLiteral("Playback finished."));
}

bool MainWindow::loadQueuedUrl(const QString& url, bool shouldStartPlayback)
{
    const QString trimmedUrl = url.trimmed();
    if (trimmedUrl.isEmpty()) {
        showStatus(QStringLiteral("Queued URL is empty."));
        return false;
    }

    if (m_urlEdit) {
        m_urlEdit->setText(trimmedUrl);
    }
    const bool loaded = loadCurrentUrl(shouldStartPlayback);
    if (!loaded) {
        showStatus(QStringLiteral("Queued URL could not be loaded."));
    }
    return loaded;
}

void MainWindow::updateQueueControls()
{
    const bool hasQueueItems = m_queueList && m_queueList->count() > 0;
    const bool hasSelection = m_queueList && !m_queueList->selectedItems().isEmpty();
    if (m_playNextButton) {
        m_playNextButton->setEnabled(hasQueueItems);
    }
    if (m_removeQueueButton) {
        m_removeQueueButton->setEnabled(hasSelection);
    }
    if (m_clearQueueButton) {
        m_clearQueueButton->setEnabled(hasQueueItems);
    }
}

void MainWindow::handlePositionHover(int sliderValue, const QPoint& globalPosition)
{
    if (!m_hasLoadedUrl || m_loadedUrl.isEmpty() || m_durationSeconds <= 0.0 || !m_positionSlider || !m_positionSlider->isEnabled()) {
        hideHoverPreview();
        return;
    }

    const double seconds = secondsFromSliderValue(sliderValue);
    m_hoverThumbnailSeconds = std::clamp(seconds, 0.0, m_durationSeconds);
    m_hoverPreviewGlobalPosition = globalPosition;
    ensureHoverPreviewPopup();

    m_hoverPreviewTimeLabel->setText(formatPlaybackTime(m_hoverThumbnailSeconds));
    const QString requestedKey = hoverThumbnailCacheKey(m_hoverThumbnailSeconds);
    const bool exactCacheHit = showCachedHoverThumbnail(m_hoverThumbnailSeconds, false);
    const bool displayedCachedThumbnail = exactCacheHit || showCachedHoverThumbnail(m_hoverThumbnailSeconds, true);
    if (!displayedCachedThumbnail && !m_hoverPreviewHasImage) {
        m_hoverPreviewImage->clear();
        m_hoverPreviewImage->setText(QStringLiteral("Loading..."));
    }
    moveHoverPreviewPopup(globalPosition);
    m_hoverPreviewPopup->show();
    if (!exactCacheHit && requestedKey != m_pendingHoverThumbnailKey) {
        m_hoverPreviewTimer->start();
    }
}

void MainWindow::requestHoverThumbnail()
{
    if (!m_hasLoadedUrl || m_loadedUrl.isEmpty() || m_hoverThumbnailSeconds < 0.0) {
        return;
    }

    if (showCachedHoverThumbnail(m_hoverThumbnailSeconds, false)) {
        m_pendingHoverThumbnailKey.clear();
        return;
    }

    const QString requestedKey = hoverThumbnailCacheKey(m_hoverThumbnailSeconds);
    if (requestedKey == m_pendingHoverThumbnailKey) {
        return;
    }

    m_pendingHoverThumbnailKey = requestedKey;
    m_thumbnailer.requestThumbnail(m_loadedUrl, m_hoverThumbnailSeconds, QSize(240, 135));
}

void MainWindow::handleHoverThumbnailReady(const QString& url, double seconds, const QImage& image)
{
    if (url != m_loadedUrl) {
        return;
    }

    const QString readyKey = hoverThumbnailCacheKey(seconds);
    if (readyKey == m_pendingHoverThumbnailKey) {
        m_pendingHoverThumbnailKey.clear();
    }

    insertHoverThumbnail(seconds, image);
    queueHoverThumbnailPrefetch(seconds);
    if (!m_hoverPreviewPopup || !m_hoverPreviewPopup->isVisible() || readyKey != hoverThumbnailCacheKey(m_hoverThumbnailSeconds)) {
        return;
    }

    displayHoverThumbnail(image, m_hoverThumbnailSeconds);
}

void MainWindow::handleHoverThumbnailUnavailable(const QString& message)
{
    Logger::instance().warning(message);
    m_pendingHoverThumbnailKey.clear();
    if (!m_hoverPreviewPopup || !m_hoverPreviewPopup->isVisible()) {
        return;
    }

    if (showCachedHoverThumbnail(m_hoverThumbnailSeconds, true)) {
        return;
    }

    if (message.contains(QStringLiteral("timed out"), Qt::CaseInsensitive)) {
        m_hoverPreviewImage->clear();
        m_hoverPreviewImage->setText(QStringLiteral("Loading..."));
        m_hoverPreviewHasImage = false;
        if (m_hoverPreviewTimer) {
            m_hoverPreviewTimer->start();
        }
        return;
    }

    m_hoverPreviewImage->clear();
    m_hoverPreviewImage->setText(QStringLiteral("Preview unavailable"));
    m_hoverPreviewHasImage = false;
}

void MainWindow::startTimelineThumbnailWarmup()
{
    if (m_timelineThumbnailWarmupStarted || !m_hasLoadedUrl || m_loadedUrl.isEmpty() || m_durationSeconds <= 0.0) {
        return;
    }

    constexpr int maximumWarmupFrames = 96;
    constexpr double targetIntervalSeconds = 2.0;
    const int durationLimitedFrames = static_cast<int>(std::floor(m_durationSeconds / targetIntervalSeconds)) + 1;
    const int frameCount = std::clamp(durationLimitedFrames, 1, maximumWarmupFrames);
    if (frameCount <= 0) {
        return;
    }

    m_timelineThumbnailWarmupStarted = true;
    m_timelineThumbnailIntervalSeconds = targetIntervalSeconds;
    m_timelineThumbnailer.requestThumbnailSeries(
        m_loadedUrl,
        m_durationSeconds,
        m_timelineThumbnailIntervalSeconds,
        frameCount,
        QSize(160, 90));
    Logger::instance().info(QStringLiteral("Started timeline thumbnail warmup: %1 frames").arg(frameCount));
}

void MainWindow::handleTimelineThumbnailReady(const QString& url, double seconds, const QImage& image)
{
    if (url != m_loadedUrl) {
        return;
    }

    insertHoverThumbnail(seconds, image);
    if (m_hoverPreviewPopup && m_hoverPreviewPopup->isVisible()
        && hoverThumbnailCacheKey(seconds) == hoverThumbnailCacheKey(m_hoverThumbnailSeconds)) {
        displayHoverThumbnail(image, m_hoverThumbnailSeconds);
    }
}

void MainWindow::handleTimelineThumbnailFinished(const QString& url, int frameCount)
{
    if (url != m_loadedUrl) {
        return;
    }
    Logger::instance().info(QStringLiteral("Finished timeline thumbnail warmup: %1 frames").arg(frameCount));
}

void MainWindow::handleTimelineThumbnailUnavailable(const QString& message)
{
    Logger::instance().warning(message);
}

void MainWindow::queueHoverThumbnailPrefetch(double seconds)
{
    if (!m_hasLoadedUrl || m_loadedUrl.isEmpty() || m_durationSeconds <= 0.0) {
        return;
    }

    constexpr double bucketSeconds = 2.0;
    const QList<double> candidates = {
        std::clamp(seconds + bucketSeconds, 0.0, m_durationSeconds),
        std::clamp(seconds - bucketSeconds, 0.0, m_durationSeconds),
    };

    for (double candidate : candidates) {
        const QString key = hoverThumbnailCacheKey(candidate);
        if (m_hoverThumbnailCache.contains(key) || key == m_pendingHoverThumbnailKey || key == m_pendingHoverPrefetchKey) {
            continue;
        }

        bool alreadyQueued = false;
        for (double queuedSeconds : std::as_const(m_hoverPrefetchQueue)) {
            if (hoverThumbnailCacheKey(queuedSeconds) == key) {
                alreadyQueued = true;
                break;
            }
        }
        if (!alreadyQueued) {
            m_hoverPrefetchQueue.append(candidate);
        }
    }

    while (m_hoverPrefetchQueue.size() > 4) {
        m_hoverPrefetchQueue.removeLast();
    }
    requestNextHoverThumbnailPrefetch();
}

void MainWindow::requestNextHoverThumbnailPrefetch()
{
    if (!m_pendingHoverPrefetchKey.isEmpty() || !m_hasLoadedUrl || m_loadedUrl.isEmpty()) {
        return;
    }

    while (!m_hoverPrefetchQueue.isEmpty()) {
        const double seconds = m_hoverPrefetchQueue.takeFirst();
        const QString key = hoverThumbnailCacheKey(seconds);
        if (m_hoverThumbnailCache.contains(key) || key == m_pendingHoverThumbnailKey) {
            continue;
        }

        m_pendingHoverPrefetchKey = key;
        m_hoverPrefetchThumbnailer.requestThumbnail(m_loadedUrl, seconds, QSize(240, 135));
        return;
    }
}

void MainWindow::handlePrefetchThumbnailReady(const QString& url, double seconds, const QImage& image)
{
    if (url != m_loadedUrl) {
        return;
    }

    const QString key = hoverThumbnailCacheKey(seconds);
    if (key == m_pendingHoverPrefetchKey) {
        m_pendingHoverPrefetchKey.clear();
    }

    insertHoverThumbnail(seconds, image);

    if (m_hoverPreviewPopup && m_hoverPreviewPopup->isVisible() && key == hoverThumbnailCacheKey(m_hoverThumbnailSeconds)) {
        displayHoverThumbnail(image, m_hoverThumbnailSeconds);
    }

    requestNextHoverThumbnailPrefetch();
}

void MainWindow::handlePrefetchThumbnailUnavailable(const QString& message)
{
    Q_UNUSED(message)
    m_pendingHoverPrefetchKey.clear();
    requestNextHoverThumbnailPrefetch();
}

void MainWindow::hideHoverPreview()
{
    if (m_hoverPreviewTimer) {
        m_hoverPreviewTimer->stop();
    }
    m_thumbnailer.cancel();
    m_hoverPrefetchThumbnailer.cancel();
    m_pendingHoverThumbnailKey.clear();
    m_pendingHoverPrefetchKey.clear();
    m_hoverPrefetchQueue.clear();
    m_hoverThumbnailSeconds = -1.0;
    if (m_hoverPreviewPopup) {
        m_hoverPreviewPopup->hide();
    }
}

void MainWindow::ensureHoverPreviewPopup()
{
    if (m_hoverPreviewPopup) {
        return;
    }

    m_hoverPreviewPopup = new QFrame(this, Qt::ToolTip | Qt::FramelessWindowHint);
    m_hoverPreviewPopup->setAttribute(Qt::WA_ShowWithoutActivating);
    m_hoverPreviewPopup->setFrameShape(QFrame::StyledPanel);
    m_hoverPreviewPopup->setStyleSheet(QStringLiteral(
        "QFrame { background: #111111; border: 1px solid #565656; border-radius: 4px; }"
        "QLabel { color: #f5f5f5; border: 0; }"));

    auto* layout = new QVBoxLayout(m_hoverPreviewPopup);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(4);

    m_hoverPreviewImage = new QLabel(m_hoverPreviewPopup);
    m_hoverPreviewImage->setFixedSize(240, 135);
    m_hoverPreviewImage->setAlignment(Qt::AlignCenter);
    m_hoverPreviewImage->setStyleSheet(QStringLiteral("background: #050505;"));
    m_hoverPreviewImage->setScaledContents(false);
    m_hoverPreviewTimeLabel = new QLabel(m_hoverPreviewPopup);
    m_hoverPreviewTimeLabel->setAlignment(Qt::AlignCenter);

    layout->addWidget(m_hoverPreviewImage);
    layout->addWidget(m_hoverPreviewTimeLabel);
}

void MainWindow::moveHoverPreviewPopup(const QPoint& globalPosition)
{
    if (!m_hoverPreviewPopup) {
        return;
    }

    m_hoverPreviewPopup->adjustSize();
    const QSize popupSize = m_hoverPreviewPopup->sizeHint();
    QPoint topLeft(globalPosition.x() - popupSize.width() / 2, globalPosition.y() - popupSize.height() - 14);

    QScreen* screen = QGuiApplication::screenAt(globalPosition);
    if (!screen) {
        screen = QGuiApplication::primaryScreen();
    }
    if (screen) {
        const QRect available = screen->availableGeometry();
        const int maximumX = std::max(available.left(), available.right() - popupSize.width());
        const int maximumY = std::max(available.top(), available.bottom() - popupSize.height());
        topLeft.setX(std::clamp(topLeft.x(), available.left(), maximumX));
        topLeft.setY(std::clamp(topLeft.y(), available.top(), maximumY));
    }

    m_hoverPreviewPopup->move(topLeft);
}

bool MainWindow::showCachedHoverThumbnail(double seconds, bool allowNearest)
{
    const QString exactKey = hoverThumbnailCacheKey(seconds);
    const auto exactIterator = m_hoverThumbnailCache.constFind(exactKey);
    if (exactIterator != m_hoverThumbnailCache.constEnd()) {
        displayHoverThumbnail(exactIterator.value(), seconds);
        return true;
    }

    if (!allowNearest || m_hoverThumbnailCache.isEmpty()) {
        return false;
    }

    const double toleranceSeconds = std::min(20.0, std::max(2.5, m_timelineThumbnailIntervalSeconds * 0.75));
    QString nearestKey;
    double nearestDistance = toleranceSeconds;
    for (auto iterator = m_hoverThumbnailCacheSeconds.constBegin(); iterator != m_hoverThumbnailCacheSeconds.constEnd(); ++iterator) {
        const double distance = std::abs(iterator.value() - seconds);
        if (distance <= nearestDistance && m_hoverThumbnailCache.contains(iterator.key())) {
            nearestDistance = distance;
            nearestKey = iterator.key();
        }
    }

    if (nearestKey.isEmpty()) {
        return false;
    }

    displayHoverThumbnail(m_hoverThumbnailCache.value(nearestKey), seconds);
    return true;
}

void MainWindow::insertHoverThumbnail(double seconds, const QImage& image)
{
    if (image.isNull()) {
        return;
    }

    const QString key = hoverThumbnailCacheKey(seconds);
    m_hoverThumbnailCache.insert(key, image);
    m_hoverThumbnailCacheSeconds.insert(key, std::clamp(seconds, 0.0, std::max(0.0, m_durationSeconds)));
    trimHoverThumbnailCache();
}

void MainWindow::trimHoverThumbnailCache()
{
    constexpr int maximumCachedThumbnails = 128;
    while (m_hoverThumbnailCache.size() > maximumCachedThumbnails) {
        const auto iterator = m_hoverThumbnailCache.begin();
        m_hoverThumbnailCacheSeconds.remove(iterator.key());
        m_hoverThumbnailCache.erase(iterator);
    }
}

void MainWindow::displayHoverThumbnail(const QImage& image, double seconds)
{
    if (!m_hoverPreviewImage || image.isNull()) {
        return;
    }

    const QPixmap pixmap = QPixmap::fromImage(image).scaled(
        m_hoverPreviewImage->size(),
        Qt::KeepAspectRatio,
        Qt::SmoothTransformation);
    m_hoverPreviewImage->setText(QString());
    m_hoverPreviewImage->setPixmap(pixmap);
    m_hoverPreviewTimeLabel->setText(formatPlaybackTime(seconds));
    m_hoverPreviewHasImage = true;
    moveHoverPreviewPopup(m_hoverPreviewGlobalPosition);
}

QString MainWindow::hoverThumbnailCacheKey(double seconds) const
{
    return QStringLiteral("%1\n%2").arg(m_loadedUrl).arg(thumbnailCacheBucket(seconds));
}

} // namespace framebridge
