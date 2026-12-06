#include "framebridge/OutputManager.h"

#include "framebridge/Logger.h"
#include "framebridge/PreviewOutput.h"
#include "framebridge/StubNdiOutput.h"
#include "framebridge/StubSpoutOutput.h"
#include "framebridge/StubSyphonOutput.h"
#include "framebridge/UnsupportedSpoutOutput.h"

#if FRAMEBRIDGE_WITH_NDI
#include "framebridge/NdiOutput.h"
#endif

#if FRAMEBRIDGE_WITH_SPOUT2
#include "framebridge/SpoutOutput.h"
#endif

#if FRAMEBRIDGE_WITH_SYPHON
#include "framebridge/SyphonOutput.h"
#endif

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QLockFile>
#include <QRegularExpression>
#include <QStandardPaths>

#include <utility>

#if defined(Q_OS_WIN)
#include <windows.h>
#else
#include <cerrno>
#include <csignal>
#endif

namespace framebridge {

namespace {

QString defaultLockDirectory()
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (base.isEmpty()) {
        base = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    }
    if (base.isEmpty()) {
        base = QDir::home().filePath(QStringLiteral(".webframebridge"));
    }
    return QDir(base).filePath(QStringLiteral("source-locks"));
}

bool processIsRunning(qint64 processId)
{
    if (processId <= 0) {
        return true;
    }

#if defined(Q_OS_WIN)
    const DWORD pid = static_cast<DWORD>(processId);
    HANDLE process = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) {
        return GetLastError() != ERROR_INVALID_PARAMETER;
    }

    DWORD exitCode = 0;
    const bool queried = GetExitCodeProcess(process, &exitCode);
    bool stillCurrentApp = true;
    if (queried && exitCode == STILL_ACTIVE) {
        wchar_t imagePath[MAX_PATH] = {};
        DWORD imagePathSize = MAX_PATH;
        if (QueryFullProcessImageNameW(process, 0, imagePath, &imagePathSize)) {
            const QString runningFileName = QFileInfo(QString::fromWCharArray(imagePath, imagePathSize)).fileName();
            const QString currentFileName = QFileInfo(QCoreApplication::applicationFilePath()).fileName();
            stillCurrentApp = runningFileName.compare(currentFileName, Qt::CaseInsensitive) == 0;
        }
    }
    CloseHandle(process);
    return !queried || (exitCode == STILL_ACTIVE && stillCurrentApp);
#else
    if (::kill(static_cast<pid_t>(processId), 0) == 0) {
        return true;
    }
    return errno != ESRCH;
#endif
}

void removeDeadProcessLockFile(const QString& lockFilePath)
{
    QFile file(lockFilePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return;
    }

    bool ok = false;
    const qint64 processId = file.readLine().trimmed().toLongLong(&ok);
    file.close();
    if (ok && !processIsRunning(processId)) {
        QFile::remove(lockFilePath);
    }
}

VideoFrame initialBlackFrame(const OutputConfig& config)
{
    VideoFrame frame;
    frame.width = std::max(1, config.width);
    frame.height = std::max(1, config.height);
    frame.ptsUsec = 0;

    const qsizetype requiredBytes = static_cast<qsizetype>(frame.width) * frame.height * 4;
    frame.rgba.resize(requiredBytes);
    frame.rgba.fill('\0');
    for (qsizetype index = 3; index < requiredBytes; index += 4) {
        frame.rgba[index] = static_cast<char>(0xFF);
    }
    return frame;
}

OutputType combinedOutputType(const QList<OutputType>& types)
{
    bool hasNdi = false;
    bool hasSpout = false;
    bool hasSyphon = false;
    for (OutputType type : types) {
        hasNdi = hasNdi || type == OutputType::Ndi;
        hasSpout = hasSpout || type == OutputType::Spout;
        hasSyphon = hasSyphon || type == OutputType::Syphon;
    }

    if (hasNdi && hasSpout) {
        return OutputType::NdiAndSpout;
    }
    if (hasNdi && hasSyphon) {
        return OutputType::NdiAndSyphon;
    }
    if (hasNdi) {
        return OutputType::Ndi;
    }
    if (hasSpout) {
        return OutputType::Spout;
    }
    if (hasSyphon) {
        return OutputType::Syphon;
    }
    return OutputType::Preview;
}

} // namespace

OutputManager::OutputManager(QObject* parent, QString lockDirectory)
    : QObject(parent)
    , m_lockDirectory(lockDirectory.isEmpty() ? defaultLockDirectory() : std::move(lockDirectory))
{
    QDir().mkpath(m_lockDirectory);
}

OutputManager::~OutputManager()
{
    stop();
}

OutputStartResult OutputManager::start(OutputType type, const OutputConfig& config)
{
    stop();

    OutputStartResult result;
    result.requestedType = type;
    result.effectiveType = type;

    OutputConfig resolvedConfig = config;
    resolvedConfig.sourceName = reserveUniqueSourceName(config.sourceName);
    result.sourceName = resolvedConfig.sourceName;
    if (resolvedConfig.sourceName.isEmpty()) {
        const QString message = QStringLiteral("Failed to reserve a unique output source name lock.");
        result.warnings.append(message);
        Logger::instance().warning(message);
        emit warningRaised(message);
        return result;
    }

    std::vector<std::pair<OutputType, std::unique_ptr<IOutputSink>>> candidates;
    const auto addCandidate = [this, &candidates, &result](OutputType requestedType) {
        OutputType effectiveType = requestedType;
        std::unique_ptr<IOutputSink> sink = createSink(requestedType, &effectiveType);
        if (requestedType == OutputType::Spout && effectiveType == OutputType::Preview) {
            result.warnings.append(QStringLiteral("Spout2 output is available only on Windows. Falling back to Preview."));
        }
        if (requestedType == OutputType::Syphon && effectiveType == OutputType::Preview) {
            result.warnings.append(QStringLiteral("Syphon output is available only on macOS. Falling back to Preview."));
        }
        if (!sink) {
            result.warnings.append(QStringLiteral("Failed to create output sink: %1.").arg(outputTypeToDisplayName(requestedType)));
            return;
        }
        candidates.emplace_back(effectiveType, std::move(sink));
    };

    if (type == OutputType::NdiAndSpout) {
        addCandidate(OutputType::Ndi);
#if defined(Q_OS_WIN)
        addCandidate(OutputType::Spout);
#else
        result.warnings.append(QStringLiteral("Spout2 output is available only on Windows. Continuing with NDI only."));
#endif
    } else if (type == OutputType::NdiAndSyphon) {
        addCandidate(OutputType::Ndi);
#if defined(Q_OS_MACOS)
        addCandidate(OutputType::Syphon);
#else
        result.warnings.append(QStringLiteral("Syphon output is available only on macOS. Continuing with NDI only."));
#endif
    } else {
        addCandidate(type);
    }

    for (const QString& warning : std::as_const(result.warnings)) {
        Logger::instance().warning(warning);
        emit warningRaised(warning);
    }

    QList<OutputType> activeTypes;
    std::vector<std::unique_ptr<IOutputSink>> activeSinks;
    for (auto& candidate : candidates) {
        IOutputSink* sink = candidate.second.get();
        QList<QString> startWarnings;
        const QMetaObject::Connection warningCollector = connect(
            sink,
            &IOutputSink::warningRaised,
            this,
            [&startWarnings](const QString& message) {
                startWarnings.append(message);
            });

        connect(sink, &IOutputSink::warningRaised, this, [this](const QString& message) {
            Logger::instance().warning(message);
            emit warningRaised(message);
        });
        connect(sink, &IOutputSink::statusChanged, this, [this](const QString& message) {
            Logger::instance().info(message);
            emit statusChanged(message);
        });

        const bool started = sink->start(resolvedConfig);
        QObject::disconnect(warningCollector);
        result.warnings.append(startWarnings);
        if (!started) {
            const QString message = QStringLiteral("Output failed to start: %1 (%2)")
                                        .arg(resolvedConfig.sourceName, outputTypeToDisplayName(candidate.first));
            result.warnings.append(message);
            Logger::instance().warning(message);
            emit warningRaised(message);
            continue;
        }

        activeTypes.append(candidate.first);
        activeSinks.push_back(std::move(candidate.second));
    }

    if (activeSinks.empty()) {
        if (m_sourceLock) {
            m_sourceLock->unlock();
            m_sourceLock.reset();
        }
        return result;
    }

    result.started = true;
    result.effectiveType = combinedOutputType(activeTypes);
    m_activeSourceName = resolvedConfig.sourceName;
    m_activeOutputType = result.effectiveType;
    m_sinks = std::move(activeSinks);
    const VideoFrame blackFrame = initialBlackFrame(resolvedConfig);
    for (const std::unique_ptr<IOutputSink>& sink : m_sinks) {
        if (sink && sink->wantsInitialVideoFrame()) {
            sink->submitVideoFrame(blackFrame);
        }
    }

    const QString status = QStringLiteral("Output started: %1 (%2)")
                               .arg(m_activeSourceName, outputTypeToDisplayName(m_activeOutputType));
    Logger::instance().info(status);
    emit statusChanged(status);
    return result;
}

void OutputManager::stop()
{
    for (const std::unique_ptr<IOutputSink>& sink : m_sinks) {
        if (sink) {
            sink->stop();
        }
    }
    m_sinks.clear();
    if (m_sourceLock) {
        m_sourceLock->unlock();
        m_sourceLock.reset();
    }
    m_activeSourceName.clear();
    m_activeOutputType = OutputType::Preview;
}

QString OutputManager::activeSourceName() const
{
    return m_activeSourceName;
}

OutputType OutputManager::activeOutputType() const
{
    return m_activeOutputType;
}

IOutputSink* OutputManager::activeSink() const
{
    return m_sinks.empty() ? nullptr : m_sinks.front().get();
}

QString OutputManager::lockDirectory() const
{
    return m_lockDirectory;
}

void OutputManager::submitVideoFrame(const VideoFrame& frame)
{
    for (const std::unique_ptr<IOutputSink>& sink : m_sinks) {
        if (sink) {
            sink->submitVideoFrame(frame);
        }
    }
}

void OutputManager::submitReadbackVideoFrame(const VideoFrame& frame)
{
    for (const std::unique_ptr<IOutputSink>& sink : m_sinks) {
        if (sink && sink->wantsReadbackVideoFrame()) {
            sink->submitVideoFrame(frame);
        }
    }
}

void OutputManager::submitGpuVideoFrame(const GpuVideoFrame& frame)
{
    for (const std::unique_ptr<IOutputSink>& sink : m_sinks) {
        if (sink) {
            sink->submitGpuVideoFrame(frame);
        }
    }
}

void OutputManager::submitAudioFrame(const AudioFrame& frame)
{
    for (const std::unique_ptr<IOutputSink>& sink : m_sinks) {
        if (sink) {
            sink->submitAudioFrame(frame);
        }
    }
}

void OutputManager::releaseGpuResources()
{
    for (const std::unique_ptr<IOutputSink>& sink : m_sinks) {
        if (sink) {
            sink->releaseGpuResources();
        }
    }
}

std::unique_ptr<IOutputSink> OutputManager::createSink(OutputType type, OutputType* effectiveType) const
{
    if (effectiveType) {
        *effectiveType = type;
    }

    switch (type) {
    case OutputType::Preview:
        return std::make_unique<PreviewOutput>();
    case OutputType::Ndi:
#if FRAMEBRIDGE_WITH_NDI
        return std::make_unique<NdiOutput>();
#else
        return std::make_unique<StubNdiOutput>();
#endif
    case OutputType::Spout:
#if defined(Q_OS_WIN)
#if FRAMEBRIDGE_WITH_SPOUT2
        return std::make_unique<SpoutOutput>();
#else
        return std::make_unique<StubSpoutOutput>();
#endif
#else
        if (effectiveType) {
            *effectiveType = OutputType::Preview;
        }
        return std::make_unique<PreviewOutput>();
#endif
    case OutputType::Syphon:
#if defined(Q_OS_MACOS)
#if FRAMEBRIDGE_WITH_SYPHON
        return std::make_unique<SyphonOutput>();
#else
        return std::make_unique<StubSyphonOutput>();
#endif
#else
        if (effectiveType) {
            *effectiveType = OutputType::Preview;
        }
        return std::make_unique<PreviewOutput>();
#endif
    case OutputType::NdiAndSpout:
    case OutputType::NdiAndSyphon:
        break;
    }

    if (effectiveType) {
        *effectiveType = OutputType::Preview;
    }
    return std::make_unique<PreviewOutput>();
}

QString OutputManager::reserveUniqueSourceName(const QString& requestedName)
{
    const QString baseName = sanitizeSourceName(requestedName);
    if (!QDir().mkpath(m_lockDirectory)) {
        Logger::instance().warning(QStringLiteral("Output source lock directory is unavailable; using unreserved source name: %1").arg(baseName));
        return baseName;
    }

    for (int index = 1; index < 10000; ++index) {
        const QString candidate = index == 1
            ? baseName
            : QStringLiteral("%1-%2").arg(baseName).arg(index);
        const QString lockFilePath = QDir(m_lockDirectory).filePath(lockFileNameForSource(candidate));
        removeDeadProcessLockFile(lockFilePath);
        auto lock = std::make_unique<QLockFile>(lockFilePath);
        lock->setStaleLockTime(0);
        if (lock->tryLock(0)) {
            m_sourceLock = std::move(lock);
            return candidate;
        }
    }

    const QString fallback = QStringLiteral("%1-%2").arg(baseName).arg(QCoreApplication::applicationPid());
    const QString fallbackLockFilePath = QDir(m_lockDirectory).filePath(lockFileNameForSource(fallback));
    removeDeadProcessLockFile(fallbackLockFilePath);
    auto lock = std::make_unique<QLockFile>(fallbackLockFilePath);
    lock->setStaleLockTime(0);
    if (!lock->tryLock(0)) {
        Logger::instance().warning(QStringLiteral("Output source name lock could not be reserved; using unreserved source name: %1").arg(fallback));
        return fallback;
    }
    m_sourceLock = std::move(lock);
    return fallback;
}

QString OutputManager::lockFileNameForSource(const QString& sourceName)
{
    QString fileName = sourceName.toLower();
    fileName.replace(QRegularExpression(QStringLiteral(R"([^a-z0-9_.-])")), QStringLiteral("_"));
    fileName = fileName.left(80);

    const QByteArray digest = QCryptographicHash::hash(sourceName.toUtf8(), QCryptographicHash::Sha256)
                                  .toHex()
                                  .left(16);
    return QStringLiteral("%1-%2.lock").arg(fileName, QString::fromLatin1(digest));
}

} // namespace framebridge
