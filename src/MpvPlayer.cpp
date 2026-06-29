#include "framebridge/MpvPlayer.h"

#include "framebridge/Logger.h"
#include "framebridge/YoutubeResolverOptions.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QList>
#include <QStandardPaths>
#include <QStringList>
#include <QUrl>
#include <QVector>
#include <QWidget>

#if defined(Q_OS_WIN)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace framebridge {

namespace {

QStringList mpvLibraryNames()
{
    return {
#if defined(Q_OS_WIN)
        QStringLiteral("mpv-2.dll"),
        QStringLiteral("libmpv-2.dll"),
        QStringLiteral("mpv.dll"),
        QStringLiteral("libmpv.dll"),
#elif defined(Q_OS_MACOS)
        QStringLiteral("libmpv.2.dylib"),
        QStringLiteral("libmpv.dylib"),
#else
        QStringLiteral("libmpv.so.2"),
        QStringLiteral("libmpv.so.1"),
        QStringLiteral("libmpv.so"),
#endif
    };
}

void appendAbsoluteLibrary(QStringList& candidates, const QString& path)
{
    if (path.trimmed().isEmpty()) {
        return;
    }

    const QFileInfo fileInfo(path);
    if (fileInfo.isAbsolute()) {
        candidates.append(QDir::toNativeSeparators(fileInfo.absoluteFilePath()));
    }
}

void appendLibraryDirectory(QStringList& candidates, const QString& directoryPath)
{
    if (directoryPath.trimmed().isEmpty()) {
        return;
    }

    const QDir directory(directoryPath);
    if (!directory.isAbsolute()) {
        return;
    }

    for (const QString& libraryName : mpvLibraryNames()) {
        appendAbsoluteLibrary(candidates, directory.filePath(libraryName));
    }
}

QStringList mpvLibraryCandidates()
{
    QStringList candidates;
    appendAbsoluteLibrary(candidates, qEnvironmentVariable("FRAMEBRIDGE_MPV_LIBRARY"));
    appendLibraryDirectory(candidates, qEnvironmentVariable("FRAMEBRIDGE_MPV_ROOT"));
#if defined(Q_OS_WIN)
    appendLibraryDirectory(candidates, QCoreApplication::applicationDirPath());
    appendLibraryDirectory(candidates, QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("mpv")));
    appendLibraryDirectory(candidates, QDir(qEnvironmentVariable("ProgramFiles")).filePath(QStringLiteral("mpv")));
    appendLibraryDirectory(candidates, QDir(qEnvironmentVariable("ProgramFiles(x86)")).filePath(QStringLiteral("mpv")));
#elif defined(Q_OS_MACOS)
    appendLibraryDirectory(candidates, QCoreApplication::applicationDirPath());
    const QDir appDir(QCoreApplication::applicationDirPath());
    appendLibraryDirectory(candidates, appDir.filePath(QStringLiteral("../Frameworks")));
    appendLibraryDirectory(candidates, appDir.filePath(QStringLiteral("../Libraries")));
    appendLibraryDirectory(candidates, QStringLiteral("/opt/homebrew/lib"));
    appendLibraryDirectory(candidates, QStringLiteral("/usr/local/lib"));
#else
    candidates.append(QStringLiteral("libmpv.so.2"));
    candidates.append(QStringLiteral("libmpv.so.1"));
    candidates.append(QStringLiteral("libmpv.so"));
#endif
    candidates.removeDuplicates();
    return candidates;
}

#if defined(Q_OS_WIN)
void addDllSearchDirectoryForLibrary(const QString& libraryPath)
{
    const QFileInfo libraryInfo(libraryPath);
    const QString directoryPath = libraryInfo.absolutePath();
    if (directoryPath.isEmpty()) {
        return;
    }

    const std::wstring nativePath = QDir::toNativeSeparators(directoryPath).toStdWString();
    if (!SetDllDirectoryW(nativePath.c_str())) {
        Logger::instance().warning(QStringLiteral("Failed to add libmpv DLL search path: %1").arg(directoryPath));
    }
}
#endif

QStringList youtubeResolverNames()
{
    return {
#if defined(Q_OS_WIN)
        QStringLiteral("yt-dlp.exe"),
        QStringLiteral("youtube-dl.exe"),
#endif
        QStringLiteral("yt-dlp"),
        QStringLiteral("youtube-dl"),
    };
}

void appendAbsoluteExecutable(QStringList& candidates, const QString& path)
{
    if (path.trimmed().isEmpty()) {
        return;
    }

    const QFileInfo fileInfo(path);
    if (fileInfo.isAbsolute() && fileInfo.exists() && fileInfo.isFile()) {
        candidates.append(QDir::toNativeSeparators(fileInfo.absoluteFilePath()));
    }
}

void appendExecutableDirectory(QStringList& candidates, const QString& directoryPath)
{
    if (directoryPath.trimmed().isEmpty()) {
        return;
    }

    const QDir directory(directoryPath);
    if (!directory.isAbsolute()) {
        return;
    }

    for (const QString& executableName : youtubeResolverNames()) {
        appendAbsoluteExecutable(candidates, directory.filePath(executableName));
    }
}

QStringList youtubeResolverCandidates()
{
    QStringList candidates;
    appendAbsoluteExecutable(candidates, qEnvironmentVariable("FRAMEBRIDGE_YTDLP"));
    appendExecutableDirectory(candidates, qEnvironmentVariable("FRAMEBRIDGE_YTDLP_ROOT"));

    const QDir appDir(QCoreApplication::applicationDirPath());
    appendExecutableDirectory(candidates, appDir.absolutePath());
    appendExecutableDirectory(candidates, appDir.filePath(QStringLiteral("yt-dlp")));
    appendExecutableDirectory(candidates, appDir.filePath(QStringLiteral("../.deps/yt-dlp")));
    appendExecutableDirectory(candidates, appDir.filePath(QStringLiteral("../yt-dlp")));

    for (const QString& executableName : youtubeResolverNames()) {
        const QString path = QStandardPaths::findExecutable(executableName);
        appendAbsoluteExecutable(candidates, path);
    }

    candidates.removeDuplicates();
    return candidates;
}

QString resolvedYoutubeResolver()
{
    const QStringList candidates = youtubeResolverCandidates();
    return candidates.isEmpty() ? QString() : candidates.first();
}

bool supportsMpvWidEmbedding()
{
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    return true;
#elif defined(Q_OS_LINUX)
    return QGuiApplication::platformName().compare(QStringLiteral("xcb"), Qt::CaseInsensitive) == 0;
#else
    return false;
#endif
}

} // namespace

MpvPlayer::MpvPlayer(QObject* parent)
    : QObject(parent)
{
}

MpvPlayer::~MpvPlayer()
{
    if (m_handle && m_mpvTerminateDestroy) {
        m_mpvTerminateDestroy(m_handle);
        m_handle = nullptr;
    }
    if (m_library.isLoaded()) {
        m_library.unload();
    }
}

bool MpvPlayer::initialize(QWidget* videoWidget)
{
    m_videoWidget = videoWidget;
    return ensureInitialized();
}

bool MpvPlayer::isAvailable() const
{
    return m_initialized;
}

QString MpvPlayer::backendDescription() const
{
    if (m_initialized) {
        return QStringLiteral("libmpv");
    }
    if (m_library.isLoaded()) {
        return QStringLiteral("libmpv loaded but not initialized");
    }
    return QStringLiteral("libmpv unavailable");
}

double MpvPlayer::playbackPositionSeconds() const
{
    double value = 0.0;
    if (!getDoubleProperty("time-pos", &value)) {
        return 0.0;
    }
    return value;
}

bool MpvPlayer::load(const QString& url)
{
    if (url.trimmed().isEmpty()) {
        const QString message = QStringLiteral("URL is empty.");
        Logger::instance().warning(message);
        emit warningRaised(message);
        return false;
    }

    if (!ensureInitialized()) {
        const QString message = QStringLiteral(
            "libmpv is not available. Install mpv/libmpv or set FRAMEBRIDGE_MPV_LIBRARY/FRAMEBRIDGE_MPV_ROOT to an absolute trusted path.");
        Logger::instance().warning(message);
        emit warningRaised(message);
        return false;
    }

    if (looksLikeYouTubeUrl(url) && !hasYoutubeResolver()) {
        const QString message = QStringLiteral("YouTube URL detected. mpv will try to resolve it, but yt-dlp/youtube-dl was not found. Install yt-dlp or set FRAMEBRIDGE_YTDLP/FRAMEBRIDGE_YTDLP_ROOT.");
        Logger::instance().warning(message);
        emit warningRaised(message);
    }

    const QByteArray urlBytes = url.toUtf8();
    return command({
        QByteArrayLiteral("loadfile"),
        urlBytes,
        QByteArrayLiteral("replace"),
    });
}

void MpvPlayer::play()
{
    setFlagProperty("pause", false);
}

void MpvPlayer::pause()
{
    setFlagProperty("pause", true);
}

void MpvPlayer::stop()
{
    command({QByteArrayLiteral("stop")});
}

void MpvPlayer::setVolume(int volume)
{
    setDoubleProperty("volume", static_cast<double>(volume));
}

void MpvPlayer::setMuted(bool muted)
{
    setFlagProperty("mute", muted);
}

void MpvPlayer::setLooping(bool looping)
{
    setStringProperty("loop-file", looping ? QByteArrayLiteral("inf") : QByteArrayLiteral("no"));
}

bool MpvPlayer::loadLibrary()
{
    if (m_library.isLoaded()) {
        return true;
    }

    const QStringList candidates = mpvLibraryCandidates();
    for (const QString& candidate : candidates) {
#if defined(Q_OS_WIN)
        addDllSearchDirectoryForLibrary(candidate);
#endif
        m_library.setFileName(candidate);
        if (m_library.load()) {
            Logger::instance().info(QStringLiteral("Loaded libmpv: %1").arg(candidate));
            return true;
        }
    }

    const QString attempted = candidates.isEmpty()
        ? QStringLiteral("(no trusted candidate paths)")
        : candidates.join(QStringLiteral(", "));
    const QString message = QStringLiteral("Failed to load libmpv. Tried: %1").arg(attempted);
    Logger::instance().warning(message);
    emit warningRaised(message);
    return false;
}

bool MpvPlayer::resolveSymbols()
{
    if (m_symbolsResolved) {
        return true;
    }

    if (!loadLibrary()) {
        return false;
    }

#define FRAMEBRIDGE_RESOLVE_MPV(name, member) \
    member = reinterpret_cast<decltype(member)>(m_library.resolve(name)); \
    if (!(member)) { \
        const QString message = QStringLiteral("libmpv symbol not found: %1").arg(QStringLiteral(name)); \
        Logger::instance().error(message); \
        emit warningRaised(message); \
        return false; \
    }

    FRAMEBRIDGE_RESOLVE_MPV("mpv_create", m_mpvCreate)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_initialize", m_mpvInitialize)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_terminate_destroy", m_mpvTerminateDestroy)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_set_option", m_mpvSetOption)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_set_option_string", m_mpvSetOptionString)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_get_property", m_mpvGetProperty)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_set_property", m_mpvSetProperty)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_set_property_string", m_mpvSetPropertyString)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_command", m_mpvCommand)
    FRAMEBRIDGE_RESOLVE_MPV("mpv_error_string", m_mpvErrorString)

#undef FRAMEBRIDGE_RESOLVE_MPV

    m_symbolsResolved = true;
    return true;
}

bool MpvPlayer::ensureInitialized()
{
    if (m_initialized) {
        return true;
    }

    if (!resolveSymbols()) {
        return false;
    }

    m_handle = m_mpvCreate();
    if (!m_handle) {
        const QString message = QStringLiteral("mpv_create failed.");
        Logger::instance().warning(message);
        emit warningRaised(message);
        return false;
    }

    m_mpvSetOptionString(m_handle, "terminal", "no");
    m_mpvSetOptionString(m_handle, "msg-level", "all=v");
    m_mpvSetOptionString(m_handle, "ytdl", "yes");
    m_mpvSetOptionString(m_handle, "hwdec", "no");
    const QString youtubeResolver = resolvedYoutubeResolver();
    if (!youtubeResolver.isEmpty()) {
        const QByteArray scriptOptions = QByteArrayLiteral("ytdl_hook-ytdl_path=")
            + QDir::toNativeSeparators(youtubeResolver).toUtf8();
        const int ytdlResult = m_mpvSetOptionString(m_handle, "script-opts", scriptOptions.constData());
        if (ytdlResult < 0) {
            Logger::instance().warning(QStringLiteral("Failed to set yt-dlp path for mpv: %1").arg(errorText(ytdlResult)));
        } else {
            const QString extractorArgs = youtubeExtractorArgAttempts().first();
            const QByteArray formatSelector = youtubeMpvFormatSelector().toUtf8();
            const int formatResult = m_mpvSetOptionString(m_handle, "ytdl-format", formatSelector.constData());
            if (formatResult < 0) {
                Logger::instance().warning(QStringLiteral("Failed to set mpv yt-dlp format selector: %1").arg(errorText(formatResult)));
            }
            setMpvYtdlRawOptions(extractorArgs);
            Logger::instance().info(QStringLiteral("Using YouTube resolver without cookies: %1 (%2, format=%3)")
                                        .arg(youtubeResolver, extractorArgs, youtubeMpvFormatSelector()));
        }
    }
    m_mpvSetOptionString(m_handle, "keep-open", "yes");
    m_mpvSetOptionString(m_handle, "force-window", "yes");

    if (m_videoWidget && supportsMpvWidEmbedding()) {
        m_videoWidget->setAttribute(Qt::WA_NativeWindow);
        const QByteArray wid = QByteArray::number(static_cast<qulonglong>(m_videoWidget->winId()));
        const int widResult = m_mpvSetOptionString(m_handle, "wid", wid.constData());
        if (widResult < 0) {
            Logger::instance().warning(QStringLiteral("Failed to set mpv wid: %1").arg(errorText(widResult)));
        }
    } else if (m_videoWidget) {
        const QString message = QStringLiteral("Qt platform '%1' does not support mpv --wid embedding in this MVP. Playback may use an mpv-managed window.")
                                    .arg(QGuiApplication::platformName());
        Logger::instance().warning(message);
        emit warningRaised(message);
    }

    const int result = m_mpvInitialize(m_handle);
    if (result < 0) {
        const QString message = QStringLiteral("mpv_initialize failed: %1").arg(errorText(result));
        Logger::instance().error(message);
        emit warningRaised(message);
        m_mpvTerminateDestroy(m_handle);
        m_handle = nullptr;
        return false;
    }

    m_initialized = true;
    emit statusChanged(QStringLiteral("libmpv initialized."));
    return true;
}

bool MpvPlayer::command(const QList<QByteArray>& arguments)
{
    if (!ensureInitialized()) {
        return false;
    }

    QList<const char*> raw;
    raw.reserve(arguments.size() + 1);
    for (const QByteArray& argument : arguments) {
        raw.append(argument.constData());
    }
    raw.append(nullptr);

    const int result = m_mpvCommand(m_handle, raw.data());
    if (result < 0) {
        const QString message = QStringLiteral("mpv command failed: %1").arg(errorText(result));
        Logger::instance().warning(message);
        emit warningRaised(message);
        return false;
    }

    return true;
}

bool MpvPlayer::setMpvYtdlRawOptions(const QString& extractorArgs)
{
    if (!m_handle || !m_mpvSetOption) {
        return false;
    }

    const QStringList rawOptions = youtubeNoCookieMpvRawOptions(extractorArgs);
    QVector<QByteArray> keyStorage;
    QVector<QByteArray> valueStorage;
    QVector<MpvNode> values;
    QVector<char*> keys;
    keyStorage.reserve(rawOptions.size());
    valueStorage.reserve(rawOptions.size());
    values.resize(rawOptions.size());
    keys.resize(rawOptions.size());

    for (qsizetype i = 0; i < rawOptions.size(); ++i) {
        const QString& rawOption = rawOptions.at(i);
        const qsizetype separator = rawOption.indexOf(QLatin1Char('='));
        const QString key = separator >= 0 ? rawOption.left(separator) : rawOption;
        const QString value = separator >= 0 ? rawOption.mid(separator + 1) : QString();

        keyStorage.append(key.toUtf8());
        valueStorage.append(value.toUtf8());
        values[i].u.string = valueStorage[i].data();
        values[i].format = MpvFormatString;
        keys[i] = keyStorage[i].data();
    }

    MpvNodeList optionList {
        static_cast<int>(rawOptions.size()),
        values.data(),
        keys.data(),
    };
    MpvNode optionNode {};
    optionNode.u.list = &optionList;
    optionNode.format = MpvFormatNodeMap;

    const int result = m_mpvSetOption(m_handle, "ytdl-raw-options", MpvFormatNode, &optionNode);
    if (result < 0) {
        const QString message = QStringLiteral("Failed to set structured yt-dlp raw options for mpv: %1")
                                    .arg(errorText(result));
        Logger::instance().warning(message);
        emit warningRaised(message);
        return false;
    }

    return true;
}

bool MpvPlayer::getDoubleProperty(const char* name, double* value) const
{
    if (!m_initialized || !m_handle || !m_mpvGetProperty || !value) {
        return false;
    }

    const int result = m_mpvGetProperty(m_handle, name, MpvFormatDouble, value);
    return result >= 0;
}

bool MpvPlayer::setFlagProperty(const char* name, bool value)
{
    if (!ensureInitialized()) {
        return false;
    }

    int flag = value ? 1 : 0;
    const int result = m_mpvSetProperty(m_handle, name, MpvFormatFlag, &flag);
    if (result < 0) {
        const QString message = QStringLiteral("mpv set property failed (%1): %2").arg(QString::fromUtf8(name), errorText(result));
        Logger::instance().warning(message);
        emit warningRaised(message);
        return false;
    }

    return true;
}

bool MpvPlayer::setDoubleProperty(const char* name, double value)
{
    if (!ensureInitialized()) {
        return false;
    }

    const int result = m_mpvSetProperty(m_handle, name, MpvFormatDouble, &value);
    if (result < 0) {
        const QString message = QStringLiteral("mpv set property failed (%1): %2").arg(QString::fromUtf8(name), errorText(result));
        Logger::instance().warning(message);
        emit warningRaised(message);
        return false;
    }

    return true;
}

bool MpvPlayer::setStringProperty(const char* name, const QByteArray& value)
{
    if (!ensureInitialized()) {
        return false;
    }

    const int result = m_mpvSetPropertyString(m_handle, name, value.constData());
    if (result < 0) {
        const QString message = QStringLiteral("mpv set property failed (%1): %2").arg(QString::fromUtf8(name), errorText(result));
        Logger::instance().warning(message);
        emit warningRaised(message);
        return false;
    }

    return true;
}

QString MpvPlayer::errorText(int code) const
{
    if (m_mpvErrorString) {
        return QString::fromUtf8(m_mpvErrorString(code));
    }
    return QStringLiteral("mpv error %1").arg(code);
}

bool MpvPlayer::looksLikeYouTubeUrl(const QString& url)
{
    const QUrl parsed(url);
    const QString host = parsed.host().toLower();
    return host == QStringLiteral("youtu.be")
        || host.endsWith(QStringLiteral(".youtube.com"))
        || host == QStringLiteral("youtube.com")
        || host == QStringLiteral("www.youtube.com");
}

bool MpvPlayer::hasYoutubeResolver()
{
    return !resolvedYoutubeResolver().isEmpty();
}

} // namespace framebridge
