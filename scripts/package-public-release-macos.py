#!/usr/bin/env python3
"""Create the macOS public release ZIP of WebFrameBridge.

The package is assembled from runtime artifacts whose origin and license are
known, the same way scripts/package-public-release-windows.ps1 does it:

* Qt frameworks and plugins deployed by macdeployqt. Qt Multimedia's FFmpeg
  backend is removed (Homebrew builds it against GPL FFmpeg); Qt Multimedia
  then uses its native Darwin backend.
* libmpv and FFmpeg from scripts/build-lgpl-runtimes-macos.sh (LGPL build),
  checked against its runtime-manifest.json.
* libmpv's other dependencies from Homebrew. Each one is recorded with its
  formula, version and license, and GPL-only licenses are refused.
* yt-dlp (scripts/fetch-yt-dlp-macos.sh), Node.js (scripts/fetch-node-macos.sh)
  and Syphon.framework (scripts/fetch-syphon-macos.sh).
* Optionally the NDI runtime (--include-ndi-runtime), only for the separate
  NDI package and only together with the NDI license material.

The app is signed ad hoc. Notarization needs a Developer ID and is not done here.

Usage:
  scripts/package-public-release-macos.py --build-dir build-mac \\
      --package-name WebFrameBridge-v1.2.0-macos-arm64 \\
      --source-package-name WebFrameBridge-v1.2.0-macos-lgpl-runtime-source
"""

from __future__ import annotations

import argparse
import datetime
import hashlib
import json
import os
import platform
import plistlib
import re
import shutil
import stat
import subprocess
import sys
import tempfile
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
SYSTEM_PREFIXES = ("/usr/lib/", "/System/Library/")
FORBIDDEN_DEPENDENCY_PATTERN = re.compile(r"(x264|x265|xvid|xvidcore|libpostproc|librubberband|libfdk)", re.IGNORECASE)
FORBIDDEN_FFMPEG_FLAGS = ("--enable-gpl", "--enable-nonfree", "--enable-libx264", "--enable-libx265", "--enable-libxvid")
FFMPEG_LIBRARY_PATTERN = re.compile(r"^lib(avcodec|avdevice|avfilter|avformat|avutil|swresample|swscale)\.\d+\.dylib$")
# Qt plugins that macdeployqt deploys but WebFrameBridge does not use. The
# virtual keyboard is GPL-3.0-only in Qt's open-source edition, the PDF image
# format plugin comes from Qt WebEngine (Chromium), and the GLib network
# information backend would pull in GLib; macOS has its own backend.
EXCLUDED_QT_PLUGINS = (
    "platforminputcontexts/*virtualkeyboard*",
    "imageformats/libqpdf*",
    "networkinformation/libqglib*",
)
# "GPL WITH <exception>" terms that do not reach a program that only links or
# loads the library: the GCC runtime library exception, the Classpath
# exception, and Qt's exception for the output of its build tools (moc, uic,
# ...), which is what Homebrew's qtbase license lists it for.
LINKING_EXCEPTIONS = {"GCC-exception-3.1", "Classpath-exception-2.0", "Qt-GPL-exception-1.0"}
# Formulae whose Homebrew license names GPL terms for parts that are not in
# the bundled library (command-line tools, tests, ...). Each entry was checked
# against the upstream sources; it applies only while Homebrew's license string
# stays exactly the same, so a license change stops the package for review.
REVIEWED_HOMEBREW_LICENSES: dict[str, dict[str, str]] = {
    "fribidi": {
        "homebrew_license": "GPL-2.0-or-later AND LGPL-2.1-or-later",
        "note": "libfribidi is LGPL-2.1-or-later (README.md and COPYING); the GPL terms cover the fribidi command-line tool, which is not bundled.",
    },
    "qtmultimedia": {
        "homebrew_license": "(LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only) AND (MPL-2.0 AND BSD-3-Clause) AND Apache-2.0 AND BSD-3-Clause AND GPL-3.0-only AND MIT",
        "note": "The Qt Multimedia module is available under LGPLv3 (https://doc.qt.io/qt-6/qtmultimedia-index.html, Licenses and attributions); Homebrew's list adds the GPL-3.0-only files of the source tree (examples, tests, tools), which are not bundled.",
    },
    "xz": {
        "homebrew_license": "0BSD AND GPL-2.0-or-later",
        "note": "liblzma is 0BSD (COPYING); the GPL terms cover the xzgrep, xzdiff, xzless and xzmore scripts, which are not bundled.",
    },
    "gettext": {
        "homebrew_license": "GPL-3.0-or-later AND LGPL-2.1-or-later",
        "note": "libintl (gettext-runtime/intl) is LGPL-2.1-or-later; the GPL terms cover the gettext tools and libgettextpo, which are not bundled.",
    },
}
MACHO_MAGICS = {
    b"\xfe\xed\xfa\xce", b"\xce\xfa\xed\xfe", b"\xfe\xed\xfa\xcf", b"\xcf\xfa\xed\xfe",
    b"\xca\xfe\xba\xbe", b"\xbe\xba\xfe\xca",
}


class PackagingError(RuntimeError):
    pass


def log(message: str) -> None:
    print(f"[package-macos] {message}", flush=True)


def run(command: list[str], *, capture: bool = True, check: bool = True) -> str:
    result = subprocess.run(command, capture_output=capture, text=True)
    if check and result.returncode != 0:
        raise PackagingError(f"Command failed ({result.returncode}): {' '.join(command)}\n{result.stderr or ''}{result.stdout or ''}")
    return (result.stdout or "") if capture else ""


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def is_macho(path: Path) -> bool:
    if path.is_symlink() or not path.is_file():
        return False
    with path.open("rb") as handle:
        return handle.read(4) in MACHO_MAGICS


def macho_files(root: Path) -> list[Path]:
    # Framework symlinks (QtCore -> Versions/Current/QtCore) are left out so
    # each binary is handled once.
    return sorted(p for p in root.rglob("*") if not p.is_symlink() and p.is_file() and is_macho(p))


def linked_libraries(path: Path) -> list[str]:
    """The libraries path loads. otool -L also lists a library's own install
    name, which is left out."""
    output = run(["otool", "-L", str(path)])
    own_id = install_id(path)
    libraries: list[str] = []
    skipped_id = False
    for line in output.splitlines():
        # Header lines: "<path>:" or, for universal binaries,
        # "<path> (architecture arm64):" once per architecture.
        if not line.startswith(("\t", " ")):
            skipped_id = False
            continue
        name = line.strip().split(" (compatibility")[0].strip()
        if name == own_id and not skipped_id:
            skipped_id = True  # skip it once per architecture; a library may still link a namesake
            continue
        if name not in libraries:
            libraries.append(name)
    return libraries


def install_id(path: Path) -> str | None:
    lines = run(["otool", "-D", str(path)]).splitlines()
    return lines[1].strip() if len(lines) > 1 else None


def rpaths(path: Path) -> list[str]:
    output = run(["otool", "-l", str(path)])
    found = []
    lines = output.splitlines()
    for index, line in enumerate(lines):
        if line.strip() == "cmd LC_RPATH":
            for follow in lines[index + 1:index + 4]:
                follow = follow.strip()
                if follow.startswith("path "):
                    found.append(follow[5:].split(" (offset")[0])
    return found


def minimum_macos(path: Path) -> str | None:
    output = run(["vtool", "-show-build", str(path)], check=False)
    versions = re.findall(r"minos (\d+(?:\.\d+)*)", output)
    if not versions:
        output = run(["otool", "-l", str(path)])
        versions = re.findall(r"cmd LC_VERSION_MIN_MACOSX.*?version (\d+(?:\.\d+)*)", output, re.S)
    return max(versions, key=version_key) if versions else None


def version_key(value: str) -> tuple[int, ...]:
    return tuple(int(part) for part in value.split("."))


def is_system_library(name: str) -> bool:
    return name.startswith(SYSTEM_PREFIXES)


def copy_file(source: Path, destination: Path) -> None:
    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(source, destination, follow_symlinks=True)
    destination.chmod(destination.stat().st_mode | stat.S_IWUSR)


def relative(path: Path, root: Path) -> str:
    return path.relative_to(root).as_posix()


# --------------------------------------------------------------------------- Homebrew


class Homebrew:
    def __init__(self) -> None:
        self.prefix = Path(run(["brew", "--prefix"]).strip())
        self.cellar = Path(run(["brew", "--cellar"]).strip())
        self._info: dict[str, dict] = {}

    def owner(self, path: Path) -> tuple[str, str] | None:
        """Return (formula, version) of the Homebrew keg that holds path."""
        resolved = path.resolve()
        try:
            parts = resolved.relative_to(self.cellar).parts
        except ValueError:
            return None
        return (parts[0], parts[1]) if len(parts) >= 2 else None

    def info(self, formula: str) -> dict:
        if formula not in self._info:
            data = json.loads(run(["brew", "info", "--json=v2", formula]))
            self._info[formula] = data["formulae"][0]
        return self._info[formula]


def license_text(value) -> str:
    if value is None:
        return "unknown"
    if isinstance(value, str):
        return value
    if isinstance(value, dict):
        if "any_of" in value:
            return " OR ".join(f"({license_text(item)})" if isinstance(item, dict) else license_text(item) for item in value["any_of"])
        if "all_of" in value:
            return " AND ".join(f"({license_text(item)})" if isinstance(item, dict) else license_text(item) for item in value["all_of"])
        key, detail = next(iter(value.items()))
        if isinstance(detail, dict) and "with" in detail:
            return f"{key} WITH {detail['with']}"
        return str(key)
    if isinstance(value, list):
        return " AND ".join(license_text(item) for item in value)
    return str(value)


def parse_spdx_expression(text: str):
    """Turn an SPDX expression string ("0BSD AND GPL-2.0-or-later",
    "(MIT OR GPL-2.0-only) AND X WITH Y") into the structure Homebrew uses for
    structured licenses: {"any_of": [...]}, {"all_of": [...]}, {id: {"with": e}}."""
    tokens = re.findall(r"\(|\)|[^\s()]+", text)
    position = 0

    def peek():
        return tokens[position] if position < len(tokens) else None

    def take():
        nonlocal position
        position += 1
        return tokens[position - 1]

    def term():
        if peek() == "(":
            take()
            inner = expression()
            if take() != ")":
                raise ValueError(f"unbalanced parentheses in {text!r}")
            return inner
        identifier = take()
        if peek() and peek().upper() == "WITH":
            take()
            return {identifier: {"with": take()}}
        return identifier

    def conjunction():
        items = [term()]
        while peek() and peek().upper() == "AND":
            take()
            items.append(term())
        return items[0] if len(items) == 1 else {"all_of": items}

    def expression():
        items = [conjunction()]
        while peek() and peek().upper() == "OR":
            take()
            items.append(conjunction())
        return items[0] if len(items) == 1 else {"any_of": items}

    result = expression()
    if position != len(tokens):
        raise ValueError(f"could not parse the license expression {text!r}")
    return result


def license_allows_redistribution(value) -> bool:
    """True unless every way to satisfy the license needs GPL (not LGPL) terms."""
    if value is None:
        return False
    if isinstance(value, str):
        if re.search(r"\s(AND|OR|WITH)\s|[()]", value, re.IGNORECASE):
            try:
                return license_allows_redistribution(parse_spdx_expression(value))
            except (ValueError, IndexError):
                return False
        return re.match(r"^A?GPL-", value) is None
    if isinstance(value, dict):
        if "any_of" in value:
            return any(license_allows_redistribution(item) for item in value["any_of"])
        if "all_of" in value:
            return all(license_allows_redistribution(item) for item in value["all_of"])
        key, detail = next(iter(value.items()))
        # "GPL-x WITH <exception>" is accepted only for the exceptions in
        # LINKING_EXCEPTIONS.
        if isinstance(detail, dict) and detail.get("with") in LINKING_EXCEPTIONS:
            return True
        return license_allows_redistribution(key)
    if isinstance(value, list):
        return all(license_allows_redistribution(item) for item in value)
    return False


# --------------------------------------------------------------------------- packaging steps


class Packager:
    def __init__(self, args: argparse.Namespace) -> None:
        self.args = args
        self.build_dir = (REPO_ROOT / args.build_dir).resolve()
        self.output_dir = (REPO_ROOT / args.output_dir).resolve()
        self.stage = self.output_dir / args.package_name
        self.app = self.stage / "WebFrameBridge.app"
        self.contents = self.app / "Contents"
        self.frameworks = self.contents / "Frameworks"
        self.macos = self.contents / "MacOS"
        self.plugins = self.contents / "PlugIns"
        self.runtime_dir = (REPO_ROOT / args.runtime_dir).resolve()
        self.runtime_install = self.runtime_dir / "install"
        self.homebrew = Homebrew()
        self.bundled: dict[str, dict] = {}
        self.verification: dict = {
            "schema": "https://webframebridge.local/schemas/package-verification-v1",
            "generated_at_utc": datetime.datetime.now(datetime.timezone.utc).isoformat(),
            "platform": f"macos-{platform.machine()}",
            "package_name": args.package_name,
            "checks": {},
        }

    # -- inputs --------------------------------------------------------------

    def check_inputs(self) -> None:
        source_app = self.build_dir / "WebFrameBridge.app"
        if not (source_app / "Contents/MacOS/WebFrameBridge").is_file():
            raise PackagingError(f"{source_app} was not found. Build the app first (see docs/build.md).")
        cache = (self.build_dir / "CMakeCache.txt").read_text(encoding="utf-8", errors="replace")
        self.with_ndi = re.search(r"^FRAMEBRIDGE_WITH_NDI:BOOL=ON$", cache, re.M) is not None
        self.with_syphon = re.search(r"^FRAMEBRIDGE_WITH_SYPHON:BOOL=ON$", cache, re.M) is not None
        if not self.with_syphon and not self.args.allow_missing_outputs:
            raise PackagingError("The build has FRAMEBRIDGE_WITH_SYPHON=OFF. Release builds enable Syphon (or pass --allow-missing-outputs).")
        if not self.with_ndi and not self.args.allow_missing_outputs:
            raise PackagingError("The build has FRAMEBRIDGE_WITH_NDI=OFF. Release builds enable NDI (or pass --allow-missing-outputs).")
        qt_dir = re.search(r"^Qt6_DIR:PATH=(.+)$", cache, re.M)
        if not qt_dir:
            raise PackagingError("Qt6_DIR is not set in CMakeCache.txt.")
        self.qt_prefix = Path(qt_dir.group(1)).resolve().parents[2]
        self.verification["build"] = {
            "with_ndi": self.with_ndi,
            "with_syphon": self.with_syphon,
            "qt_version": self.qt_version(),
        }

    def qt_version(self) -> str:
        config = self.qt_prefix / "lib/cmake/Qt6/Qt6ConfigVersion.cmake"
        match = re.search(r'set\(PACKAGE_VERSION "([^"]+)"\)', config.read_text()) if config.exists() else None
        return match.group(1) if match else "unknown"

    def test_runtime_manifest(self) -> dict:
        manifest_path = self.runtime_dir / "runtime-manifest.json"
        if not manifest_path.is_file():
            raise PackagingError(f"{manifest_path} was not found. Run scripts/build-lgpl-runtimes-macos.sh first.")
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
        if manifest.get("license_mode") != "LGPL":
            raise PackagingError("runtime-manifest.json does not declare license_mode LGPL.")
        ffmpeg = manifest["ffmpeg"]
        for flag in FORBIDDEN_FFMPEG_FLAGS:
            if flag in ffmpeg["configure_line"] or flag in ffmpeg["version_output"]:
                raise PackagingError(f"The FFmpeg runtime was configured with {flag}.")
        # ffmpeg -L wraps its text, so compare with the whitespace collapsed.
        license_output = " ".join(ffmpeg["license_output"].split())
        if "General Public License as published" in license_output.replace("Lesser General Public License", ""):
            raise PackagingError("The FFmpeg runtime reports GPL licensing.")
        if "--disable-gpl" not in ffmpeg["configure_line"] or "GNU Lesser General Public License" not in license_output:
            raise PackagingError("The FFmpeg runtime is not an LGPL build.")
        if "-Dgpl=false" not in manifest["mpv"]["meson_options"]:
            raise PackagingError("libmpv was not built with -Dgpl=false.")
        for artifact in manifest["artifacts"]:
            directory = "bin" if artifact["path"] == "ffmpeg" else "lib"
            path = self.runtime_install / directory / artifact["path"]
            if not path.is_file() or sha256(path) != artifact["sha256"]:
                raise PackagingError(f"Runtime artifact changed since the manifest was written: {path}")
        self.runtime_manifest = manifest
        self.verification["checks"]["runtime_manifest"] = "LGPL FFmpeg and libmpv match runtime-manifest.json"
        return manifest

    # -- assembly ------------------------------------------------------------

    def stage_app(self) -> None:
        if self.stage.exists():
            shutil.rmtree(self.stage)
        self.stage.mkdir(parents=True)
        run(["ditto", str(self.build_dir / "WebFrameBridge.app"), str(self.app)])
        # The build tree copy of Syphon.framework is replaced below with the verified one.
        shutil.rmtree(self.frameworks / "Syphon.framework", ignore_errors=True)

    def deploy_qt(self) -> None:
        macdeployqt = self.qt_prefix / "bin/macdeployqt"
        if not macdeployqt.exists():
            found = shutil.which("macdeployqt")
            if not found:
                raise PackagingError("macdeployqt was not found.")
            macdeployqt = Path(found)
        log(f"Running {macdeployqt}")
        # Homebrew splits Qt into one keg per module (qtbase, qtsvg, ...), and a
        # plugin's @rpath only points into its own keg, so name the shared lib
        # folder where every keg links its frameworks.
        run([str(macdeployqt), str(self.app), "-always-overwrite", "-verbose=1",
             f"-libpath={self.homebrew.prefix / 'lib'}"], capture=True)

        # Qt Multimedia's FFmpeg backend links Homebrew's GPL FFmpeg. Remove it;
        # Qt Multimedia falls back to its Darwin (AVFoundation) backend.
        removed = []
        for plugin in sorted((self.plugins / "multimedia").glob("*ffmpeg*")):
            removed.append(relative(plugin, self.app))
            plugin.unlink()
        excluded = []
        for pattern in EXCLUDED_QT_PLUGINS:
            for plugin in sorted(self.plugins.glob(pattern)):
                excluded.append(relative(plugin, self.app))
                plugin.unlink()
        for directory in sorted(self.plugins.iterdir()):
            if directory.is_dir() and not any(directory.iterdir()):
                directory.rmdir()
        self.verification["checks"]["excluded_qt_plugins"] = excluded
        if not any((self.plugins / "multimedia").glob("*darwin*")):
            raise PackagingError("Qt Multimedia's Darwin backend plugin was not deployed.")
        self.verification["checks"]["qt_ffmpeg_media_runtime"] = {"removed": removed}

    def copy_runtime(self) -> None:
        lib = self.runtime_install / "lib"
        expected = {item["path"]: item["sha256"] for item in self.runtime_manifest["artifacts"]}
        self.ffmpeg_copied: dict[str, str] = {}
        copy_file(lib / "libmpv.2.dylib", self.frameworks / "libmpv.2.dylib")
        for library in sorted(lib.glob("lib*.dylib")):
            if FFMPEG_LIBRARY_PATTERN.match(library.name):
                # libavcodec.61.dylib is a symlink to libavcodec.61.19.101.dylib,
                # the file runtime-manifest.json records.
                real = library.resolve()
                if expected.get(real.name) != sha256(real):
                    raise PackagingError(f"{library.name} does not match runtime-manifest.json.")
                copy_file(real, self.frameworks / library.name)
                self.ffmpeg_copied[library.name] = real.name
        copy_file(self.runtime_install / "bin/ffmpeg", self.macos / "ffmpeg/ffmpeg")

    def copy_helpers(self) -> None:
        yt_dlp_dir = (REPO_ROOT / self.args.yt_dlp_dir).resolve()
        node_dir = (REPO_ROOT / self.args.node_dir).resolve()
        yt_dlp_version = (yt_dlp_dir / "VERSION").read_text().strip()
        node_version = (node_dir / "VERSION").read_text().strip()
        yt_dlp_source = yt_dlp_dir / "source" / yt_dlp_version
        node_source = node_dir / "source" / node_version
        if (yt_dlp_source / "yt-dlp_macos.sha256").read_text().strip() != sha256(yt_dlp_dir / "yt-dlp"):
            raise PackagingError("yt-dlp differs from the verified official yt-dlp_macos download.")
        if (node_source / "node.sha256").read_text().strip() != sha256(node_dir / "node"):
            raise PackagingError("node differs from the verified official Node.js download.")
        for required in ("yt-dlp.tar.gz", "THIRD_PARTY_LICENSES.txt"):
            if not (yt_dlp_source / required).is_file():
                raise PackagingError(f"yt-dlp {yt_dlp_version} source material is missing: {required}")
        copy_file(yt_dlp_dir / "yt-dlp", self.macos / "yt-dlp/yt-dlp")
        copy_file(node_dir / "node", self.macos / "node/node")
        self.helpers = {
            "yt_dlp": {"version": yt_dlp_version, "source": yt_dlp_source},
            "node": {"version": node_version, "source": node_source},
        }

    def copy_syphon(self) -> None:
        if not self.with_syphon:
            return
        syphon_dir = (REPO_ROOT / self.args.syphon_dir).resolve()
        manifest = json.loads((syphon_dir / "syphon-manifest.json").read_text())
        if sha256(syphon_dir / "Syphon.framework/Syphon") != manifest["binary_sha256"]:
            raise PackagingError("Syphon.framework differs from syphon-manifest.json.")
        run(["ditto", str(syphon_dir / "Syphon.framework"), str(self.frameworks / "Syphon.framework")])
        # Headers and module maps are only needed to build against the framework.
        for name in ("Headers", "Modules", "Versions/A/Headers", "Versions/A/Modules"):
            target = self.frameworks / "Syphon.framework" / name
            if target.is_symlink() or target.is_file():
                target.unlink()
            elif target.is_dir():
                shutil.rmtree(target)
        self.syphon = {"dir": syphon_dir, "manifest": manifest}

    def copy_ndi_runtime(self) -> None:
        self.ndi = None
        if not self.args.include_ndi_runtime:
            return
        if not self.with_ndi:
            raise PackagingError("--include-ndi-runtime needs a build with FRAMEBRIDGE_WITH_NDI=ON.")
        runtime = Path(self.args.ndi_runtime).resolve()
        license_dir = Path(self.args.ndi_license_dir).resolve()
        agreement = next(iter(sorted(license_dir.glob("NDI SDK License Agreement.*"))), None)
        notices = next((d / "libndi_licenses.txt" for d in (license_dir, license_dir / "licenses", license_dir / "lib/macOS")
                        if (d / "libndi_licenses.txt").is_file()), None)
        if not runtime.is_file() or agreement is None or notices is None:
            raise PackagingError("The NDI runtime, the NDI SDK License Agreement and libndi_licenses.txt are all required.")
        version = run([sys.executable, "-c", "import re,sys; d=open(sys.argv[1],'rb').read(); m=re.search(rb'NDI SDK [A-Z]+ [^\\x00]*?(\\d+\\.\\d+\\.\\d+\\.\\d+)\\x00', d); print(m.group(1).decode() if m else '')", str(runtime)]).strip()
        if not version:
            raise PackagingError(f"Could not read the NDI runtime version from {runtime}.")
        copy_file(runtime, self.frameworks / "libndi.dylib")
        self.ndi = {"version": version, "agreement": agreement, "notices": notices, "sha256": sha256(runtime)}

    # -- dependency handling -------------------------------------------------

    def resolve_dependency(self, owner: Path, name: str) -> Path | None:
        """Find the file a non-system install name refers to."""
        if name.startswith("@rpath/"):
            leaf = name[len("@rpath/"):]
            candidates = [self.frameworks / leaf, self.runtime_install / "lib" / leaf]
            for rpath in rpaths(owner):
                if not rpath.startswith("@"):
                    candidates.append(Path(rpath) / leaf)
            candidates.append(self.homebrew.prefix / "lib" / Path(leaf).name)
        elif name.startswith(("@loader_path/", "@executable_path/")):
            base = owner.parent if name.startswith("@loader_path/") else self.macos
            candidates = [base / name.split("/", 1)[1]]
        else:
            candidates = [Path(name)]
        for candidate in candidates:
            if candidate.exists():
                return candidate
        return None

    def bundle_dependencies(self) -> None:
        """Copy every non-system library into Contents/Frameworks and point all
        references at @rpath, recursively."""
        signed_by_vendor = {self.macos / "yt-dlp/yt-dlp", self.macos / "node/node", self.frameworks / "libndi.dylib"}
        # macdeployqt names the frameworks it copies @executable_path/../Frameworks/...;
        # every library in Frameworks is named @rpath/<path inside Frameworks>.
        for library in macho_files(self.frameworks):
            if library in signed_by_vendor or library.is_symlink():
                continue
            current = install_id(library)
            if current and not current.startswith("@rpath/"):
                inside = library.relative_to(self.frameworks).as_posix()
                run(["install_name_tool", "-id", f"@rpath/{inside}", str(library)])
        changed = True
        while changed:
            changed = False
            for binary in macho_files(self.app):
                if binary in signed_by_vendor:
                    continue
                for name in linked_libraries(binary):
                    if is_system_library(name) or name.startswith("@rpath/") and self.in_bundle(name):
                        continue
                    framework = re.search(r"([^/]+\.framework/.*)$", name)
                    if framework:
                        target_name = framework.group(1)
                        if not (self.frameworks / target_name).exists():
                            self.copy_framework(binary, name, target_name.split("/")[0])
                            changed = True
                        new_name = f"@rpath/{target_name}"
                    else:
                        source = self.resolve_dependency(binary, name)
                        if source is None:
                            raise PackagingError(f"Cannot resolve {name} needed by {relative(binary, self.app)}.")
                        leaf = Path(name).name
                        destination = self.frameworks / leaf
                        if not destination.exists():
                            copy_file(source, destination)
                            run(["install_name_tool", "-id", f"@rpath/{leaf}", str(destination)])
                            self.record_origin(destination, source)
                            changed = True
                        new_name = f"@rpath/{leaf}"
                    if new_name != name:
                        run(["install_name_tool", "-change", name, new_name, str(binary)])
                        changed = True
        self.fix_rpaths(signed_by_vendor)

    def copy_framework(self, binary: Path, name: str, framework: str) -> None:
        """Copy a Qt framework that macdeployqt missed. Homebrew links every Qt
        keg's frameworks into <prefix>/lib."""
        source = (self.homebrew.prefix / "lib" / framework).resolve()
        if not (source / "Versions").is_dir():
            raise PackagingError(f"{relative(binary, self.app)} needs framework {name}, which was not found in Homebrew.")
        destination = self.frameworks / framework
        run(["ditto", str(source), str(destination)])
        for leftover in ("Headers", "Versions/A/Headers", "Versions/Current/Headers", "Resources/Headers"):
            target = destination / leftover
            if target.is_symlink():
                target.unlink()
            elif target.is_dir():
                shutil.rmtree(target)
        for library in macho_files(destination):
            for path in rpaths(library):
                if not path.startswith("@"):
                    run(["install_name_tool", "-delete_rpath", path, str(library)])
        log(f"Copied {framework} from Homebrew (macdeployqt did not deploy it)")

    def in_bundle(self, name: str) -> bool:
        return (self.frameworks / name[len("@rpath/"):]).exists()

    def record_origin(self, destination: Path, source: Path) -> None:
        owner = self.homebrew.owner(source)
        if owner:
            self.bundled[destination.name] = {"source": "homebrew", "formula": owner[0], "version": owner[1]}

    def fix_rpaths(self, skip: set[Path]) -> None:
        """Drop absolute rpaths and give each binary the one it needs:
        executables find Contents/Frameworks relative to themselves, libraries
        in Contents/Frameworks find their siblings with @loader_path. Qt
        frameworks and plugins resolve @rpath through the loading executable."""
        for binary in macho_files(self.app):
            if binary in skip:
                continue
            for rpath in rpaths(binary):
                if not rpath.startswith("@"):
                    run(["install_name_tool", "-delete_rpath", rpath, str(binary)])
            if binary.is_relative_to(self.macos):
                depth = len(binary.parent.relative_to(self.macos).parts)
                wanted = "@executable_path/" + "../" * (depth + 1) + "Frameworks"
            elif binary.parent == self.frameworks:
                wanted = "@loader_path"
            else:
                continue
            if wanted not in rpaths(binary):
                run(["install_name_tool", "-add_rpath", wanted, str(binary)])

    def remove_unreferenced_libraries(self) -> None:
        """Delete libraries in Frameworks that nothing in the bundle loads (for
        example the dependencies of the removed Qt FFmpeg plugin)."""
        roots = [p for p in macho_files(self.app) if not p.is_relative_to(self.frameworks)]
        reachable: set[str] = set()
        queue = list(roots)
        seen: set[Path] = set()
        while queue:
            binary = queue.pop()
            if binary in seen:
                continue
            seen.add(binary)
            for name in linked_libraries(binary):
                if not name.startswith("@rpath/"):
                    continue
                leaf = name[len("@rpath/"):]
                reachable.add(leaf.split("/")[0])
                path = self.frameworks / leaf
                if path.exists():
                    queue.append(path.resolve())
        # libmpv and libndi are loaded with dlopen, not linked.
        for dynamic in ("libmpv.2.dylib", "libndi.dylib"):
            if (self.frameworks / dynamic).exists():
                reachable.add(dynamic)
                queue.append(self.frameworks / dynamic)
        while queue:
            binary = queue.pop()
            if binary in seen:
                continue
            seen.add(binary)
            for name in linked_libraries(binary):
                if name.startswith("@rpath/"):
                    leaf = name[len("@rpath/"):]
                    reachable.add(leaf.split("/")[0])
                    if (self.frameworks / leaf).exists():
                        queue.append((self.frameworks / leaf).resolve())
        removed = []
        for entry in sorted(self.frameworks.iterdir()):
            if entry.name not in reachable:
                removed.append(entry.name)
                shutil.rmtree(entry) if entry.is_dir() and not entry.is_symlink() else entry.unlink()
        self.verification["checks"]["removed_unreferenced_libraries"] = removed

    def record_qt_origins(self) -> None:
        """Map the files macdeployqt copied back to their Homebrew formulae."""
        for entry in sorted(self.frameworks.iterdir()):
            if entry.name in self.bundled:
                continue
            if entry.suffix == ".framework":
                source = self.qt_prefix / "lib" / entry.name
                if not source.exists():
                    source = self.homebrew.prefix / "lib" / entry.name
            else:
                source = self.homebrew.prefix / "lib" / entry.name
            owner = self.homebrew.owner(source) if source.exists() else None
            if owner is None:
                # Keg-only formulae (icu4c@79, ...) are not linked into <prefix>/lib.
                matches = {self.homebrew.owner(path) for path in self.homebrew.cellar.glob(f"*/*/lib/{entry.name}")}
                matches.discard(None)
                if len(matches) == 1:
                    owner = matches.pop()
            if owner:
                self.bundled[entry.name] = {"source": "homebrew", "formula": owner[0], "version": owner[1]}
        for name in ("libmpv.2.dylib",):
            self.bundled[name] = {"source": "webframebridge-lgpl-runtime", "component": "libmpv"}
        for entry in self.frameworks.iterdir():
            if FFMPEG_LIBRARY_PATTERN.match(entry.name):
                self.bundled[entry.name] = {"source": "webframebridge-lgpl-runtime", "component": "FFmpeg"}
        if (self.frameworks / "Syphon.framework").exists():
            self.bundled["Syphon.framework"] = {"source": "webframebridge-syphon-build", "component": "Syphon", "license": "BSD-3-Clause"}
        if (self.frameworks / "libndi.dylib").exists():
            self.bundled["libndi.dylib"] = {"source": "ndi-sdk", "component": "NDI runtime", "license": "NDI License Agreement"}
        unknown = sorted(name for name in os.listdir(self.frameworks) if name not in self.bundled)
        if unknown:
            raise PackagingError(f"The origin of these bundled libraries is unknown: {', '.join(unknown)}")
        # Plugins are checked like libraries: each must come from a Homebrew keg
        # whose license the standard package may include.
        plugin_sources = []
        plugin_root = self.homebrew.prefix / "share/qt/plugins"
        for plugin in macho_files(self.plugins):
            name = relative(plugin, self.plugins)
            owner = self.homebrew.owner(plugin_root / name) if (plugin_root / name).exists() else None
            if owner is None:
                raise PackagingError(f"The origin of the Qt plugin {name} is unknown.")
            self.bundled[f"PlugIns/{name}"] = {"source": "homebrew", "formula": owner[0], "version": owner[1]}
            plugin_sources.append({"path": relative(plugin, self.app), "formula": owner[0], "version": owner[1]})
        self.verification["qt_plugins"] = plugin_sources

    def test_homebrew_licenses(self) -> list[dict]:
        packages: dict[str, dict] = {}
        for name, origin in self.bundled.items():
            if origin.get("source") != "homebrew":
                continue
            formula = origin["formula"]
            info = self.homebrew.info(formula)
            entry = packages.setdefault(formula, {
                "formula": formula,
                "version": origin["version"],
                "license": license_text(info.get("license")),
                "license_spdx": info.get("license"),
                "homepage": info.get("homepage"),
                "source_url": (info.get("urls") or {}).get("stable", {}).get("url"),
                "files": [],
            })
            entry["files"].append(name)
            origin["license"] = entry["license"]
        problems = []
        for formula, entry in sorted(packages.items()):
            if license_allows_redistribution(entry["license_spdx"]):
                continue
            reviewed = REVIEWED_HOMEBREW_LICENSES.get(formula)
            if reviewed and reviewed["homebrew_license"] == entry["license"]:
                entry["license_review"] = reviewed["note"]
                continue
            problems.append(f"{formula} ({entry['license']}): {', '.join(sorted(entry['files']))}")
        if problems:
            raise PackagingError("These Homebrew formulae are under GPL terms that the standard package cannot include:\n  "
                                 + "\n  ".join(problems))
        self.homebrew_packages = sorted(packages.values(), key=lambda item: item["formula"])
        return self.homebrew_packages

    # -- checks --------------------------------------------------------------

    def test_no_forbidden_dependencies(self) -> None:
        problems = []
        for binary in macho_files(self.app):
            if FORBIDDEN_DEPENDENCY_PATTERN.search(binary.name):
                problems.append(f"forbidden library {relative(binary, self.app)}")
            for name in linked_libraries(binary):
                if FORBIDDEN_DEPENDENCY_PATTERN.search(name):
                    problems.append(f"{relative(binary, self.app)} links {name}")
                if not (is_system_library(name) or name.startswith("@")):
                    problems.append(f"{relative(binary, self.app)} links {name} outside the bundle")
            for rpath in rpaths(binary):
                if not rpath.startswith("@"):
                    problems.append(f"{relative(binary, self.app)} has the absolute rpath {rpath}")
        if problems:
            raise PackagingError("Dependency check failed:\n  " + "\n  ".join(problems))
        self.verification["checks"]["forbidden_dependencies"] = "none"

    def test_ffmpeg_alignment(self) -> None:
        """Every FFmpeg library in the bundle must be the LGPL build."""
        mismatched = []
        for entry in sorted(self.frameworks.iterdir()):
            if FFMPEG_LIBRARY_PATTERN.match(entry.name) and entry.name not in self.ffmpeg_copied:
                mismatched.append(entry.name)
        if mismatched:
            raise PackagingError(f"FFmpeg libraries that are not from the LGPL runtime build: {', '.join(mismatched)}")
        self.verification["checks"]["ffmpeg_runtime_alignment"] = "all FFmpeg libraries come from the LGPL runtime build"

    def forbidden_strings(self) -> list[str]:
        strings = {str(Path.home()), str(REPO_ROOT), str(REPO_ROOT.parent)}
        extra = REPO_ROOT / ".release-forbidden-strings.txt"
        if extra.is_file():
            for line in extra.read_text(encoding="utf-8").splitlines():
                line = line.strip()
                if line and not line.startswith("#"):
                    strings.add(line)
        for entry in os.environ.get("FRAMEBRIDGE_RELEASE_FORBIDDEN_STRINGS", "").split(";"):
            if entry.strip():
                strings.add(entry.strip())
        return sorted(s for s in strings if len(s) > 3)

    def test_no_forbidden_release_strings(self, root: Path) -> None:
        needles = [s.encode("utf-8") for s in self.forbidden_strings()]
        found = []
        for path in sorted(root.rglob("*")):
            if path.is_symlink() or not path.is_file():
                continue
            data = path.read_bytes()
            for needle in needles:
                if needle in data:
                    found.append(f"{relative(path, root)} contains a forbidden local string")
                    break
        if found:
            raise PackagingError("Release strings check failed:\n  " + "\n  ".join(found))
        self.verification["checks"]["forbidden_release_strings"] = "none"

    # -- finishing -----------------------------------------------------------

    def strip_binaries(self) -> None:
        skip = {self.macos / "yt-dlp/yt-dlp", self.macos / "node/node", self.frameworks / "libndi.dylib"}
        for binary in macho_files(self.app):
            if binary not in skip and not binary.is_relative_to(self.frameworks / "Syphon.framework"):
                run(["strip", "-x", "-S", str(binary)], check=False)

    def update_info_plist(self) -> str:
        minimums = [m for m in (minimum_macos(p) for p in macho_files(self.app)) if m]
        minimum = max(minimums, key=version_key)
        plist_path = self.contents / "Info.plist"
        with plist_path.open("rb") as handle:
            info = plistlib.load(handle)
        info["LSMinimumSystemVersion"] = minimum
        with plist_path.open("wb") as handle:
            plistlib.dump(info, handle)
        self.verification["minimum_macos"] = minimum
        return minimum

    def sign(self) -> None:
        # Inside out: nested code first, the app bundle last. yt-dlp, node and
        # libndi keep the signatures of their publishers.
        vendor = {self.macos / "yt-dlp/yt-dlp", self.macos / "node/node", self.frameworks / "libndi.dylib"}
        for binary in macho_files(self.app):
            if binary in vendor or binary == self.macos / "WebFrameBridge" or ".framework/" in binary.as_posix():
                continue
            run(["codesign", "--force", "--sign", "-", "--timestamp=none", str(binary)])
        for framework in sorted(self.frameworks.glob("*.framework")):
            run(["codesign", "--force", "--sign", "-", "--timestamp=none", str(framework)])
        run(["codesign", "--force", "--sign", "-", "--timestamp=none", str(self.app)])
        run(["codesign", "--verify", "--deep", "--strict", str(self.app)])
        self.verification["checks"]["code_signature"] = "ad hoc signature verified (not notarized)"

    def copy_license_material(self) -> None:
        for name in ("LICENSE", "THIRD_PARTY_NOTICES.md", "SOURCE_OFFER.md"):
            copy_file(REPO_ROOT / name, self.stage / name)
        shutil.copytree(REPO_ROOT / "licenses", self.stage / "licenses")
        licenses = self.stage / "licenses"
        copy_file(self.helpers["yt_dlp"]["source"] / "THIRD_PARTY_LICENSES.txt", licenses / "yt-dlp/THIRD_PARTY_LICENSES.txt")
        copy_file(self.helpers["node"]["source"] / "LICENSE", licenses / "node/LICENSE")
        if self.with_syphon:
            copy_file(self.syphon["dir"] / "source/License.txt", licenses / "Syphon/License.txt")

        homebrew_dir = licenses / "Homebrew"
        lines = [
            "Homebrew packages whose libraries are bundled in WebFrameBridge.app/Contents/Frameworks",
            "",
            f"{'Formula':<20} {'Version':<16} {'License':<48} Files",
        ]
        for package in self.homebrew_packages:
            keg = self.homebrew.cellar / package["formula"] / package["version"]
            copied = []
            for candidate in sorted(keg.iterdir()):
                if candidate.is_file() and re.match(r"^(LICENSE|LICENCE|COPYING|COPYRIGHT|NOTICE|AUTHORS|LICENSE\.|COPYING\.)", candidate.name, re.I):
                    copy_file(candidate, homebrew_dir / package["formula"] / candidate.name)
                    copied.append(candidate.name)
            share_licenses = keg / "share/licenses" / package["formula"]
            if share_licenses.is_dir():
                for candidate in sorted(share_licenses.iterdir()):
                    if candidate.is_file():
                        copy_file(candidate, homebrew_dir / package["formula"] / candidate.name)
                        copied.append(candidate.name)
            package["license_files"] = copied
            lines.append(f"{package['formula']:<20} {package['version']:<16} {package['license']:<48} {', '.join(sorted(package['files']))}")
            lines.append(f"{'':<20} source: {package['source_url']}")
            if package.get("license_review"):
                lines.append(f"{'':<20} note: {package['license_review']}")
        (homebrew_dir).mkdir(parents=True, exist_ok=True)
        (homebrew_dir / "BUNDLED-PACKAGES.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")

        if self.ndi:
            copy_file(self.ndi["agreement"], licenses / "NDI" / self.ndi["agreement"].name)
            copy_file(self.ndi["notices"], licenses / "NDI/libndi_licenses.txt")

        manifest = dict(self.runtime_manifest)
        manifest.pop("work_root", None)
        manifest.pop("install_dir", None)
        (self.stage / "runtime-manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")

        start_here = [
            "WebFrameBridge for macOS",
            "",
            "1. Move WebFrameBridge.app to the Applications folder (or any folder you can write to).",
            "2. This build is signed ad hoc and is not notarized by Apple. The first time, open it with",
            "   Control-click (or right-click) > Open, then choose Open in the dialog.",
            "   If macOS still refuses, run: xattr -dr com.apple.quarantine /Applications/WebFrameBridge.app",
            "3. The first time you use NDI output, macOS asks whether WebFrameBridge may find devices",
            "   on your local network. Allow it, or NDI receivers such as OBS will not see the source.",
            "",
            "Syphon output can be received in OBS with a \"Syphon Client\" source.",
        ]
        if self.ndi:
            start_here += ["", f"This package includes the NDI runtime {self.ndi['version']} in WebFrameBridge.app/Contents/Frameworks."]
        else:
            start_here += ["", "NDI output needs the NDI runtime. Install NDI Tools or the NDI runtime from https://ndi.video/tools/."]
        start_here += ["", "License information: LICENSE, THIRD_PARTY_NOTICES.md, SOURCE_OFFER.md and licenses/."]
        (self.stage / "START_HERE.txt").write_text("\n".join(start_here) + "\n", encoding="utf-8")

    def write_verification(self) -> None:
        files = []
        for path in sorted(self.stage.rglob("*")):
            if path.is_file() and not path.is_symlink() and path.name != "package-verification.json":
                item = {"path": relative(path, self.stage), "sha256": sha256(path), "bytes": path.stat().st_size}
                origin = self.bundled.get(path.name) if path.parent == self.frameworks else None
                if origin:
                    item["origin"] = origin
                files.append(item)
        self.verification.update({
            "homebrew_packages": [{k: v for k, v in p.items() if k != "license_spdx"} for p in self.homebrew_packages],
            "helpers": {
                "yt_dlp": {"version": self.helpers["yt_dlp"]["version"], "license": "GPL-3.0-or-later (bundled executable); Unlicense (source)"},
                "node": {"version": self.helpers["node"]["version"], "license": "MIT and bundled components, see licenses/node/LICENSE"},
            },
            "syphon": self.syphon["manifest"] if self.with_syphon else None,
            "ndi_runtime_included": bool(self.ndi),
            "ndi_runtime": {"version": self.ndi["version"], "sha256": self.ndi["sha256"]} if self.ndi else None,
            "files": files,
        })
        (self.stage / "package-verification.json").write_text(json.dumps(self.verification, indent=2, default=str) + "\n", encoding="utf-8")

    def make_zip(self) -> Path:
        archive = self.output_dir / f"{self.args.package_name}.zip"
        archive.unlink(missing_ok=True)
        run(["ditto", "-c", "-k", "--sequesterRsrc", "--keepParent", str(self.stage), str(archive)])
        return archive

    def make_source_archive(self) -> Path | None:
        if self.args.skip_source_archive:
            return None
        name = self.args.source_package_name
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp) / name
            root.mkdir()
            for component in ("ffmpeg", "mpv"):
                repository = self.runtime_dir / "src" / component
                commit = self.runtime_manifest[component]["commit"]
                run(["git", "-C", str(repository), "archive", "--format=tar.gz", f"--prefix={component}-{commit}/",
                     "-o", str(root / f"{component}-{commit}.tar.gz"), commit])
                diff = self.runtime_dir / "source-offer" / f"{component}-changes.diff"
                if diff.exists():
                    copy_file(diff, root / diff.name)
            copy_file(self.stage / "runtime-manifest.json", root / "runtime-manifest.json")
            yt_dlp_version = self.helpers["yt_dlp"]["version"]
            copy_file(self.helpers["yt_dlp"]["source"] / "yt-dlp.tar.gz", root / f"yt-dlp/yt-dlp-{yt_dlp_version}.tar.gz")
            copy_file(self.helpers["yt_dlp"]["source"] / "THIRD_PARTY_LICENSES.txt", root / "yt-dlp/THIRD_PARTY_LICENSES.txt")
            if self.with_syphon:
                archive = self.syphon["dir"] / self.syphon["manifest"]["source_archive"]
                copy_file(archive, root / "syphon" / archive.name)
            for name_ in ("LICENSE", "THIRD_PARTY_NOTICES.md", "SOURCE_OFFER.md"):
                copy_file(REPO_ROOT / name_, root / name_)
            shutil.copytree(REPO_ROOT / "licenses", root / "licenses")
            self.test_no_forbidden_release_strings(root)
            archive_path = self.output_dir / f"{name}.zip"
            archive_path.unlink(missing_ok=True)
            run(["ditto", "-c", "-k", "--keepParent", str(root), str(archive_path)])
        return archive_path

    def build(self) -> None:
        self.check_inputs()
        self.test_runtime_manifest()
        log("Staging the app bundle")
        self.stage_app()
        self.deploy_qt()
        self.copy_runtime()
        self.copy_helpers()
        self.copy_syphon()
        self.copy_ndi_runtime()
        log("Bundling non-system libraries")
        self.bundle_dependencies()
        self.remove_unreferenced_libraries()
        self.record_qt_origins()
        self.test_homebrew_licenses()
        self.test_no_forbidden_dependencies()
        self.test_ffmpeg_alignment()
        self.strip_binaries()
        minimum = self.update_info_plist()
        self.copy_license_material()
        self.test_no_forbidden_release_strings(self.stage)
        log("Signing")
        self.sign()
        self.write_verification()
        archive = self.make_zip()
        source = self.make_source_archive()
        log(f"Minimum macOS: {minimum}")
        log(f"Package: {archive}")
        if source:
            log(f"Runtime source package: {source}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build-dir", default="build-mac")
    parser.add_argument("--package-name", required=True)
    parser.add_argument("--source-package-name")
    parser.add_argument("--output-dir", default="dist")
    parser.add_argument("--runtime-dir", default=f"third_party_build/lgpl-runtimes/macos-{platform.machine()}")
    parser.add_argument("--yt-dlp-dir", default=".deps/yt-dlp-macos")
    parser.add_argument("--node-dir", default=".deps/node-macos")
    parser.add_argument("--syphon-dir", default=".deps/syphon")
    parser.add_argument("--include-ndi-runtime", action="store_true",
                        help="Bundle the NDI runtime. Only for the separate NDI package, after checking the NDI SDK redistribution terms.")
    parser.add_argument("--ndi-runtime", default="/Library/NDI SDK for Apple/lib/macOS/libndi.dylib")
    parser.add_argument("--ndi-license-dir", default="/Library/NDI SDK for Apple",
                        help="The NDI SDK folder, which holds 'NDI SDK License Agreement.*' and libndi_licenses.txt (in it, licenses/ or lib/macOS/)")
    parser.add_argument("--skip-source-archive", action="store_true")
    parser.add_argument("--allow-missing-outputs", action="store_true",
                        help="Allow a build without NDI or Syphon (for local testing only).")
    args = parser.parse_args()
    if not args.skip_source_archive and not args.source_package_name:
        parser.error("--source-package-name is required unless --skip-source-archive is given")
    if platform.system() != "Darwin":
        parser.error("This script runs on macOS.")
    try:
        Packager(args).build()
    except PackagingError as error:
        print(f"error: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
