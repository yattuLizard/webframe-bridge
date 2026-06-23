#include "framebridge/Logger.h"

#include <QDateTime>
#include <QDir>
#include <QStandardPaths>
#include <QTextStream>

#include <cstdio>

namespace framebridge {

Logger& Logger::instance()
{
    static Logger logger;
    return logger;
}

Logger::Logger(QObject* parent)
    : QObject(parent)
{
}

void Logger::initialize(const QString& applicationName)
{
    if (m_initialized) {
        return;
    }

    QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (base.isEmpty()) {
        base = QDir::homePath() + QStringLiteral("/.local/share/") + applicationName;
    }

    QDir dir(base);
    dir.mkpath(QStringLiteral("logs"));
    m_logFilePath = dir.filePath(QStringLiteral("logs/WebFrameBridge.log"));
    m_file.setFileName(m_logFilePath);
    m_file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text);
    m_initialized = true;
    info(QStringLiteral("Logger initialized: %1").arg(m_logFilePath));
}

QString Logger::logFilePath() const
{
    return m_logFilePath;
}

void Logger::debug(const QString& message)
{
    write(Level::Debug, message);
}

void Logger::info(const QString& message)
{
    write(Level::Info, message);
}

void Logger::warning(const QString& message)
{
    write(Level::Warning, message);
}

void Logger::error(const QString& message)
{
    write(Level::Error, message);
}

void Logger::write(Level level, const QString& message)
{
    if (!m_initialized) {
        initialize();
    }

    const QString line = QStringLiteral("%1 [%2] %3")
                             .arg(QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs),
                                  levelName(level),
                                  message);

    QTextStream stderrStream(stderr);
    stderrStream << line << Qt::endl;

    if (m_file.isOpen()) {
        QTextStream fileStream(&m_file);
        fileStream << line << Qt::endl;
        m_file.flush();
    }

    emit messageLogged(level, message);
}

QString Logger::levelName(Level level)
{
    switch (level) {
    case Level::Debug:
        return QStringLiteral("DEBUG");
    case Level::Info:
        return QStringLiteral("INFO");
    case Level::Warning:
        return QStringLiteral("WARN");
    case Level::Error:
        return QStringLiteral("ERROR");
    }

    return QStringLiteral("INFO");
}

} // namespace framebridge
