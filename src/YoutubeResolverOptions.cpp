#include "framebridge/YoutubeResolverOptions.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcessEnvironment>

namespace framebridge {

QString youtubeJsRuntimeExecutable()
{
#if defined(Q_OS_WIN)
    const QString denoName = QStringLiteral("deno.exe");
#else
    const QString denoName = QStringLiteral("deno");
#endif
    QStringList candidates;
    const QString configured = qEnvironmentVariable("FRAMEBRIDGE_DENO").trimmed();
    if (!configured.isEmpty()) {
        candidates.append(configured);
    }
    const QDir appDir(QCoreApplication::applicationDirPath());
    candidates.append(appDir.filePath(QStringLiteral("deno/") + denoName));
    candidates.append(appDir.filePath(QStringLiteral("../.deps/deno/") + denoName));

    for (const QString& candidate : candidates) {
        const QFileInfo info(candidate);
        if (info.isAbsolute() && info.exists() && info.isFile()) {
            return QDir::toNativeSeparators(info.absoluteFilePath());
        }
    }
    return QString();
}

QStringList youtubeJsRuntimeArguments()
{
    // yt-dlp needs a JavaScript runtime to solve YouTube's challenges. Point it at
    // the bundled Deno; without one, yt-dlp falls back to a Deno found on PATH.
    const QString deno = youtubeJsRuntimeExecutable();
    if (deno.isEmpty()) {
        return {};
    }
    return { QStringLiteral("--js-runtimes"), QStringLiteral("deno:%1").arg(deno) };
}

QStringList youtubeExtractorArgAttempts()
{
    const QString configured = qEnvironmentVariable("FRAMEBRIDGE_YTDLP_EXTRACTOR_ARGS").trimmed();
    if (!configured.isEmpty()) {
        return { configured };
    }

    QStringList attempts {
        QStringLiteral("youtube:player_client=android_vr,web_embedded,tv"),
        QStringLiteral("youtube:player_client=ios,android"),
        QStringLiteral("youtube:player_client=web_creator,web_safari,mweb"),
        QStringLiteral("youtube:player_client=tv,web_embedded"),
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
        ? QStringLiteral("youtube:player_client=android_vr,web_embedded,tv")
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
        ? QStringLiteral("youtube:player_client=android_vr,web_embedded,tv")
        : extractorArgs.trimmed();

    QStringList options {
        QStringLiteral("no-cookies="),
        QStringLiteral("no-cookies-from-browser="),
        QStringLiteral("extractor-args=%1").arg(effectiveExtractorArgs),
    };
    const QString deno = youtubeJsRuntimeExecutable();
    if (!deno.isEmpty()) {
        options.append(QStringLiteral("js-runtimes=deno:%1").arg(deno));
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

} // namespace framebridge
