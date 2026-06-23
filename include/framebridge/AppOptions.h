#pragma once

#include "framebridge/OutputTypes.h"

#include <QString>

namespace framebridge {

struct AppOptions {
    QString url;
    QString sourceName = QStringLiteral("WebFrameBridge");
    OutputType outputType = OutputType::Preview;
    int width = 1920;
    int height = 1080;
    double fps = 30.0;
    bool autoplay = false;
    bool loop = false;
    bool audioEnabled = true;
};

AppOptions defaultAppOptions();
void normalizeAppOptions(AppOptions& options);

} // namespace framebridge
