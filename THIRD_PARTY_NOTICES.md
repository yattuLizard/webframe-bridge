# Third-party notices

This notice is intended to be distributed with public WebFrameBridge source and binary releases. It describes the third-party components used by the standard public package and identifies the license texts included in this repository.

## WebFrameBridge

WebFrameBridge source code is licensed under the Apache License 2.0.

- License text: `LICENSE` and `licenses/Apache-2.0.txt`
- Source code: <https://github.com/yattuLizard/WebFrameBridge>

## Standard public binary package

The standard public binary package is assembled from runtime artifacts only. It is not the same as a local CMake build directory.

The standard public binary package may include:

- `WebFrameBridge.exe`
- Required Qt 6 runtime DLLs and Qt plugins
- Qt Multimedia FFmpeg backend DLLs deployed by Qt
- `libmpv-2.dll` from an LGPL-compatible libmpv build
- `yt-dlp.exe`
- Spout2 runtime on Windows
- MinGW runtime DLLs required by the build
- `LICENSE`, `THIRD_PARTY_NOTICES.md`, `SOURCE_OFFER.md`, and `licenses/`

The standard public binary package does not include:

- CMake build files, object files, static libraries, test executables, or sample media
- Development dependency folders
- Local development FFmpeg command-line binaries unless the release explicitly includes matching FFmpeg license and source materials
- NDI runtime libraries, unless a separate NDI-enabled package is prepared under the NDI SDK/runtime redistribution terms

A separate NDI-enabled package may include `Processing.NDI.Lib.x64.dll`, the adjacent `Processing.NDI.Lib.Licenses.txt`, and the NDI SDK License Agreement supplied with the SDK/runtime.

## Included third-party components

| Component | Files / usage | License notice |
| --- | --- | --- |
| Qt 6.8.3 | `Qt6Core.dll`, `Qt6Gui.dll`, `Qt6Widgets.dll`, `Qt6Multimedia.dll`, `Qt6Network.dll`, `Qt6OpenGL.dll`, `Qt6OpenGLWidgets.dll`, `Qt6Svg.dll`, and deployed Qt plugins | The standard package uses Qt under the LGPLv3 option for the listed dynamically linked Qt modules. License text: `licenses/LGPL-3.0.txt` and `licenses/GPL-3.0.txt`. Corresponding source information is in `SOURCE_OFFER.md`. |
| Qt Multimedia FFmpeg backend | `avcodec-61.dll`, `avformat-61.dll`, `avutil-59.dll`, `swresample-5.dll`, `swscale-8.dll`, `multimedia/ffmpegmediaplugin.dll` | Qt deploys FFmpeg libraries for its multimedia backend. FFmpeg is available under LGPLv2.1-or-later by default, with GPL applying when GPL components are enabled. The standard package uses Qt-provided dynamic FFmpeg backend files and includes LGPL/GPL texts in `licenses/`. Source information is in `SOURCE_OFFER.md`. |
| libmpv | `libmpv-2.dll` | The standard package must use an LGPL-compatible libmpv build. mpv is GPLv2-or-later by default and can be LGPLv2.1-or-later only when built without GPL-only files. License texts: `licenses/LGPL-2.1.txt` and `licenses/GPL-2.0.txt`. Source information is in `SOURCE_OFFER.md`. |
| yt-dlp | `yt-dlp.exe` when bundled for YouTube URL support | Unlicense. License text: `licenses/Unlicense.txt`. |
| Spout2 | `SpoutLibrary.dll` on Windows packages with Spout2 output | BSD 2-Clause. License text: `licenses/Spout2-BSD-2-Clause.txt`. |
| MinGW runtime | `libstdc++-6.dll`, `libgcc_s_seh-1.dll`, `libwinpthread-1.dll` | GCC runtime libraries are distributed under GNU licenses with the GCC Runtime Library Exception where applicable. License texts: `licenses/GPL-3.0.txt`, `licenses/GCC-Runtime-Library-Exception-3.1.txt`, and `licenses/MinGW-w64-runtime.txt`. |
| NDI runtime | Loaded dynamically when installed by the user or included in a separate NDI-enabled package | NDI is proprietary technology from Vizrt/NDI. The standard public package does not bundle NDI runtime libraries. See `licenses/NDI-Runtime-Notice.txt`. |
| FFmpeg command-line tool | User-provided executable found via `FRAMEBRIDGE_FFMPEG`, `FRAMEBRIDGE_FFMPEG_ROOT`, application directory, application-adjacent `ffmpeg/`, or `PATH` | The standard package does not bundle an FFmpeg command-line executable. Users may install FFmpeg separately. A package that bundles FFmpeg must include matching FFmpeg license text, source offer, and build configuration for the exact binary included. |

## Qt third-party components

Qt modules and plugins may contain additional third-party code. Qt publishes the corresponding third-party license information and SBOM for Qt releases. The standard package keeps Qt DLL and plugin names intact and uses dynamic linking so that users can replace LGPL-covered Qt libraries with compatible builds.

Qt license information:

- <https://doc.qt.io/qt-6/licenses-used-in-qt.html>
- <https://www.qt.io/development/open-source-lgpl-obligations>

## Trademarks

Qt, FFmpeg, mpv, yt-dlp, Spout2, MinGW, Windows, macOS, Linux, OBS, and YouTube are trademarks or names of their respective owners. NDI® is a registered trademark of Vizrt NDI AB. Their inclusion here is only to identify interoperability or bundled runtime components.
