#include "framebridge/NdiOutput.h"

#ifndef NDILIB_CPP_DEFAULT_CONSTRUCTORS
#define NDILIB_CPP_DEFAULT_CONSTRUCTORS 0
#endif
#include <Processing.NDI.Lib.h>

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace framebridge {

namespace {

QStringList ndiLibraryNames()
{
    return {
#if defined(Q_OS_WIN)
        QStringLiteral("Processing.NDI.Lib.x64.dll"),
        QStringLiteral("Processing.NDI.Lib.x86.dll"),
#elif defined(Q_OS_MACOS)
        QStringLiteral("libndi.dylib"),
#else
        QStringLiteral("libndi.so.6"),
        QStringLiteral("libndi.so"),
#endif
    };
}

void appendAbsoluteLibrary(QStringList& candidates, const QString& path)
{
    if (path.trimmed().isEmpty()) {
        return;
    }

    const QFileInfo fileInfo(path);
    if (fileInfo.isAbsolute() && fileInfo.exists() && fileInfo.isFile()) {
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

    for (const QString& libraryName : ndiLibraryNames()) {
        appendAbsoluteLibrary(candidates, directory.filePath(libraryName));
    }
}

QStringList ndiLibraryCandidates()
{
    QStringList candidates;
    appendAbsoluteLibrary(candidates, qEnvironmentVariable("FRAMEBRIDGE_NDI_RUNTIME"));
#ifdef FRAMEBRIDGE_NDI_ROOT_HINT
    appendLibraryDirectory(candidates, QStringLiteral(FRAMEBRIDGE_NDI_ROOT_HINT));
#endif
    appendLibraryDirectory(candidates, qEnvironmentVariable("FRAMEBRIDGE_NDI_ROOT"));
    appendLibraryDirectory(candidates, qEnvironmentVariable("NDI_ROOT"));
    appendLibraryDirectory(candidates, qEnvironmentVariable("NDI_SDK_DIR"));
    appendLibraryDirectory(candidates, qEnvironmentVariable("NDI_SDK"));

    const QStringList roots = {
#ifdef FRAMEBRIDGE_NDI_ROOT_HINT
        QStringLiteral(FRAMEBRIDGE_NDI_ROOT_HINT),
#endif
        qEnvironmentVariable("FRAMEBRIDGE_NDI_ROOT"),
        qEnvironmentVariable("NDI_ROOT"),
        qEnvironmentVariable("NDI_SDK_DIR"),
        qEnvironmentVariable("NDI_SDK"),
    };
    for (const QString& root : roots) {
        appendLibraryDirectory(candidates, QDir(root).filePath(QStringLiteral("Bin/x64")));
        appendLibraryDirectory(candidates, QDir(root).filePath(QStringLiteral("Bin/x86")));
        appendLibraryDirectory(candidates, QDir(root).filePath(QStringLiteral("Redist")));
    }

    appendLibraryDirectory(candidates, QCoreApplication::applicationDirPath());
    candidates.append(QStringLiteral("Processing.NDI.Lib.x64"));
    candidates.append(QStringLiteral("Processing.NDI.Lib.x86"));
    candidates.append(QStringLiteral("ndi"));
    candidates.removeDuplicates();
    return candidates;
}

void frameRateRatio(double fps, int* numerator, int* denominator)
{
    const double safeFps = std::max(0.001, fps);
    constexpr int scale = 1000;
    *numerator = std::max(1, static_cast<int>(std::llround(safeFps * scale)));
    *denominator = scale;
}

} // namespace

NdiOutput::NdiOutput(QObject* parent)
    : IOutputSink(parent)
{
}

NdiOutput::~NdiOutput()
{
    stop();
    if (m_ndiInitialized && m_destroy) {
        m_destroy();
        m_ndiInitialized = false;
    }
}

QString NdiOutput::id() const
{
    return QStringLiteral("ndi");
}

QString NdiOutput::displayName() const
{
    return QStringLiteral("NDI");
}

bool NdiOutput::start(const OutputConfig& config)
{
    stop();

    if (!resolveSymbols()) {
        return false;
    }

    if (!m_ndiInitialized) {
        m_ndiInitialized = m_initialize();
        if (!m_ndiInitialized) {
            emit warningRaised(QStringLiteral("NDI runtime failed to initialize."));
            return false;
        }
    }

    m_sourceNameUtf8 = config.sourceName.toUtf8();
    m_fps = config.fps;
    frameRateRatio(m_fps, &m_frameRateN, &m_frameRateD);
    m_videoScratch[0].clear();
    m_videoScratch[1].clear();
    m_videoScratchIndex = 0;
    m_loggedFirstVideoFrame = false;
    m_loggedFirstAudioFrame = false;

    NDIlib_send_create_t createSettings{};
    createSettings.p_ndi_name = m_sourceNameUtf8.constData();
    createSettings.p_groups = nullptr;
    createSettings.clock_video = false;
    createSettings.clock_audio = false;

    m_sender = m_sendCreate(&createSettings);
    if (!m_sender) {
        emit warningRaised(QStringLiteral("Failed to create NDI sender '%1'.").arg(config.sourceName));
        return false;
    }

    emit statusChanged(QStringLiteral("NDI sender active: %1").arg(config.sourceName));
    return true;
}

void NdiOutput::stop()
{
    if (m_sender && m_sendDestroy) {
        if (m_sendVideoAsync) {
            m_sendVideoAsync(m_sender, nullptr);
        }
        m_sendDestroy(m_sender);
        m_sender = nullptr;
        m_videoScratch[0].clear();
        m_videoScratch[1].clear();
        emit statusChanged(QStringLiteral("NDI sender stopped."));
    }
}

void NdiOutput::submitVideoFrame(const VideoFrame& frame)
{
    if (!m_sender || frame.width <= 0 || frame.height <= 0) {
        return;
    }

    const qsizetype requiredBytes = static_cast<qsizetype>(frame.width) * frame.height * 4;
    if (frame.rgba.size() < requiredBytes) {
        return;
    }

    NDIlib_video_frame_v2_t videoFrame{};
    videoFrame.xres = frame.width;
    videoFrame.yres = frame.height;
    videoFrame.FourCC = NDIlib_FourCC_type_RGBA;
    videoFrame.frame_rate_N = m_frameRateN;
    videoFrame.frame_rate_D = m_frameRateD;
    videoFrame.picture_aspect_ratio = frame.height == 0 ? 0.0f : static_cast<float>(frame.width) / static_cast<float>(frame.height);
    videoFrame.frame_format_type = NDIlib_frame_format_type_progressive;
    videoFrame.timecode = NDIlib_send_timecode_synthesize;
    videoFrame.line_stride_in_bytes = frame.width * 4;
    videoFrame.p_metadata = nullptr;
    videoFrame.timestamp = 0;

    if (m_sendVideoAsync) {
        const int nextScratchIndex = 1 - m_videoScratchIndex;
        m_videoScratch[nextScratchIndex].resize(requiredBytes);
        std::memcpy(m_videoScratch[nextScratchIndex].data(), frame.rgba.constData(), static_cast<size_t>(requiredBytes));
        videoFrame.p_data = reinterpret_cast<uint8_t*>(m_videoScratch[nextScratchIndex].data());
        m_sendVideoAsync(m_sender, &videoFrame);
        m_videoScratchIndex = nextScratchIndex;
    } else {
        videoFrame.p_data = reinterpret_cast<uint8_t*>(const_cast<char*>(frame.rgba.constData()));
        m_sendVideo(m_sender, &videoFrame);
    }

    if (!m_loggedFirstVideoFrame) {
        emit statusChanged(QStringLiteral("NDI video frames sending: %1").arg(QString::fromUtf8(m_sourceNameUtf8)));
        m_loggedFirstVideoFrame = true;
    }
}

void NdiOutput::submitAudioFrame(const AudioFrame& frame)
{
    if (!m_sender || frame.sampleRate <= 0 || frame.channels <= 0 || frame.interleavedFloat32.isEmpty()) {
        return;
    }

    const qsizetype sampleSize = static_cast<qsizetype>(sizeof(float));
    const qsizetype totalSamples = frame.interleavedFloat32.size() / sampleSize;
    const int samplesPerChannel = static_cast<int>(totalSamples / frame.channels);
    if (samplesPerChannel <= 0) {
        return;
    }

    m_audioScratch.resize(static_cast<qsizetype>(samplesPerChannel) * frame.channels * sampleSize);
    const float* interleaved = reinterpret_cast<const float*>(frame.interleavedFloat32.constData());
    float* planar = reinterpret_cast<float*>(m_audioScratch.data());
    for (int channel = 0; channel < frame.channels; ++channel) {
        for (int sample = 0; sample < samplesPerChannel; ++sample) {
            planar[channel * samplesPerChannel + sample] = interleaved[sample * frame.channels + channel];
        }
    }

    NDIlib_audio_frame_v3_t audioFrame{};
    audioFrame.sample_rate = frame.sampleRate;
    audioFrame.no_channels = frame.channels;
    audioFrame.no_samples = samplesPerChannel;
    audioFrame.timecode = NDIlib_send_timecode_synthesize;
    audioFrame.FourCC = NDIlib_FourCC_type_FLTP;
    audioFrame.p_data = reinterpret_cast<uint8_t*>(m_audioScratch.data());
    audioFrame.channel_stride_in_bytes = samplesPerChannel * static_cast<int>(sampleSize);
    audioFrame.p_metadata = nullptr;
    audioFrame.timestamp = 0;

    m_sendAudio(m_sender, &audioFrame);
    if (!m_loggedFirstAudioFrame) {
        emit statusChanged(QStringLiteral("NDI audio frames sending: %1").arg(QString::fromUtf8(m_sourceNameUtf8)));
        m_loggedFirstAudioFrame = true;
    }
}

bool NdiOutput::wantsReadbackVideoFrame() const
{
    return true;
}

bool NdiOutput::loadLibrary()
{
    if (m_library.isLoaded()) {
        return true;
    }

    const QStringList candidates = ndiLibraryCandidates();
    for (const QString& candidate : candidates) {
        m_library.setFileName(candidate);
        if (m_library.load()) {
            emit statusChanged(QStringLiteral("Loaded NDI runtime: %1").arg(candidate));
            return true;
        }
    }

    emit warningRaised(QStringLiteral("Failed to load NDI runtime. Tried: %1").arg(candidates.join(QStringLiteral(", "))));
    return false;
}

bool NdiOutput::resolveSymbols()
{
    if (m_symbolsResolved) {
        return true;
    }

    if (!loadLibrary()) {
        return false;
    }

#define FRAMEBRIDGE_RESOLVE_NDI(name, member) \
    member = reinterpret_cast<decltype(member)>(m_library.resolve(name)); \
    if (!(member)) { \
        emit warningRaised(QStringLiteral("NDI runtime symbol not found: %1").arg(QStringLiteral(name))); \
        return false; \
    }

    FRAMEBRIDGE_RESOLVE_NDI("NDIlib_initialize", m_initialize)
    FRAMEBRIDGE_RESOLVE_NDI("NDIlib_destroy", m_destroy)
    FRAMEBRIDGE_RESOLVE_NDI("NDIlib_send_create", m_sendCreate)
    FRAMEBRIDGE_RESOLVE_NDI("NDIlib_send_destroy", m_sendDestroy)
    FRAMEBRIDGE_RESOLVE_NDI("NDIlib_send_send_video_v2", m_sendVideo)
    FRAMEBRIDGE_RESOLVE_NDI("NDIlib_send_send_audio_v3", m_sendAudio)

#undef FRAMEBRIDGE_RESOLVE_NDI

    m_sendVideoAsync = reinterpret_cast<SendVideoV2Fn>(m_library.resolve("NDIlib_send_send_video_async_v2"));
    if (m_sendVideoAsync) {
        emit statusChanged(QStringLiteral("NDI async video sender available."));
    }

    m_symbolsResolved = true;
    return true;
}

} // namespace framebridge
