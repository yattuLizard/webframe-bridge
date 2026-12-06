#include "framebridge/YoutubeResolverOptions.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcessEnvironment>

namespace framebridge {

QString youtubeJsRuntimeExecutable()
{
#if defined(Q_OS_WIN)
    const QString nodeName = QStringLiteral("node.exe");
#else
    const QString nodeName = QStringLiteral("node");
#endif
    QStringList candidates;
    for (const char* variable : { "FRAMEBRIDGE_NODE", "FRAMEBRIDGE_DENO" }) {
        const QString configured = qEnvironmentVariable(variable).trimmed();
        if (!configured.isEmpty()) {
            candidates.append(configured);
        }
    }
    const QDir appDir(QCoreApplication::applicationDirPath());
    candidates.append(appDir.filePath(QStringLiteral("node/") + nodeName));
    candidates.append(appDir.filePath(QStringLiteral("../.deps/node/") + nodeName));

    for (const QString& candidate : candidates) {
        const QFileInfo info(candidate);
        if (info.isAbsolute() && info.exists() && info.isFile()) {
            return QDir::toNativeSeparators(info.absoluteFilePath());
        }
    }
    return QString();
}

QString youtubeJsRuntimeName(const QString& executable)
{
    return QFileInfo(executable).completeBaseName().compare(QStringLiteral("deno"), Qt::CaseInsensitive) == 0
        ? QStringLiteral("deno")
        : QStringLiteral("node");
}

QStringList youtubeJsRuntimeArguments()
{
    // yt-dlp needs a JavaScript runtime to solve YouTube's challenges. Point it at
    // the bundled Node.js; without one, yt-dlp only looks for Deno on PATH.
    const QString runtime = youtubeJsRuntimeExecutable();
    if (runtime.isEmpty()) {
        return {};
    }
    return { QStringLiteral("--js-runtimes"), QStringLiteral("%1:%2").arg(youtubeJsRuntimeName(runtime), runtime) };
}

QStringList youtubeExtractorArgAttempts()
{
    const QString configured = qEnvironmentVariable("FRAMEBRIDGE_YTDLP_EXTRACTOR_ARGS").trimmed();
    if (!configured.isEmpty()) {
        return { configured };
    }

    // android_vr https formats now need a GVS PO token and fail with HTTP 403,
    // so the tv client comes first. Players move to the next entry on 403.
    QStringList attempts {
        QStringLiteral("youtube:player_client=tv,web_embedded"),
        QStringLiteral("youtube:player_client=android_vr,web_embedded,tv"),
        QStringLiteral("youtube:player_client=ios,android"),
        QStringLiteral("youtube:player_client=web_creator,web_safari,mweb"),
        QStringLiteral("youtube:player_client=android_vr"),
    };
    attempts.removeDuplicates();
    return attempts;
}

QString youtubeMpvFormatSelector()
{
    return QStringLiteral(
        "bestvideo[vcodec^=avc1][height<=1080]+bestaudio[ext=m4a]/"
        "bestvideo[vcodec^=avc1][height<=1080]+bestaudio/"
        "bestvideo[vcodec^=avc1]+bestaudio[ext=m4a]/"
        "best[ext=mp4][vcodec^=avc1]/"
        "best[ext=mp4]/best");
}

QStringList youtubeNoCookieArguments(const QString& extractorArgs)
{
    const QString effectiveExtractorArgs = extractorArgs.trimmed().isEmpty()
        ? youtubeExtractorArgAttempts().first()
        : extractorArgs.trimmed();

    QStringList arguments {
        QStringLiteral("--no-cookies"),
        QStringLiteral("--no-cookies-from-browser"),
        QStringLiteral("--extractor-args"),
        effectiveExtractorArgs,
    };
    arguments += youtubeJsRuntimeArguments();
    return arguments;
}

QStringList youtubeNoCookieMpvRawOptions(const QString& extractorArgs)
{
    const QString effectiveExtractorArgs = extractorArgs.trimmed().isEmpty()
        ? youtubeExtractorArgAttempts().first()
        : extractorArgs.trimmed();

    QStringList options {
        QStringLiteral("no-cookies="),
        QStringLiteral("no-cookies-from-browser="),
        QStringLiteral("extractor-args=%1").arg(effectiveExtractorArgs),
    };
    const QString runtime = youtubeJsRuntimeExecutable();
    if (!runtime.isEmpty()) {
        options.append(QStringLiteral("js-runtimes=%1:%2").arg(youtubeJsRuntimeName(runtime), runtime));
    }
    return options;
}

QString youtubeNoCookieTroubleshootingHint(const QString& details)
{
    if (details.contains(QStringLiteral("Could not copy Chrome cookie database"), Qt::CaseInsensitive)) {
        return QStringLiteral(" Cookie loading is disabled by WebFrameBridge. Clear external yt-dlp config or environment cookie options if this persists.");
    }
    if (details.contains(QStringLiteral("Failed to decrypt with DPAPI"), Qt::CaseInsensitive)) {
        return QStringLiteral(" Cookie loading is disabled by WebFrameBridge. Clear external yt-dlp config or environment cookie options if this persists.");
    }
    if (details.contains(QStringLiteral("Sign in to confirm"), Qt::CaseInsensitive)
        || details.contains(QStringLiteral("not a bot"), Qt::CaseInsensitive)) {
        return QStringLiteral(" YouTube blocked unauthenticated extraction for this URL. WebFrameBridge retried no-cookie player clients; update yt-dlp or set FRAMEBRIDGE_YTDLP_EXTRACTOR_ARGS to another no-cookie client set.");
    }
    return QString();
}

bool youtubeErrorLooksRetryableNoCookie(const QString& details)
{
    return details.contains(QStringLiteral("Sign in to confirm"), Qt::CaseInsensitive)
        || details.contains(QStringLiteral("not a bot"), Qt::CaseInsensitive)
        || details.contains(QStringLiteral("Requested format is not available"), Qt::CaseInsensitive)
        || details.contains(QStringLiteral("This video is unavailable"), Qt::CaseInsensitive);
}

bool youtubeMpvLogLooksRetryable(const QString& text)
{
    return text.contains(QStringLiteral("HTTP error 403"), Qt::CaseInsensitive)
        || text.contains(QStringLiteral("403 Forbidden"), Qt::CaseInsensitive)
        || youtubeErrorLooksRetryableNoCookie(text);
}

} // namespace framebridge
