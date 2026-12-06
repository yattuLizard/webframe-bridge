# Third-party notices

This notice is intended to be distributed with public WebFrameBridge source and binary releases. It describes the third-party components used by the standard public package and identifies the license texts included in this repository.

## WebFrameBridge

WebFrameBridge source code is licensed under the Apache License 2.0.

- License text: `LICENSE` and `licenses/Apache-2.0.txt`
- Source code: <https://github.com/yattuLizard/webframe-bridge>

## Standard public binary package

The standard public binary package is assembled from runtime artifacts only. It is not the same as a local CMake build directory such as `build-real`.

The standard public binary package may include:

- `WebFrameBridge.exe`
- Required Qt 6 runtime DLLs and Qt plugins
- FFmpeg DLLs from the WebFrameBridge LGPL runtime build in place of the Qt Multimedia FFmpeg backend
- `app/mpv/libmpv-2.dll` from the WebFrameBridge LGPL runtime build
- `app/ffmpeg/ffmpeg.exe` from the WebFrameBridge LGPL runtime build
- `app/yt-dlp/yt-dlp.exe` (GPL-3.0-or-later; see below)
- Spout2 runtime on Windows
- MinGW runtime DLLs required by the build
- Private aliased MSYS2 MinGW runtime DLL copies used by the bundled FFmpeg/libmpv dependency set, such as `fbstdcxx-6.dll`, `fb_gcc_s_seh-1.dll`, and `fbwinpthread-1.dll`
- `LICENSE`, `THIRD_PARTY_NOTICES.md`, `SOURCE_OFFER.md`, `licenses/`, `runtime-manifest.json`, and `package-verification.json`

The standard public binary package does not include:

- CMake build files, object files, static libraries, test executables, or sample media
- Development dependency folders such as `.deps/`
- The local development `build-real/ffmpeg.exe` because that file reports GPLv3-or-later licensing
- NDI runtime libraries, unless the separate NDI-enabled package is prepared under the NDI SDK/runtime redistribution terms and includes the NDI license material listed below

The Windows public package is created by `scripts/package-public-release-windows.ps1`.
That script refuses FFmpeg binaries that report GPL licensing or contain GPL/nonfree
configure flags such as `--enable-gpl`, `--enable-nonfree`, `--enable-libx264`,
`--enable-libx265`, or `--enable-libxvid`.

## Included third-party components

| Component | Files / usage | License notice |
| --- | --- | --- |
| Qt 6.8.3 | `Qt6Core.dll`, `Qt6Gui.dll`, `Qt6Widgets.dll`, `Qt6Multimedia.dll`, `Qt6Network.dll`, `Qt6OpenGL.dll`, `Qt6OpenGLWidgets.dll`, `Qt6Svg.dll`, and deployed Qt plugins | The standard package uses Qt under the LGPLv3 option for the listed dynamically linked Qt modules. License text: `licenses/LGPL-3.0.txt` and `licenses/GPL-3.0.txt`. The corresponding Qt module sources are in the third-party source ZIP; see `SOURCE_OFFER.md`. |
| FFmpeg libraries in `app/` | `avcodec-61.dll`, `avformat-61.dll`, `avutil-59.dll`, `avdevice-61.dll`, `avfilter-10.dll`, `swresample-5.dll`, `swscale-8.dll` | These are the WebFrameBridge LGPL FFmpeg build, the same as `app/ffmpeg/`. The package script removes the FFmpeg backend that `windeployqt` deploys for Qt Multimedia (`multimedia/ffmpegmediaplugin.dll` and Qt's FFmpeg DLLs) and puts these DLLs in its place; Qt Multimedia uses its Windows Media Foundation backend. License texts: `licenses/LGPL-2.1.txt`, `licenses/GPL-2.0.txt`, and `licenses/GPL-3.0.txt`. Source information is in `SOURCE_OFFER.md` and `runtime-manifest.json`. |
| libmpv | `app/mpv/libmpv-2.dll` and runtime DLLs copied from the LGPL runtime build | The standard package uses the WebFrameBridge LGPL runtime build, configured with `-Dgpl=false` for libmpv. mpv is GPLv2-or-later by default and can be LGPLv2.1-or-later only when built without GPL-only files and without GPL-linked dependencies. License texts: `licenses/LGPL-2.1.txt` and `licenses/GPL-2.0.txt`. Source information is in `SOURCE_OFFER.md` and `runtime-manifest.json`. |
| FFmpeg command-line tool | `app/ffmpeg/ffmpeg.exe` and runtime DLLs copied from the LGPL runtime build | The standard package uses the WebFrameBridge LGPL runtime build, configured with `--disable-gpl --disable-nonfree` and checked before packaging. License texts: `licenses/LGPL-2.1.txt`, `licenses/GPL-2.0.txt`, and `licenses/GPL-3.0.txt`. Source information is in `SOURCE_OFFER.md` and `runtime-manifest.json`. |
| yt-dlp | `app/yt-dlp/yt-dlp.exe`, the official Windows executable used for YouTube URL support | The yt-dlp source code is released under the Unlicense, but the official Windows `yt-dlp.exe` is a PyInstaller-bundled executable that contains GPLv3-or-later code, so the bundled executable as a whole is distributed under **GPL-3.0-or-later**. License texts: `licenses/GPL-3.0.txt` and `licenses/Unlicense.txt`. The licenses of the components bundled inside `yt-dlp.exe` are listed in `licenses/yt-dlp/THIRD_PARTY_LICENSES.txt`. The matching yt-dlp source tarball is included in the runtime source ZIP; see `SOURCE_OFFER.md`. WebFrameBridge runs yt-dlp as a separate process and does not link to it. |
| Node.js | `app/node/node.exe`, the official Node.js release, run by yt-dlp to solve YouTube's JavaScript challenges | Node.js is MIT-licensed and bundles V8, ICU, OpenSSL, libuv and other third-party components. The official Node.js license file, which lists every bundled component with its license, is shipped as `licenses/node/LICENSE`. The matching Node.js source archive is in the third-party source ZIP. WebFrameBridge passes the executable to yt-dlp with `--js-runtimes` and does not link to it. |
| Spout2 | `SpoutLibrary.dll` on Windows packages with Spout2 output | BSD 2-Clause. License text: `licenses/Spout2-BSD-2-Clause.txt`. |
| MinGW runtime | `libstdc++-6.dll`, `libgcc_s_seh-1.dll`, `libwinpthread-1.dll`, and private aliased MSYS2 MinGW runtime copies such as `fbstdcxx-6.dll`, `fb_gcc_s_seh-1.dll`, and `fbwinpthread-1.dll` | GCC runtime libraries are distributed under GNU licenses with the GCC Runtime Library Exception where applicable. The package script keeps Qt's MinGW runtime names intact and aliases only the FFmpeg/libmpv-side MSYS2 runtime imports to avoid DLL name collisions. License texts: `licenses/GPL-3.0.txt`, `licenses/GCC-Runtime-Library-Exception-3.1.txt`, and `licenses/MinGW-w64-runtime.txt`. The corresponding GCC and MinGW-w64 sources for both toolchains are in the third-party source ZIP; see `SOURCE_OFFER.md`. |
| MSYS2 MinGW64 runtime dependencies | DLLs copied beside `app/mpv/libmpv-2.dll` and `app/ffmpeg/ffmpeg.exe`, such as libass, libplacebo, shaderc, SPIRV-Cross, Vulkan loader, glib2, fribidi, libiconv, zlib, libjpeg-turbo, lcms2, and their transitive dependencies when required by the audited build | `licenses/MSYS2-MinGW64/BUNDLED-PACKAGES.txt` lists the exact MSYS2 package name, version, license, and source package of every bundled DLL. `package-verification.json` records the same package and version for each copied file together with its SHA-256. The MSYS2 MinGW64 license directories are copied to `licenses/MSYS2-MinGW64/`. The exact MSYS2 source packages of the LGPL/GPL-licensed dependencies are included in the runtime source ZIP. These dependencies must remain LGPL-compatible for the standard package. |
| NDI SDK headers | Compiled into `WebFrameBridge.exe` when it is built with NDI output support | The NDI SDK header files used to build WebFrameBridge are provided by Vizrt NDI AB under the MIT license (this applies to the header files only, not to the NDI SDK or runtime as a whole). Copyright (C) 2023-2026 Vizrt NDI AB. The MIT notice is reproduced in `licenses/NDI-Runtime-Notice.txt`. |
| NDI runtime | Standard package: loaded dynamically when installed by the user. NDI-enabled package: `app/Processing.NDI.Lib.x64.dll` plus `licenses/NDI/NDI License Agreement.pdf` and `licenses/NDI/Processing.NDI.Lib.Licenses.txt`. | NDI is proprietary technology from Vizrt NDI AB. The bundled NDI runtime is distributed under the included NDI License Agreement, not under the WebFrameBridge Apache-2.0 license. WebFrameBridge keeps the NDI DLL in the application folder and does not install it into the system path. WebFrameBridge does not bundle NDI Tools; users can get NDI information and tools from <https://ndi.video/>. The terms that apply to the NDI components of any WebFrameBridge package are listed in `licenses/NDI-Runtime-Notice.txt`. |

## macOS package

The macOS public package (`WebFrameBridge-v<version>-macos-<arch>.zip`) is created by `scripts/package-public-release-macos.py`. It follows the same rules as the Windows package: FFmpeg and libmpv come only from the WebFrameBridge LGPL runtime build (`scripts/build-lgpl-runtimes-macos.sh`), the standard package does not include the NDI runtime, and the matching sources are published beside the binaries. Homebrew's own `ffmpeg` and `mpv` are not bundled, because Homebrew builds FFmpeg with `--enable-gpl` and links x264 and x265.

| Component | Files / usage | License notice |
| --- | --- | --- |
| Qt 6 (Homebrew) | `WebFrameBridge.app/Contents/Frameworks/Qt*.framework` and the plugins deployed by `macdeployqt` | Used under the LGPLv3 option and dynamically linked. The Qt Multimedia FFmpeg backend is removed; Qt Multimedia uses its Darwin backend. License texts: `licenses/LGPL-3.0.txt` and `licenses/GPL-3.0.txt`. The Qt module sources are in the macOS third-party source ZIP. |
| FFmpeg libraries and command-line tool | `Contents/Frameworks/libav*.dylib`, `libsw*.dylib`, and `Contents/MacOS/ffmpeg/ffmpeg` | The WebFrameBridge LGPL FFmpeg build, configured with `--disable-gpl --disable-nonfree --disable-autodetect`. License texts: `licenses/LGPL-2.1.txt`, `licenses/GPL-2.0.txt`, and `licenses/GPL-3.0.txt`. Source information is in `SOURCE_OFFER.md` and `runtime-manifest.json`. |
| libmpv | `Contents/Frameworks/libmpv.2.dylib` | The WebFrameBridge LGPL runtime build, configured with `-Dgpl=false`. License texts: `licenses/LGPL-2.1.txt` and `licenses/GPL-2.0.txt`. |
| Homebrew runtime dependencies | Libraries copied into `Contents/Frameworks/` for libmpv and Qt, such as libass, libplacebo, LuaJIT, Little CMS, freetype, fribidi, harfbuzz, and their transitive dependencies | `licenses/Homebrew/BUNDLED-PACKAGES.txt` lists the Homebrew formula, version, license, and source URL of every bundled library, and `package-verification.json` records the same for each file with its SHA-256. The license files of each formula are copied to `licenses/Homebrew/<formula>/`. The package script refuses formulae whose license allows only GPL terms. The sources of the formulae under copyleft licenses are in the macOS third-party source ZIP. |
| Syphon | `Contents/Frameworks/Syphon.framework`, built from the official Syphon-Framework sources at a pinned commit | BSD 3-Clause. Copyright 2010 bangnoise (Tom Butterworth) & vade (Anton Marini). License text: `licenses/Syphon-BSD-3-Clause.txt` and `licenses/Syphon/License.txt`. The source of the pinned commit is in the macOS LGPL runtime source ZIP. |
| yt-dlp | `Contents/MacOS/yt-dlp/yt-dlp`, the official `yt-dlp_macos` executable | Distributed under **GPL-3.0-or-later** as a bundled executable, as on Windows. License texts: `licenses/GPL-3.0.txt`, `licenses/Unlicense.txt`, and `licenses/yt-dlp/THIRD_PARTY_LICENSES.txt`. |
| Node.js | `Contents/MacOS/node/node`, the official Node.js macOS release, signed by the Node.js project | MIT and the bundled components listed in `licenses/node/LICENSE`. |
| NDI runtime | Standard package: loaded dynamically from the user's NDI Tools or NDI runtime installation. NDI-enabled package: `Contents/Frameworks/libndi.dylib`, `licenses/NDI/NDI SDK License Agreement.pdf`, and `licenses/NDI/libndi_licenses.txt`. | Distributed under the NDI SDK License Agreement, not under the WebFrameBridge Apache-2.0 license. The bundled `libndi.dylib` is not modified and keeps its original signature. See `licenses/NDI-Runtime-Notice.txt`. |

## Qt third-party components

Qt modules and plugins may contain additional third-party code. Qt publishes the corresponding third-party license information and SBOM for Qt releases. The standard package keeps Qt DLL and plugin names intact and uses dynamic linking so that users can replace LGPL-covered Qt libraries with compatible builds.

Qt license information:

- <https://doc.qt.io/qt-6/licenses-used-in-qt.html>
- <https://www.qt.io/development/open-source-lgpl-obligations>

## Trademarks

Qt, FFmpeg, mpv, yt-dlp, Spout2, Syphon, Homebrew, MinGW, Windows, macOS, Linux, OBS, and YouTube are trademarks or names of their respective owners. Their inclusion here is only to identify interoperability or bundled runtime components.

NDI® is a registered trademark of Vizrt NDI AB.
