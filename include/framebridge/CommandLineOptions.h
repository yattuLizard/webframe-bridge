#pragma once

#include "framebridge/AppOptions.h"

#include <QString>
#include <QStringList>

#include <optional>

namespace framebridge {

struct CommandLineOverrides {
    std::optional<QString> url;
    std::optional<QString> sourceName;
    std::optional<OutputType> outputType;
    std::optional<int> width;
    std::optional<int> height;
    std::optional<double> fps;
    std::optional<bool> autoplay;
    std::optional<bool> loop;
    std::optional<bool> audioEnabled;

    void apply(AppOptions& options) const;
};

struct CommandLineParseResult {
    CommandLineOverrides overrides;
    bool helpRequested = false;
    bool versionRequested = false;
    QString helpText;
};

CommandLineParseResult parseCommandLine(const QStringList& arguments, QString* errorMessage = nullptr);

} // namespace framebridge
