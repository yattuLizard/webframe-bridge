#pragma once

#include "framebridge/IOutputSink.h"

#include <QList>
#include <QObject>
#include <QString>

#include <memory>
#include <vector>

class QLockFile;

namespace framebridge {

struct OutputStartResult {
    bool started = false;
    OutputType requestedType = OutputType::Preview;
    OutputType effectiveType = OutputType::Preview;
    QString sourceName;
    QList<QString> warnings;
};

class OutputManager : public QObject {
    Q_OBJECT

public:
    explicit OutputManager(QObject* parent = nullptr, QString lockDirectory = QString());
    ~OutputManager() override;

    OutputStartResult start(OutputType type, const OutputConfig& config);
    void stop();

    QString activeSourceName() const;
    OutputType activeOutputType() const;
    IOutputSink* activeSink() const;
    QString lockDirectory() const;
    void submitVideoFrame(const VideoFrame& frame);
    void submitReadbackVideoFrame(const VideoFrame& frame);
    void submitGpuVideoFrame(const GpuVideoFrame& frame);
    void submitAudioFrame(const AudioFrame& frame);
    void releaseGpuResources();

signals:
    void warningRaised(const QString& message);
    void statusChanged(const QString& message);

private:
    std::unique_ptr<IOutputSink> createSink(OutputType type, OutputType* effectiveType) const;
    QString reserveUniqueSourceName(const QString& requestedName);
    static QString lockFileNameForSource(const QString& sourceName);

    QString m_lockDirectory;
    std::unique_ptr<QLockFile> m_sourceLock;
    std::vector<std::unique_ptr<IOutputSink>> m_sinks;
    QString m_activeSourceName;
    OutputType m_activeOutputType = OutputType::Preview;
};

} // namespace framebridge
