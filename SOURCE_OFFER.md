# Source code and relinking information

This document is distributed with WebFrameBridge public releases to identify corresponding source locations for bundled open-source runtime components and to describe how users can replace dynamically linked LGPL-covered libraries.

Each Windows release publishes two source ZIPs beside the binary ZIPs:

- `WebFrameBridge-v<version>-lgpl-runtime-source.zip`: FFmpeg and mpv sources with build logs and the runtime manifest, the bundled yt-dlp source, and the MSYS2 source packages of the LGPL/GPL-licensed runtime dependencies
- `WebFrameBridge-v<version>-third-party-source.zip`: the Qt module sources, the GCC runtime sources from both toolchains, and the copyleft Python packages inside `yt-dlp.exe`. `SOURCES.md` in that ZIP lists what each archive corresponds to, its SHA-256, and how it was verified

Each macOS release publishes two source ZIPs beside the macOS binary ZIPs:

- `WebFrameBridge-v<version>-macos-lgpl-runtime-source.zip`: the FFmpeg and mpv sources with the runtime manifest, the bundled yt-dlp source, and the Syphon-Framework source of the pinned commit
- `WebFrameBridge-v<version>-macos-third-party-source.zip`: in `homebrew-sources/`, the source archives of the bundled Homebrew formulae under copyleft licenses (the Qt modules among them); in `yt-dlp-components/`, the copyleft Python packages inside `yt-dlp_macos`; and in `node/`, the Node.js source. `SOURCES.json` and `README.txt` in that ZIP list each archive with its version, license, upstream URL, and SHA-256

## Written offer

For at least three years after the last distribution of a WebFrameBridge binary release, the WebFrameBridge maintainer will provide the complete corresponding source code of every GPL-, LGPL-, or MPL-licensed component included in that release, for no more than the cost of physically performing the source distribution. To request it, open an issue at <https://github.com/yattuLizard/webframe-bridge/issues> and name the release version and the component.

## WebFrameBridge

- License: Apache-2.0
- Source: <https://github.com/yattuLizard/webframe-bridge>
- Local license text: `licenses/Apache-2.0.txt`

## Qt 6.8.3

- Standard package use: dynamically linked Qt runtime DLLs and plugins
- License option used by the standard package: LGPLv3 for the listed Qt modules
- Deployed modules: qtbase (Qt6Core, Qt6Gui, Qt6Widgets, Qt6Network, Qt6OpenGL, Qt6OpenGLWidgets, and the platforms, styles, tls, networkinformation, generic, and imageformats plugins), qtmultimedia (Qt6Multimedia and the multimedia plugin), qtsvg (Qt6Svg, the SVG icon engine and image format plugin), and qttranslations (`translations/`)
- Binaries: the unmodified official Qt 6.8.3 MinGW 13.1.0 64-bit binaries, deployed with `windeployqt`
- Corresponding source: `qt/*-everywhere-src-6.8.3.tar.xz` in the third-party source ZIP, verified against the official Qt `md5sums.txt`
- Upstream source: <https://download.qt.io/archive/qt/6.8/6.8.3/submodules/>
- Qt third-party license index: <https://doc.qt.io/qt-6/licenses-used-in-qt.html>
- Local license texts: `licenses/LGPL-3.0.txt`, `licenses/GPL-3.0.txt`

Users may replace Qt DLLs and Qt plugins in the application directory with ABI-compatible Qt builds. WebFrameBridge does not apply DRM or installation restrictions that prevent replacing those dynamic libraries.

## FFmpeg libraries in the application folder

`windeployqt` deploys the Qt Multimedia FFmpeg backend (`multimedia/ffmpegmediaplugin.dll` and the FFmpeg DLLs built by Qt). The package script removes that backend and its FFmpeg DLLs and places the WebFrameBridge LGPL FFmpeg build (`avcodec-61.dll`, `avformat-61.dll`, `avutil-59.dll`, `avdevice-61.dll`, `avfilter-10.dll`, `swresample-5.dll`, `swscale-8.dll`) in `app/` instead, so that libmpv and the application load the same FFmpeg ABI. Qt Multimedia uses its Windows Media Foundation backend (`multimedia/windowsmediaplugin.dll`). The removal and replacement are recorded in `package-verification.json` under `qt_ffmpeg_media_runtime`.

- Source of the FFmpeg DLLs in `app/`: the same FFmpeg source as `app/ffmpeg/`, recorded in `runtime-manifest.json` and included in the runtime source ZIP
- Local license texts: `licenses/LGPL-2.1.txt`, `licenses/GPL-2.0.txt`, `licenses/GPL-3.0.txt`

## libmpv

- Standard package use: dynamic `app/mpv/libmpv-2.dll`
- Required standard package license mode: LGPLv2.1-or-later compatible libmpv build
- Upstream source: <https://github.com/mpv-player/mpv>
- License notes: <https://github.com/mpv-player/mpv/blob/master/Copyright>
- Local license texts: `licenses/LGPL-2.1.txt`, `licenses/GPL-2.0.txt`

The Windows public package uses `scripts/build-lgpl-runtimes-windows.ps1` to build libmpv from the `mpv-player/mpv` source tag recorded in `runtime-manifest.json`. The build sets `-Dgpl=false` and links against the same LGPL FFmpeg runtime recorded in that manifest. Users may replace `app/mpv/libmpv-2.dll` and the DLLs beside it with ABI-compatible LGPL-compatible builds.

If a release package uses a GPL libmpv build instead of an LGPL-compatible build, that release must say so in its release notes and include the corresponding GPL source offer for the exact binary.

## yt-dlp

- Standard package use: `app/yt-dlp/yt-dlp.exe`, the official Windows executable, run as a separate process for YouTube URL resolution
- License of the bundled executable: GPL-3.0-or-later. The yt-dlp source code itself is released under the Unlicense, but the official Windows executable is built with PyInstaller and contains GPLv3-or-later code, so the combined executable is distributed under GPL-3.0-or-later.
- Corresponding source: the runtime source ZIP published beside each binary release contains `yt-dlp/yt-dlp-<version>.tar.gz`, the official source tarball for the exact yt-dlp version that the package bundles, and `yt-dlp/THIRD_PARTY_LICENSES.txt`. The bundled version and SHA-256 hashes are recorded in `package-verification.json` under `yt_dlp`.
- Upstream source: <https://github.com/yt-dlp/yt-dlp>
- Third-party components inside `yt-dlp.exe`: listed with their licenses and project URLs in `licenses/yt-dlp/THIRD_PARTY_LICENSES.txt`. The sources of the copyleft Python packages bundled in the Windows executable (mutagen, GPL-2.0-or-later; certifi, MPL-2.0) are in `yt-dlp-components/` of the third-party source ZIP. The other bundled components are under permissive licenses, and their sources are available from the projects listed there.
- Local license texts: `licenses/GPL-3.0.txt`, `licenses/Unlicense.txt`, `licenses/yt-dlp/THIRD_PARTY_LICENSES.txt`

If you cannot obtain the corresponding source for the bundled `yt-dlp.exe` from the locations above, open an issue at <https://github.com/yattuLizard/webframe-bridge/issues> and the source will be provided. This offer is valid for at least three years after the last distribution of the binary release.

The application's `Tools` > `Check yt-dlp Updates...` menu runs yt-dlp's own updater, which replaces `yt-dlp.exe` with a newer official release downloaded from the yt-dlp project. The license and source information for that newer executable is published by the yt-dlp project with that release.

## Node.js

- Standard package use: `app/node/node.exe`, the official Node.js release, which yt-dlp runs as a separate process to solve YouTube's JavaScript challenges
- License: Node.js is MIT-licensed. Node.js bundles V8, ICU, OpenSSL, libuv and other components; the official Node.js `LICENSE` file, shipped as `licenses/node/LICENSE`, lists each of them with its license
- Corresponding source: `node/node-v<version>.tar.xz` in the third-party source ZIP, the official source archive of the bundled release, which contains all bundled dependencies under `deps/`. It is verified against the official `SHASUMS256.txt`
- Upstream source: <https://nodejs.org/dist/>

## Spout2

- Standard package use: Windows runtime for Spout2 output
- License: BSD 2-Clause
- Source: <https://github.com/leadedge/Spout2>
- Local license text: `licenses/Spout2-BSD-2-Clause.txt`

## MinGW runtime

- Standard package use: runtime DLLs required by the MinGW build
- Components: `libstdc++-6.dll`, `libgcc_s_seh-1.dll`, `libwinpthread-1.dll`, and private aliased copies such as `fbstdcxx-6.dll`, `fb_gcc_s_seh-1.dll`, and `fbwinpthread-1.dll`
- License texts: `licenses/GPL-3.0.txt`, `licenses/GCC-Runtime-Library-Exception-3.1.txt`, `licenses/MinGW-w64-runtime.txt`
- Source of `libstdc++-6.dll`, `libgcc_s_seh-1.dll`, and `libwinpthread-1.dll` (Qt MinGW 13.1.0 toolchain, MinGW-builds x86_64-13.1.0-release-posix-seh-msvcrt-rt_v11-rev1): `gcc-qt-toolchain/` in the third-party source ZIP, which contains the signature-verified GCC 13.1.0 source, the MinGW-builds scripts and patches at the revision used for that toolchain, the mingw-w64 v11.0.0 source, and the toolchain `build-info.txt`
- Source of `fbstdcxx-6.dll` and `fb_gcc_s_seh-1.dll` (MSYS2 GCC runtime): `gcc-msys2/` in the third-party source ZIP contains the signature-verified MSYS2 GCC source package. `fbwinpthread-1.dll` comes from the MSYS2 winpthreads package listed in `licenses/MSYS2-MinGW64/BUNDLED-PACKAGES.txt`

The Windows package keeps the Qt MinGW runtime names intact for Qt and WebFrameBridge. To avoid a same-process DLL name collision with the MSYS2 MinGW runtime required by the bundled FFmpeg/libmpv dependency set, `scripts/package-public-release-windows.ps1` creates private aliased copies of the MSYS2 MinGW runtime DLLs and rewrites only the bundled FFmpeg/libmpv-side import names to those private names. The rewrite is recorded in `package-verification.json` under `private_mingw_runtime` and `private_mingw_runtime_imports`.

## MSYS2 MinGW64 runtime dependencies

The Windows package script recursively copies DLL dependencies needed by `app/mpv/libmpv-2.dll` and `app/ffmpeg/ffmpeg.exe` from the audited MSYS2 MinGW64 environment. Exact file names, source paths, and SHA-256 hashes are recorded in `package-verification.json`.

The package also includes the MSYS2 MinGW64 license directories under `licenses/MSYS2-MinGW64/`.

`licenses/MSYS2-MinGW64/BUNDLED-PACKAGES.txt` lists, for every bundled MSYS2 DLL, the exact MSYS2 package name, version, license, project URL, and source package URL. `package-verification.json` records the same package and version for each copied file.

The runtime source ZIP contains the exact MSYS2 source packages (`msys2-sources/*.src.tar.zst`) of every bundled dependency whose license includes LGPL or GPL terms, such as glib2, fribidi, gettext, libiconv, graphite2, and libplacebo. The GCC runtime DLLs (`libstdc++-6.dll`, `libgcc_s_seh-1.dll`) are covered by the GCC Runtime Library Exception; their source package is listed in `BUNDLED-PACKAGES.txt` and is available from MSYS2. Sources of the permissively licensed dependencies are available from the source package URLs in that list.

MSYS2 package database: <https://packages.msys2.org/>
MSYS2 source packages: <https://repo.msys2.org/mingw/sources/>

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
Apache-2.0 license. WebFrameBridge does not bundle NDI Tools. The terms that
apply to the NDI components are listed in `licenses/NDI-Runtime-Notice.txt`.

NDI SDK information: <https://ndi.video/for-developers/ndi-sdk/>

## macOS package

The macOS package keeps every LGPL-covered library as a separate file in `WebFrameBridge.app/Contents/Frameworks/`, and the application loads them through `@rpath`. Users may replace the Qt frameworks, `libmpv.2.dylib`, the FFmpeg libraries, and the Homebrew libraries with ABI-compatible builds. Replacing a library invalidates the ad hoc code signature; sign the app again afterwards, for example with `codesign --force --deep --sign - WebFrameBridge.app`.

- FFmpeg and libmpv: built by `scripts/build-lgpl-runtimes-macos.sh` from the tags recorded in `runtime-manifest.json`, with `--disable-gpl --disable-nonfree` and `-Dgpl=false`. Sources: the macOS LGPL runtime source ZIP
- Qt: the unmodified Homebrew Qt binaries. Sources: `homebrew-sources/` in the macOS third-party source ZIP, matching the versions in `licenses/Homebrew/BUNDLED-PACKAGES.txt`
- Homebrew runtime dependencies: the unmodified Homebrew bottles, except that the package script rewrites their install names to `@rpath` and signs them again. Sources of the copyleft formulae: `homebrew-sources/` in the macOS third-party source ZIP. Each formula's upstream source URL is listed in `licenses/Homebrew/BUNDLED-PACKAGES.txt`
- Syphon.framework (BSD-3-Clause): built by `scripts/fetch-syphon-macos.sh` from <https://github.com/Syphon/Syphon-Framework> at the commit recorded in `package-verification.json`
- yt-dlp (`yt-dlp_macos`, GPL-3.0-or-later): `yt-dlp/yt-dlp-<version>.tar.gz` in the macOS LGPL runtime source ZIP; the copyleft Python packages inside it are in `yt-dlp-components/` of the macOS third-party source ZIP
- Node.js: `node/node-v<version>.tar.gz` in the macOS third-party source ZIP
- NDI runtime (`libndi.dylib`, NDI-enabled package only): proprietary, not part of this source offer

## FFmpeg command-line executable

The standard public package does not bundle the local development `build-real/ffmpeg.exe`. WebFrameBridge can use a user-installed FFmpeg executable for thumbnail generation when one is found through the documented search paths.

The Windows public package bundles `app/ffmpeg/ffmpeg.exe` only when it was built by `scripts/build-lgpl-runtimes-windows.ps1` or an equivalent audited process. The configured FFmpeg build must not use `--enable-gpl`, `--enable-nonfree`, `--enable-libx264`, `--enable-libx265`, or `--enable-libxvid`. `scripts/package-public-release-windows.ps1` checks `ffmpeg.exe -L` and `ffmpeg.exe -version` before creating the ZIP.

Each binary release must publish a matching source ZIP beside the binary ZIP. The source ZIP contains:

- FFmpeg source archive for the exact commit recorded in `runtime-manifest.json`
- mpv source archive for the exact commit recorded in `runtime-manifest.json`
- `ffmpeg-changes.diff` and `mpv-changes.diff`
- configure/Meson logs and options
- `runtime-manifest.json`
- `yt-dlp/yt-dlp-<version>.tar.gz` and `yt-dlp/THIRD_PARTY_LICENSES.txt` for the bundled `yt-dlp.exe`
- `msys2-sources/` with `BUNDLED-PACKAGES.txt` and the MSYS2 source packages of the LGPL/GPL-licensed runtime dependencies

If a release bundles a GPL-enabled FFmpeg executable, that release is not the standard public package and must be distributed with GPL-compliant source and license materials.
