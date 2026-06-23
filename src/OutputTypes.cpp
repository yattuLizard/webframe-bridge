#include "framebridge/OutputTypes.h"

#include <QRegularExpression>

namespace framebridge {

QString outputTypeToString(OutputType type)
{
    switch (type) {
    case OutputType::Preview:
        return QStringLiteral("preview");
    case OutputType::Ndi:
        return QStringLiteral("ndi");
    case OutputType::Spout:
        return QStringLiteral("spout");
    case OutputType::NdiAndSpout:
        return QStringLiteral("ndi-spout");
    }

    return QStringLiteral("preview");
}

QString outputTypeToDisplayName(OutputType type)
{
    switch (type) {
    case OutputType::Preview:
        return QStringLiteral("Preview");
    case OutputType::Ndi:
        return QStringLiteral("NDI");
    case OutputType::Spout:
        return QStringLiteral("Spout2");
    case OutputType::NdiAndSpout:
        return QStringLiteral("NDI + Spout2");
    }

    return QStringLiteral("Preview");
}

std::optional<OutputType> outputTypeFromString(const QString& value)
{
    const QString normalized = value.trimmed().toLower();
    if (normalized == QStringLiteral("preview")) {
        return OutputType::Preview;
    }
    if (normalized == QStringLiteral("ndi")) {
        return OutputType::Ndi;
    }
    if (normalized == QStringLiteral("spout") || normalized == QStringLiteral("spout2")) {
        return OutputType::Spout;
    }
    if (normalized == QStringLiteral("ndi-spout")
        || normalized == QStringLiteral("spout-ndi")
        || normalized == QStringLiteral("ndi+spout")
        || normalized == QStringLiteral("spout+ndi")
        || normalized == QStringLiteral("ndi_spout")
        || normalized == QStringLiteral("spout_ndi")
        || normalized == QStringLiteral("ndi,spout")
        || normalized == QStringLiteral("spout,ndi")
        || normalized == QStringLiteral("both")
        || normalized == QStringLiteral("all")) {
        return OutputType::NdiAndSpout;
    }

    return std::nullopt;
}

QString sanitizeSourceName(const QString& value)
{
    QString sanitized = value.trimmed();
    sanitized.replace(QRegularExpression(QStringLiteral(R"([\\/:*?"<>|])")), QStringLiteral("_"));
    sanitized.replace(QRegularExpression(QStringLiteral(R"(\s+)")), QStringLiteral(" "));
    if (sanitized.isEmpty()) {
        sanitized = QStringLiteral("WebFrameBridge");
    }
    return sanitized;
}

} // namespace framebridge
