<#
Build LGPL-compatible FFmpeg and libmpv runtimes for the Windows x64 public package.

This script intentionally writes all downloaded source, build output, logs, and
runtime artifacts under third_party_build/. Do not commit those artifacts.
#>

[CmdletBinding()]
param(
    [string]$MSYS2_ROOT = $(if ($env:MSYS2_ROOT) { $env:MSYS2_ROOT } else { "C:\msys64" }),
    [ValidateSet("MINGW64")]
    [string]$MSYSTEM = "MINGW64",
    [string]$WorkRoot = $(Join-Path (Split-Path -Parent $PSScriptRoot) "third_party_build\lgpl-runtimes\windows-x64"),
    [string]$FfmpegTag = "n7.1.5",
    [string]$MpvTag = "v0.41.0",
    [switch]$SkipPackageInstall,
    [switch]$Clean
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

function ConvertTo-MsysPath {
    param([Parameter(Mandatory = $true)][string]$Path)

    $fullPath = [System.IO.Path]::GetFullPath($Path)
    $drive = $fullPath.Substring(0, 1).ToLowerInvariant()
    $tail = $fullPath.Substring(2).Replace("\", "/")
    return "/$drive$tail"
}

function Get-RelativePathCompat {
    param(
        [Parameter(Mandatory = $true)][string]$Root,
        [Parameter(Mandatory = $true)][string]$Path
    )

    $rootFull = [System.IO.Path]::GetFullPath($Root)
    if (-not $rootFull.EndsWith([string][System.IO.Path]::DirectorySeparatorChar)) {
        $rootFull += [System.IO.Path]::DirectorySeparatorChar
    }

    $pathFull = [System.IO.Path]::GetFullPath($Path)
    $rootUri = New-Object System.Uri -ArgumentList $rootFull
    $pathUri = New-Object System.Uri -ArgumentList $pathFull
    $relativeUri = $rootUri.MakeRelativeUri($pathUri)
    return [System.Uri]::UnescapeDataString($relativeUri.ToString()).Replace("/", "\")
}

function Test-PathWithinRoot {
    param(
        [Parameter(Mandatory = $true)][string]$Root,
        [Parameter(Mandatory = $true)][string]$Path
    )

    $relative = Get-RelativePathCompat -Root $Root -Path $Path
    if ($relative.Length -eq 0 -or $relative -eq "." -or $relative -eq "..") {
        return $false
    }
    if ($relative.StartsWith(".." + [System.IO.Path]::DirectorySeparatorChar, [System.StringComparison]::Ordinal)) {
        return $false
    }
    return -not [System.IO.Path]::IsPathRooted($relative)
}

function Set-Utf8NoBomFile {
    param(
        [Parameter(Mandatory = $true)][string]$Path,
        [Parameter(Mandatory = $true)][string]$Content
    )

    $encoding = New-Object System.Text.UTF8Encoding -ArgumentList $false
    [System.IO.File]::WriteAllText($Path, $Content, $encoding)
}

function Invoke-Msys {
    param([Parameter(Mandatory = $true)][string]$Command)

    $shell = Join-Path $MSYS2_ROOT "msys2_shell.cmd"
    if (-not (Test-Path -LiteralPath $shell)) {
        throw "MSYS2 shell was not found: $shell"
    }

    $environmentArg = "-mingw64"
    if ($MSYSTEM -ne "MINGW64") {
        throw "Unsupported MSYS2 environment: $MSYSTEM"
    }

    & $shell $environmentArg -defterm -no-start -here -c $Command
    if ($LASTEXITCODE -ne 0) {
        throw "MSYS2 command failed with exit code $LASTEXITCODE."
    }
}

function Get-GitCommit {
    param([Parameter(Mandatory = $true)][string]$RepositoryPath)

    $commit = & git -C $RepositoryPath rev-parse HEAD
    if ($LASTEXITCODE -ne 0) {
        throw "Failed to read git commit from $RepositoryPath."
    }
    return ($commit | Select-Object -First 1).Trim()
}

function Get-RelativeArtifactHashes {
    param(
        [Parameter(Mandatory = $true)][string]$Root,
        [Parameter(Mandatory = $true)][string[]]$Patterns
    )

    $rootFull = [System.IO.Path]::GetFullPath($Root)
    $artifacts = New-Object System.Collections.Generic.List[object]
    foreach ($pattern in $Patterns) {
        Get-ChildItem -LiteralPath $rootFull -Filter $pattern -File -Recurse | ForEach-Object {
            $relative = (Get-RelativePathCompat -Root $rootFull -Path $_.FullName).Replace("\", "/")
            $hash = Get-FileHash -Algorithm SHA256 -LiteralPath $_.FullName
            $artifacts.Add([ordered]@{
                path = $relative
                sha256 = $hash.Hash.ToLowerInvariant()
                bytes = $_.Length
            })
        }
    }
    return $artifacts
}

function Read-TextIfPresent {
    param([Parameter(Mandatory = $true)][string]$Path)

    if (Test-Path -LiteralPath $Path) {
        return (Get-Content -LiteralPath $Path -Raw)
    }
    return ""
}

function ConvertTo-PublicManifestText {
    param([Parameter(Mandatory = $true)][AllowEmptyString()][string]$Text)

    $public = $Text
    $public = $public.Replace($workRootFull, "<runtime-build-root>")
    $public = $public.Replace($installDir, "<runtime-install>")
    $public = $public.Replace((ConvertTo-MsysPath $workRootFull), "<runtime-build-root>")
    $public = $public.Replace((ConvertTo-MsysPath $installDir), "<runtime-install>")
    return $public
}

$repoRoot = Split-Path -Parent $PSScriptRoot
$workRootFull = [System.IO.Path]::GetFullPath($WorkRoot)
$installDir = Join-Path $workRootFull "install"
$logsDir = Join-Path $workRootFull "logs"
$sourceOfferDir = Join-Path $workRootFull "source-offer"

if ($Clean -and (Test-Path -LiteralPath $workRootFull)) {
    $repoFull = [System.IO.Path]::GetFullPath($repoRoot)
    if (-not (Test-PathWithinRoot -Root $repoFull -Path $workRootFull)) {
        throw "Refusing to clean a directory outside the repository: $workRootFull"
    }
    Remove-Item -LiteralPath $workRootFull -Recurse -Force
}

New-Item -ItemType Directory -Force -Path $workRootFull, $logsDir, $sourceOfferDir | Out-Null

$env:FRAMEBRIDGE_LGPL_WORK = ConvertTo-MsysPath $workRootFull
$env:FRAMEBRIDGE_FFMPEG_TAG = $FfmpegTag
$env:FRAMEBRIDGE_MPV_TAG = $MpvTag
$env:FRAMEBRIDGE_SKIP_PACMAN = $(if ($SkipPackageInstall) { "1" } else { "0" })

$bashScript = Join-Path $workRootFull "build-lgpl-runtimes.sh"
$bashContent = @'
#!/usr/bin/env bash
set -euo pipefail

export PATH="/mingw64/bin:/usr/bin:$PATH"

WORK="${FRAMEBRIDGE_LGPL_WORK:?}"
SRC="$WORK/src"
BUILD="$WORK/build"
PREFIX="$WORK/install"
LOG="$WORK/logs"
SOURCE_OFFER="$WORK/source-offer"

mkdir -p "$SRC" "$BUILD" "$PREFIX" "$LOG" "$SOURCE_OFFER"

if [ "${FRAMEBRIDGE_SKIP_PACMAN:-0}" != "1" ]; then
    pacman -S --needed --noconfirm \
        base-devel git make diffutils nasm yasm pkgconf \
        mingw-w64-x86_64-gcc \
        mingw-w64-x86_64-meson \
        mingw-w64-x86_64-ninja \
        mingw-w64-x86_64-pkgconf \
        mingw-w64-x86_64-python \
        mingw-w64-x86_64-lua51 \
        mingw-w64-x86_64-libass \
        mingw-w64-x86_64-libjpeg-turbo \
        mingw-w64-x86_64-libplacebo \
        mingw-w64-x86_64-lcms2 \
        mingw-w64-x86_64-vulkan-headers
fi

if [ ! -d "$SRC/ffmpeg/.git" ]; then
    git clone https://github.com/FFmpeg/FFmpeg.git "$SRC/ffmpeg"
fi

git -C "$SRC/ffmpeg" fetch --tags --force
git -C "$SRC/ffmpeg" checkout -f "$FRAMEBRIDGE_FFMPEG_TAG"
git -C "$SRC/ffmpeg" clean -fdx

FFMPEG_CONFIGURE=(
    ./configure
    --prefix=/
    --enable-shared
    --disable-static
    --disable-debug
    --disable-doc
    --disable-ffplay
    --disable-ffprobe
    --disable-gpl
    --disable-nonfree
    --enable-schannel
)

printf '%q ' "${FFMPEG_CONFIGURE[@]}" > "$LOG/ffmpeg-configure.args"
printf '\n' >> "$LOG/ffmpeg-configure.args"

(
    cd "$SRC/ffmpeg"
    "${FFMPEG_CONFIGURE[@]}" 2>&1 | tee "$LOG/ffmpeg-configure.log"
    make -j"$(nproc)" 2>&1 | tee "$LOG/ffmpeg-make.log"
    make DESTDIR="$PREFIX" install 2>&1 | tee "$LOG/ffmpeg-install.log"
    find "$PREFIX/lib/pkgconfig" -name '*.pc' -type f -print0 |
        while IFS= read -r -d '' pc_file; do
            sed -i \
                -e "s|^prefix=.*|prefix=$PREFIX|" \
                -e 's|^exec_prefix=.*|exec_prefix=${prefix}|' \
                -e 's|^libdir=.*|libdir=${prefix}/lib|' \
                -e 's|^includedir=.*|includedir=${prefix}/include|' \
                "$pc_file"
        done
    git diff > "$SOURCE_OFFER/ffmpeg-changes.diff"
)

"$PREFIX/bin/ffmpeg.exe" -L > "$LOG/ffmpeg-license.txt"
"$PREFIX/bin/ffmpeg.exe" -version > "$LOG/ffmpeg-version.txt"

if grep -E -- '--enable-gpl|--enable-nonfree|--enable-libx264|--enable-libx265|--enable-libxvid' "$LOG/ffmpeg-version.txt"; then
    echo "Forbidden GPL/nonfree FFmpeg configure flag detected." >&2
    exit 1
fi

if grep -F 'GNU General Public License' "$LOG/ffmpeg-license.txt"; then
    echo "FFmpeg reported GPL licensing instead of LGPL." >&2
    exit 1
fi

if [ ! -d "$SRC/mpv/.git" ]; then
    git clone https://github.com/mpv-player/mpv.git "$SRC/mpv"
fi

git -C "$SRC/mpv" fetch --tags --force
git -C "$SRC/mpv" checkout -f "$FRAMEBRIDGE_MPV_TAG"
git -C "$SRC/mpv" clean -fdx

export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
export PATH="$PREFIX/bin:$PATH"

MPV_MESON_OPTIONS=(
    -Dlibmpv=true
    -Dcplayer=false
    -Dgpl=false
    -Ddefault_library=shared
    -Dbuild-date=false
    -Dtests=false
    -Dmanpage-build=disabled
    -Dhtml-build=disabled
    -Dpdf-build=disabled
    -Dlua=lua5.1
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
    -Ddirect3d=disabled
)

printf '%q ' "${MPV_MESON_OPTIONS[@]}" > "$LOG/mpv-meson.args"
printf '\n' >> "$LOG/mpv-meson.args"

rm -rf "$BUILD/mpv"
# libmpv embeds its meson options (including the prefix) in the binary, so build
# with a neutral prefix of "/" and install into $PREFIX with --destdir, the same
# way FFmpeg uses --prefix=/ and DESTDIR. MSYS2_ARG_CONV_EXCL stops MSYS2 from
# rewriting "/" into the local MSYS2 installation path.
# Header assertions (for example in libplacebo) embed __FILE__ as a UTF-16 string.
# Map the local MSYS2 and work directories to neutral names; CFLAGS are not part of
# the option string that libmpv embeds.
MSYS_ROOT_M="$(cygpath -m /)"
MSYS_ROOT_M="${MSYS_ROOT_M%/}"
WORK_M="$(cygpath -m "$WORK")"
PREFIX_MAPS="-ffile-prefix-map=$MSYS_ROOT_M=/msys64 -ffile-prefix-map=$WORK_M=/build -ffile-prefix-map=$WORK=/build"
export CFLAGS="${CFLAGS:-} $PREFIX_MAPS"
export CXXFLAGS="${CXXFLAGS:-} $PREFIX_MAPS"
MSYS2_ARG_CONV_EXCL='--prefix=' meson setup "$BUILD/mpv" "$SRC/mpv" --prefix=/ "${MPV_MESON_OPTIONS[@]}" 2>&1 | tee "$LOG/mpv-meson-setup.log"
meson compile -C "$BUILD/mpv" 2>&1 | tee "$LOG/mpv-meson-compile.log"
meson install -C "$BUILD/mpv" --destdir "$PREFIX" 2>&1 | tee "$LOG/mpv-meson-install.log"
# The installed DLL still has debug information (with source paths); the package
# script strips it. Check a stripped copy, which is what ships.
strip -o "$BUILD/libmpv-2.stripped.dll" "$PREFIX/bin/libmpv-2.dll"
if { strings -a "$BUILD/libmpv-2.stripped.dll"; strings -a -el "$BUILD/libmpv-2.stripped.dll"; } |
    grep -F -i -e "$WORK_M" -e "$(cygpath -w "$WORK")" -e "$WORK" -e "$MSYS_ROOT_M" -e "$(cygpath -w /)" >/dev/null; then
    echo "The stripped libmpv-2.dll still embeds the local build path." >&2
    exit 1
fi
rm -f "$BUILD/libmpv-2.stripped.dll"
git -C "$SRC/mpv" diff > "$SOURCE_OFFER/mpv-changes.diff"

test -f "$PREFIX/bin/libmpv-2.dll"
'@
Set-Utf8NoBomFile -Path $bashScript -Content $bashContent

Invoke-Msys "bash '$(ConvertTo-MsysPath $bashScript)'"

$ffmpegSource = Join-Path $workRootFull "src\ffmpeg"
$mpvSource = Join-Path $workRootFull "src\mpv"
$ffmpegLicense = Read-TextIfPresent (Join-Path $logsDir "ffmpeg-license.txt")
$ffmpegVersion = Read-TextIfPresent (Join-Path $logsDir "ffmpeg-version.txt")

$manifest = [ordered]@{
    schema = "https://webframebridge.local/schemas/lgpl-runtime-manifest-v1"
    generated_at_utc = (Get-Date).ToUniversalTime().ToString("o")
    target = "windows-x64"
    license_mode = "LGPL"
    work_root = "third_party_build/lgpl-runtimes/windows-x64"
    install_dir = "third_party_build/lgpl-runtimes/windows-x64/install"
    ffmpeg = [ordered]@{
        repository = "https://github.com/FFmpeg/FFmpeg"
        tag = $FfmpegTag
        commit = Get-GitCommit $ffmpegSource
        configure_line = (ConvertTo-PublicManifestText (Read-TextIfPresent (Join-Path $logsDir "ffmpeg-configure.args"))).Trim()
        license_output = (ConvertTo-PublicManifestText $ffmpegLicense).Trim()
        version_output = (ConvertTo-PublicManifestText $ffmpegVersion).Trim()
    }
    mpv = [ordered]@{
        repository = "https://github.com/mpv-player/mpv"
        tag = $MpvTag
        commit = Get-GitCommit $mpvSource
        meson_options = (Read-TextIfPresent (Join-Path $logsDir "mpv-meson.args")).Trim()
        license_note = "Built with -Dgpl=false for libmpv. Linked libraries, including FFmpeg, must remain LGPL-compatible."
    }
    artifacts = Get-RelativeArtifactHashes -Root $installDir -Patterns @("*.exe", "*.dll")
    logs = Get-RelativeArtifactHashes -Root $logsDir -Patterns @("*.txt", "*.log", "*.args")
}

$manifestPath = Join-Path $workRootFull "runtime-manifest.json"
$manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $manifestPath -Encoding UTF8

Write-Host "LGPL runtimes were built under: $installDir"
Write-Host "Runtime manifest: $manifestPath"
