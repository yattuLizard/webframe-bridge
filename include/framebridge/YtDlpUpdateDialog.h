#pragma once

#include <QDialog>

class QLabel;
class QPlainTextEdit;
class QPushButton;

namespace framebridge {

class YtDlpUpdater;

class YtDlpUpdateDialog : public QDialog {
    Q_OBJECT

public:
    explicit YtDlpUpdateDialog(QWidget* parent = nullptr);

private:
    void refreshLabels();
    void refreshButtons();
    void appendOutput(const QString& text);

    YtDlpUpdater* m_updater = nullptr;
    QLabel* m_pathLabel = nullptr;
    QLabel* m_installedLabel = nullptr;
    QLabel* m_latestLabel = nullptr;
    QLabel* m_statusLabel = nullptr;
    QPlainTextEdit* m_outputView = nullptr;
    QPushButton* m_checkButton = nullptr;
    QPushButton* m_updateButton = nullptr;
};

} // namespace framebridge
