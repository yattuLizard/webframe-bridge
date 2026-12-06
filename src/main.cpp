#include "framebridge/CommandLineOptions.h"
#include "framebridge/ConfigStore.h"
#include "framebridge/Logger.h"
#include "framebridge/MainWindow.h"

#include <QApplication>
#include <QCoreApplication>
#include <QStringList>
#include <QSurfaceFormat>
#include <QTextStream>

#include <cstdio>

namespace {

QStringList commandLineArguments(int argc, char* argv[])
{
    QStringList arguments;
    arguments.reserve(argc);
    for (int index = 0; index < argc; ++index) {
        arguments.append(QString::fromLocal8Bit(argv[index]));
    }
    return arguments;
}

bool containsAnyOption(const QStringList& arguments, const QStringList& options)
{
    for (int index = 1; index < arguments.size(); ++index) {
        const QString argument = arguments.at(index);
        for (const QString& option : options) {
            if (argument == option || argument.startsWith(option + QStringLiteral("="))) {
                return true;
            }
        }
    }
    return false;
}

} // namespace

int main(int argc, char* argv[])
{
    QCoreApplication::setApplicationName(QStringLiteral("WebFrameBridge"));
    QCoreApplication::setOrganizationName(QStringLiteral("WebFrameBridge"));
    QCoreApplication::setApplicationVersion(QStringLiteral(FRAMEBRIDGE_VERSION));

    const QStringList rawArguments = commandLineArguments(argc, argv);
    if (containsAnyOption(rawArguments, {QStringLiteral("--help"), QStringLiteral("-h"), QStringLiteral("-?")})) {
        QString ignoredError;
        const framebridge::CommandLineParseResult help =
            framebridge::parseCommandLine({rawArguments.value(0), QStringLiteral("--help")}, &ignoredError);
        QTextStream(stdout) << help.helpText;
        return 0;
    }

    if (containsAnyOption(rawArguments, {QStringLiteral("--version"), QStringLiteral("-v")})) {
        QTextStream(stdout) << QCoreApplication::applicationVersion() << Qt::endl;
        return 0;
    }

#if defined(Q_OS_MACOS)
    // macOS gives a legacy OpenGL 2.1 context unless a core profile is
    // requested. With 2.1, libmpv reports that the GLSL version is too old
    // and falls back to bilinear scaling.
    // This must be set before QApplication creates any OpenGL context.
    QSurfaceFormat surfaceFormat = QSurfaceFormat::defaultFormat();
    surfaceFormat.setRenderableType(QSurfaceFormat::OpenGL);
    surfaceFormat.setVersion(3, 2);
    surfaceFormat.setProfile(QSurfaceFormat::CoreProfile);
    QSurfaceFormat::setDefaultFormat(surfaceFormat);
#endif

    QApplication application(argc, argv);
    QApplication::setApplicationName(QStringLiteral("WebFrameBridge"));
    QApplication::setOrganizationName(QStringLiteral("WebFrameBridge"));
    QApplication::setApplicationVersion(QStringLiteral(FRAMEBRIDGE_VERSION));

    QString errorMessage;
    const framebridge::CommandLineParseResult commandLine =
        framebridge::parseCommandLine(QCoreApplication::arguments(), &errorMessage);
    if (!errorMessage.isEmpty()) {
        QTextStream(stderr) << errorMessage << Qt::endl;
        return 2;
    }

    if (commandLine.helpRequested) {
        QTextStream(stdout) << commandLine.helpText;
        return 0;
    }

    if (commandLine.versionRequested) {
        QTextStream(stdout) << QCoreApplication::applicationVersion() << Qt::endl;
        return 0;
    }

    framebridge::Logger::instance().initialize();

    framebridge::ConfigStore configStore;
    QString configError;
    framebridge::AppOptions options = configStore.load(framebridge::defaultAppOptions(), &configError);
    const bool autoSaveEnabled = configError.isEmpty();
    if (!configError.isEmpty()) {
        framebridge::Logger::instance().warning(configError);
    }
    commandLine.overrides.apply(options);

    framebridge::MainWindow window(options, autoSaveEnabled);
    window.show();

    return QApplication::exec();
}
