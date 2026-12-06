#!/bin/bash
#
# Build Syphon.framework from the official Syphon-Framework sources for the
# macOS Syphon output.
#
# Syphon has no recent tagged release (tag "5" dates from 2019 and predates the
# core-profile OpenGL server), so a known upstream commit is pinned here, as OBS
# does. The framework is BSD-3-Clause licensed; packages ship its License.txt.
#
# Output:
#   <destination>/Syphon.framework
#   <destination>/source/Syphon-Framework-<commit>.tar.gz   (git archive of the pinned commit)
#   <destination>/source/License.txt
#   <destination>/syphon-manifest.json
#
# Usage: scripts/fetch-syphon-macos.sh [--commit <sha>] [--destination <dir>] [--arch "arm64 x86_64"]

set -euo pipefail

SYPHON_REPOSITORY="https://github.com/Syphon/Syphon-Framework.git"
SYPHON_COMMIT="f4761677a45b8034a3c2069ec0f3d2553da81fba"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DESTINATION="$(cd "${SCRIPT_DIR}/.." && pwd)/.deps/syphon"
ARCHS="$(uname -m)"
DEPLOYMENT_TARGET="11.0"

while [[ $# -gt 0 ]]; do
    case "$1" in
        --commit) SYPHON_COMMIT="$2"; shift 2 ;;
        --destination) DESTINATION="$2"; shift 2 ;;
        --arch) ARCHS="$2"; shift 2 ;;
        --deployment-target) DEPLOYMENT_TARGET="$2"; shift 2 ;;
        -h|--help) sed -n '2,20p' "$0"; exit 0 ;;
        *) echo "Unknown option: $1" >&2; exit 2 ;;
    esac
done

if [[ "$(uname -s)" != "Darwin" ]]; then
    echo "Syphon is available only on macOS." >&2
    exit 1
fi

mkdir -p "${DESTINATION}"
DESTINATION="$(cd "${DESTINATION}" && pwd)"
SOURCE_DIR="${DESTINATION}/src"
BUILD_DIR="${DESTINATION}/build"

if [[ ! -d "${SOURCE_DIR}/.git" ]]; then
    rm -rf "${SOURCE_DIR}"
    git clone --quiet "${SYPHON_REPOSITORY}" "${SOURCE_DIR}"
fi
git -C "${SOURCE_DIR}" fetch --quiet origin
git -C "${SOURCE_DIR}" checkout --quiet --detach "${SYPHON_COMMIT}"
RESOLVED_COMMIT="$(git -C "${SOURCE_DIR}" rev-parse HEAD)"

rm -rf "${BUILD_DIR}"
xcodebuild \
    -project "${SOURCE_DIR}/Syphon.xcodeproj" \
    -scheme Syphon \
    -configuration Release \
    -derivedDataPath "${BUILD_DIR}" \
    ARCHS="${ARCHS}" \
    ONLY_ACTIVE_ARCH=NO \
    MACOSX_DEPLOYMENT_TARGET="${DEPLOYMENT_TARGET}" \
    CODE_SIGNING_ALLOWED=NO \
    DEBUG_INFORMATION_FORMAT=dwarf \
    "OTHER_CFLAGS=-ffile-prefix-map=${DESTINATION}=/syphon" \
    build >"${DESTINATION}/xcodebuild.log" 2>&1 || {
        echo "xcodebuild failed; see ${DESTINATION}/xcodebuild.log" >&2
        tail -n 30 "${DESTINATION}/xcodebuild.log" >&2
        exit 1
    }

BUILT_FRAMEWORK="${BUILD_DIR}/Build/Products/Release/Syphon.framework"
if [[ ! -f "${BUILT_FRAMEWORK}/Syphon" ]]; then
    echo "Syphon.framework was not produced." >&2
    exit 1
fi

rm -rf "${DESTINATION}/Syphon.framework"
ditto "${BUILT_FRAMEWORK}" "${DESTINATION}/Syphon.framework"
# Debug symbols name the local build paths; release packages must not carry them.
strip -x -S "${DESTINATION}/Syphon.framework/Versions/A/Syphon"
if strings -a "${DESTINATION}/Syphon.framework/Versions/A/Syphon" | grep -F -q "${DESTINATION}"; then
    echo "Syphon.framework still contains the local build path." >&2
    exit 1
fi

mkdir -p "${DESTINATION}/source"
git -C "${SOURCE_DIR}" archive --format=tar.gz --prefix="Syphon-Framework-${RESOLVED_COMMIT}/" \
    -o "${DESTINATION}/source/Syphon-Framework-${RESOLVED_COMMIT}.tar.gz" "${RESOLVED_COMMIT}"
cp "${SOURCE_DIR}/License.txt" "${DESTINATION}/source/License.txt"

BINARY="${DESTINATION}/Syphon.framework/Syphon"
SHA256="$(shasum -a 256 "${BINARY}" | awk '{print $1}')"
BUILT_ARCHS="$(lipo -archs "${BINARY}")"
cat >"${DESTINATION}/syphon-manifest.json" <<EOF
{
  "component": "Syphon.framework",
  "license": "BSD-3-Clause",
  "repository": "${SYPHON_REPOSITORY}",
  "commit": "${RESOLVED_COMMIT}",
  "architectures": "${BUILT_ARCHS}",
  "macos_deployment_target": "${DEPLOYMENT_TARGET}",
  "binary_sha256": "${SHA256}",
  "source_archive": "source/Syphon-Framework-${RESOLVED_COMMIT}.tar.gz"
}
EOF

echo "Syphon.framework (${RESOLVED_COMMIT}, ${BUILT_ARCHS}) is ready in ${DESTINATION}"
