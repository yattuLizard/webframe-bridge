#include "framebridge/LicenseDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QLabel>
#include <QTabWidget>
#include <QTextBrowser>
#include <QVBoxLayout>

#include <algorithm>
#include <array>

static void initializeFramebridgeLicenseResources()
{
    Q_INIT_RESOURCE(framebridge_resources);
}

namespace framebridge {

namespace {

struct LicenseDocument {
    const char* title;
    const char* fileName;
};

constexpr std::array<LicenseDocument, 11> kLicenseDocuments = {{
    {"Apache License 2.0", "Apache-2.0.txt"},
    {"GNU Lesser General Public License 3.0", "LGPL-3.0.txt"},
    {"GNU General Public License 3.0", "GPL-3.0.txt"},
    {"GNU Lesser General Public License 2.1", "LGPL-2.1.txt"},
    {"GNU General Public License 2.0", "GPL-2.0.txt"},
    {"GCC Runtime Library Exception 3.1", "GCC-Runtime-Library-Exception-3.1.txt"},
    {"MinGW-w64 runtime notice", "MinGW-w64-runtime.txt"},
    {"Spout2 BSD 2-Clause", "Spout2-BSD-2-Clause.txt"},
    {"Syphon BSD 3-Clause", "Syphon-BSD-3-Clause.txt"},
    {"Unlicense", "Unlicense.txt"},
    {"NDI runtime notice", "NDI-Runtime-Notice.txt"},
}};

QTextBrowser* createLicenseBrowser(QWidget* parent)
{
    auto* browser = new QTextBrowser(parent);
    browser->setOpenExternalLinks(true);
    browser->setLineWrapMode(QTextEdit::WidgetWidth);

    QFont font = browser->font();
    font.setPointSize(std::max(9, font.pointSize()));
    browser->setFont(font);
    return browser;
}

} // namespace

LicenseDialog::LicenseDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Licenses"));
    resize(900, 680);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(10);

    auto* summaryLabel = new QLabel(
        QStringLiteral("WebFrameBridge public packageに含めるライセンス通知、source offer、ライセンス本文です。"),
        this);
    summaryLabel->setWordWrap(true);
    layout->addWidget(summaryLabel);

    auto* tabs = new QTabWidget(this);

    QTextBrowser* appLicenseBrowser = createLicenseBrowser(tabs);
    appLicenseBrowser->setPlainText(applicationLicenseText());
    tabs->addTab(appLicenseBrowser, QStringLiteral("WebFrameBridge"));

    QTextBrowser* thirdPartyBrowser = createLicenseBrowser(tabs);
    thirdPartyBrowser->setMarkdown(thirdPartyNoticesText());
    tabs->addTab(thirdPartyBrowser, QStringLiteral("Third-party notices"));

    QTextBrowser* sourceOfferBrowser = createLicenseBrowser(tabs);
    sourceOfferBrowser->setMarkdown(sourceOfferText());
    tabs->addTab(sourceOfferBrowser, QStringLiteral("Source offer"));

    auto* licenseTextsPage = new QWidget(tabs);
    auto* licenseTextsLayout = new QVBoxLayout(licenseTextsPage);
    licenseTextsLayout->setContentsMargins(0, 0, 0, 0);
    licenseTextsLayout->setSpacing(8);

    auto* licenseSelector = new QComboBox(licenseTextsPage);
    for (const LicenseDocument& document : kLicenseDocuments) {
        licenseSelector->addItem(QString::fromUtf8(document.title), QString::fromUtf8(document.fileName));
    }
    licenseTextsLayout->addWidget(licenseSelector);

    QTextBrowser* licenseTextBrowser = createLicenseBrowser(licenseTextsPage);
    licenseTextsLayout->addWidget(licenseTextBrowser, 1);

    const auto updateLicenseText = [licenseSelector, licenseTextBrowser]() {
        licenseTextBrowser->setPlainText(LicenseDialog::bundledLicenseText(licenseSelector->currentData().toString()));
    };
    connect(licenseSelector, qOverload<int>(&QComboBox::currentIndexChanged), this, [updateLicenseText](int) {
        updateLicenseText();
    });
    updateLicenseText();
    tabs->addTab(licenseTextsPage, QStringLiteral("License documents"));

    layout->addWidget(tabs, 1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

QString LicenseDialog::applicationLicenseText()
{
    return readTextResource(QStringLiteral(":/framebridge/licenses/LICENSE"));
}

QString LicenseDialog::thirdPartyNoticesText()
{
    return readTextResource(QStringLiteral(":/framebridge/licenses/THIRD_PARTY_NOTICES.md"));
}

QString LicenseDialog::sourceOfferText()
{
    return readTextResource(QStringLiteral(":/framebridge/licenses/SOURCE_OFFER.md"));
}

QString LicenseDialog::bundledLicenseText(const QString& fileName)
{
    const QString sanitizedFileName = QFileInfo(fileName).fileName();
    return readTextResource(QStringLiteral(":/framebridge/licenses/%1").arg(sanitizedFileName));
}

QString LicenseDialog::readTextResource(const QString& path)
{
    initializeFramebridgeLicenseResources();

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QStringLiteral("License text could not be loaded from %1.").arg(path);
    }

    return QString::fromUtf8(file.readAll());
}

} // namespace framebridge
