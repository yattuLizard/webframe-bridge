#include "framebridge/ConfigStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>

#include <utility>

namespace framebridge {

namespace {

QString defaultConfigPath()
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if (base.isEmpty()) {
        base = QDir::homePath() + QStringLiteral("/.config/WebFrameBridge");
    }
    return QDir(base).filePath(QStringLiteral("settings.json"));
}

} // namespace

ConfigStore::ConfigStore(QString path)
    : m_path(path.isEmpty() ? defaultConfigPath() : std::move(path))
{
}

QString ConfigStore::path() const
{
    return m_path;
}

AppOptions ConfigStore::load(const AppOptions& fallback, QString* errorMessage) const
{
    QFile file(m_path);
    if (!file.exists()) {
        return fallback;
    }

    if (!file.open(QIODevice::ReadOnly)) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Failed to read settings: %1").arg(file.errorString());
        }
        return fallback;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Invalid settings JSON: %1").arg(parseError.errorString());
        }
        return fallback;
    }

    return fromJson(document.object(), fallback);
}

bool ConfigStore::save(const AppOptions& options, QString* errorMessage) const
{
    QFileInfo info(m_path);
    QDir dir = info.dir();
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Failed to create settings directory: %1").arg(dir.absolutePath());
        }
        return false;
    }

    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Failed to write settings: %1").arg(file.errorString());
        }
        return false;
    }

    const QByteArray payload = QJsonDocument(toJson(options)).toJson(QJsonDocument::Indented);
    const qint64 bytesWritten = file.write(payload);
    if (bytesWritten != payload.size()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Failed to write settings completely: %1").arg(file.errorString());
        }
        file.cancelWriting();
        return false;
    }

    if (!file.commit()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Failed to commit settings: %1").arg(file.errorString());
        }
        return false;
    }

    return true;
}

QJsonObject ConfigStore::toJson(const AppOptions& options)
{
    QJsonObject object;
    object.insert(QStringLiteral("url"), options.url);
    object.insert(QStringLiteral("name"), options.sourceName);
    object.insert(QStringLiteral("output"), outputTypeToString(options.outputType));
    object.insert(QStringLiteral("width"), options.width);
    object.insert(QStringLiteral("height"), options.height);
    object.insert(QStringLiteral("fps"), options.fps);
    object.insert(QStringLiteral("autoplay"), options.autoplay);
    object.insert(QStringLiteral("loop"), options.loop);
    object.insert(QStringLiteral("audio"), options.audioEnabled);
    return object;
}

AppOptions ConfigStore::fromJson(const QJsonObject& object, const AppOptions& fallback)
{
    AppOptions options = fallback;

    if (object.value(QStringLiteral("url")).isString()) {
        options.url = object.value(QStringLiteral("url")).toString();
    }
    if (object.value(QStringLiteral("name")).isString()) {
        options.sourceName = object.value(QStringLiteral("name")).toString();
    }
    if (object.value(QStringLiteral("output")).isString()) {
        const auto parsed = outputTypeFromString(object.value(QStringLiteral("output")).toString());
        if (parsed.has_value()) {
            options.outputType = parsed.value();
        }
    }
    if (object.value(QStringLiteral("width")).isDouble()) {
        options.width = object.value(QStringLiteral("width")).toInt(options.width);
    }
    if (object.value(QStringLiteral("height")).isDouble()) {
        options.height = object.value(QStringLiteral("height")).toInt(options.height);
    }
    if (object.value(QStringLiteral("fps")).isDouble()) {
        options.fps = object.value(QStringLiteral("fps")).toDouble(options.fps);
    }
    if (object.value(QStringLiteral("autoplay")).isBool()) {
        options.autoplay = object.value(QStringLiteral("autoplay")).toBool(options.autoplay);
    }
    if (object.value(QStringLiteral("loop")).isBool()) {
        options.loop = object.value(QStringLiteral("loop")).toBool(options.loop);
    }
    if (object.value(QStringLiteral("audio")).isBool()) {
        options.audioEnabled = object.value(QStringLiteral("audio")).toBool(options.audioEnabled);
    }

    normalizeAppOptions(options);
    return options;
}

} // namespace framebridge
