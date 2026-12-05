#include "framebridge/YtDlpUpdater.h"

#include "framebridge/Logger.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStringList>
#include <QTimer>
#include <QUrl>

#include <algorithm>

namespace framebridge {

namespace {

constexpr int kVersionTimeoutMs = 20000;
constexpr int kUpdateTimeoutMs = 300000;
constexpr int kNetworkTimeoutMs = 20000;

const char* kLatestReleaseApiUrl = "https://api.github.com/repos/yt-dlp/yt-dlp/releases/latest";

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

QString processOutputText(QProcess* process)
{
    return QString::fromLocal8Bit(process->readAllStandardOutput())
        + QString::fromLocal8Bit(process->readAllStandardError());
}

} // namespace

YtDlpUpdater::YtDlpUpdater(QObject* parent)
    : QObject(parent)
    , m_network(new QNetworkAccessManager(this))
{
    m_executablePath = findExecutable();
}

YtDlpUpdater::~YtDlpUpdater()
{
    if (m_process) {
        m_process->disconnect(this);
        m_process->kill();
        m_process->waitForFinished(2000);
    }
    if (m_latestReply) {
        m_latestReply->disconnect(this);
        m_latestReply->abort();
    }
}

QString YtDlpUpdater::executablePath() const
{
    return m_executablePath;
}

QString YtDlpUpdater::installedVersion() const
{
    return m_installedVersion;
}

QString YtDlpUpdater::latestVersion() const
{
    return m_latestVersion;
}

YtDlpUpdater::State YtDlpUpdater::state() const
{
    return m_state;
}

bool YtDlpUpdater::isBusy() const
{
    return m_state != State::Idle;
}

bool YtDlpUpdater::updateAvailable() const
{
    return !m_installedVersion.isEmpty()
        && !m_latestVersion.isEmpty()
        && compareVersions(m_installedVersion, m_latestVersion) < 0;
}

void YtDlpUpdater::checkForUpdates()
{
    if (isBusy()) {
        return;
    }

    m_executablePath = findExecutable();
    m_installedVersion.clear();
    m_latestVersion.clear();
    m_checkError.clear();
    m_versionQueryDone = false;
    m_latestQueryDone = false;
    setState(State::Checking);

    if (m_executablePath.isEmpty()) {
        m_versionQueryDone = true;
        m_checkError = QStringLiteral("yt-dlp was not found. Place yt-dlp next to the app or set FRAMEBRIDGE_YTDLP.");
    } else {
        startVersionQuery();
    }
    startLatestQuery();
}

void YtDlpUpdater::update()
{
    if (isBusy()) {
        return;
    }

    m_executablePath = findExecutable();
    if (m_executablePath.isEmpty()) {
        emit updateFinished(false, QStringLiteral("yt-dlp was not found."));
        return;
    }
    if (!isYtDlpExecutable(m_executablePath)) {
        emit updateFinished(false, QStringLiteral("Self-update is only supported for yt-dlp, not %1.")
                                       .arg(QFileInfo(m_executablePath).fileName()));
        return;
    }

    const QFileInfo directoryInfo(QFileInfo(m_executablePath).absolutePath());
    if (!directoryInfo.isWritable()) {
        emit updateFinished(false, QStringLiteral("The yt-dlp folder is not writable: %1. Move the app to a writable folder or update yt-dlp manually.")
                                       .arg(QDir::toNativeSeparators(directoryInfo.absoluteFilePath())));
        return;
    }

    setState(State::Updating);
    m_updateOutput.clear();
    Logger::instance().info(QStringLiteral("Updating yt-dlp: %1 -U").arg(m_executablePath));

    auto* process = new QProcess(this);
    m_process = process;
    process->setProcessChannelMode(QProcess::MergedChannels);
    connect(process, &QProcess::readyReadStandardOutput, this, [this, process]() {
        const QString text = QString::fromLocal8Bit(process->readAllStandardOutput());
        m_updateOutput += text;
        emit outputReceived(text);
    });
    connect(process, &QProcess::finished, this, [this, process](int exitCode, QProcess::ExitStatus exitStatus) {
        const QString rest = QString::fromLocal8Bit(process->readAllStandardOutput());
        if (!rest.isEmpty()) {
            m_updateOutput += rest;
            emit outputReceived(rest);
        }
        process->deleteLater();
        m_process.clear();
        handleUpdateProcessFinished(exitStatus == QProcess::NormalExit ? exitCode : -1);
    });
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) {
            return;
        }
        process->deleteLater();
        m_process.clear();
        setState(State::Idle);
        emit updateFinished(false, QStringLiteral("Failed to start yt-dlp: %1").arg(process->errorString()));
    });
    QTimer::singleShot(kUpdateTimeoutMs, process, [process]() {
        if (process->state() != QProcess::NotRunning) {
            process->kill();
        }
    });

    process->start(m_executablePath, { QStringLiteral("--ignore-config"), QStringLiteral("-U") });
}

QString YtDlpUpdater::findExecutable()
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
        appendAbsoluteExecutable(candidates, QStandardPaths::findExecutable(executableName));
    }

    return candidates.isEmpty() ? QString() : candidates.first();
}

bool YtDlpUpdater::isYtDlpExecutable(const QString& path)
{
    const QString name = QFileInfo(path).completeBaseName();
    return name.compare(QStringLiteral("yt-dlp"), Qt::CaseInsensitive) == 0;
}

QString YtDlpUpdater::parseVersionOutput(const QString& output)
{
    static const QRegularExpression versionPattern(QStringLiteral("(\\d{4}\\.\\d{1,2}\\.\\d{1,2}(?:\\.\\d+)?)"));
    const QRegularExpressionMatch match = versionPattern.match(output);
    return match.hasMatch() ? match.captured(1) : QString();
}

QString YtDlpUpdater::parseLatestReleaseTag(const QByteArray& json)
{
    const QJsonDocument document = QJsonDocument::fromJson(json);
    if (!document.isObject()) {
        return QString();
    }
    return parseVersionOutput(document.object().value(QStringLiteral("tag_name")).toString());
}

int YtDlpUpdater::compareVersions(const QString& left, const QString& right)
{
    const QStringList leftParts = left.trimmed().split(QLatin1Char('.'), Qt::SkipEmptyParts);
    const QStringList rightParts = right.trimmed().split(QLatin1Char('.'), Qt::SkipEmptyParts);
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

void YtDlpUpdater::setState(State state)
{
    if (m_state == state) {
        return;
    }
    m_state = state;
    emit stateChanged(state);
}

void YtDlpUpdater::startVersionQuery()
{
    auto* process = new QProcess(this);
    m_process = process;
    connect(process, &QProcess::finished, this, [this, process](int exitCode, QProcess::ExitStatus exitStatus) {
        const QString output = processOutputText(process);
        process->deleteLater();
        m_process.clear();

        m_installedVersion = parseVersionOutput(output);
        if (exitStatus != QProcess::NormalExit || exitCode != 0 || m_installedVersion.isEmpty()) {
            const QString detail = output.trimmed().isEmpty() ? QStringLiteral("no output") : output.trimmed();
            m_checkError = QStringLiteral("Could not read the yt-dlp version (%1).").arg(detail);
        }
        m_versionQueryDone = true;
        finishCheckIfReady();
    });
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) {
            return;
        }
        process->deleteLater();
        m_process.clear();
        m_checkError = QStringLiteral("Failed to start yt-dlp: %1").arg(process->errorString());
        m_versionQueryDone = true;
        finishCheckIfReady();
    });
    QTimer::singleShot(kVersionTimeoutMs, process, [process]() {
        if (process->state() != QProcess::NotRunning) {
            process->kill();
        }
    });

    process->start(m_executablePath, { QStringLiteral("--ignore-config"), QStringLiteral("--version") });
}

void YtDlpUpdater::startLatestQuery()
{
    QNetworkRequest request(QUrl(QString::fromLatin1(kLatestReleaseApiUrl)));
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("WebFrameBridge/%1").arg(QStringLiteral(FRAMEBRIDGE_VERSION)));
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setTransferTimeout(kNetworkTimeoutMs);

    QNetworkReply* reply = m_network->get(request);
    m_latestReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        m_latestReply.clear();

        if (reply->error() != QNetworkReply::NoError) {
            const QString message = QStringLiteral("Could not fetch the latest yt-dlp release: %1").arg(reply->errorString());
            m_checkError = m_checkError.isEmpty() ? message : m_checkError + QLatin1Char('\n') + message;
        } else {
            m_latestVersion = parseLatestReleaseTag(reply->readAll());
            if (m_latestVersion.isEmpty()) {
                const QString message = QStringLiteral("The latest yt-dlp release response could not be parsed.");
                m_checkError = m_checkError.isEmpty() ? message : m_checkError + QLatin1Char('\n') + message;
            }
        }
        m_latestQueryDone = true;
        finishCheckIfReady();
    });
}

void YtDlpUpdater::finishCheckIfReady()
{
    if (!m_versionQueryDone || !m_latestQueryDone || m_state != State::Checking) {
        return;
    }

    setState(State::Idle);

    if (!m_checkError.isEmpty()) {
        Logger::instance().warning(QStringLiteral("yt-dlp update check failed: %1").arg(m_checkError));
        emit checkFinished(false, m_checkError);
        return;
    }

    QString message;
    if (updateAvailable()) {
        message = QStringLiteral("A newer yt-dlp is available: %1 -> %2").arg(m_installedVersion, m_latestVersion);
    } else {
        message = QStringLiteral("yt-dlp is up to date (%1).").arg(m_installedVersion);
    }
    Logger::instance().info(message);
    emit checkFinished(true, message);
}

void YtDlpUpdater::handleUpdateProcessFinished(int exitCode)
{
    // yt-dlp's exit code after a successful self-update is not guaranteed to be 0,
    // so confirm the result by reading the installed version again.
    auto* process = new QProcess(this);
    m_process = process;
    connect(process, &QProcess::finished, this, [this, process, exitCode](int, QProcess::ExitStatus) {
        const QString versionOutput = processOutputText(process);
        process->deleteLater();
        m_process.clear();

        const QString previousVersion = m_installedVersion;
        const QString newVersion = parseVersionOutput(versionOutput);
        if (!newVersion.isEmpty()) {
            m_installedVersion = newVersion;
        }
        setState(State::Idle);

        const bool upToDateMessage = m_updateOutput.contains(QStringLiteral("is up to date"), Qt::CaseInsensitive);
        const bool reachedLatest = !newVersion.isEmpty()
            && (m_latestVersion.isEmpty() || compareVersions(newVersion, m_latestVersion) >= 0);
        const bool versionChanged = !newVersion.isEmpty() && !previousVersion.isEmpty()
            && compareVersions(newVersion, previousVersion) > 0;
        const bool ok = !newVersion.isEmpty() && (reachedLatest || upToDateMessage || versionChanged);

        QString message;
        if (ok) {
            message = versionChanged
                ? QStringLiteral("yt-dlp was updated to %1.").arg(newVersion)
                : QStringLiteral("yt-dlp is up to date (%1).").arg(newVersion);
            Logger::instance().info(message);
        } else {
            message = QStringLiteral("yt-dlp update failed (exit code %1). See the output for details.").arg(exitCode);
            Logger::instance().warning(QStringLiteral("%1\n%2").arg(message, m_updateOutput.trimmed()));
        }
        emit updateFinished(ok, message);
    });
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) {
            return;
        }
        process->deleteLater();
        m_process.clear();
        setState(State::Idle);
        emit updateFinished(false, QStringLiteral("yt-dlp could not be started after the update: %1").arg(process->errorString()));
    });
    QTimer::singleShot(kVersionTimeoutMs, process, [process]() {
        if (process->state() != QProcess::NotRunning) {
            process->kill();
        }
    });

    process->start(m_executablePath, { QStringLiteral("--ignore-config"), QStringLiteral("--version") });
}

} // namespace framebridge
