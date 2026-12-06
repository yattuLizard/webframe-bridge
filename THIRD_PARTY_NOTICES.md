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
- `opengl32sw.dll` (Mesa llvmpipe) and `D3Dcompiler_47.dll` deployed by `windeployqt`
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
| Mesa llvmpipe | `opengl32sw.dll`, the software OpenGL fallback deployed by `windeployqt` | Mesa is distributed under the MIT license. License text: `licenses/Mesa-MIT.txt`. |
| Microsoft D3D shader compiler | `D3Dcompiler_47.dll`, deployed by `windeployqt` | Redistributable component of the Microsoft Windows SDK, distributed under the Windows SDK license terms. It is not covered by the WebFrameBridge Apache-2.0 license. |
| libmpv | `app/mpv/libmpv-2.dll` and runtime DLLs copied from the LGPL runtime build | The standard package uses the WebFrameBridge LGPL runtime build, configured with `-Dgpl=false` for libmpv. mpv is GPLv2-or-later by default and can be LGPLv2.1-or-later only when built without GPL-only files and without GPL-linked dependencies. License texts: `licenses/LGPL-2.1.txt` and `licenses/GPL-2.0.txt`. Source information is in `SOURCE_OFFER.md` and `runtime-manifest.json`. |
| FFmpeg command-line tool | `app/ffmpeg/ffmpeg.exe` and runtime DLLs copied from the LGPL runtime build | The standard package uses the WebFrameBridge LGPL runtime build, configured with `--disable-gpl --disable-nonfree` and checked before packaging. License texts: `licenses/LGPL-2.1.txt`, `licenses/GPL-2.0.txt`, and `licenses/GPL-3.0.txt`. Source information is in `SOURCE_OFFER.md` and `runtime-manifest.json`. |
| yt-dlp | `app/yt-dlp/yt-dlp.exe`, the official Windows executable used for YouTube URL support | The yt-dlp source code is released under the Unlicense, but the official Windows `yt-dlp.exe` is a PyInstaller-bundled executable that contains GPLv3-or-later code, so the bundled executable as a whole is distributed under **GPL-3.0-or-later**. License texts: `licenses/GPL-3.0.txt` and `licenses/Unlicense.txt`. The licenses of the components bundled inside `yt-dlp.exe` are listed in `licenses/yt-dlp/THIRD_PARTY_LICENSES.txt`. The matching yt-dlp source tarball is included in the runtime source ZIP; see `SOURCE_OFFER.md`. WebFrameBridge runs yt-dlp as a separate process and does not link to it. |
| Deno | `app/deno/deno.exe`, the official Deno release, run by yt-dlp to solve YouTube's JavaScript challenges | MIT. License text: `licenses/deno/LICENSE.md`. Deno includes V8 and other third-party components; the matching Deno source archive (`deno_src.tar.gz`) is in the third-party source ZIP. WebFrameBridge passes the executable to yt-dlp with `--js-runtimes` and does not link to it. |
| Spout2 | `SpoutLibrary.dll` on Windows packages with Spout2 output | BSD 2-Clause. License text: `licenses/Spout2-BSD-2-Clause.txt`. |
| MinGW runtime | `libstdc++-6.dll`, `libgcc_s_seh-1.dll`, `libwinpthread-1.dll`, and private aliased MSYS2 MinGW runtime copies such as `fbstdcxx-6.dll`, `fb_gcc_s_seh-1.dll`, and `fbwinpthread-1.dll` | GCC runtime libraries are distributed under GNU licenses with the GCC Runtime Library Exception where applicable. The package script keeps Qt's MinGW runtime names intact and aliases only the FFmpeg/libmpv-side MSYS2 runtime imports to avoid DLL name collisions. License texts: `licenses/GPL-3.0.txt`, `licenses/GCC-Runtime-Library-Exception-3.1.txt`, and `licenses/MinGW-w64-runtime.txt`. The corresponding GCC and MinGW-w64 sources for both toolchains are in the third-party source ZIP; see `SOURCE_OFFER.md`. |
| MSYS2 MinGW64 runtime dependencies | DLLs copied beside `app/mpv/libmpv-2.dll` and `app/ffmpeg/ffmpeg.exe`, such as libass, libplacebo, shaderc, SPIRV-Cross, Vulkan loader, glib2, fribidi, libiconv, zlib, libjpeg-turbo, lcms2, and their transitive dependencies when required by the audited build | `licenses/MSYS2-MinGW64/BUNDLED-PACKAGES.txt` lists the exact MSYS2 package name, version, license, and source package of every bundled DLL. `package-verification.json` records the same package and version for each copied file together with its SHA-256. The MSYS2 MinGW64 license directories are copied to `licenses/MSYS2-MinGW64/`. The exact MSYS2 source packages of the LGPL/GPL-licensed dependencies are included in the runtime source ZIP. These dependencies must remain LGPL-compatible for the standard package. |
| NDI SDK headers | Compiled into `WebFrameBridge.exe` when it is built with NDI output support | The NDI SDK header files used to build WebFrameBridge are provided by Vizrt NDI AB under the MIT license (this applies to the header files only, not to the NDI SDK or runtime as a whole). Copyright (C) 2023-2026 Vizrt NDI AB. The MIT notice is reproduced in `licenses/NDI-Runtime-Notice.txt`. |
| NDI runtime | Standard package: loaded dynamically when installed by the user. NDI-enabled package: `app/Processing.NDI.Lib.x64.dll` plus `licenses/NDI/NDI License Agreement.pdf` and `licenses/NDI/Processing.NDI.Lib.Licenses.txt`. | NDI is proprietary technology from Vizrt NDI AB. The bundled NDI runtime is distributed under the included NDI License Agreement, not under the WebFrameBridge Apache-2.0 license. WebFrameBridge keeps the NDI DLL in the application folder and does not install it into the system path. WebFrameBridge does not bundle NDI Tools; users can get NDI information and tools from <https://ndi.video/>. The terms that apply to the NDI components of any WebFrameBridge package are listed in `licenses/NDI-Runtime-Notice.txt`. |

## Qt third-party components

Qt modules and plugins may contain additional third-party code. Qt publishes the corresponding third-party license information and SBOM for Qt releases. The standard package keeps Qt DLL and plugin names intact and uses dynamic linking so that users can replace LGPL-covered Qt libraries with compatible builds.

Qt license information:

- <https://doc.qt.io/qt-6/licenses-used-in-qt.html>
- <https://www.qt.io/development/open-source-lgpl-obligations>

## Trademarks

Qt, FFmpeg, mpv, yt-dlp, Spout2, MinGW, Windows, macOS, Linux, OBS, and YouTube are trademarks or names of their respective owners. Their inclusion here is only to identify interoperability or bundled runtime components.

NDI® is a registered trademark of Vizrt NDI AB.
