#pragma once

#include <QFile>
#include <QObject>
#include <QString>

namespace framebridge {

class Logger : public QObject {
    Q_OBJECT

public:
    enum class Level {
        Debug,
        Info,
        Warning,
        Error
    };
    Q_ENUM(Level)

    static Logger& instance();

    void initialize(const QString& applicationName = QStringLiteral("WebFrameBridge"));
    QString logFilePath() const;

    void debug(const QString& message);
    void info(const QString& message);
    void warning(const QString& message);
    void error(const QString& message);

signals:
    void messageLogged(framebridge::Logger::Level level, const QString& message);

private:
    explicit Logger(QObject* parent = nullptr);

    void write(Level level, const QString& message);
    static QString levelName(Level level);

    QFile m_file;
    QString m_logFilePath;
    bool m_initialized = false;
};

} // namespace framebridge
