#pragma once

#include "framebridge/IOutputSink.h"

#include <array>

#include <QByteArray>
#include <QLibrary>

namespace framebridge {

class NdiOutput final : public IOutputSink {
    Q_OBJECT

public:
    explicit NdiOutput(QObject* parent = nullptr);
    ~NdiOutput() override;

    QString id() const override;
    QString displayName() const override;
    bool start(const OutputConfig& config) override;
    void stop() override;
    void submitVideoFrame(const VideoFrame& frame) override;
    void submitAudioFrame(const AudioFrame& frame) override;
    bool wantsReadbackVideoFrame() const override;

private:
    bool loadLibrary();
    bool resolveSymbols();

    using NdiSendInstance = void*;
    using InitializeFn = bool (*)();
    using DestroyFn = void (*)();
    using SendCreateFn = NdiSendInstance (*)(const void*);
    using SendDestroyFn = void (*)(NdiSendInstance);
    using SendVideoV2Fn = void (*)(NdiSendInstance, const void*);
    using SendAudioV3Fn = void (*)(NdiSendInstance, const void*);

    QLibrary m_library;
    QByteArray m_sourceNameUtf8;
    QByteArray m_audioScratch;
    std::array<QByteArray, 2> m_videoScratch;
    NdiSendInstance m_sender = nullptr;
    double m_fps = 30.0;
    int m_frameRateN = 30000;
    int m_frameRateD = 1000;
    int m_videoScratchIndex = 0;
    bool m_symbolsResolved = false;
    bool m_ndiInitialized = false;
    bool m_loggedFirstVideoFrame = false;
    bool m_loggedFirstAudioFrame = false;

    InitializeFn m_initialize = nullptr;
    DestroyFn m_destroy = nullptr;
    SendCreateFn m_sendCreate = nullptr;
    SendDestroyFn m_sendDestroy = nullptr;
    SendVideoV2Fn m_sendVideo = nullptr;
    SendVideoV2Fn m_sendVideoAsync = nullptr;
    SendAudioV3Fn m_sendAudio = nullptr;
};

} // namespace framebridge
