#pragma once

#include <QString>
#include <QStringList>

namespace framebridge {

QStringList youtubeExtractorArgAttempts();
// JavaScript runtime that yt-dlp uses to solve YouTube's challenges: FRAMEBRIDGE_NODE,
// FRAMEBRIDGE_DENO, the bundled app/node/node.exe, or ../.deps/node/node.exe; empty if none.
QString youtubeJsRuntimeExecutable();
// yt-dlp runtime name ("node" or "deno") for an executable.
QString youtubeJsRuntimeName(const QString& executable);
QStringList youtubeJsRuntimeArguments();
QString youtubeMpvFormatSelector();
QStringList youtubeNoCookieArguments(const QString& extractorArgs);
QStringList youtubeNoCookieMpvRawOptions(const QString& extractorArgs);
QString youtubeNoCookieTroubleshootingHint(const QString& details);
bool youtubeErrorLooksRetryableNoCookie(const QString& details);

} // namespace framebridge
