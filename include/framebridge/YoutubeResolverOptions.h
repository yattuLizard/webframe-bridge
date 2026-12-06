#pragma once

#include <QString>
#include <QStringList>

namespace framebridge {

QStringList youtubeExtractorArgAttempts();
// Bundled Deno that yt-dlp uses to solve YouTube's JavaScript challenges
// (FRAMEBRIDGE_DENO, app/deno/deno.exe, or ../.deps/deno/deno.exe), or empty.
QString youtubeJsRuntimeExecutable();
QStringList youtubeJsRuntimeArguments();
QString youtubeMpvFormatSelector();
QStringList youtubeNoCookieArguments(const QString& extractorArgs);
QStringList youtubeNoCookieMpvRawOptions(const QString& extractorArgs);
QString youtubeNoCookieTroubleshootingHint(const QString& details);
bool youtubeErrorLooksRetryableNoCookie(const QString& details);

} // namespace framebridge
