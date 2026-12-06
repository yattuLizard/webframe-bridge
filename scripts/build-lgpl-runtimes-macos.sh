#!/bin/bash
#
# Build LGPL-compatible FFmpeg and libmpv runtimes for the macOS public package.
#
# Homebrew's ffmpeg and mpv cannot be redistributed in the standard package:
# Homebrew builds FFmpeg with --enable-gpl and links x264/x265. This script
# builds FFmpeg with --disable-gpl --disable-nonfree and libmpv with -Dgpl=false,
# the same versions as scripts/build-lgpl-runtimes-windows.ps1.
#
# libmpv's other dependencies (libass, libplacebo, LuaJIT, ...) come from
# Homebrew. scripts/package-public-release-macos.py copies them into the app,
# records each one's Homebrew formula, version and license, and refuses
# GPL-only ones.
#
# Everything is written under third_party_build/lgpl-runtimes/macos-<arch>/.
# Do not commit those artifacts.
#
# Usage: scripts/build-lgpl-runtimes-macos.sh [--ffmpeg-tag n7.1.5] [--mpv-tag v0.41.0] [--clean]

set -euo pipefail

FFMPEG_TAG="n7.1.5"
MPV_TAG="v0.41.0"
CLEAN=0
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
ARCH="$(uname -m)"
WORK="${REPO_ROOT}/third_party_build/lgpl-runtimes/macos-${ARCH}"

while [[ $# -gt 0 ]]; do
    case "$1" in
        --ffmpeg-tag) FFMPEG_TAG="$2"; shift 2 ;;
        --mpv-tag) MPV_TAG="$2"; shift 2 ;;
        --work-root) WORK="$2"; shift 2 ;;
        --clean) CLEAN=1; shift ;;
        -h|--help) sed -n '2,20p' "$0"; exit 0 ;;
        *) echo "Unknown option: $1" >&2; exit 2 ;;
    esac
done

if [[ "$(uname -s)" != "Darwin" ]]; then
    echo "This script builds the macOS runtimes and must run on macOS." >&2
    exit 1
fi

mkdir -p "${WORK}"
WORK="$(cd "${WORK}" && pwd)"
case "${WORK}/" in
    "${REPO_ROOT}/"?*) ;;
    *) echo "Refusing to use a work root outside the repository: ${WORK}" >&2; exit 1 ;;
esac
if [[ "${CLEAN}" == "1" ]]; then
    rm -rf "${WORK}"
    mkdir -p "${WORK}"
fi

SRC="${WORK}/src"
BUILD="${WORK}/build"
PREFIX="${WORK}/install"
LOG="${WORK}/logs"
SOURCE_OFFER="${WORK}/source-offer"
mkdir -p "${SRC}" "${BUILD}" "${PREFIX}" "${LOG}" "${SOURCE_OFFER}"

for tool in git make meson ninja nasm pkg-config python3 brew; do
    if ! command -v "${tool}" >/dev/null 2>&1; then
        echo "Required tool not found: ${tool}. Install it with Homebrew (brew install meson ninja nasm pkgconf)." >&2
        exit 1
    fi
done
for formula in libass libplacebo little-cms2 luajit; do
    if ! brew list --versions "${formula}" >/dev/null 2>&1; then
        echo "Required Homebrew formula not installed: ${formula} (brew install ${formula})." >&2
        exit 1
    fi
done

HOMEBREW_PREFIX="$(brew --prefix)"
JOBS="$(sysctl -n hw.ncpu)"
# Keep local paths out of the binaries: __FILE__ in assertions and debug info.
PREFIX_MAPS="-ffile-prefix-map=${WORK}=/build -ffile-prefix-map=${HOMEBREW_PREFIX}=/homebrew"

# ---------------------------------------------------------------- FFmpeg
if [[ ! -d "${SRC}/ffmpeg/.git" ]]; then
    git clone --quiet https://github.com/FFmpeg/FFmpeg.git "${SRC}/ffmpeg"
fi
git -C "${SRC}/ffmpeg" fetch --quiet --tags --force
git -C "${SRC}/ffmpeg" checkout --quiet -f "${FFMPEG_TAG}"
git -C "${SRC}/ffmpeg" clean -fdxq

# --disable-autodetect keeps FFmpeg from picking up Homebrew libraries
# (including GPL ones); only macOS system frameworks and libraries are enabled.
FFMPEG_CONFIGURE=(
    ./configure
    --prefix=/
    --install-name-dir=@rpath
    --enable-shared
    --disable-static
    --disable-debug
    --disable-doc
    --disable-ffplay
    --disable-ffprobe
    --disable-gpl
    --disable-nonfree
    --disable-autodetect
    --enable-appkit
    --enable-avfoundation
    --enable-coreimage
    --enable-audiotoolbox
    --enable-videotoolbox
    --enable-securetransport
    --enable-zlib
    --enable-bzlib
    --enable-iconv
    "--extra-cflags=${PREFIX_MAPS}"
    # iconv lives in /usr/lib/libiconv.dylib on macOS, not in libSystem.
    --extra-libs=-liconv
    # The package script rewrites install names and rpaths; leave room for them.
    --extra-ldflags=-Wl,-headerpad_max_install_names
)
printf '%q ' "${FFMPEG_CONFIGURE[@]}" >"${LOG}/ffmpeg-configure.args"
printf '\n' >>"${LOG}/ffmpeg-configure.args"
(
    cd "${SRC}/ffmpeg"
    # An empty pkg-config search path: FFmpeg must not see any Homebrew package.
    PKG_CONFIG_LIBDIR="" PKG_CONFIG_PATH="" "${FFMPEG_CONFIGURE[@]}" >"${LOG}/ffmpeg-configure.log" 2>&1 || {
        tail -n 30 "${LOG}/ffmpeg-configure.log" >&2
        exit 1
    }
    # FFmpeg embeds its configure line (shown by "ffmpeg -version"), which holds
    # the local paths of the prefix maps. Write the mapped names instead.
    sed -i '' -e "s|${WORK}|/build|g" -e "s|${HOMEBREW_PREFIX}|/homebrew|g" config.h
    make -j"${JOBS}" >"${LOG}/ffmpeg-make.log" 2>&1 || { tail -n 30 "${LOG}/ffmpeg-make.log" >&2; exit 1; }
    make DESTDIR="${PREFIX}" install >"${LOG}/ffmpeg-install.log" 2>&1
    find "${PREFIX}/lib/pkgconfig" -name '*.pc' -type f -print0 |
        while IFS= read -r -d '' pc_file; do
            sed -i '' \
                -e "s|^prefix=.*|prefix=${PREFIX}|" \
                -e 's|^exec_prefix=.*|exec_prefix=${prefix}|' \
                -e 's|^libdir=.*|libdir=${prefix}/lib|' \
                -e 's|^includedir=.*|includedir=${prefix}/include|' \
                "${pc_file}"
        done
    git diff >"${SOURCE_OFFER}/ffmpeg-changes.diff"
)

# The ffmpeg tool finds its libraries next to it in the build tree.
install_name_tool -add_rpath @executable_path/../lib "${PREFIX}/bin/ffmpeg" 2>/dev/null || true

"${PREFIX}/bin/ffmpeg" -L >"${LOG}/ffmpeg-license.txt" 2>&1
# ffmpeg -L wraps its text, so join the lines before matching the license name.
LICENSE_TEXT="$(tr -s '\n ' '  ' <"${LOG}/ffmpeg-license.txt")"
"${PREFIX}/bin/ffmpeg" -version >"${LOG}/ffmpeg-version.txt" 2>&1
if grep -E -- '--enable-gpl|--enable-nonfree|--enable-libx264|--enable-libx265|--enable-libxvid' "${LOG}/ffmpeg-version.txt"; then
    echo "Forbidden GPL/nonfree FFmpeg configure flag detected." >&2
    exit 1
fi
if grep -F 'GNU General Public License' <<<"${LICENSE_TEXT}" >/dev/null; then
    echo "FFmpeg reported GPL licensing instead of LGPL." >&2
    exit 1
fi
if ! grep -F 'GNU Lesser General Public License' <<<"${LICENSE_TEXT}" >/dev/null; then
    echo "FFmpeg did not report LGPL licensing." >&2
    exit 1
fi

# ---------------------------------------------------------------- libmpv
if [[ ! -d "${SRC}/mpv/.git" ]]; then
    git clone --quiet https://github.com/mpv-player/mpv.git "${SRC}/mpv"
fi
git -C "${SRC}/mpv" fetch --quiet --tags --force
git -C "${SRC}/mpv" checkout --quiet -f "${MPV_TAG}"
git -C "${SRC}/mpv" clean -fdxq

# Our LGPL FFmpeg comes first, so pkg-config never resolves Homebrew's GPL ffmpeg.
# Homebrew describes the macOS system libraries (zlib, bzip2, ...) that its
# packages depend on in .pc files under Library/Homebrew/os/mac/pkgconfig/<macOS>.
SYSTEM_PC_DIR="$(pkg-config --variable pc_path pkg-config | tr ':' '\n' | grep '/os/mac/pkgconfig/' | head -n 1 || true)"
MPV_PC_PATH="${PREFIX}/lib/pkgconfig:${HOMEBREW_PREFIX}/lib/pkgconfig:${HOMEBREW_PREFIX}/share/pkgconfig"
if [[ -n "${SYSTEM_PC_DIR}" ]]; then
    MPV_PC_PATH="${MPV_PC_PATH}:${SYSTEM_PC_DIR}"
fi
export PKG_CONFIG_PATH="${MPV_PC_PATH}"
export PKG_CONFIG_LIBDIR="${MPV_PC_PATH}"

# libmpv is used only through its render API (WebFrameBridge draws with OpenGL),
# so the player front end (cplayer, cocoa-cb) is not built. Cocoa and Swift stay
# on because VideoToolbox hardware decoding through OpenGL needs gl-cocoa, and
# mpv's Cocoa code needs Swift; the Swift runtime is part of macOS. Homebrew packages that a
# macOS app does not need (X11, SDL2, PulseAudio, ...) are disabled so they are
# never linked and bundled. audiounit is the iOS audio output. Lua (LuaJIT) is required
# for mpv's ytdl_hook, which plays YouTube URLs through yt-dlp.
MPV_MESON_OPTIONS=(
    -Dbuildtype=release
    -Dc_link_args=-Wl,-headerpad_max_install_names
    -Dobjc_link_args=-Wl,-headerpad_max_install_names
    -Dlibmpv=true
    -Dcplayer=false
    -Dgpl=false
    -Ddefault_library=shared
    -Dbuild-date=false
    -Dtests=false
    -Dmanpage-build=disabled
    -Dhtml-build=disabled
    -Dpdf-build=disabled
    -Dlua=luajit
    -Djavascript=disabled
    -Dcdda=disabled
    -Ddvbin=disabled
    -Ddvdnav=disabled
    -Dlibarchive=disabled
    -Dlibbluray=disabled
    -Drubberband=disabled
    -Dvapoursynth=disabled
    -Djack=disabled
    -Dcaca=disabled
    -Duchardet=disabled
    -Djpeg=disabled
    -Dzimg=disabled
    -Dsdl2-audio=disabled
    -Dsdl2-video=disabled
    -Dvulkan=disabled
    -Dswift-build=enabled
    -Dcocoa=enabled
    -Dgl-cocoa=enabled
    -Dmacos-cocoa-cb=disabled
    -Dmacos-media-player=disabled
    -Dmacos-touchbar=disabled
    -Dsdl2-gamepad=disabled
    -Dx11=disabled
    -Dx11-clipboard=disabled
    -Dxv=disabled
    -Dwayland=disabled
    -Degl=disabled
    -Ddrm=disabled
    -Dgbm=disabled
    -Dvaapi=disabled
    -Dvdpau=disabled
    -Dopenal=disabled
    -Dpulse=disabled
    -Dpipewire=disabled
    -Dsndio=disabled
    -Doss-audio=disabled
    -Dsixel=disabled
    -Dshaderc=disabled
    -Dspirv-cross=disabled
    -Daudiounit=disabled
    -Dlcms2=enabled
    -Dgl=enabled
    -Dplain-gl=enabled
    -Dcoreaudio=enabled
    -Dvideotoolbox-gl=enabled
)
printf '%q ' "${MPV_MESON_OPTIONS[@]}" >"${LOG}/mpv-meson.args"
printf '\n' >>"${LOG}/mpv-meson.args"

rm -rf "${BUILD}/mpv"
# libmpv embeds its meson options (including the prefix) in the binary, so build
# with a neutral prefix of "/" and install into $PREFIX with --destdir, as on Windows.
export CFLAGS="${CFLAGS:-} ${PREFIX_MAPS}"
export OBJCFLAGS="${OBJCFLAGS:-} ${PREFIX_MAPS}"
meson setup "${BUILD}/mpv" "${SRC}/mpv" --prefix=/ "${MPV_MESON_OPTIONS[@]}" >"${LOG}/mpv-meson-setup.log" 2>&1 || {
    tail -n 40 "${LOG}/mpv-meson-setup.log" >&2
    exit 1
}
meson compile -C "${BUILD}/mpv" >"${LOG}/mpv-meson-compile.log" 2>&1 || { tail -n 40 "${LOG}/mpv-meson-compile.log" >&2; exit 1; }
meson install -C "${BUILD}/mpv" --destdir "${PREFIX}" >"${LOG}/mpv-meson-install.log" 2>&1

LIBMPV="${PREFIX}/lib/libmpv.2.dylib"
test -f "${LIBMPV}"
install_name_tool -id @rpath/libmpv.2.dylib "${LIBMPV}"

# libmpv must link this FFmpeg build, never Homebrew's GPL ffmpeg.
otool -L "${LIBMPV}" >"${LOG}/libmpv-otool.txt"
if grep -E '/(ffmpeg|x264|x265|xvid)[^ ]*/lib/' "${LOG}/libmpv-otool.txt"; then
    echo "libmpv links a Homebrew FFmpeg or GPL codec library." >&2
    exit 1
fi
for library in libavcodec libavformat libavutil libswscale libswresample; do
    if ! grep -E "@rpath/${library}\\.[0-9]+\\.dylib" "${LOG}/libmpv-otool.txt" >/dev/null; then
        echo "libmpv does not link ${library} from this build." >&2
        exit 1
    fi
done

# The package script strips symbols; check a stripped copy for local paths.
cp "${LIBMPV}" "${BUILD}/libmpv.stripped.dylib"
strip -x "${BUILD}/libmpv.stripped.dylib"
if strings -a "${BUILD}/libmpv.stripped.dylib" | grep -F -e "${WORK}" -e "${HOME}" >/dev/null; then
    echo "The stripped libmpv still embeds a local build path." >&2
    exit 1
fi
rm -f "${BUILD}/libmpv.stripped.dylib"
git -C "${SRC}/mpv" diff >"${SOURCE_OFFER}/mpv-changes.diff"

# ---------------------------------------------------------------- manifest
python3 - "${WORK}" "${REPO_ROOT}" "${FFMPEG_TAG}" "${MPV_TAG}" "${ARCH}" "${HOMEBREW_PREFIX}" <<'PYTHON'
import datetime, hashlib, json, os, subprocess, sys

work, repo_root, ffmpeg_tag, mpv_tag, arch, homebrew_prefix = sys.argv[1:7]
prefix = os.path.join(work, "install")
logs = os.path.join(work, "logs")

def public(text):
    return (text.replace(prefix, "<runtime-install>")
                .replace(work, "<runtime-build-root>")
                .replace(homebrew_prefix, "<homebrew>")
                .replace(os.path.expanduser("~"), "<home>"))

def read(name):
    path = os.path.join(logs, name)
    return open(path, encoding="utf-8", errors="replace").read() if os.path.exists(path) else ""

def commit(path):
    return subprocess.check_output(["git", "-C", path, "rev-parse", "HEAD"], text=True).strip()

def hashes(root, suffixes):
    items = []
    for directory, _, files in os.walk(root):
        for name in sorted(files):
            full = os.path.join(directory, name)
            if os.path.islink(full) or not name.endswith(suffixes):
                continue
            data = open(full, "rb").read()
            items.append({"path": os.path.relpath(full, root), "sha256": hashlib.sha256(data).hexdigest(), "bytes": len(data)})
    return sorted(items, key=lambda item: item["path"])

relative_work = os.path.relpath(work, repo_root)
manifest = {
    "schema": "https://webframebridge.local/schemas/lgpl-runtime-manifest-v1",
    "generated_at_utc": datetime.datetime.now(datetime.timezone.utc).isoformat(),
    "target": f"macos-{arch}",
    "license_mode": "LGPL",
    "work_root": relative_work,
    "install_dir": os.path.join(relative_work, "install"),
    "ffmpeg": {
        "repository": "https://github.com/FFmpeg/FFmpeg",
        "tag": ffmpeg_tag,
        "commit": commit(os.path.join(work, "src", "ffmpeg")),
        "configure_line": public(read("ffmpeg-configure.args")).strip(),
        "license_output": public(read("ffmpeg-license.txt")).strip(),
        "version_output": public(read("ffmpeg-version.txt")).strip(),
    },
    "mpv": {
        "repository": "https://github.com/mpv-player/mpv",
        "tag": mpv_tag,
        "commit": commit(os.path.join(work, "src", "mpv")),
        "meson_options": read("mpv-meson.args").strip(),
        "license_note": "Built with -Dgpl=false for libmpv. Linked libraries, including FFmpeg, must remain LGPL-compatible.",
    },
    "artifacts": hashes(os.path.join(prefix, "bin"), ("ffmpeg",)) + hashes(os.path.join(prefix, "lib"), (".dylib",)),
    "logs": hashes(logs, (".txt", ".log", ".args")),
}
with open(os.path.join(work, "runtime-manifest.json"), "w", encoding="utf-8") as handle:
    json.dump(manifest, handle, indent=2)
    handle.write("\n")
PYTHON

echo "LGPL runtimes were built under: ${PREFIX}"
echo "Runtime manifest: ${WORK}/runtime-manifest.json"
