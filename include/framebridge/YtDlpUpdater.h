#pragma once

#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <QString>

class QNetworkAccessManager;
class QNetworkReply;
class QProcess;

namespace framebridge {

// Checks the installed yt-dlp version against the latest GitHub release and
// runs yt-dlp's own self-updater (`yt-dlp -U`), which downloads the release
// and verifies its checksum before replacing the executable.
class YtDlpUpdater : public QObject {
    Q_OBJECT

public:
    enum class State {
        Idle,
        Checking,
        Updating,
    };
    Q_ENUM(State)

    explicit YtDlpUpdater(QObject* parent = nullptr);
    ~YtDlpUpdater() override;

    QString executablePath() const;
    QString installedVersion() const;
    QString latestVersion() const;
    State state() const;
    bool isBusy() const;
    bool updateAvailable() const;

    void checkForUpdates();
    void update();

    static QString findExecutable();
    static bool isYtDlpExecutable(const QString& path);
    static QString parseVersionOutput(const QString& output);
    static QString parseLatestReleaseTag(const QByteArray& json);
    // Returns <0 if left is older, 0 if equal, >0 if left is newer.
    static int compareVersions(const QString& left, const QString& right);

signals:
    void stateChanged(framebridge::YtDlpUpdater::State state);
    void checkFinished(bool ok, const QString& message);
    void updateFinished(bool ok, const QString& message);
    void outputReceived(const QString& text);

private:
    void setState(State state);
    void startVersionQuery();
    void startLatestQuery();
    void finishCheckIfReady();
    void handleUpdateProcessFinished(int exitCode);

    QNetworkAccessManager* m_network = nullptr;
    QPointer<QNetworkReply> m_latestReply;
    QPointer<QProcess> m_process;
    QString m_executablePath;
    QString m_installedVersion;
    QString m_latestVersion;
    QString m_checkError;
    bool m_versionQueryDone = false;
    bool m_latestQueryDone = false;
    QString m_updateOutput;
    State m_state = State::Idle;
};

} // namespace framebridge
