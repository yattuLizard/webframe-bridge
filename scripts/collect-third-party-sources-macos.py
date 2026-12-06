#!/usr/bin/env python3
"""Collect the source code that goes with a macOS public package.

Reads package-verification.json written by scripts/package-public-release-macos.py
and builds <package-name>.zip with:

* homebrew-sources/: the upstream source archive of every bundled Homebrew
  package under a copyleft license (LGPL, GPL, MPL, ...), including the Qt
  modules. Each archive is fetched with `brew fetch --build-from-source` and
  must match the version that was bundled.
* yt-dlp-components/: the source distributions of the copyleft Python
  packages bundled inside yt-dlp_macos (mutagen, GPL-2.0-or-later; certifi,
  MPL-2.0), at the versions that the bundled executable reports, checked
  against the SHA-256 published by PyPI.
* node/: the Node.js source archive matching the bundled node, checked against
  the official SHASUMS256.txt.

The LGPL FFmpeg / libmpv, yt-dlp and Syphon sources are in the runtime source
ZIP that the package script writes.

Usage:
  scripts/collect-third-party-sources-macos.py \\
      --package-dir dist/WebFrameBridge-v1.2.1-macos-arm64 \\
      --package-name WebFrameBridge-v1.2.1-macos-third-party-source
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.request
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
COPYLEFT = re.compile(r"(GPL|MPL|EPL|CDDL|OFL)", re.IGNORECASE)
USER_AGENT = "WebFrameBridge-release-tools"
YT_DLP_COPYLEFT_PACKAGES = {"mutagen": "GPL-2.0-or-later", "certifi": "MPL-2.0"}


def run(command: list[str]) -> str:
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode != 0:
        raise SystemExit(f"error: {' '.join(command)} failed:\n{result.stderr}{result.stdout}")
    return result.stdout


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def download(url: str, destination: Path) -> None:
    request = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    with urllib.request.urlopen(request) as response, destination.open("wb") as handle:
        shutil.copyfileobj(response, handle)


def collect_homebrew(packages: list[dict], target: Path) -> list[dict]:
    collected = []
    for package in packages:
        if not COPYLEFT.search(package["license"]):
            continue
        formula = package["formula"]
        info = json.loads(run(["brew", "info", "--json=v2", formula]))["formulae"][0]
        stable = info["versions"]["stable"]
        bundled = package["version"]
        # Installed kegs carry a revision suffix ("2.20_1"); the source is the same.
        if bundled.split("_")[0] != stable:
            raise SystemExit(
                f"error: {formula} {bundled} is bundled, but Homebrew's formula is now {stable}. "
                "Rebuild the package with the current Homebrew packages, or fetch this version's source by hand.")
        print(f"Fetching the source of {formula} {stable}", flush=True)
        run(["brew", "fetch", "--build-from-source", "--formula", formula])
        cached = Path(run(["brew", "--cache", "--build-from-source", "--formula", formula]).strip())
        if not cached.is_file():
            raise SystemExit(f"error: the source archive of {formula} was not downloaded.")
        suffix = "".join(Path(info["urls"]["stable"]["url"]).suffixes[-2:]) or cached.suffix
        destination = target / f"{formula}-{stable}{suffix}"
        shutil.copy2(cached, destination)
        expected = info["urls"]["stable"].get("checksum")
        actual = sha256(destination)
        if expected and expected != actual:
            raise SystemExit(f"error: the source archive of {formula} does not match Homebrew's checksum.")
        collected.append({
            "formula": formula,
            "version": stable,
            "license": package["license"],
            "url": info["urls"]["stable"]["url"],
            "file": destination.name,
            "sha256": actual,
        })
    return collected


def collect_yt_dlp_components(yt_dlp: Path, target: Path) -> list[dict]:
    result = subprocess.run([str(yt_dlp), "-v", "--ignore-config", "--no-update", "https://example.invalid/"],
                            capture_output=True, text=True)
    line = next((l for l in (result.stdout + result.stderr).splitlines() if "Optional libraries:" in l), None)
    if not line:
        raise SystemExit("error: could not read the bundled library versions from yt-dlp.")
    versions = {}
    for item in line.split("Optional libraries:", 1)[1].split(","):
        match = re.match(r"^\s*(.+)-([0-9][^-]*)\s*$", item)
        if match:
            versions[match.group(1).lower()] = match.group(2)
    collected = []
    for name, license_name in YT_DLP_COPYLEFT_PACKAGES.items():
        version = versions.get(name)
        if not version:
            print(f"warning: {name} is not bundled in yt-dlp; no source is added for it.", file=sys.stderr)
            continue
        request = urllib.request.Request(f"https://pypi.org/pypi/{name}/{version}/json", headers={"User-Agent": USER_AGENT})
        with urllib.request.urlopen(request) as response:
            release = json.load(response)
        sdist = next((u for u in release["urls"] if u["packagetype"] == "sdist"), None)
        if not sdist:
            raise SystemExit(f"error: PyPI has no source distribution of {name} {version}.")
        destination = target / sdist["filename"]
        print(f"Fetching {sdist['filename']}", flush=True)
        download(sdist["url"], destination)
        if sha256(destination) != sdist["digests"]["sha256"].lower():
            raise SystemExit(f"error: {sdist['filename']} does not match the SHA-256 published by PyPI.")
        collected.append({"package": name, "version": version, "license": license_name,
                          "file": f"yt-dlp-components/{sdist['filename']}", "url": sdist["url"],
                          "sha256": sdist["digests"]["sha256"].lower()})
    return collected


def collect_node(version: str, node_source_dir: Path, target: Path) -> dict:
    name = f"node-v{version}.tar.gz"
    sums = (node_source_dir / "SHASUMS256.txt").read_text()
    expected = next((line.split()[0] for line in sums.splitlines() if line.split()[-1] == name), None)
    if not expected:
        raise SystemExit(f"error: SHASUMS256.txt does not list {name}.")
    destination = target / name
    print(f"Fetching {name}", flush=True)
    download(f"https://nodejs.org/dist/v{version}/{name}", destination)
    if sha256(destination) != expected:
        raise SystemExit(f"error: {name} does not match the official SHASUMS256.txt.")
    return {"file": f"node/{name}", "sha256": expected}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--package-dir", required=True, help="The staged package directory (dist/<package-name>)")
    parser.add_argument("--package-name", required=True)
    parser.add_argument("--node-dir", default=".deps/node-macos")
    parser.add_argument("--yt-dlp", default=".deps/yt-dlp-macos/yt-dlp")
    parser.add_argument("--output-dir", default="dist")
    args = parser.parse_args()

    package_dir = (REPO_ROOT / args.package_dir).resolve()
    verification = json.loads((package_dir / "package-verification.json").read_text())
    output_dir = (REPO_ROOT / args.output_dir).resolve()

    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp) / args.package_name
        (root / "homebrew-sources").mkdir(parents=True)
        (root / "node").mkdir()
        (root / "yt-dlp-components").mkdir()
        homebrew = collect_homebrew(verification["homebrew_packages"], root / "homebrew-sources")
        components = collect_yt_dlp_components((REPO_ROOT / args.yt_dlp).resolve(), root / "yt-dlp-components")
        node_version = verification["helpers"]["node"]["version"]
        node = collect_node(node_version, (REPO_ROOT / args.node_dir / "source" / node_version).resolve(), root / "node")
        index = {"package": verification["package_name"], "homebrew_sources": homebrew,
                 "yt_dlp_components": components, "node_source": node}
        (root / "SOURCES.json").write_text(json.dumps(index, indent=2) + "\n", encoding="utf-8")
        lines = ["Source code for the third-party components bundled in " + verification["package_name"], ""]
        for item in homebrew:
            lines.append(f"homebrew-sources/{item['file']}  ({item['formula']} {item['version']}, {item['license']})  {item['url']}")
        for item in components:
            lines.append(f"{item['file']}  ({item['package']} {item['version']}, {item['license']}, bundled inside yt-dlp)  {item['url']}")
        lines.append(f"{node['file']}  (Node.js {node_version})")
        (root / "README.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
        for name in ("LICENSE", "THIRD_PARTY_NOTICES.md", "SOURCE_OFFER.md"):
            shutil.copy2(REPO_ROOT / name, root / name)
        archive = output_dir / f"{args.package_name}.zip"
        archive.unlink(missing_ok=True)
        run(["ditto", "-c", "-k", "--keepParent", str(root), str(archive)])
    print(f"Third-party source package: {archive}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
