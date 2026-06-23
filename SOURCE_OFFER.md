# Source code and relinking information

This document is distributed with WebFrameBridge public releases to identify corresponding source locations for bundled open-source runtime components and to describe how users can replace dynamically linked LGPL-covered libraries.

## WebFrameBridge

- License: Apache-2.0
- Source: <https://github.com/yattuLizard/WebFrameBridge>
- Local license text: `licenses/Apache-2.0.txt`

## Qt 6.8.3

- Standard package use: dynamically linked Qt runtime DLLs and plugins
- License option used by the standard package: LGPLv3 for the listed Qt modules
- Source archive: <https://download.qt.io/official_releases/qt/6.8/6.8.3/single/>
- Qt third-party license index: <https://doc.qt.io/qt-6/licenses-used-in-qt.html>
- Local license texts: `licenses/LGPL-3.0.txt`, `licenses/GPL-3.0.txt`

Users may replace Qt DLLs and Qt plugins in the application directory with ABI-compatible Qt builds. WebFrameBridge does not apply DRM or installation restrictions that prevent replacing those dynamic libraries.

## Qt Multimedia FFmpeg backend

- Standard package use: dynamic FFmpeg backend files deployed by Qt Multimedia
- Source information: Qt 6.8.3 source archive and Qt third-party license/SBOM references above
- FFmpeg project source: <https://ffmpeg.org/download.html>
- Local license texts: `licenses/LGPL-2.1.txt`, `licenses/GPL-2.0.txt`, `licenses/GPL-3.0.txt`

FFmpeg backend DLL names are kept in their deployed form. The standard package does not rename FFmpeg DLLs to hide their origin.

## libmpv

- Standard package use: dynamic `libmpv-2.dll`
- Required standard package license mode: LGPLv2.1-or-later compatible libmpv build
- Upstream source: <https://github.com/mpv-player/mpv>
- License notes: <https://github.com/mpv-player/mpv/blob/master/Copyright>
- Local license texts: `licenses/LGPL-2.1.txt`, `licenses/GPL-2.0.txt`

Users may replace `libmpv-2.dll` in the application directory with an ABI-compatible libmpv build. If a release package uses a GPL libmpv build instead of an LGPL-compatible build, that release must say so in its release notes and include the corresponding GPL source offer for the exact binary.

## yt-dlp

- Standard package use: optional executable for YouTube URL resolution
- License: Unlicense
- Source: <https://github.com/yt-dlp/yt-dlp>
- Local license text: `licenses/Unlicense.txt`

## Spout2

- Standard package use: Windows runtime for Spout2 output
- License: BSD 2-Clause
- Source: <https://github.com/leadedge/Spout2>
- Local license text: `licenses/Spout2-BSD-2-Clause.txt`

## MinGW runtime

- Standard package use: runtime DLLs required by the MinGW build
- Components: `libstdc++-6.dll`, `libgcc_s_seh-1.dll`, `libwinpthread-1.dll`
- License texts: `licenses/GPL-3.0.txt`, `licenses/GCC-Runtime-Library-Exception-3.1.txt`, `licenses/MinGW-w64-runtime.txt`

## NDI runtime

The standard public package does not include NDI runtime libraries. WebFrameBridge can dynamically load a user-installed NDI runtime when NDI output is enabled.

A separate NDI-enabled package may bundle `Processing.NDI.Lib.x64.dll` from the NDI SDK `Bin/x64` directory when the package follows the NDI SDK License Agreement and SDK Documentation distribution requirements. That package must include the adjacent `Processing.NDI.Lib.Licenses.txt` file and the NDI SDK License Agreement supplied with the SDK/runtime under `licenses/NDI/`.

NDI® is a registered trademark of Vizrt NDI AB.

NDI SDK information: <https://ndi.video/for-developers/ndi-sdk/>

## FFmpeg command-line executable

The standard public package does not bundle an FFmpeg command-line executable. WebFrameBridge can use a user-installed FFmpeg executable for thumbnail generation when one is found through the documented search paths.

If a release bundles an FFmpeg executable, the release must identify the exact FFmpeg binary, license mode, configure line, and matching source archive. A GPL-enabled FFmpeg executable must be distributed with GPL-compliant source and license materials.
