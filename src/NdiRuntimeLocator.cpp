#include "framebridge/NdiRuntimeLocator.h"

#include <QByteArrayView>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

#include <algorithm>

#if defined(Q_OS_WIN)
#include <windows.h>
#endif

namespace framebridge {

namespace {

QStringList ndiLibraryNames()
{
    return {
#if defined(Q_OS_WIN) && defined(Q_PROCESSOR_X86_64)
        QStringLiteral("Processing.NDI.Lib.x64.dll"),
#elif defined(Q_OS_WIN)
        QStringLiteral("Processing.NDI.Lib.x86.dll"),
#elif defined(Q_OS_MACOS)
        QStringLiteral("libndi.dylib"),
#else
        QStringLiteral("libndi.so.6"),
        QStringLiteral("libndi.so"),
#endif
    };
}

void appendRuntime(QList<NdiRuntimeCandidate>& runtimes, const QString& path, const QString& source, bool explicitOverride = false)
{
    if (path.trimmed().isEmpty()) {
        return;
    }

    const QFileInfo fileInfo(path);
    if (!fileInfo.isAbsolute() || !fileInfo.exists() || !fileInfo.isFile()) {
        return;
    }

    const QString nativePath = QDir::toNativeSeparators(fileInfo.absoluteFilePath());
    for (const NdiRuntimeCandidate& existing : runtimes) {
        if (existing.path.compare(nativePath, Qt::CaseInsensitive) == 0) {
            return;
        }
    }

    NdiRuntimeCandidate candidate;
    candidate.path = nativePath;
    candidate.version = ndiRuntimeFileVersion(nativePath);
    candidate.source = source;
    candidate.explicitOverride = explicitOverride;
    runtimes.append(candidate);
}

void appendRuntimeDirectory(QList<NdiRuntimeCandidate>& runtimes, const QString& directoryPath, const QString& source)
{
    if (directoryPath.trimmed().isEmpty()) {
        return;
    }

    const QDir directory(directoryPath);
    if (!directory.isAbsolute()) {
        return;
    }

    for (const QString& libraryName : ndiLibraryNames()) {
        appendRuntime(runtimes, directory.filePath(libraryName), source);
    }
}

} // namespace

QString ndiRuntimeDownloadUrl()
{
#if defined(Q_OS_MACOS)
    return QStringLiteral("http://ndi.link/NDIRedistV6Apple");
#else
    return QStringLiteral("http://ndi.link/NDIRedistV6");
#endif
}

QString ndiRuntimeFolderVariable()
{
    return QStringLiteral("NDI_RUNTIME_DIR_V6");
}

QList<NdiRuntimeCandidate> findNdiRuntimes()
{
    QList<NdiRuntimeCandidate> runtimes;
    appendRuntime(runtimes, qEnvironmentVariable("FRAMEBRIDGE_NDI_RUNTIME"), QStringLiteral("FRAMEBRIDGE_NDI_RUNTIME"), true);
    appendRuntimeDirectory(runtimes, QCoreApplication::applicationDirPath(), QStringLiteral("Bundled with WebFrameBridge"));
#if defined(Q_OS_MACOS)
    // In the macOS app bundle the NDI runtime is kept in Contents/Frameworks.
    appendRuntimeDirectory(runtimes,
        QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(QStringLiteral("../Frameworks")),
        QStringLiteral("Bundled with WebFrameBridge"));
#endif
    appendRuntimeDirectory(runtimes, qEnvironmentVariable(qPrintable(ndiRuntimeFolderVariable())), QStringLiteral("Installed NDI Runtime"));

    const QList<QPair<QString, QString>> roots = {
        { QStringLiteral("FRAMEBRIDGE_NDI_ROOT"), qEnvironmentVariable("FRAMEBRIDGE_NDI_ROOT") },
        { QStringLiteral("NDI_ROOT"), qEnvironmentVariable("NDI_ROOT") },
        { QStringLiteral("NDI_SDK_DIR"), qEnvironmentVariable("NDI_SDK_DIR") },
        { QStringLiteral("NDI_SDK"), qEnvironmentVariable("NDI_SDK") },
    };
    for (const auto& root : roots) {
        const QString label = QStringLiteral("NDI SDK (%1)").arg(root.first);
        appendRuntimeDirectory(runtimes, root.second, label);
        if (root.second.trimmed().isEmpty()) {
            continue;
        }
        appendRuntimeDirectory(runtimes, QDir(root.second).filePath(QStringLiteral("Bin/x64")), label);
        appendRuntimeDirectory(runtimes, QDir(root.second).filePath(QStringLiteral("Bin/x86")), label);
        appendRuntimeDirectory(runtimes, QDir(root.second).filePath(QStringLiteral("Redist")), label);
        appendRuntimeDirectory(runtimes, QDir(root.second).filePath(QStringLiteral("lib/macOS")), label);
    }

#if defined(Q_OS_MACOS)
    // The NDI runtime installer (libNDI_for_Mac.pkg, also installed by NDI Tools)
    // puts libndi.dylib in /usr/local/lib. The NDI SDK for Apple installer keeps
    // its copy in "/Library/NDI SDK for Apple/lib/macOS".
    appendRuntimeDirectory(runtimes, QStringLiteral("/usr/local/lib"), QStringLiteral("Installed NDI Runtime"));
    appendRuntimeDirectory(runtimes, QStringLiteral("/Library/NDI SDK for Apple/lib/macOS"), QStringLiteral("NDI SDK for Apple"));
#endif
    return runtimes;
}

QStringList ndiRuntimeLoadOrder()
{
    return ndiRuntimeLoadOrder(findNdiRuntimes());
}

QStringList ndiRuntimeLoadOrder(const QList<NdiRuntimeCandidate>& runtimes)
{
    QList<NdiRuntimeCandidate> overrides;
    QList<NdiRuntimeCandidate> others;
    for (const NdiRuntimeCandidate& runtime : runtimes) {
        (runtime.explicitOverride ? overrides : others).append(runtime);
    }

    // Prefer the newest runtime so that an updated NDI Runtime installation is used
    // even when an older copy is bundled next to the application.
    std::stable_sort(others.begin(), others.end(), [](const NdiRuntimeCandidate& left, const NdiRuntimeCandidate& right) {
        return compareNdiRuntimeVersions(left.version, right.version) > 0;
    });

    QStringList order;
    for (const NdiRuntimeCandidate& runtime : overrides) {
        order.append(runtime.path);
    }
    for (const NdiRuntimeCandidate& runtime : others) {
        order.append(runtime.path);
    }
#if defined(Q_OS_WIN) && defined(Q_PROCESSOR_X86_64)
    order.append(QStringLiteral("Processing.NDI.Lib.x64"));
#elif defined(Q_OS_WIN)
    order.append(QStringLiteral("Processing.NDI.Lib.x86"));
#endif
    order.append(QStringLiteral("ndi"));
    order.removeDuplicates();
    return order;
}

QString ndiRuntimeFileVersion(const QString& path)
{
#if defined(Q_OS_WIN)
    const std::wstring widePath = QDir::toNativeSeparators(path).toStdWString();
    DWORD handle = 0;
    const DWORD size = GetFileVersionInfoSizeW(widePath.c_str(), &handle);
    if (size == 0) {
        return QString();
    }

    QByteArray buffer(static_cast<int>(size), Qt::Uninitialized);
    if (!GetFileVersionInfoW(widePath.c_str(), 0, size, buffer.data())) {
        return QString();
    }

    VS_FIXEDFILEINFO* info = nullptr;
    UINT infoSize = 0;
    if (!VerQueryValueW(buffer.data(), L"\\", reinterpret_cast<void**>(&info), &infoSize) || !info || infoSize == 0) {
        return QString();
    }

    return QStringLiteral("%1.%2.%3.%4")
        .arg(HIWORD(info->dwFileVersionMS))
        .arg(LOWORD(info->dwFileVersionMS))
        .arg(HIWORD(info->dwFileVersionLS))
        .arg(LOWORD(info->dwFileVersionLS));
#else
    // macOS and Linux NDI runtimes carry no usable file version (the Mach-O
    // current version of libndi.dylib is always 6.0.0), but the library embeds
    // the string that NDIlib_version() returns, for example
    // "NDI SDK APPLE 14:03:05 Nov 17 2026 6.4.0.2". Read the version from it
    // without loading the library.
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return QString();
    }
    const qint64 size = file.size();
    const uchar* data = size > 0 ? file.map(0, size) : nullptr;
    if (!data) {
        return QString();
    }

    const QByteArrayView bytes(reinterpret_cast<const char*>(data), size);
    static const QRegularExpression versionPattern(QStringLiteral(R"(^NDI SDK [A-Z]+ .*\b(\d+\.\d+\.\d+\.\d+)$)"));
    constexpr QByteArrayView marker("NDI SDK ");
    constexpr qsizetype maxLength = 96;
    QString version;
    for (qsizetype offset = bytes.indexOf(marker); offset >= 0; offset = bytes.indexOf(marker, offset + 1)) {
        const qsizetype end = bytes.indexOf('\0', offset);
        if (end < 0 || end - offset > maxLength) {
            continue;
        }
        const QRegularExpressionMatch match =
            versionPattern.match(QString::fromLatin1(bytes.sliced(offset, end - offset)));
        if (match.hasMatch()) {
            version = match.captured(1);
            break;
        }
    }
    file.unmap(const_cast<uchar*>(data));
    return version;
#endif
}

int compareNdiRuntimeVersions(const QString& left, const QString& right)
{
    if (left.isEmpty() || right.isEmpty()) {
        if (left.isEmpty() && right.isEmpty()) {
            return 0;
        }
        return left.isEmpty() ? -1 : 1;
    }

    const QStringList leftParts = left.split(QLatin1Char('.'), Qt::SkipEmptyParts);
    const QStringList rightParts = right.split(QLatin1Char('.'), Qt::SkipEmptyParts);
    const qsizetype count = std::max(leftParts.size(), rightParts.size());
    for (qsizetype i = 0; i < count; ++i) {
        const qlonglong leftValue = i < leftParts.size() ? leftParts.at(i).toLongLong() : 0;
        const qlonglong rightValue = i < rightParts.size() ? rightParts.at(i).toLongLong() : 0;
        if (leftValue != rightValue) {
            return leftValue < rightValue ? -1 : 1;
        }
    }
    return 0;
}

} // namespace framebridge
