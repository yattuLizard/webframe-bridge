#include "framebridge/CommandLineOptions.h"
#include "framebridge/ConfigStore.h"
#include "framebridge/FfmpegPlaybackController.h"
#include "framebridge/LicenseDialog.h"
#include "framebridge/LocalAudioOutput.h"
#include "framebridge/NdiRuntimeLocator.h"
#include "framebridge/OutputManager.h"
#include "framebridge/AudioVideoSynchronizer.h"
#include "framebridge/YoutubeResolverOptions.h"
#include "framebridge/YtDlpUpdater.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include <cstring>

using namespace framebridge;

class ProjectTests final : public QObject {
    Q_OBJECT

private slots:
    void versionMacroIsDefined()
    {
        QVERIFY(!QStringLiteral(FRAMEBRIDGE_VERSION).isEmpty());
    }

    void commandLineParsesAllOptions()
    {
        QString error;
        const CommandLineParseResult result = parseCommandLine({
            QStringLiteral("WebFrameBridge"),
            QStringLiteral("--url"),
            QStringLiteral("https://example.com/live.m3u8"),
            QStringLiteral("--name"),
            QStringLiteral("Program"),
            QStringLiteral("--output"),
            QStringLiteral("ndi"),
            QStringLiteral("--width"),
            QStringLiteral("1280"),
            QStringLiteral("--height"),
            QStringLiteral("720"),
            QStringLiteral("--fps"),
            QStringLiteral("59.94"),
            QStringLiteral("--autoplay"),
            QStringLiteral("--loop"),
            QStringLiteral("--audio"),
            QStringLiteral("off"),
        }, &error);

        QVERIFY2(error.isEmpty(), qPrintable(error));

        AppOptions options = defaultAppOptions();
        result.overrides.apply(options);

        QCOMPARE(options.url, QStringLiteral("https://example.com/live.m3u8"));
        QCOMPARE(options.sourceName, QStringLiteral("Program"));
        QCOMPARE(static_cast<int>(options.outputType), static_cast<int>(OutputType::Ndi));
        QCOMPARE(options.width, 1280);
        QCOMPARE(options.height, 720);
        QVERIFY(qAbs(options.fps - 59.94) < 0.0001);
        QVERIFY(options.autoplay);
        QVERIFY(options.loop);
        QVERIFY(!options.audioEnabled);
    }

    void commandLineParsesCombinedOutput()
    {
        QString error;
        const CommandLineParseResult result = parseCommandLine({
            QStringLiteral("WebFrameBridge"),
            QStringLiteral("--output"),
            QStringLiteral("ndi-spout"),
        }, &error);

        QVERIFY2(error.isEmpty(), qPrintable(error));

        AppOptions options = defaultAppOptions();
        result.overrides.apply(options);

        QCOMPARE(static_cast<int>(options.outputType), static_cast<int>(OutputType::NdiAndSpout));
        QCOMPARE(outputTypeToString(options.outputType), QStringLiteral("ndi-spout"));
        QCOMPARE(outputTypeToDisplayName(options.outputType), QStringLiteral("NDI + Spout2"));
    }

    void commandLineParsesSyphonOutputs()
    {
        QString error;
        const CommandLineParseResult result = parseCommandLine({
            QStringLiteral("WebFrameBridge"),
            QStringLiteral("--output"),
            QStringLiteral("ndi-syphon"),
        }, &error);

        QVERIFY2(error.isEmpty(), qPrintable(error));

        AppOptions options = defaultAppOptions();
        result.overrides.apply(options);

        QCOMPARE(static_cast<int>(options.outputType), static_cast<int>(OutputType::NdiAndSyphon));
        QCOMPARE(outputTypeToString(options.outputType), QStringLiteral("ndi-syphon"));
        QCOMPARE(outputTypeToDisplayName(options.outputType), QStringLiteral("NDI + Syphon"));

        QCOMPARE(outputTypeFromString(QStringLiteral(" Syphon ")).value_or(OutputType::Preview), OutputType::Syphon);
        QCOMPARE(outputTypeFromString(QStringLiteral("syphon+ndi")).value_or(OutputType::Preview), OutputType::NdiAndSyphon);
        QCOMPARE(outputTypeToDisplayName(OutputType::Syphon), QStringLiteral("Syphon"));
        // "both" and "all" keep meaning NDI + Spout2 for existing configurations.
        QCOMPARE(outputTypeFromString(QStringLiteral("both")).value_or(OutputType::Preview), OutputType::NdiAndSpout);
    }

    void commandLineRejectsInvalidOutput()
    {
        QString error;
        parseCommandLine({
            QStringLiteral("WebFrameBridge"),
            QStringLiteral("--output"),
            QStringLiteral("invalid"),
        }, &error);

        QVERIFY(error.contains(QStringLiteral("--output")));
    }

    void configRoundTripsJson()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        ConfigStore store(dir.filePath(QStringLiteral("settings.json")));
        AppOptions options = defaultAppOptions();
        options.url = QStringLiteral("https://example.com/video.mp4");
        options.sourceName = QStringLiteral("Stage");
        options.outputType = OutputType::NdiAndSpout;
        options.width = 3840;
        options.height = 2160;
        options.fps = 60.0;
        options.autoplay = true;
        options.loop = true;
        options.audioEnabled = false;

        QString error;
        QVERIFY2(store.save(options, &error), qPrintable(error));

        const AppOptions loaded = store.load(defaultAppOptions(), &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(loaded.url, options.url);
        QCOMPARE(loaded.sourceName, options.sourceName);
        QCOMPARE(static_cast<int>(loaded.outputType), static_cast<int>(options.outputType));
        QCOMPARE(loaded.width, options.width);
        QCOMPARE(loaded.height, options.height);
        QVERIFY(qAbs(loaded.fps - options.fps) < 0.0001);
        QCOMPARE(loaded.autoplay, options.autoplay);
        QCOMPARE(loaded.loop, options.loop);
        QCOMPARE(loaded.audioEnabled, options.audioEnabled);
    }

    void configInvalidJsonReturnsFallbackAndError()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString path = dir.filePath(QStringLiteral("settings.json"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QVERIFY(file.write(QByteArrayLiteral("{ invalid json")) > 0);
        file.close();

        ConfigStore store(path);
        AppOptions fallback = defaultAppOptions();
        fallback.sourceName = QStringLiteral("FallbackName");

        QString error;
        const AppOptions loaded = store.load(fallback, &error);
        QVERIFY(error.contains(QStringLiteral("Invalid settings JSON")));
        QCOMPARE(loaded.sourceName, fallback.sourceName);
    }

    void ffmpegPlaybackControllerStoresNormalizedOptions()
    {
        FfmpegPlaybackController controller;
        FfmpegPlaybackOptions options;
        options.width = -1;
        options.height = 0;
        options.fps = -10.0;
        options.loop = true;
        options.audioEnabled = false;
        options.audioSampleRate = 0;
        options.audioChannels = -2;

        QVERIFY(controller.load(QStringLiteral(" https://example.com/video.mp4 "), options));
        QVERIFY(controller.isLoaded());
        QVERIFY(!controller.isPlaying());

        const FfmpegPlaybackOptions loaded = controller.options();
        QCOMPARE(loaded.url, QStringLiteral("https://example.com/video.mp4"));
        QCOMPARE(loaded.width, 1);
        QCOMPARE(loaded.height, 1);
        QVERIFY(qAbs(loaded.fps - 30.0) < 0.0001);
        QVERIFY(loaded.loop);
        QVERIFY(!loaded.audioEnabled);
        QCOMPARE(loaded.audioSampleRate, 1);
        QCOMPARE(loaded.audioChannels, 1);

        controller.setFormat(1280, 720, 59.94);
        controller.setLoop(false);
        controller.setAudioEnabled(true);
        QVERIFY(controller.seek(12.5));

        const FfmpegPlaybackOptions updated = controller.options();
        QCOMPARE(updated.width, 1280);
        QCOMPARE(updated.height, 720);
        QVERIFY(qAbs(updated.fps - 59.94) < 0.0001);
        QVERIFY(!updated.loop);
        QVERIFY(updated.audioEnabled);
        QVERIFY(qAbs(controller.currentPositionSeconds() - 12.5) < 0.0001);
    }

    void ffmpegPlaybackControllerTracksManualSeekPosition()
    {
        FfmpegPlaybackController controller;
        QVERIFY(!controller.seek(4.0));

        FfmpegPlaybackOptions options;
        options.audioEnabled = false;
        QVERIFY(controller.load(QStringLiteral("https://example.com/video.mp4"), options));
        QCOMPARE(controller.durationSeconds(), 0.0);

        QSignalSpy positionSpy(&controller, &FfmpegPlaybackController::positionChanged);
        QVERIFY(controller.seek(4.25));
        QVERIFY(qAbs(controller.currentPositionSeconds() - 4.25) < 0.0001);

        controller.stop();
        QCOMPARE(controller.currentPositionSeconds(), 0.0);
        QVERIFY(positionSpy.count() >= 2);
    }

    void audioVideoSynchronizerHoldsAudioUntilVideoCatchesUp()
    {
        AudioVideoSynchronizer synchronizer;
        synchronizer.reset(true);

        AudioFrame firstAudio;
        firstAudio.ptsUsec = 0;
        AudioFrame secondAudio;
        secondAudio.ptsUsec = AudioVideoSynchronizer::AudioLeadUsec + 1;

        QVERIFY(synchronizer.submitAudioFrame(firstAudio).isEmpty());
        QVERIFY(synchronizer.submitAudioFrame(secondAudio).isEmpty());
        QCOMPARE(synchronizer.pendingAudioFrameCount(), 2);

        VideoFrame firstVideo;
        firstVideo.ptsUsec = 0;
        const QList<AudioFrame> firstReady = synchronizer.submitVideoFrame(firstVideo);
        QCOMPARE(firstReady.size(), 1);
        QCOMPARE(firstReady.first().ptsUsec, firstAudio.ptsUsec);
        QCOMPARE(synchronizer.pendingAudioFrameCount(), 1);

        VideoFrame secondVideo;
        secondVideo.ptsUsec = 1;
        const QList<AudioFrame> secondReady = synchronizer.submitVideoFrame(secondVideo);
        QCOMPARE(secondReady.size(), 1);
        QCOMPARE(secondReady.first().ptsUsec, secondAudio.ptsUsec);
        QCOMPARE(synchronizer.pendingAudioFrameCount(), 0);
    }

    void audioVideoSynchronizerPassesAudioThroughWhenDisabled()
    {
        AudioVideoSynchronizer synchronizer;
        synchronizer.reset(false);

        AudioFrame audio;
        audio.ptsUsec = 1234;
        const QList<AudioFrame> ready = synchronizer.submitAudioFrame(audio);
        QCOMPARE(ready.size(), 1);
        QCOMPARE(ready.first().ptsUsec, audio.ptsUsec);
        QCOMPARE(synchronizer.pendingAudioFrameCount(), 0);
    }

    void youtubeResolverOptionsUseNoCookieRetriesAndEnvOverride()
    {
        const QByteArray previous = qgetenv("FRAMEBRIDGE_YTDLP_EXTRACTOR_ARGS");
        qunsetenv("FRAMEBRIDGE_YTDLP_EXTRACTOR_ARGS");

        const QStringList attempts = youtubeExtractorArgAttempts();
        QVERIFY(attempts.size() > 1);
        QVERIFY(attempts.first().contains(QStringLiteral("youtube:player_client=")));
        // android_vr https formats need a GVS PO token and return HTTP 403, so it must not be tried first.
        QVERIFY(!attempts.first().contains(QStringLiteral("android_vr")));
        QVERIFY(youtubeMpvLogLooksRetryable(QStringLiteral("HTTP error 403")));
        QVERIFY(youtubeMpvLogLooksRetryable(QStringLiteral("https: HTTP error 403 Forbidden")));
        QVERIFY(youtubeMpvLogLooksRetryable(QStringLiteral("Server returned 403 Forbidden (access denied)")));
        QVERIFY(!youtubeMpvLogLooksRetryable(QStringLiteral("HTTP error 404 Not Found")));

        const QString formatSelector = youtubeMpvFormatSelector();
        QVERIFY(formatSelector.contains(QStringLiteral("vcodec^=avc1")));
        QVERIFY(formatSelector.contains(QStringLiteral("height<=1080")));
        QVERIFY(!formatSelector.contains(QStringLiteral("av01")));

        const QStringList arguments = youtubeNoCookieArguments(attempts.first());
        QVERIFY(arguments.contains(QStringLiteral("--no-cookies")));
        QVERIFY(arguments.contains(QStringLiteral("--no-cookies-from-browser")));
        QVERIFY(arguments.contains(QStringLiteral("--extractor-args")));
        QVERIFY(youtubeErrorLooksRetryableNoCookie(QStringLiteral("Sign in to confirm you're not a bot.")));

        // The bundled Node.js is passed to yt-dlp so YouTube's JavaScript challenges can be solved.
        const QByteArray previousNode = qgetenv("FRAMEBRIDGE_NODE");
        QTemporaryDir nodeDir;
        QVERIFY(nodeDir.isValid());
        QFile nodeFile(nodeDir.filePath(QStringLiteral("node.exe")));
        QVERIFY(nodeFile.open(QIODevice::WriteOnly));
        nodeFile.close();
        qputenv("FRAMEBRIDGE_NODE", QDir::toNativeSeparators(nodeFile.fileName()).toLocal8Bit());
        const QString nodePath = QDir::toNativeSeparators(QFileInfo(nodeFile.fileName()).absoluteFilePath());
        QCOMPARE(youtubeJsRuntimeExecutable(), nodePath);
        const QStringList withNode = youtubeNoCookieArguments(attempts.first());
        QVERIFY(withNode.contains(QStringLiteral("--js-runtimes")));
        QVERIFY(withNode.contains(QStringLiteral("node:%1").arg(nodePath)));
        QVERIFY(youtubeNoCookieMpvRawOptions(attempts.first()).contains(QStringLiteral("js-runtimes=node:%1").arg(nodePath)));
        QCOMPARE(youtubeJsRuntimeName(QStringLiteral("C:/tools/deno.exe")), QStringLiteral("deno"));
        QCOMPARE(youtubeJsRuntimeName(QStringLiteral("C:/tools/node.exe")), QStringLiteral("node"));
        if (previousNode.isNull()) {
            qunsetenv("FRAMEBRIDGE_NODE");
        } else {
            qputenv("FRAMEBRIDGE_NODE", previousNode);
        }

        const QStringList mpvRawOptions = youtubeNoCookieMpvRawOptions(attempts.first());
        QVERIFY(mpvRawOptions.contains(QStringLiteral("no-cookies=")));
        QVERIFY(mpvRawOptions.contains(QStringLiteral("no-cookies-from-browser=")));
        QVERIFY(mpvRawOptions.contains(QStringLiteral("extractor-args=%1").arg(attempts.first())));

        qputenv("FRAMEBRIDGE_YTDLP_EXTRACTOR_ARGS", "youtube:player_client=testclient");
        QCOMPARE(youtubeExtractorArgAttempts(), QStringList({ QStringLiteral("youtube:player_client=testclient") }));

        if (previous.isNull()) {
            qunsetenv("FRAMEBRIDGE_YTDLP_EXTRACTOR_ARGS");
        } else {
            qputenv("FRAMEBRIDGE_YTDLP_EXTRACTOR_ARGS", previous);
        }
    }

    void ytDlpUpdaterParsesAndComparesVersions()
    {
        QCOMPARE(YtDlpUpdater::parseVersionOutput(QStringLiteral("2026.11.23\r\n")), QStringLiteral("2026.11.23"));
        QCOMPARE(YtDlpUpdater::parseVersionOutput(QStringLiteral("stable@2026.06.09 from yt-dlp/yt-dlp")), QStringLiteral("2026.06.09"));
        QCOMPARE(YtDlpUpdater::parseVersionOutput(QStringLiteral("2026.11.23.123456")), QStringLiteral("2026.11.23.123456"));
        QVERIFY(YtDlpUpdater::parseVersionOutput(QStringLiteral("not a version")).isEmpty());

        QCOMPARE(YtDlpUpdater::parseLatestReleaseTag(QByteArrayLiteral(R"({"tag_name":"2026.11.23","name":"yt-dlp 2026.11.23"})")),
                 QStringLiteral("2026.11.23"));
        QVERIFY(YtDlpUpdater::parseLatestReleaseTag(QByteArrayLiteral("{}")).isEmpty());
        QVERIFY(YtDlpUpdater::parseLatestReleaseTag(QByteArrayLiteral("not json")).isEmpty());

        QVERIFY(YtDlpUpdater::compareVersions(QStringLiteral("2026.06.09"), QStringLiteral("2026.11.23")) < 0);
        QVERIFY(YtDlpUpdater::compareVersions(QStringLiteral("2026.11.23"), QStringLiteral("2026.11.23")) == 0);
        QVERIFY(YtDlpUpdater::compareVersions(QStringLiteral("2026.11.23.1"), QStringLiteral("2026.11.23")) > 0);
        QVERIFY(YtDlpUpdater::compareVersions(QStringLiteral("2027.01.02"), QStringLiteral("2026.12.31")) > 0);

        QVERIFY(YtDlpUpdater::isYtDlpExecutable(QStringLiteral("C:/app/yt-dlp/yt-dlp.exe")));
        QVERIFY(YtDlpUpdater::isYtDlpExecutable(QStringLiteral("/usr/bin/yt-dlp")));
        QVERIFY(!YtDlpUpdater::isYtDlpExecutable(QStringLiteral("C:/tools/youtube-dl.exe")));
    }

    void ndiRuntimeLocatorFindsInstalledRuntimeAndPrefersNewest()
    {
        // The NDI Runtime installer exposes its folder only through NDI_RUNTIME_DIR_V6.
        QTemporaryDir runtimeDir;
        QVERIFY(runtimeDir.isValid());
#if defined(Q_OS_WIN)
        const QString libraryName = QStringLiteral("Processing.NDI.Lib.x64.dll");
#elif defined(Q_OS_MACOS)
        const QString libraryName = QStringLiteral("libndi.dylib");
#else
        const QString libraryName = QStringLiteral("libndi.so.6");
#endif
        QFile library(runtimeDir.filePath(libraryName));
        QVERIFY(library.open(QIODevice::WriteOnly));
        library.write("placeholder");
        library.close();

        const QByteArray previous = qgetenv("NDI_RUNTIME_DIR_V6");
        qputenv("NDI_RUNTIME_DIR_V6", QDir::toNativeSeparators(runtimeDir.path()).toLocal8Bit());

        const QList<NdiRuntimeCandidate> runtimes = findNdiRuntimes();
        bool foundInstalled = false;
        for (const NdiRuntimeCandidate& runtime : runtimes) {
            if (QFileInfo(runtime.path) == QFileInfo(library.fileName())) {
                foundInstalled = true;
                QCOMPARE(runtime.source, QStringLiteral("Installed NDI Runtime"));
            }
        }
        QVERIFY(foundInstalled);
        QVERIFY(ndiRuntimeLoadOrder().contains(QDir::toNativeSeparators(QFileInfo(library.fileName()).absoluteFilePath())));

        if (previous.isNull()) {
            qunsetenv("NDI_RUNTIME_DIR_V6");
        } else {
            qputenv("NDI_RUNTIME_DIR_V6", previous);
        }

        QVERIFY(compareNdiRuntimeVersions(QStringLiteral("6.4.0.0"), QStringLiteral("6.3.2.0")) > 0);
        QVERIFY(compareNdiRuntimeVersions(QStringLiteral("6.3.2.0"), QStringLiteral("6.3.2.0")) == 0);
        QVERIFY(compareNdiRuntimeVersions(QString(), QStringLiteral("6.3.2.0")) < 0);

        NdiRuntimeCandidate bundled;
        bundled.path = QStringLiteral("C:/app/Processing.NDI.Lib.x64.dll");
        bundled.version = QStringLiteral("6.3.2.0");
        NdiRuntimeCandidate installed;
        installed.path = QStringLiteral("C:/NDI/Processing.NDI.Lib.x64.dll");
        installed.version = QStringLiteral("6.4.0.0");
        NdiRuntimeCandidate overridden;
        overridden.path = QStringLiteral("C:/override/Processing.NDI.Lib.x64.dll");
        overridden.version = QStringLiteral("6.0.0.0");
        overridden.explicitOverride = true;

        const QStringList newestFirst = ndiRuntimeLoadOrder({ bundled, installed });
        QCOMPARE(newestFirst.value(0), installed.path);
        QCOMPARE(newestFirst.value(1), bundled.path);

        const QStringList overrideFirst = ndiRuntimeLoadOrder({ bundled, installed, overridden });
        QCOMPARE(overrideFirst.value(0), overridden.path);

        QVERIFY(ndiRuntimeDownloadUrl().startsWith(QStringLiteral("http://ndi.link/NDIRedistV6")));
    }

    void ndiRuntimeVersionIsReadFromEmbeddedVersionString()
    {
#if defined(Q_OS_WIN)
        QSKIP("Windows reads the NDI runtime version from the DLL version resource.");
#else
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        QFile library(dir.filePath(QStringLiteral("libndi.dylib")));
        QVERIFY(library.open(QIODevice::WriteOnly));
        QByteArray contents(4096, '\x7f');
        contents.append(QByteArrayLiteral("NDI SDK is not a version string"));
        contents.append('\0');
        contents.append(QByteArrayLiteral("NDI SDK APPLE 14:03:05 Nov 17 2026 6.4.0.2"));
        contents.append('\0');
        contents.append(QByteArray(512, '\0'));
        library.write(contents);
        library.close();
        QCOMPARE(ndiRuntimeFileVersion(library.fileName()), QStringLiteral("6.4.0.2"));

        QFile other(dir.filePath(QStringLiteral("other.dylib")));
        QVERIFY(other.open(QIODevice::WriteOnly));
        other.write(QByteArray(1024, 'x'));
        other.close();
        QVERIFY(ndiRuntimeFileVersion(other.fileName()).isEmpty());
        QVERIFY(ndiRuntimeFileVersion(dir.filePath(QStringLiteral("missing.dylib"))).isEmpty());
#endif
    }

    void licenseResourcesAreEmbedded()
    {
        const QString applicationLicense = LicenseDialog::applicationLicenseText();
        QVERIFY(applicationLicense.contains(QStringLiteral("Apache License")));
        QVERIFY(applicationLicense.contains(QStringLiteral("Version 2.0")));

        const QString thirdPartyNotices = LicenseDialog::thirdPartyNoticesText();
        QVERIFY(thirdPartyNotices.contains(QStringLiteral("Qt")));
        QVERIFY(thirdPartyNotices.contains(QStringLiteral("ffmpeg")));
        QVERIFY(thirdPartyNotices.contains(QStringLiteral("NDI")));
        QVERIFY(thirdPartyNotices.contains(QStringLiteral("Spout2")));
        QVERIFY(thirdPartyNotices.contains(QStringLiteral("app/ffmpeg/ffmpeg.exe")));
        QVERIFY(thirdPartyNotices.contains(QStringLiteral("--disable-gpl")));
        QVERIFY(!thirdPartyNotices.contains(QStringLiteral("ライセンスメモ")));
        // The official Windows yt-dlp.exe is PyInstaller-bundled and distributed under GPLv3+.
        QVERIFY(thirdPartyNotices.contains(QStringLiteral("GPL-3.0-or-later")));
        QVERIFY(thirdPartyNotices.contains(QStringLiteral("licenses/yt-dlp/THIRD_PARTY_LICENSES.txt")));
        QVERIFY(thirdPartyNotices.contains(QStringLiteral("BUNDLED-PACKAGES.txt")));
        QVERIFY(thirdPartyNotices.contains(QStringLiteral("NDI SDK headers")));

        const QString sourceOffer = LicenseDialog::sourceOfferText();
        QVERIFY(sourceOffer.contains(QStringLiteral("Source code")));
        QVERIFY(sourceOffer.contains(QStringLiteral("Qt 6.8.3")));
        QVERIFY(sourceOffer.contains(QStringLiteral("runtime-manifest.json")));
        QVERIFY(!sourceOffer.contains(QStringLiteral("繝")));
        QVERIFY(sourceOffer.contains(QStringLiteral("yt-dlp/yt-dlp-<version>.tar.gz")));
        QVERIFY(sourceOffer.contains(QStringLiteral("msys2-sources/")));
        QVERIFY(sourceOffer.contains(QStringLiteral("## Written offer")));
        QVERIFY(sourceOffer.contains(QStringLiteral("third-party-source.zip")));
        QVERIFY(sourceOffer.contains(QStringLiteral("gcc-qt-toolchain/")));
        QVERIFY(thirdPartyNotices.contains(QStringLiteral("licenses/node/LICENSE")));
        // D3Dcompiler_47.dll and the Mesa software OpenGL fallback are not redistributed.
        QVERIFY(!thirdPartyNotices.contains(QStringLiteral("opengl32sw.dll")));
        QVERIFY(!thirdPartyNotices.contains(QStringLiteral("uses Qt-provided dynamic FFmpeg backend files")));

        const QString ndiNotice = LicenseDialog::bundledLicenseText(QStringLiteral("NDI-Runtime-Notice.txt"));
        QVERIFY(ndiNotice.contains(QStringLiteral("Terms that apply to the NDI components")));
        QVERIFY(ndiNotice.contains(QStringLiteral("Copyright (C) 2023-2026 Vizrt NDI AB")));

        const QString lgpl3 = LicenseDialog::bundledLicenseText(QStringLiteral("LGPL-3.0.txt"));
        QVERIFY(lgpl3.contains(QStringLiteral("GNU LESSER GENERAL PUBLIC LICENSE")));

        const QString spoutLicense = LicenseDialog::bundledLicenseText(QStringLiteral("Spout2-BSD-2-Clause.txt"));
        QVERIFY(spoutLicense.contains(QStringLiteral("BSD 2-Clause License")));

        const QString syphonLicense = LicenseDialog::bundledLicenseText(QStringLiteral("Syphon-BSD-3-Clause.txt"));
        QVERIFY(syphonLicense.contains(QStringLiteral("Syphon Framework License")));
        QVERIFY(syphonLicense.contains(QStringLiteral("Neither the name of the Syphon Project")));
        QVERIFY(thirdPartyNotices.contains(QStringLiteral("licenses/Syphon-BSD-3-Clause.txt")));
        QVERIFY(thirdPartyNotices.contains(QStringLiteral("licenses/Homebrew/BUNDLED-PACKAGES.txt")));
        QVERIFY(sourceOffer.contains(QStringLiteral("macos-lgpl-runtime-source.zip")));
        QVERIFY(sourceOffer.contains(QStringLiteral("homebrew-sources/")));
    }

    void publicReleasePolicyDocumentsLgplRuntimeGate()
    {
        const QString policyPath = QStringLiteral(FRAMEBRIDGE_SOURCE_DIR) + QStringLiteral("/docs/public-release.md");
        QFile policyFile(policyPath);
        QVERIFY2(policyFile.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(policyPath));

        const QString policy = QString::fromUtf8(policyFile.readAll());
        QVERIFY(policy.contains(QStringLiteral("LGPL 構成として自前ビルドした runtime")));
        QVERIFY(policy.contains(QStringLiteral("scripts/build-lgpl-runtimes-windows.ps1")));
        QVERIFY(policy.contains(QStringLiteral("MSYS2 MinGW64 DLL")));
        QVERIFY(policy.contains(QStringLiteral("licenses/MSYS2-MinGW64/")));
        QVERIFY(policy.contains(QStringLiteral("--disable-gpl")));
        QVERIFY(policy.contains(QStringLiteral("-Dgpl=false")));
        QVERIFY(policy.contains(QStringLiteral("private DLL 名")));
        QVERIFY(policy.contains(QStringLiteral("NDI runtime DLL")));
        QVERIFY(!policy.contains(QStringLiteral("繝")));
        QVERIFY(!policy.contains(QStringLiteral("郢")));

        const QString packageScriptPath = QStringLiteral(FRAMEBRIDGE_SOURCE_DIR)
            + QStringLiteral("/scripts/package-public-release-windows.ps1");
        QFile packageScript(packageScriptPath);
        QVERIFY2(packageScript.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(packageScriptPath));

        const QString packageScriptText = QString::fromUtf8(packageScript.readAll());
        QVERIFY(packageScriptText.contains(QStringLiteral("Copy-ImportedDllDependencies")));
        QVERIFY(packageScriptText.contains(QStringLiteral("Copy-YtDlpRuntime")));
        QVERIFY(packageScriptText.contains(QStringLiteral("Copy-YtDlpLicenseMaterial")));
        QVERIFY(packageScriptText.contains(QStringLiteral("Copy-NodeRuntime")));
        QVERIFY(packageScriptText.contains(QStringLiteral("Get-Msys2BundledPackages")));
        QVERIFY(packageScriptText.contains(QStringLiteral("Get-Msys2SourcePackages")));
        QVERIFY(packageScriptText.contains(QStringLiteral("BUNDLED-PACKAGES.txt")));
        QVERIFY(packageScriptText.contains(QStringLiteral("Copy-Spout2Runtime")));
        QVERIFY(packageScriptText.contains(QStringLiteral("Test-NoForbiddenRuntimeDependencyNames")));
        QVERIFY(packageScriptText.contains(QStringLiteral("Test-RuntimeArtifactHashes")));
        QVERIFY(packageScriptText.contains(QStringLiteral("Test-NoForbiddenReleaseStrings")));
        QVERIFY(packageScriptText.contains(QStringLiteral(".release-forbidden-strings.txt")));
        QVERIFY(packageScriptText.contains(QStringLiteral("Update-CopiedDependencyHashes")));
        QVERIFY(packageScriptText.contains(QStringLiteral("Test-RuntimeSourceCommits")));
        QVERIFY(packageScriptText.contains(QStringLiteral("Test-YtDlpOfficialHash")));
        QVERIFY(packageScriptText.contains(QStringLiteral("Test-Msys2SourceSignature")));
        // The temporary git config holds local paths and must stay out of the source ZIP.
        QVERIFY(packageScriptText.contains(QStringLiteral("WebFrameBridge-gitconfig-")));
        QVERIFY(packageScriptText.contains(QStringLiteral("Replace-QtFfmpegMediaRuntime")));
        QVERIFY(packageScriptText.contains(QStringLiteral("Enable-PrivateMingwRuntimeAliases")));
        QVERIFY(packageScriptText.contains(QStringLiteral("Rename-ImportedDllNameInBinary")));
        QVERIFY(packageScriptText.contains(QStringLiteral("Test-RootMpvFfmpegRuntimeAlignment")));
        QVERIFY(packageScriptText.contains(QStringLiteral("Test-PrivateMingwRuntimeImports")));
        QVERIFY(packageScriptText.contains(QStringLiteral("qt_ffmpeg_media_runtime")));
        QVERIFY(packageScriptText.contains(QStringLiteral("private_mingw_runtime")));
        QVERIFY(packageScriptText.contains(QStringLiteral("ffmpeg_runtime_alignment")));
        QVERIFY(packageScriptText.contains(QStringLiteral("private_mingw_runtime_imports")));
        QVERIFY(packageScriptText.contains(QStringLiteral("ConvertTo-PublicJsonValue")));
        QVERIFY(packageScriptText.contains(QStringLiteral("MakeRelativeUri")));
        QVERIFY(packageScriptText.contains(QStringLiteral("SourcePackageName")));
        QVERIFY(packageScriptText.contains(QStringLiteral("IncludeNdiRuntime")));

        const QString cmakeListsPath = QStringLiteral(FRAMEBRIDGE_SOURCE_DIR)
            + QStringLiteral("/CMakeLists.txt");
        QFile cmakeLists(cmakeListsPath);
        QVERIFY2(cmakeLists.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(cmakeListsPath));
        const QString cmakeListsText = QString::fromUtf8(cmakeLists.readAll());
        QVERIFY(!cmakeListsText.contains(QStringLiteral("FRAMEBRIDGE_NDI_ROOT_HINT")));
        QVERIFY(!cmakeListsText.contains(QStringLiteral("FRAMEBRIDGE_SPOUT2_ROOT_HINT")));

        const QString runtimeBuildScriptPath = QStringLiteral(FRAMEBRIDGE_SOURCE_DIR)
            + QStringLiteral("/scripts/build-lgpl-runtimes-windows.ps1");
        QFile runtimeBuildScript(runtimeBuildScriptPath);
        QVERIFY2(runtimeBuildScript.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(runtimeBuildScriptPath));

        const QString runtimeBuildScriptText = QString::fromUtf8(runtimeBuildScript.readAll());
        QVERIFY(runtimeBuildScriptText.contains(QStringLiteral("mingw-w64-x86_64-lua51")));
        QVERIFY(runtimeBuildScriptText.contains(QStringLiteral("-Dlua=lua5.1")));
        QVERIFY(runtimeBuildScriptText.contains(QStringLiteral("Test-PathWithinRoot")));
        QVERIFY(!runtimeBuildScriptText.contains(QStringLiteral("-Dlua=disabled")));
        QVERIFY(!runtimeBuildScriptText.contains(QStringLiteral("workRootFull.StartsWith")));
        // libmpv embeds its meson options; a neutral prefix keeps local paths out of the DLL.
        QVERIFY(runtimeBuildScriptText.contains(QStringLiteral("--prefix=/ \"${MPV_MESON_OPTIONS[@]}\"")));
        QVERIFY(runtimeBuildScriptText.contains(QStringLiteral("--destdir \"$PREFIX\"")));
        QVERIFY(!runtimeBuildScriptText.contains(QStringLiteral("--prefix=\"$PREFIX\"")));

        const QString mpvRenderWidgetPath = QStringLiteral(FRAMEBRIDGE_SOURCE_DIR)
            + QStringLiteral("/src/MpvRenderWidget.cpp");
        QFile mpvRenderWidget(mpvRenderWidgetPath);
        QVERIFY2(mpvRenderWidget.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(mpvRenderWidgetPath));
        const QString mpvRenderWidgetText = QString::fromUtf8(mpvRenderWidget.readAll());
        QVERIFY(mpvRenderWidgetText.contains(QStringLiteral("SetDllDirectoryW")));
        QVERIFY(mpvRenderWidgetText.contains(QStringLiteral("mpv_request_log_messages")));
        QVERIFY(mpvRenderWidgetText.contains(QStringLiteral("mpv_wait_event")));
        QVERIFY(mpvRenderWidgetText.contains(QStringLiteral("mpv_set_option")));
        QVERIFY(mpvRenderWidgetText.contains(QStringLiteral("ytdl-raw-options")));
        QVERIFY(mpvRenderWidgetText.contains(QStringLiteral("ytdl-format")));
        QVERIFY(mpvRenderWidgetText.contains(QStringLiteral("hwdec")));
        QVERIFY(mpvRenderWidgetText.contains(QStringLiteral("\"no\"")));
        QVERIFY(mpvRenderWidgetText.contains(QStringLiteral("MpvFormatNodeMap")));
        QVERIFY(mpvRenderWidgetText.contains(QStringLiteral("youtubeNoCookieMpvRawOptions")));
        QVERIFY(mpvRenderWidgetText.contains(QStringLiteral("youtubeMpvFormatSelector")));

        const QString thumbnailerPath = QStringLiteral(FRAMEBRIDGE_SOURCE_DIR)
            + QStringLiteral("/src/FfmpegThumbnailer.cpp");
        QFile thumbnailer(thumbnailerPath);
        QVERIFY2(thumbnailer.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(thumbnailerPath));
        const QString thumbnailerText = QString::fromUtf8(thumbnailer.readAll());
        QVERIFY(thumbnailerText.contains(QStringLiteral("youtubeMpvFormatSelector")));
        QVERIFY(thumbnailerText.contains(QStringLiteral("Thumbnail preview timed out.")));

        const QString mainWindowPath = QStringLiteral(FRAMEBRIDGE_SOURCE_DIR)
            + QStringLiteral("/src/MainWindow.cpp");
        QFile mainWindow(mainWindowPath);
        QVERIFY2(mainWindow.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(mainWindowPath));
        const QString mainWindowText = QString::fromUtf8(mainWindow.readAll());
        QVERIFY(mainWindowText.contains(QStringLiteral("if (!m_options.url.isEmpty())")));
        QVERIFY(mainWindowText.contains(QStringLiteral("const bool shouldStartPlayback = m_options.autoplay")));
        QVERIFY(mainWindowText.contains(QStringLiteral("loadCurrentUrl(shouldStartPlayback)")));
        QVERIFY(!mainWindowText.contains(QStringLiteral("!m_options.url.isEmpty() && m_options.autoplay")));
    }

    void macosReleasePolicyDocumentsLgplRuntimeGate()
    {
        const auto readSource = [](const QString& relativePath) {
            QFile file(QStringLiteral(FRAMEBRIDGE_SOURCE_DIR) + QLatin1Char('/') + relativePath);
            if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
                return QString();
            }
            return QString::fromUtf8(file.readAll());
        };

        const QString policy = readSource(QStringLiteral("docs/public-release.md"));
        QVERIFY(policy.contains(QStringLiteral("## macOS")));
        QVERIFY(policy.contains(QStringLiteral("scripts/build-lgpl-runtimes-macos.sh")));
        QVERIFY(policy.contains(QStringLiteral("scripts/collect-third-party-sources-macos.py")));
        QVERIFY(policy.contains(QStringLiteral("licenses/Homebrew/BUNDLED-PACKAGES.txt")));
        QVERIFY(policy.contains(QStringLiteral("libndi.dylib")));
        QVERIFY(policy.contains(QStringLiteral("NSLocalNetworkUsageDescription")));

        const QString buildDoc = readSource(QStringLiteral("docs/build.md"));
        QVERIFY(buildDoc.contains(QStringLiteral("scripts/fetch-syphon-macos.sh")));
        QVERIFY(buildDoc.contains(QStringLiteral("scripts/package-public-release-macos.py")));
        QVERIFY(buildDoc.contains(QStringLiteral("-DFRAMEBRIDGE_WITH_SYPHON=ON")));

        const QString runtimeScript = readSource(QStringLiteral("scripts/build-lgpl-runtimes-macos.sh"));
        QVERIFY(runtimeScript.contains(QStringLiteral("--disable-gpl")));
        QVERIFY(runtimeScript.contains(QStringLiteral("--disable-nonfree")));
        QVERIFY(runtimeScript.contains(QStringLiteral("--disable-autodetect")));
        QVERIFY(runtimeScript.contains(QStringLiteral("-Dgpl=false")));
        QVERIFY(runtimeScript.contains(QStringLiteral("GNU Lesser General Public License")));
        QVERIFY(runtimeScript.contains(QStringLiteral("runtime-manifest.json")));

        const QString packageScript = readSource(QStringLiteral("scripts/package-public-release-macos.py"));
        QVERIFY(packageScript.contains(QStringLiteral("def license_allows_redistribution")));
        QVERIFY(packageScript.contains(QStringLiteral("def test_homebrew_licenses")));
        QVERIFY(packageScript.contains(QStringLiteral("def parse_spdx_expression")));
        QVERIFY(packageScript.contains(QStringLiteral("REVIEWED_HOMEBREW_LICENSES")));
        QVERIFY(packageScript.contains(QStringLiteral("EXCLUDED_QT_PLUGINS")));
        QVERIFY(packageScript.contains(QStringLiteral("virtualkeyboard")));
        QVERIFY(packageScript.contains(QStringLiteral("def test_no_forbidden_dependencies")));
        QVERIFY(packageScript.contains(QStringLiteral("def test_ffmpeg_alignment")));
        QVERIFY(packageScript.contains(QStringLiteral("def test_no_forbidden_release_strings")));
        QVERIFY(packageScript.contains(QStringLiteral(".release-forbidden-strings.txt")));
        QVERIFY(packageScript.contains(QStringLiteral("BUNDLED-PACKAGES.txt")));
        QVERIFY(packageScript.contains(QStringLiteral("libndi_licenses.txt")));
        QVERIFY(packageScript.contains(QStringLiteral("--include-ndi-runtime")));

        const QString sourceScript = readSource(QStringLiteral("scripts/collect-third-party-sources-macos.py"));
        QVERIFY(sourceScript.contains(QStringLiteral("--build-from-source")));
        QVERIFY(sourceScript.contains(QStringLiteral("mutagen")));
        QVERIFY(sourceScript.contains(QStringLiteral("SHASUMS256.txt")));

        const QString syphonScript = readSource(QStringLiteral("scripts/fetch-syphon-macos.sh"));
        QVERIFY(syphonScript.contains(QStringLiteral("SYPHON_COMMIT=")));
        QVERIFY(syphonScript.contains(QStringLiteral("License.txt")));

        const QString plist = readSource(QStringLiteral("cmake/MacOSXBundleInfo.plist.in"));
        QVERIFY(plist.contains(QStringLiteral("NSLocalNetworkUsageDescription")));
        QVERIFY(plist.contains(QStringLiteral("_ndi._tcp")));
    }

    void localAudioOutputScalesFloatFrames()
    {
        AudioFrame frame;
        frame.sampleRate = 48000;
        frame.channels = 2;
        const float samples[] = {1.0F, -0.5F, 0.25F, -0.125F};
        frame.interleavedFloat32.resize(static_cast<int>(sizeof(samples)));
        std::memcpy(frame.interleavedFloat32.data(), samples, sizeof(samples));

        const AudioFrame halfVolume = LocalAudioOutput::scaledFrame(frame, 50, false);
        const float* halfSamples = reinterpret_cast<const float*>(halfVolume.interleavedFloat32.constData());
        QCOMPARE(halfSamples[0], 0.5F);
        QCOMPARE(halfSamples[1], -0.25F);
        QCOMPARE(halfSamples[2], 0.125F);
        QCOMPARE(halfSamples[3], -0.0625F);

        const AudioFrame muted = LocalAudioOutput::scaledFrame(frame, 100, true);
        const float* mutedSamples = reinterpret_cast<const float*>(muted.interleavedFloat32.constData());
        QCOMPARE(mutedSamples[0], 0.0F);
        QCOMPARE(mutedSamples[1], 0.0F);
        QCOMPARE(mutedSamples[2], 0.0F);
        QCOMPARE(mutedSamples[3], 0.0F);
    }

    void outputManagerDeduplicatesSourceNames()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        OutputConfig config;
        config.sourceName = QStringLiteral("Program");

        OutputManager first(nullptr, dir.path());
        const OutputStartResult firstResult = first.start(OutputType::Preview, config);
        QVERIFY(firstResult.started);
        QCOMPARE(firstResult.sourceName, QStringLiteral("Program"));

        OutputManager second(nullptr, dir.path());
        const OutputStartResult secondResult = second.start(OutputType::Preview, config);
        QVERIFY(secondResult.started);
        QCOMPARE(secondResult.sourceName, QStringLiteral("Program-2"));
    }

    void outputManagerKeepsDistinctSanitizedLockNames()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        OutputConfig spaceConfig;
        spaceConfig.sourceName = QStringLiteral("Program 1");

        OutputManager first(nullptr, dir.path());
        const OutputStartResult firstResult = first.start(OutputType::Preview, spaceConfig);
        QVERIFY(firstResult.started);
        QCOMPARE(firstResult.sourceName, QStringLiteral("Program 1"));

        OutputConfig underscoreConfig;
        underscoreConfig.sourceName = QStringLiteral("Program_1");

        OutputManager second(nullptr, dir.path());
        const OutputStartResult secondResult = second.start(OutputType::Preview, underscoreConfig);
        QVERIFY(secondResult.started);
        QCOMPARE(secondResult.sourceName, QStringLiteral("Program_1"));
    }

    void outputManagerStartsWhenLockDirectoryIsUnavailable()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString unavailableLockPath = dir.filePath(QStringLiteral("not-a-directory"));
        QFile blockingFile(unavailableLockPath);
        QVERIFY(blockingFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
        blockingFile.write("blocked");
        blockingFile.close();

        OutputConfig config;
        config.sourceName = QStringLiteral("NoLock");

        OutputManager manager(nullptr, unavailableLockPath);
        const OutputStartResult result = manager.start(OutputType::Preview, config);
        QVERIFY(result.started);
        QCOMPARE(result.sourceName, QStringLiteral("NoLock"));
        QCOMPARE(manager.activeSourceName(), QStringLiteral("NoLock"));
    }

    void spoutSelectionIsSafeOnEveryOs()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        OutputConfig config;
        config.sourceName = QStringLiteral("SpoutTest");

        OutputManager manager(nullptr, dir.path());
        const OutputStartResult result = manager.start(OutputType::Spout, config);

#if defined(Q_OS_WIN)
        QCOMPARE(static_cast<int>(result.requestedType), static_cast<int>(OutputType::Spout));
#if FRAMEBRIDGE_WITH_SPOUT2
        QVERIFY(result.started || !result.warnings.isEmpty());
#else
        QVERIFY(result.started);
#endif
#else
        QVERIFY(result.started);
        QCOMPARE(static_cast<int>(result.effectiveType), static_cast<int>(OutputType::Preview));
        QVERIFY(!result.warnings.isEmpty());
#endif
    }

    void outputManagerCanSelectNdiAndSpoutTogether()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        OutputConfig config;
        config.sourceName = QStringLiteral("BothOutputs");

        OutputManager manager(nullptr, dir.path());
        const OutputStartResult result = manager.start(OutputType::NdiAndSpout, config);

        QCOMPARE(static_cast<int>(result.requestedType), static_cast<int>(OutputType::NdiAndSpout));
#if defined(Q_OS_WIN) && !FRAMEBRIDGE_WITH_NDI && !FRAMEBRIDGE_WITH_SPOUT2
        QVERIFY(result.started);
        QCOMPARE(static_cast<int>(result.effectiveType), static_cast<int>(OutputType::NdiAndSpout));
        QVERIFY(manager.activeSink() != nullptr);
#else
        QVERIFY(result.started || !result.warnings.isEmpty());
        if (result.started) {
#if defined(Q_OS_WIN)
            QVERIFY(result.effectiveType == OutputType::NdiAndSpout
                || result.effectiveType == OutputType::Ndi
                || result.effectiveType == OutputType::Spout);
#else
            QCOMPARE(static_cast<int>(result.effectiveType), static_cast<int>(OutputType::Ndi));
            QVERIFY(!result.warnings.isEmpty());
#endif
            QVERIFY(manager.activeSink() != nullptr);
        }
#endif
    }

    void syphonSelectionIsSafeOnEveryOs()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        OutputConfig config;
        config.sourceName = QStringLiteral("SyphonTest");

        OutputManager manager(nullptr, dir.path());
        const OutputStartResult result = manager.start(OutputType::Syphon, config);

        QVERIFY(result.started);
        QCOMPARE(static_cast<int>(result.requestedType), static_cast<int>(OutputType::Syphon));
#if defined(Q_OS_MACOS)
        QCOMPARE(static_cast<int>(result.effectiveType), static_cast<int>(OutputType::Syphon));
        QVERIFY(manager.activeSink() != nullptr);
#if FRAMEBRIDGE_WITH_SYPHON
        QCOMPARE(manager.activeSink()->id(), QStringLiteral("syphon"));
        QVERIFY(!manager.activeSink()->wantsInitialVideoFrame());
#else
        QCOMPARE(manager.activeSink()->id(), QStringLiteral("syphon-stub"));
        QVERIFY(!result.warnings.isEmpty());
#endif
#else
        QCOMPARE(static_cast<int>(result.effectiveType), static_cast<int>(OutputType::Preview));
        QVERIFY(!result.warnings.isEmpty());
#endif
    }

    void outputManagerCanSelectNdiAndSyphonTogether()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        OutputConfig config;
        config.sourceName = QStringLiteral("NdiSyphon");

        OutputManager manager(nullptr, dir.path());
        const OutputStartResult result = manager.start(OutputType::NdiAndSyphon, config);

        QCOMPARE(static_cast<int>(result.requestedType), static_cast<int>(OutputType::NdiAndSyphon));
        QVERIFY(result.started || !result.warnings.isEmpty());
        if (result.started) {
#if defined(Q_OS_MACOS)
            QVERIFY(result.effectiveType == OutputType::NdiAndSyphon
                || result.effectiveType == OutputType::Ndi
                || result.effectiveType == OutputType::Syphon);
#else
            QCOMPARE(static_cast<int>(result.effectiveType), static_cast<int>(OutputType::Ndi));
            QVERIFY(!result.warnings.isEmpty());
#endif
            QVERIFY(manager.activeSink() != nullptr);
        }
    }
};

QTEST_GUILESS_MAIN(ProjectTests)

#include "tst_project.moc"
