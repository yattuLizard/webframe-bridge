#pragma once

#include <QDialog>

class QLabel;
class QTableWidget;

namespace framebridge {

class NdiRuntimeDialog : public QDialog {
    Q_OBJECT

public:
    explicit NdiRuntimeDialog(QWidget* parent = nullptr);

private:
    void refresh();

    QTableWidget* m_table = nullptr;
    QLabel* m_statusLabel = nullptr;
};

} // namespace framebridge
