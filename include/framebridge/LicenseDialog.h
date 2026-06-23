#pragma once

#include <QDialog>
#include <QString>

namespace framebridge {

class LicenseDialog final : public QDialog {
public:
    explicit LicenseDialog(QWidget* parent = nullptr);

    static QString applicationLicenseText();
    static QString thirdPartyNoticesText();
    static QString sourceOfferText();
    static QString bundledLicenseText(const QString& fileName);

private:
    static QString readTextResource(const QString& path);
};

} // namespace framebridge
