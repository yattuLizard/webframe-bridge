#pragma once

#include "framebridge/AppOptions.h"

#include <QJsonObject>
#include <QString>

namespace framebridge {

class ConfigStore {
public:
    explicit ConfigStore(QString path = QString());

    QString path() const;
    AppOptions load(const AppOptions& fallback = defaultAppOptions(), QString* errorMessage = nullptr) const;
    bool save(const AppOptions& options, QString* errorMessage = nullptr) const;

    static QJsonObject toJson(const AppOptions& options);
    static AppOptions fromJson(const QJsonObject& object, const AppOptions& fallback = defaultAppOptions());

private:
    QString m_path;
};

} // namespace framebridge
