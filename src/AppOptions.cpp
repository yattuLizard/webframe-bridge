#include "framebridge/AppOptions.h"

#include <algorithm>

namespace framebridge {

AppOptions defaultAppOptions()
{
    AppOptions options;
    normalizeAppOptions(options);
    return options;
}

void normalizeAppOptions(AppOptions& options)
{
    options.sourceName = sanitizeSourceName(options.sourceName);
    options.width = std::max(1, options.width);
    options.height = std::max(1, options.height);
    if (options.fps <= 0.0) {
        options.fps = 30.0;
    }
}

} // namespace framebridge
