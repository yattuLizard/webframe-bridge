#include "framebridge/YoutubeResolverOptions.h"

#include <QProcessEnvironment>

namespace framebridge {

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

    return {
        QStringLiteral("--no-cookies"),
        QStringLiteral("--no-cookies-from-browser"),
        QStringLiteral("--extractor-args"),
        effectiveExtractorArgs,
    };
}

QStringList youtubeNoCookieMpvRawOptions(const QString& extractorArgs)
{
    const QString effectiveExtractorArgs = extractorArgs.trimmed().isEmpty()
        ? QStringLiteral("youtube:player_client=android_vr,web_embedded,tv")
        : extractorArgs.trimmed();

    return {
        QStringLiteral("no-cookies="),
        QStringLiteral("no-cookies-from-browser="),
        QStringLiteral("extractor-args=%1").arg(effectiveExtractorArgs),
    };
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
