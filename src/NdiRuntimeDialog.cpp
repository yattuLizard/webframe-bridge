#include "framebridge/NdiRuntimeDialog.h"

#include "framebridge/NdiRuntimeLocator.h"

#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QUrl>
#include <QVBoxLayout>

namespace framebridge {

NdiRuntimeDialog::NdiRuntimeDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("NDI Runtime"));
    resize(760, 380);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(10);

    auto* summaryLabel = new QLabel(
        QStringLiteral("NDI出力に使うNDI runtimeを確認します。\n"
                       "見つかったruntimeのうち、バージョンが最も新しいものを使います。"
                       "更新するときは、NDI公式のNDI Runtimeインストーラーを入手してインストールしてください。"
                       "インストール時にNDIのライセンスへの同意が必要です。"),
        this);
    summaryLabel->setWordWrap(true);
    layout->addWidget(summaryLabel);

    m_table = new QTableWidget(0, 3, this);
    m_table->setHorizontalHeaderLabels({ QStringLiteral("Version"), QStringLiteral("Source"), QStringLiteral("Path") });
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_table->verticalHeader()->setVisible(false);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    layout->addWidget(m_table, 1);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(m_statusLabel);

    auto* noteLabel = new QLabel(
        QStringLiteral("NDI Runtimeをインストールまたは更新したあとは、WebFrameBridgeを再起動してください。"
                       "NDI&reg; is a registered trademark of Vizrt NDI AB."),
        this);
    noteLabel->setWordWrap(true);
    noteLabel->setTextFormat(Qt::RichText);
    layout->addWidget(noteLabel);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    QPushButton* downloadButton = buttons->addButton(QStringLiteral("Download NDI Runtime..."), QDialogButtonBox::ActionRole);
    QPushButton* refreshButton = buttons->addButton(QStringLiteral("Refresh"), QDialogButtonBox::ActionRole);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(downloadButton, &QPushButton::clicked, this, []() {
        QDesktopServices::openUrl(QUrl(ndiRuntimeDownloadUrl()));
    });
    connect(refreshButton, &QPushButton::clicked, this, &NdiRuntimeDialog::refresh);
    layout->addWidget(buttons);

    refresh();
}

void NdiRuntimeDialog::refresh()
{
    const QList<NdiRuntimeCandidate> runtimes = findNdiRuntimes();
    const QStringList loadOrder = ndiRuntimeLoadOrder(runtimes);
    const QString selectedPath = runtimes.isEmpty() ? QString() : loadOrder.value(0);

    m_table->setRowCount(0);
    for (const NdiRuntimeCandidate& runtime : runtimes) {
        const int row = m_table->rowCount();
        m_table->insertRow(row);
        const bool selected = runtime.path.compare(selectedPath, Qt::CaseInsensitive) == 0;
        const QString version = runtime.version.isEmpty() ? QStringLiteral("unknown") : runtime.version;
        auto* versionItem = new QTableWidgetItem(selected ? QStringLiteral("%1 (used)").arg(version) : version);
        auto* sourceItem = new QTableWidgetItem(runtime.source);
        auto* pathItem = new QTableWidgetItem(runtime.path);
        if (selected) {
            QFont font = versionItem->font();
            font.setBold(true);
            versionItem->setFont(font);
            sourceItem->setFont(font);
            pathItem->setFont(font);
        }
        m_table->setItem(row, 0, versionItem);
        m_table->setItem(row, 1, sourceItem);
        m_table->setItem(row, 2, pathItem);
    }

    if (runtimes.isEmpty()) {
        m_statusLabel->setText(
            QStringLiteral("NDI runtime was not found. Use \"Download NDI Runtime...\" to install the NDI Runtime, or use the NDI-enabled package."));
        return;
    }

    const NdiRuntimeCandidate* selected = nullptr;
    for (const NdiRuntimeCandidate& runtime : runtimes) {
        if (runtime.path.compare(selectedPath, Qt::CaseInsensitive) == 0) {
            selected = &runtime;
        }
    }
    if (selected) {
        m_statusLabel->setText(QStringLiteral("NDI output uses %1 (%2).")
                                   .arg(selected->version.isEmpty() ? QStringLiteral("an NDI runtime of unknown version") : QStringLiteral("NDI runtime %1").arg(selected->version),
                                        selected->source));
    }
}

} // namespace framebridge
