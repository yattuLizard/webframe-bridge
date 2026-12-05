# Source code and relinking information

This document is distributed with WebFrameBridge public releases to identify corresponding source locations for bundled open-source runtime components and to describe how users can replace dynamically linked LGPL-covered libraries.

## WebFrameBridge

- License: Apache-2.0
- Source: <https://github.com/yattuLizard/webframe-bridge>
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

- Standard package use: dynamic `app/mpv/libmpv-2.dll`
- Required standard package license mode: LGPLv2.1-or-later compatible libmpv build
- Upstream source: <https://github.com/mpv-player/mpv>
- License notes: <https://github.com/mpv-player/mpv/blob/master/Copyright>
- Local license texts: `licenses/LGPL-2.1.txt`, `licenses/GPL-2.0.txt`

The Windows public package uses `scripts/build-lgpl-runtimes-windows.ps1` to build libmpv from the `mpv-player/mpv` source tag recorded in `runtime-manifest.json`. The build sets `-Dgpl=false` and links against the same LGPL FFmpeg runtime recorded in that manifest. Users may replace `app/mpv/libmpv-2.dll` and the DLLs beside it with ABI-compatible LGPL-compatible builds.

If a release package uses a GPL libmpv build instead of an LGPL-compatible build, that release must say so in its release notes and include the corresponding GPL source offer for the exact binary.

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
- Components: `libstdc++-6.dll`, `libgcc_s_seh-1.dll`, `libwinpthread-1.dll`, and private aliased copies such as `fbstdcxx-6.dll`, `fb_gcc_s_seh-1.dll`, and `fbwinpthread-1.dll`
- License texts: `licenses/GPL-3.0.txt`, `licenses/GCC-Runtime-Library-Exception-3.1.txt`, `licenses/MinGW-w64-runtime.txt`

The Windows package keeps the Qt MinGW runtime names intact for Qt and WebFrameBridge. To avoid a same-process DLL name collision with the MSYS2 MinGW runtime required by the bundled FFmpeg/libmpv dependency set, `scripts/package-public-release-windows.ps1` creates private aliased copies of the MSYS2 MinGW runtime DLLs and rewrites only the bundled FFmpeg/libmpv-side import names to those private names. The rewrite is recorded in `package-verification.json` under `private_mingw_runtime` and `private_mingw_runtime_imports`.

## MSYS2 MinGW64 runtime dependencies

The Windows package script recursively copies DLL dependencies needed by `app/mpv/libmpv-2.dll` and `app/ffmpeg/ffmpeg.exe` from the audited MSYS2 MinGW64 environment. Exact file names, source paths, and SHA-256 hashes are recorded in `package-verification.json`.

The package also includes the MSYS2 MinGW64 license directories under `licenses/MSYS2-MinGW64/`. For source code and package metadata for these dependencies, use the MSYS2 package database and upstream project links corresponding to the package names in that directory.

MSYS2 package database: <https://packages.msys2.org/>

## NDI runtime

The standard public package does not include NDI runtime libraries.
WebFrameBridge can dynamically load a user-installed NDI runtime when NDI output
is enabled.

A separate NDI-enabled package may include `app/Processing.NDI.Lib.x64.dll`.
That package is subject to the NDI SDK/runtime redistribution terms and includes
the applicable NDI license material from the SDK/runtime at:

- `licenses/NDI/NDI License Agreement.pdf`
- `licenses/NDI/Processing.NDI.Lib.Licenses.txt`

The bundled NDI runtime is proprietary technology from Vizrt NDI AB. It is not
part of this source offer and is not licensed under the WebFrameBridge
Apache-2.0 license. WebFrameBridge does not bundle NDI Tools.

NDI SDK information: <https://ndi.video/for-developers/ndi-sdk/>

## FFmpeg command-line executable

The standard public package does not bundle the local development `build-real/ffmpeg.exe`. WebFrameBridge can use a user-installed FFmpeg executable for thumbnail generation when one is found through the documented search paths.

The Windows public package bundles `app/ffmpeg/ffmpeg.exe` only when it was built by `scripts/build-lgpl-runtimes-windows.ps1` or an equivalent audited process. The configured FFmpeg build must not use `--enable-gpl`, `--enable-nonfree`, `--enable-libx264`, `--enable-libx265`, or `--enable-libxvid`. `scripts/package-public-release-windows.ps1` checks `ffmpeg.exe -L` and `ffmpeg.exe -version` before creating the ZIP.

Each binary release must publish a matching source ZIP beside the binary ZIP. The source ZIP contains:

- FFmpeg source archive for the exact commit recorded in `runtime-manifest.json`
- mpv source archive for the exact commit recorded in `runtime-manifest.json`
- `ffmpeg-changes.diff` and `mpv-changes.diff`
- configure/Meson logs and options
- `runtime-manifest.json`

If a release bundles a GPL-enabled FFmpeg executable, that release is not the standard public package and must be distributed with GPL-compliant source and license materials.
