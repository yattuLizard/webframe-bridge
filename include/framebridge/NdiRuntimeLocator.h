#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace framebridge {

// One NDI runtime library found on this machine.
struct NdiRuntimeCandidate {
    QString path;
    QString version;
    QString source;
    bool explicitOverride = false;
};

// Official URL from the NDI SDK (NDILIB_REDIST_URL) that installs the NDI runtime.
QString ndiRuntimeDownloadUrl();

// Environment variable that the NDI runtime installer sets to its install folder
// (NDILIB_REDIST_FOLDER in the NDI SDK).
QString ndiRuntimeFolderVariable();

// NDI runtime libraries that exist on disk, in search order.
QList<NdiRuntimeCandidate> findNdiRuntimes();

// Order in which NdiOutput tries to load the runtime: an explicit
// FRAMEBRIDGE_NDI_RUNTIME override first, then the found runtimes from the
// newest version to the oldest, then bare library names for the OS loader.
QStringList ndiRuntimeLoadOrder();
QStringList ndiRuntimeLoadOrder(const QList<NdiRuntimeCandidate>& runtimes);

// File version of a library ("6.3.2.0"), or an empty string when unknown.
QString ndiRuntimeFileVersion(const QString& path);

// Returns <0 if left is older, 0 if equal, >0 if left is newer. Unknown (empty)
// versions are treated as older than any known version.
int compareNdiRuntimeVersions(const QString& left, const QString& right);

} // namespace framebridge
