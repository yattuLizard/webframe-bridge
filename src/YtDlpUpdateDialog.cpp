#include "framebridge/YtDlpUpdateDialog.h"

#include "framebridge/YtDlpUpdater.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QFormLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

namespace framebridge {

YtDlpUpdateDialog::YtDlpUpdateDialog(QWidget* parent)
    : QDialog(parent)
    , m_updater(new YtDlpUpdater(this))
{
    setWindowTitle(QStringLiteral("yt-dlp Update"));
    resize(640, 420);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(10);

    auto* summaryLabel = new QLabel(
        QStringLiteral("YouTube再生に使う yt-dlp のバージョンを確認し、最新版に更新します。\n"
                       "YouTube側の変更で再生できなくなった場合は、まず更新を試してください。"),
        this);
    summaryLabel->setWordWrap(true);
    layout->addWidget(summaryLabel);

    auto* form = new QFormLayout();
    m_pathLabel = new QLabel(this);
    m_pathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_pathLabel->setWordWrap(true);
    m_installedLabel = new QLabel(this);
    m_latestLabel = new QLabel(this);
    form->addRow(QStringLiteral("Path:"), m_pathLabel);
    form->addRow(QStringLiteral("Installed:"), m_installedLabel);
    form->addRow(QStringLiteral("Latest:"), m_latestLabel);
    layout->addLayout(form);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(m_statusLabel);

    m_outputView = new QPlainTextEdit(this);
    m_outputView->setReadOnly(true);
    m_outputView->setPlaceholderText(QStringLiteral("yt-dlp output"));
    layout->addWidget(m_outputView, 1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    m_checkButton = buttons->addButton(QStringLiteral("Check for Updates"), QDialogButtonBox::ActionRole);
    m_updateButton = buttons->addButton(QStringLiteral("Update yt-dlp"), QDialogButtonBox::ActionRole);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);

    connect(m_checkButton, &QPushButton::clicked, this, [this]() {
        m_statusLabel->setText(QStringLiteral("Checking..."));
        m_updater->checkForUpdates();
    });
    connect(m_updateButton, &QPushButton::clicked, this, [this]() {
        m_outputView->clear();
        m_statusLabel->setText(QStringLiteral("Updating yt-dlp..."));
        m_updater->update();
    });
    connect(m_updater, &YtDlpUpdater::stateChanged, this, [this]() {
        refreshButtons();
    });
    connect(m_updater, &YtDlpUpdater::outputReceived, this, &YtDlpUpdateDialog::appendOutput);
    connect(m_updater, &YtDlpUpdater::checkFinished, this, [this](bool, const QString& message) {
        m_statusLabel->setText(message);
        refreshLabels();
        refreshButtons();
    });
    connect(m_updater, &YtDlpUpdater::updateFinished, this, [this](bool, const QString& message) {
        m_statusLabel->setText(message);
        refreshLabels();
        refreshButtons();
    });

    refreshLabels();
    refreshButtons();
    QTimer::singleShot(0, this, [this]() {
        m_statusLabel->setText(QStringLiteral("Checking..."));
        m_updater->checkForUpdates();
    });
}

void YtDlpUpdateDialog::refreshLabels()
{
    const QString path = m_updater->executablePath();
    m_pathLabel->setText(path.isEmpty() ? QStringLiteral("(not found)") : QDir::toNativeSeparators(path));

    const QString installed = m_updater->installedVersion();
    m_installedLabel->setText(installed.isEmpty() ? QStringLiteral("-") : installed);

    const QString latest = m_updater->latestVersion();
    m_latestLabel->setText(latest.isEmpty() ? QStringLiteral("-") : latest);
}

void YtDlpUpdateDialog::refreshButtons()
{
    const bool busy = m_updater->isBusy();
    const QString path = m_updater->executablePath();
    m_checkButton->setEnabled(!busy);
    m_updateButton->setEnabled(!busy && !path.isEmpty() && YtDlpUpdater::isYtDlpExecutable(path));
    m_updateButton->setDefault(m_updater->updateAvailable());
}

void YtDlpUpdateDialog::appendOutput(const QString& text)
{
    m_outputView->moveCursor(QTextCursor::End);
    m_outputView->insertPlainText(text);
    m_outputView->moveCursor(QTextCursor::End);
}

} // namespace framebridge
