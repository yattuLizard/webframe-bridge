#pragma once

#include <QString>
#include <QStringList>

namespace framebridge {

QStringList youtubeExtractorArgAttempts();
QStringList youtubeNoCookieArguments(const QString& extractorArgs);
QStringList youtubeNoCookieMpvRawOptions(const QString& extractorArgs);
QString youtubeNoCookieTroubleshootingHint(const QString& details);
bool youtubeErrorLooksRetryableNoCookie(const QString& details);

} // namespace framebridge
