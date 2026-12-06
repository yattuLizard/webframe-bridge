#!/bin/bash
#
# Download the official Node.js macOS release that yt-dlp uses to solve
# YouTube's JavaScript challenges (see scripts/fetch-node-windows.ps1 for why
# Node.js is used instead of Deno).
#
# Files are written to:
#   <destination>/node
#   <destination>/source/<version>/LICENSE
#   <destination>/source/<version>/SHASUMS256.txt
#   <destination>/source/<version>/node.sha256
#
# The release tarball is checked against the official SHASUMS256.txt, and the
# node binary must carry a valid Developer ID signature of the Node.js project.
#
# Usage: scripts/fetch-node-macos.sh [--version lts|<version>] [--arch arm64|x64] [--destination <dir>]

set -euo pipefail

VERSION="lts"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DESTINATION="$(cd "${SCRIPT_DIR}/.." && pwd)/.deps/node-macos"
case "$(uname -m)" in
    arm64) ARCH="arm64" ;;
    *) ARCH="x64" ;;
esac
USER_AGENT="WebFrameBridge-release-tools"

while [[ $# -gt 0 ]]; do
    case "$1" in
        --version) VERSION="$2"; shift 2 ;;
        --arch) ARCH="$2"; shift 2 ;;
        --destination) DESTINATION="$2"; shift 2 ;;
        -h|--help) sed -n '2,18p' "$0"; exit 0 ;;
        *) echo "Unknown option: $1" >&2; exit 2 ;;
    esac
done

if [[ "${VERSION}" == "lts" ]]; then
    TAG="$(curl -fsSL -A "${USER_AGENT}" https://nodejs.org/dist/index.json |
        python3 -c 'import json,sys; print(next(r["version"] for r in json.load(sys.stdin) if r["lts"]))')"
else
    TAG="v${VERSION#v}"
fi
VERSION_NUMBER="${TAG#v}"
BASE="https://nodejs.org/dist/${TAG}"
TARBALL="node-${TAG}-darwin-${ARCH}.tar.gz"

mkdir -p "${DESTINATION}"
DESTINATION="$(cd "${DESTINATION}" && pwd)"
SOURCE_DIR="${DESTINATION}/source/${VERSION_NUMBER}"
TEMP_DIR="$(mktemp -d)"
trap 'rm -rf "${TEMP_DIR}"' EXIT

curl -fsSL -A "${USER_AGENT}" -o "${TEMP_DIR}/SHASUMS256.txt" "${BASE}/SHASUMS256.txt"
curl -fsSL -A "${USER_AGENT}" -o "${TEMP_DIR}/${TARBALL}" "${BASE}/${TARBALL}"
EXPECTED="$(awk -v asset="${TARBALL}" '$2 == asset { print tolower($1) }' "${TEMP_DIR}/SHASUMS256.txt")"
ACTUAL="$(shasum -a 256 "${TEMP_DIR}/${TARBALL}" | awk '{ print $1 }')"
if [[ -z "${EXPECTED}" || "${EXPECTED}" != "${ACTUAL}" ]]; then
    echo "The Node.js release tarball does not match the official SHASUMS256.txt." >&2
    exit 1
fi

tar -xzf "${TEMP_DIR}/${TARBALL}" -C "${TEMP_DIR}"
ROOT="${TEMP_DIR}/node-${TAG}-darwin-${ARCH}"
NODE="${ROOT}/bin/node"
if ! codesign --verify --strict "${NODE}" 2>/dev/null; then
    echo "The node binary does not carry a valid code signature." >&2
    exit 1
fi
AUTHORITY="$(codesign -dvv "${NODE}" 2>&1 | awk -F= '/^Authority=Developer ID Application/ && !found { print $2; found = 1 }')"
case "${AUTHORITY}" in
    *"Node.js Foundation"*|*"OpenJS Foundation"*) ;;
    *) echo "The node binary is not signed by the Node.js project (signer: ${AUTHORITY:-none})." >&2; exit 1 ;;
esac

mkdir -p "${SOURCE_DIR}"
install -m 0755 "${NODE}" "${DESTINATION}/node"
cp "${ROOT}/LICENSE" "${SOURCE_DIR}/LICENSE"
cp "${TEMP_DIR}/SHASUMS256.txt" "${SOURCE_DIR}/SHASUMS256.txt"
shasum -a 256 "${DESTINATION}/node" | awk '{ print $1 }' >"${SOURCE_DIR}/node.sha256"
echo "${VERSION_NUMBER}" >"${DESTINATION}/VERSION"

echo "Node.js ${TAG} (darwin-${ARCH}, signed by ${AUTHORITY}) is ready in ${DESTINATION}"
