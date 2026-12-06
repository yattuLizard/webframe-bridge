# License texts

This directory is intended to be included with WebFrameBridge public release packages.

| File | Applies to |
| --- | --- |
| `Apache-2.0.txt` | WebFrameBridge source code |
| `LGPL-3.0.txt` | Qt modules used under the LGPLv3 option |
| `GPL-3.0.txt` | GPLv3 text referenced by Qt, FFmpeg variants, GCC runtime notices, and the bundled `yt-dlp.exe` / `yt-dlp_macos` (GPL-3.0-or-later) |
| `LGPL-2.1.txt` | FFmpeg libraries and LGPL-compatible libmpv builds |
| `GPL-2.0.txt` | GPLv2 text referenced by mpv and FFmpeg GPL variants |
| `GCC-Runtime-Library-Exception-3.1.txt` | GCC runtime libraries |
| `MinGW-w64-runtime.txt` | MinGW-w64 runtime notice |
| `Spout2-BSD-2-Clause.txt` | Spout2 runtime |
| `Syphon-BSD-3-Clause.txt` | Syphon.framework in macOS packages (the package script also copies the license file of the exact build to `Syphon/License.txt`) |
| `node/LICENSE` | `app/node/node.exe` (Windows) or `Contents/MacOS/node/node` (macOS) and every third-party component bundled in it (added to release packages by the package script) |
| `Unlicense.txt` | yt-dlp / youtube-dl source code |
| `yt-dlp/THIRD_PARTY_LICENSES.txt` | Components bundled inside the official `yt-dlp.exe` / `yt-dlp_macos` (added to release packages by the package script) |
| `Homebrew/` | macOS packages: the license files of the Homebrew packages whose libraries are bundled in `WebFrameBridge.app/Contents/Frameworks`, and `BUNDLED-PACKAGES.txt` with each formula's version, license and source URL (added to release packages by the package script) |
| `MSYS2-MinGW64/` | License directories of the MSYS2 MinGW64 packages, and `BUNDLED-PACKAGES.txt` with the exact package versions (added to release packages by the package script) |
| `NDI-Runtime-Notice.txt` | NDI runtime notice, the terms that apply to NDI components, and the MIT notice for the NDI SDK header files |
