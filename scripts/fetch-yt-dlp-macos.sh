#!/bin/bash
#
# Download the official yt-dlp macOS executable together with the files needed
# to redistribute it: the matching source tarball and THIRD_PARTY_LICENSES.txt.
#
# The official yt-dlp_macos is a PyInstaller-bundled universal executable that
# contains GPLv3+ code, so, like yt-dlp.exe on Windows, the combined executable
# is distributed under GPL-3.0-or-later. Public packages therefore ship its
# third-party license list and offer the matching source tarball.
#
# Files are written to:
#   <destination>/yt-dlp                               (renamed from yt-dlp_macos)
#   <destination>/source/<version>/yt-dlp.tar.gz
#   <destination>/source/<version>/THIRD_PARTY_LICENSES.txt
#   <destination>/source/<version>/SHA2-256SUMS
# yt-dlp_macos and yt-dlp.tar.gz are verified against the release SHA2-256SUMS.
#
# Usage: scripts/fetch-yt-dlp-macos.sh [--version <tag>|latest] [--destination <dir>]

set -euo pipefail

VERSION="latest"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DESTINATION="$(cd "${SCRIPT_DIR}/.." && pwd)/.deps/yt-dlp-macos"
USER_AGENT="WebFrameBridge-release-tools"

while [[ $# -gt 0 ]]; do
    case "$1" in
        --version) VERSION="$2"; shift 2 ;;
        --destination) DESTINATION="$2"; shift 2 ;;
        -h|--help) sed -n '2,22p' "$0"; exit 0 ;;
        *) echo "Unknown option: $1" >&2; exit 2 ;;
    esac
done

if [[ "${VERSION}" == "latest" ]]; then
    TAG="$(curl -fsSL -A "${USER_AGENT}" https://api.github.com/repos/yt-dlp/yt-dlp/releases/latest |
        python3 -c 'import json,sys; print(json.load(sys.stdin)["tag_name"])')"
else
    TAG="${VERSION}"
fi
RELEASE_BASE="https://github.com/yt-dlp/yt-dlp/releases/download/${TAG}"

mkdir -p "${DESTINATION}"
DESTINATION="$(cd "${DESTINATION}" && pwd)"
SOURCE_DIR="${DESTINATION}/source/${TAG}"
TEMP_DIR="$(mktemp -d)"
trap 'rm -rf "${TEMP_DIR}"' EXIT

fetch() {
    curl -fsSL -A "${USER_AGENT}" -o "$2" "$1"
}

assert_sha256() {
    local path="$1" asset="$2" expected actual
    expected="$(awk -v asset="${asset}" '$2 == asset { print tolower($1) }' "${TEMP_DIR}/SHA2-256SUMS")"
    if [[ -z "${expected}" ]]; then
        echo "SHA2-256SUMS does not list ${asset}." >&2
        exit 1
    fi
    actual="$(shasum -a 256 "${path}" | awk '{ print $1 }')"
    if [[ "${actual}" != "${expected}" ]]; then
        echo "SHA-256 mismatch for ${asset}: expected ${expected}, got ${actual}" >&2
        exit 1
    fi
}

fetch "${RELEASE_BASE}/SHA2-256SUMS" "${TEMP_DIR}/SHA2-256SUMS"
fetch "${RELEASE_BASE}/yt-dlp.tar.gz" "${TEMP_DIR}/yt-dlp.tar.gz"
assert_sha256 "${TEMP_DIR}/yt-dlp.tar.gz" "yt-dlp.tar.gz"
fetch "https://raw.githubusercontent.com/yt-dlp/yt-dlp/${TAG}/THIRD_PARTY_LICENSES.txt" "${TEMP_DIR}/THIRD_PARTY_LICENSES.txt"
fetch "${RELEASE_BASE}/yt-dlp_macos" "${TEMP_DIR}/yt-dlp_macos"
assert_sha256 "${TEMP_DIR}/yt-dlp_macos" "yt-dlp_macos"

mkdir -p "${SOURCE_DIR}"
install -m 0755 "${TEMP_DIR}/yt-dlp_macos" "${DESTINATION}/yt-dlp"
# Downloads made by curl carry no quarantine attribute; clear it in case one was copied in.
xattr -d com.apple.quarantine "${DESTINATION}/yt-dlp" 2>/dev/null || true
cp "${TEMP_DIR}/SHA2-256SUMS" "${TEMP_DIR}/yt-dlp.tar.gz" "${TEMP_DIR}/THIRD_PARTY_LICENSES.txt" "${SOURCE_DIR}/"
shasum -a 256 "${DESTINATION}/yt-dlp" | awk '{ print $1 }' >"${SOURCE_DIR}/yt-dlp_macos.sha256"
echo "${TAG}" >"${DESTINATION}/VERSION"

echo "yt-dlp ${TAG} files are ready in ${DESTINATION}"
