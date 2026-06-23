#pragma once

#include <QByteArray>
#include <QLibrary>
#include <QList>
#include <QObject>
#include <QString>

class QWidget;

namespace framebridge {

class MpvPlayer : public QObject {
    Q_OBJECT

public:
    explicit MpvPlayer(QObject* parent = nullptr);
    ~MpvPlayer() override;

    bool initialize(QWidget* videoWidget);
    bool isAvailable() const;
    QString backendDescription() const;
    double playbackPositionSeconds() const;

public slots:
    bool load(const QString& url);
    void play();
    void pause();
    void stop();
    void setVolume(int volume);
    void setMuted(bool muted);
    void setLooping(bool looping);

signals:
    void warningRaised(const QString& message);
    void statusChanged(const QString& message);

private:
    using MpvHandle = void;
    using MpvCreateFn = MpvHandle* (*)();
    using MpvInitializeFn = int (*)(MpvHandle*);
    using MpvTerminateDestroyFn = void (*)(MpvHandle*);
    using MpvSetOptionStringFn = int (*)(MpvHandle*, const char*, const char*);
    using MpvGetPropertyFn = int (*)(MpvHandle*, const char*, int, void*);
    using MpvSetPropertyFn = int (*)(MpvHandle*, const char*, int, void*);
    using MpvSetPropertyStringFn = int (*)(MpvHandle*, const char*, const char*);
    using MpvCommandFn = int (*)(MpvHandle*, const char**);
    using MpvErrorStringFn = const char* (*)(int);

    enum MpvFormat {
        MpvFormatNone = 0,
        MpvFormatString = 1,
        MpvFormatFlag = 3,
        MpvFormatInt64 = 4,
        MpvFormatDouble = 5
    };

    bool loadLibrary();
    bool resolveSymbols();
    bool ensureInitialized();
    bool command(const QList<QByteArray>& arguments);
    bool getDoubleProperty(const char* name, double* value) const;
    bool setFlagProperty(const char* name, bool value);
    bool setDoubleProperty(const char* name, double value);
    bool setStringProperty(const char* name, const QByteArray& value);
    QString errorText(int code) const;
    static bool looksLikeYouTubeUrl(const QString& url);
    static bool hasYoutubeResolver();

    QWidget* m_videoWidget = nullptr;
    QLibrary m_library;
    MpvHandle* m_handle = nullptr;
    bool m_symbolsResolved = false;
    bool m_initialized = false;

    MpvCreateFn m_mpvCreate = nullptr;
    MpvInitializeFn m_mpvInitialize = nullptr;
    MpvTerminateDestroyFn m_mpvTerminateDestroy = nullptr;
    MpvSetOptionStringFn m_mpvSetOptionString = nullptr;
    MpvGetPropertyFn m_mpvGetProperty = nullptr;
    MpvSetPropertyFn m_mpvSetProperty = nullptr;
    MpvSetPropertyStringFn m_mpvSetPropertyString = nullptr;
    MpvCommandFn m_mpvCommand = nullptr;
    MpvErrorStringFn m_mpvErrorString = nullptr;
};

} // namespace framebridge
