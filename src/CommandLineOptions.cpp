#include "framebridge/CommandLineOptions.h"

#include <QCommandLineOption>
#include <QCommandLineParser>

namespace framebridge {

namespace {

std::optional<bool> parseOnOff(const QString& value, QString* errorMessage, const QString& optionName)
{
    const QString normalized = value.trimmed().toLower();
    if (normalized == QStringLiteral("on") || normalized == QStringLiteral("true") || normalized == QStringLiteral("1")) {
        return true;
    }
    if (normalized == QStringLiteral("off") || normalized == QStringLiteral("false") || normalized == QStringLiteral("0")) {
        return false;
    }

    if (errorMessage) {
        *errorMessage = QStringLiteral("--%1 must be on or off.").arg(optionName);
    }
    return std::nullopt;
}

template <typename T>
std::optional<T> parseNumber(const QString& value, bool* ok);

template <>
std::optional<int> parseNumber<int>(const QString& value, bool* ok)
{
    const int parsed = value.toInt(ok);
    return *ok ? std::optional<int>(parsed) : std::nullopt;
}

template <>
std::optional<double> parseNumber<double>(const QString& value, bool* ok)
{
    const double parsed = value.toDouble(ok);
    return *ok ? std::optional<double>(parsed) : std::nullopt;
}

} // namespace

void CommandLineOverrides::apply(AppOptions& options) const
{
    if (url.has_value()) {
        options.url = url.value();
    }
    if (sourceName.has_value()) {
        options.sourceName = sourceName.value();
    }
    if (outputType.has_value()) {
        options.outputType = outputType.value();
    }
    if (width.has_value()) {
        options.width = width.value();
    }
    if (height.has_value()) {
        options.height = height.value();
    }
    if (fps.has_value()) {
        options.fps = fps.value();
    }
    if (autoplay.has_value()) {
        options.autoplay = autoplay.value();
    }
    if (loop.has_value()) {
        options.loop = loop.value();
    }
    if (audioEnabled.has_value()) {
        options.audioEnabled = audioEnabled.value();
    }

    normalizeAppOptions(options);
}

CommandLineParseResult parseCommandLine(const QStringList& arguments, QString* errorMessage)
{
    CommandLineParseResult result;
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("WebFrameBridge URL video output player"));

    const QCommandLineOption helpOption = parser.addHelpOption();
    const QCommandLineOption versionOption = parser.addVersionOption();
    const QCommandLineOption urlOption(QStringList() << QStringLiteral("url"), QStringLiteral("URL to load at startup."), QStringLiteral("url"));
    const QCommandLineOption nameOption(QStringList() << QStringLiteral("name"), QStringLiteral("Output source name."), QStringLiteral("name"));
    const QCommandLineOption outputOption(QStringList() << QStringLiteral("output"), QStringLiteral("Output type: preview, ndi, spout, ndi-spout, syphon, or ndi-syphon."), QStringLiteral("type"));
    const QCommandLineOption widthOption(QStringList() << QStringLiteral("width"), QStringLiteral("Output width in pixels."), QStringLiteral("px"));
    const QCommandLineOption heightOption(QStringList() << QStringLiteral("height"), QStringLiteral("Output height in pixels."), QStringLiteral("px"));
    const QCommandLineOption fpsOption(QStringList() << QStringLiteral("fps"), QStringLiteral("Output frame rate."), QStringLiteral("fps"));
    const QCommandLineOption autoplayOption(QStringList() << QStringLiteral("autoplay"), QStringLiteral("Start playback after loading."));
    const QCommandLineOption loopOption(QStringList() << QStringLiteral("loop"), QStringLiteral("Loop playback."));
    const QCommandLineOption audioOption(QStringList() << QStringLiteral("audio"), QStringLiteral("Audio output: on or off."), QStringLiteral("on|off"));

    parser.addOptions({
        urlOption,
        nameOption,
        outputOption,
        widthOption,
        heightOption,
        fpsOption,
        autoplayOption,
        loopOption,
        audioOption,
    });

    if (!parser.parse(arguments)) {
        if (errorMessage) {
            *errorMessage = parser.errorText();
        }
        return result;
    }

    result.helpText = parser.helpText();
    result.helpRequested = parser.isSet(helpOption);
    result.versionRequested = parser.isSet(versionOption);

    if (parser.isSet(urlOption)) {
        result.overrides.url = parser.value(urlOption);
    }
    if (parser.isSet(nameOption)) {
        result.overrides.sourceName = parser.value(nameOption);
    }
    if (parser.isSet(outputOption)) {
        const auto parsedOutput = outputTypeFromString(parser.value(outputOption));
        if (!parsedOutput.has_value()) {
            if (errorMessage) {
                *errorMessage = QStringLiteral("--output must be preview, ndi, spout, ndi-spout, syphon, or ndi-syphon.");
            }
            return result;
        }
        result.overrides.outputType = parsedOutput.value();
    }

    const auto parsePositiveIntOption = [&](const QCommandLineOption& option, const QString& name) -> std::optional<int> {
        if (!parser.isSet(option)) {
            return std::nullopt;
        }
        bool ok = false;
        const auto parsed = parseNumber<int>(parser.value(option), &ok);
        if (!ok || parsed.value_or(0) <= 0) {
            if (errorMessage) {
                *errorMessage = QStringLiteral("--%1 must be a positive integer.").arg(name);
            }
            return std::nullopt;
        }
        return parsed;
    };

    if (parser.isSet(widthOption)) {
        const auto parsed = parsePositiveIntOption(widthOption, QStringLiteral("width"));
        if (!parsed.has_value()) {
            return result;
        }
        result.overrides.width = parsed.value();
    }

    if (parser.isSet(heightOption)) {
        const auto parsed = parsePositiveIntOption(heightOption, QStringLiteral("height"));
        if (!parsed.has_value()) {
            return result;
        }
        result.overrides.height = parsed.value();
    }

    if (parser.isSet(fpsOption)) {
        bool ok = false;
        const auto parsed = parseNumber<double>(parser.value(fpsOption), &ok);
        if (!ok || parsed.value_or(0.0) <= 0.0) {
            if (errorMessage) {
                *errorMessage = QStringLiteral("--fps must be a positive number.");
            }
            return result;
        }
        result.overrides.fps = parsed.value();
    }

    if (parser.isSet(autoplayOption)) {
        result.overrides.autoplay = true;
    }
    if (parser.isSet(loopOption)) {
        result.overrides.loop = true;
    }
    if (parser.isSet(audioOption)) {
        const auto parsed = parseOnOff(parser.value(audioOption), errorMessage, QStringLiteral("audio"));
        if (!parsed.has_value()) {
            return result;
        }
        result.overrides.audioEnabled = parsed.value();
    }

    return result;
}

} // namespace framebridge
