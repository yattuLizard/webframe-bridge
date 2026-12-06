#pragma once

#include <QByteArray>
#include <QMetaType>
#include <QString>

#include <optional>

namespace framebridge {

enum class OutputType {
    Preview,
    Ndi,
    Spout,
    NdiAndSpout,
    Syphon,
    NdiAndSyphon
};

struct OutputConfig {
    QString sourceName = QStringLiteral("WebFrameBridge");
    int width = 1920;
    int height = 1080;
    double fps = 30.0;
    bool audioEnabled = true;
};

struct VideoFrame {
    int width = 0;
    int height = 0;
    QByteArray rgba;
    qint64 ptsUsec = 0;
};

struct GpuVideoFrame {
    unsigned int textureId = 0;
    unsigned int textureTarget = 0;
    unsigned int hostFramebufferId = 0;
    int width = 0;
    int height = 0;
    bool invert = true;
    qint64 ptsUsec = 0;
};

struct AudioFrame {
    int sampleRate = 48000;
    int channels = 2;
    QByteArray interleavedFloat32;
    qint64 ptsUsec = 0;
};

QString outputTypeToString(OutputType type);
QString outputTypeToDisplayName(OutputType type);
std::optional<OutputType> outputTypeFromString(const QString& value);
QString sanitizeSourceName(const QString& value);

} // namespace framebridge

Q_DECLARE_METATYPE(framebridge::OutputType)
Q_DECLARE_METATYPE(framebridge::VideoFrame)
Q_DECLARE_METATYPE(framebridge::GpuVideoFrame)
Q_DECLARE_METATYPE(framebridge::AudioFrame)
