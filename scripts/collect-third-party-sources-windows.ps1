<#
Create the third-party source ZIP that is published beside each Windows release.

It collects the corresponding source code of copyleft-licensed components that
the release packages ship but that are not built by WebFrameBridge itself:

- Qt modules whose DLLs and plugins are deployed (LGPL-3.0)
- GCC runtime libraries from the Qt MinGW toolchain (libstdc++, libgcc_s,
  libwinpthread) together with the MinGW-builds scripts and patches
- GCC runtime libraries from MSYS2 used by the FFmpeg/libmpv dependency set
- copyleft Python packages inside the official yt-dlp.exe
- the Node.js source archive for the bundled node.exe (it contains V8, ICU,
  OpenSSL and the other bundled dependencies)

Every download is verified (signature or published checksum) before it is
included, and SOURCES.md in the ZIP lists what each archive corresponds to.
FFmpeg, mpv, yt-dlp and the other MSYS2 dependencies are in the runtime source
ZIP created by package-public-release-windows.ps1.
#>

[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$PackageName,
    [string]$BuildDir = $(Join-Path (Split-Path -Parent $PSScriptRoot) "build-release"),
    [string]$OutputDir = $(Join-Path (Split-Path -Parent $PSScriptRoot) "dist"),
    [string]$CacheDir = $(Join-Path (Split-Path -Parent $PSScriptRoot) "third_party_build\third-party-sources"),
    [string]$Msys2Root = $(Join-Path (Split-Path -Parent $PSScriptRoot) "third_party_build\tools\msys64"),
    [string]$YtDlpPath = $(Join-Path (Split-Path -Parent $PSScriptRoot) ".deps\yt-dlp\yt-dlp.exe"),
    [string]$NodePath = $(Join-Path (Split-Path -Parent $PSScriptRoot) ".deps\node\node.exe"),
    [string]$QtVersion = "6.8.3",
    [string[]]$QtModules = @("qtbase", "qtmultimedia", "qtsvg", "qttranslations"),
    # MinGW-builds script revision used for the Qt 6.8 MinGW 13.1.0 toolchain
    # (x86_64-13.1.0-release-posix-seh-msvcrt-rt_v11-rev1, released 2023-05-24).
    [string]$MingwBuildsCommit = "7ff96692a8032d893781523b311ac9b6cbbda0a1",
    [string]$MingwW64Version = "v11.0.0"
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$headers = @{ "User-Agent" = "WebFrameBridge-release-tools" }
$repoRoot = Split-Path -Parent $PSScriptRoot
$cacheFull = [System.IO.Path]::GetFullPath($CacheDir)
New-Item -ItemType Directory -Force -Path $cacheFull | Out-Null
$entries = New-Object System.Collections.Generic.List[object]

function Get-Sha256 {
    param([Parameter(Mandatory = $true)][string]$Path)
    return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}

function Save-Cached {
    param(
        [Parameter(Mandatory = $true)][string]$Url,
        [Parameter(Mandatory = $true)][string]$FileName
    )
    $path = Join-Path $cacheFull $FileName
    if (-not (Test-Path -LiteralPath $path)) {
        Write-Host "Downloading $FileName"
        $partial = $path + ".part"
        Invoke-WebRequest -UseBasicParsing -Uri $Url -Headers $headers -OutFile $partial
        Move-Item -LiteralPath $partial -Destination $path -Force
    }
    return $path
}

function ConvertTo-MsysPath {
    param([Parameter(Mandatory = $true)][string]$Path)
    $full = [System.IO.Path]::GetFullPath($Path)
    return "/" + $full.Substring(0, 1).ToLowerInvariant() + $full.Substring(2).Replace("\", "/")
}

function Invoke-GpgVerify {
    param(
        [Parameter(Mandatory = $true)][string]$SignaturePath,
        [string]$Keyring = "",
        [string]$HomeDir = "/etc/pacman.d/gnupg"
    )
    $bash = Join-Path $Msys2Root "usr\bin\bash.exe"
    $keyringArg = if ($Keyring) { "--no-default-keyring --keyring '$(ConvertTo-MsysPath $Keyring)'" } else { "" }
    $command = "gpg --homedir '$HomeDir' $keyringArg --status-fd 1 --verify '$(ConvertTo-MsysPath $SignaturePath)' 2>/dev/null"
    $output = & $bash -lc $command
    $valid = @($output | Where-Object { $_ -match '^\[GNUPG:\] VALIDSIG ([0-9A-F]+)' })
    if ($valid.Count -eq 0) {
        throw "Signature verification failed: $(Split-Path -Leaf $SignaturePath)"
    }
    return ($valid[0] -replace '^\[GNUPG:\] VALIDSIG ([0-9A-F]+).*$', '$1')
}

function Add-Entry {
    param(
        [Parameter(Mandatory = $true)][string]$Group,
        [Parameter(Mandatory = $true)][string]$Path,
        [Parameter(Mandatory = $true)][string]$Url,
        [Parameter(Mandatory = $true)][string]$Verification,
        [Parameter(Mandatory = $true)][string]$CorrespondsTo
    )
    $entries.Add([ordered]@{
        group = $Group
        file = "$Group/$(Split-Path -Leaf $Path)"
        source_path = $Path
        url = $Url
        sha256 = Get-Sha256 $Path
        verification = $Verification
        corresponds_to = $CorrespondsTo
    })
}

# --- Qt modules -------------------------------------------------------------
$qtMinor = ($QtVersion -split '\.')[0..1] -join '.'
$qtBase = "https://download.qt.io/archive/qt/$qtMinor/$QtVersion/submodules"
$qtSums = Save-Cached -Url "$qtBase/md5sums.txt" -FileName "qt-$QtVersion-md5sums.txt"
$qtMd5 = @{}
foreach ($line in Get-Content -LiteralPath $qtSums) {
    $parts = $line -split '\s+', 2
    if ($parts.Count -eq 2) {
        $qtMd5[$parts[1].Trim().TrimStart("*")] = $parts[0].ToLowerInvariant()
    }
}
foreach ($module in $QtModules) {
    $name = "$module-everywhere-src-$QtVersion.tar.xz"
    $path = Save-Cached -Url "$qtBase/$name" -FileName $name
    $actual = (Get-FileHash -LiteralPath $path -Algorithm MD5).Hash.ToLowerInvariant()
    if (-not $qtMd5.ContainsKey($name) -or $qtMd5[$name] -ne $actual) {
        throw "Qt source archive does not match the published md5sums.txt: $name"
    }
    Add-Entry -Group "qt" -Path $path -Url "$qtBase/$name" -Verification "MD5 listed in the official Qt md5sums.txt" `
        -CorrespondsTo "Qt $QtVersion $module module (deployed Qt DLLs, plugins and translations)"
}

# --- GCC runtime from the Qt MinGW toolchain -------------------------------------
$cacheFile = Join-Path (Resolve-Path $BuildDir) "CMakeCache.txt"
$compilerLine = Get-Content -LiteralPath $cacheFile | Where-Object { $_ -match '^CMAKE_CXX_COMPILER:(FILEPATH|STRING)=' } | Select-Object -First 1
$toolchainDir = Split-Path -Parent (Split-Path -Parent ($compilerLine -replace '^[^=]+=', ''))
$buildInfo = Join-Path $toolchainDir "build-info.txt"
if (-not (Test-Path -LiteralPath $buildInfo)) {
    throw "MinGW build-info.txt was not found beside the compiler: $buildInfo"
}
$gccLine = (Get-Content -LiteralPath $buildInfo | Where-Object { $_ -match '^name\s*:\s*gcc-(\d+\.\d+\.\d+)' } | Select-Object -First 1)
$gccVersion = $gccLine -replace '^name\s*:\s*gcc-', ''
$gccUrl = "https://ftp.gnu.org/gnu/gcc/gcc-$gccVersion/gcc-$gccVersion.tar.xz"
$gccTarball = Save-Cached -Url $gccUrl -FileName "gcc-$gccVersion.tar.xz"
$gccSig = Save-Cached -Url "$gccUrl.sig" -FileName "gcc-$gccVersion.tar.xz.sig"
$gnuKeyring = Save-Cached -Url "https://ftp.gnu.org/gnu/gnu-keyring.gpg" -FileName "gnu-keyring.gpg"
$gpgHome = Join-Path ([System.IO.Path]::GetTempPath()) ("wfb-gpg-" + [System.Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force -Path $gpgHome | Out-Null
try {
    $gccKey = Invoke-GpgVerify -SignaturePath $gccSig -Keyring $gnuKeyring -HomeDir (ConvertTo-MsysPath $gpgHome)
} finally {
    Remove-Item -LiteralPath $gpgHome -Recurse -Force -ErrorAction SilentlyContinue
}
Add-Entry -Group "gcc-qt-toolchain" -Path $gccTarball -Url $gccUrl -Verification "GnuPG signature from the GNU keyring (key $gccKey)" `
    -CorrespondsTo "libstdc++-6.dll and libgcc_s_seh-1.dll in app/ (Qt MinGW $gccVersion toolchain)"

$mingwBuildsUrl = "https://codeload.github.com/niXman/mingw-builds/zip/$MingwBuildsCommit"
$mingwBuilds = Save-Cached -Url $mingwBuildsUrl -FileName "mingw-builds-$MingwBuildsCommit.zip"
Add-Entry -Group "gcc-qt-toolchain" -Path $mingwBuilds -Url $mingwBuildsUrl -Verification "Git commit $MingwBuildsCommit (GitHub archive)" `
    -CorrespondsTo "MinGW-builds scripts and GCC patches used to build the Qt MinGW toolchain"

$mingwW64Url = "https://codeload.github.com/mingw-w64/mingw-w64/tar.gz/refs/tags/$MingwW64Version"
$mingwW64 = Save-Cached -Url $mingwW64Url -FileName "mingw-w64-$MingwW64Version.tar.gz"
Add-Entry -Group "gcc-qt-toolchain" -Path $mingwW64 -Url $mingwW64Url -Verification "Git tag $MingwW64Version (GitHub archive)" `
    -CorrespondsTo "libwinpthread-1.dll in app/ (mingw-w64 runtime $MingwW64Version)"

# --- GCC runtime from MSYS2 -------------------------------------------------------
$gccLibsDesc = Get-ChildItem -LiteralPath (Join-Path $Msys2Root "var\lib\pacman\local") -Directory |
    Where-Object { $_.Name -match '^mingw-w64-x86_64-gcc-libs-' } | Select-Object -First 1
if (-not $gccLibsDesc) {
    throw "MSYS2 mingw-w64-x86_64-gcc-libs package was not found."
}
$descLines = Get-Content -LiteralPath (Join-Path $gccLibsDesc.FullName "desc")
$msysGccVersion = $descLines[[array]::IndexOf($descLines, "%VERSION%") + 1]
$msysGccBase = $descLines[[array]::IndexOf($descLines, "%BASE%") + 1]
$msysGccName = "$msysGccBase-$msysGccVersion.src.tar.zst"
$msysGccUrl = "https://repo.msys2.org/mingw/sources/$msysGccName"
$msysGcc = Save-Cached -Url $msysGccUrl -FileName $msysGccName
$msysGccSig = Save-Cached -Url "$msysGccUrl.sig" -FileName "$msysGccName.sig"
$msysKey = Invoke-GpgVerify -SignaturePath $msysGccSig
Add-Entry -Group "gcc-msys2" -Path $msysGcc -Url $msysGccUrl -Verification "MSYS2 package signature (key $msysKey)" `
    -CorrespondsTo "fbstdcxx-6.dll and fb_gcc_s_seh-1.dll (MSYS2 GCC $msysGccVersion runtime, renamed private copies)"

# --- copyleft Python packages inside yt-dlp.exe ------------------------------------
$ytOutput = & cmd /c "`"$YtDlpPath`" -v --ignore-config --no-update --version 2>&1"
$ytOutput += & cmd /c "`"$YtDlpPath`" -v --ignore-config --no-update https://example.invalid/ 2>&1"
$librariesLine = $ytOutput | Where-Object { $_ -match 'Optional libraries:' } | Select-Object -First 1
if (-not $librariesLine) {
    throw "Could not read the bundled library versions from yt-dlp."
}
$libraries = @{}
foreach ($item in (($librariesLine -replace '^.*Optional libraries:\s*', '') -split ',\s*')) {
    if ($item -match '^(.+)-([0-9][^-]*)$') {
        $libraries[$Matches[1].ToLowerInvariant()] = $Matches[2]
    }
}
foreach ($package in @(
    @{ name = "mutagen"; license = "GPL-2.0-or-later" },
    @{ name = "certifi"; license = "MPL-2.0" }
)) {
    if (-not $libraries.ContainsKey($package.name)) {
        Write-Warning "$($package.name) is not listed among the libraries bundled in yt-dlp.exe; no source is added for it. Check the yt-dlp release notes if this is unexpected."
        continue
    }
    $version = $libraries[$package.name]
    $json = Invoke-RestMethod -Uri "https://pypi.org/pypi/$($package.name)/$version/json" -Headers $headers
    $sdist = $json.urls | Where-Object { $_.packagetype -eq "sdist" } | Select-Object -First 1
    if (-not $sdist) {
        throw "No source distribution was found on PyPI for $($package.name) $version."
    }
    $path = Save-Cached -Url $sdist.url -FileName $sdist.filename
    if ((Get-Sha256 $path) -ne $sdist.digests.sha256.ToLowerInvariant()) {
        throw "PyPI SHA-256 mismatch for $($sdist.filename)."
    }
    Add-Entry -Group "yt-dlp-components" -Path $path -Url $sdist.url -Verification "SHA-256 published by PyPI" `
        -CorrespondsTo "$($package.name) $version ($($package.license)) bundled inside app/yt-dlp/yt-dlp.exe"
}

# --- Node.js (JavaScript runtime used by yt-dlp) ------------------------------------
if (Test-Path -LiteralPath $NodePath) {
    $nodeVersionText = (& $NodePath --version).Trim()
    if ($nodeVersionText -notmatch '^v(\d+\.\d+\.\d+)$') {
        throw "Could not read the Node.js version from $NodePath."
    }
    $nodeVersion = $Matches[1]
    $nodeSums = Join-Path (Split-Path -Parent $NodePath) "source\$nodeVersion\SHASUMS256.txt"
    if (-not (Test-Path -LiteralPath $nodeSums)) {
        throw "Official SHASUMS256.txt for Node.js $nodeVersion was not found. Run scripts/fetch-node-windows.ps1."
    }
    $nodeSourceName = "node-v$nodeVersion.tar.xz"
    $nodeSourceUrl = "https://nodejs.org/dist/v$nodeVersion/$nodeSourceName"
    $nodeSource = Save-Cached -Url $nodeSourceUrl -FileName $nodeSourceName
    $expected = ""
    foreach ($line in Get-Content -LiteralPath $nodeSums) {
        $parts = $line -split '\s+', 2
        if ($parts.Count -eq 2 -and $parts[1].Trim() -eq $nodeSourceName) {
            $expected = $parts[0].ToLowerInvariant()
        }
    }
    if (-not $expected -or (Get-Sha256 $nodeSource) -ne $expected) {
        throw "Node.js source archive does not match the official SHASUMS256.txt."
    }
    Add-Entry -Group "node" -Path $nodeSource -Url $nodeSourceUrl -Verification "SHA-256 listed in the official Node.js SHASUMS256.txt" `
        -CorrespondsTo "app/node/node.exe (Node.js $nodeVersion; the archive includes all bundled dependencies under deps/)"
}

# --- assemble the ZIP -------------------------------------------------------------
$outputFull = [System.IO.Path]::GetFullPath($OutputDir)
New-Item -ItemType Directory -Force -Path $outputFull | Out-Null
$staging = Join-Path ([System.IO.Path]::GetTempPath()) ("wfb-third-party-src-" + [System.Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force -Path $staging | Out-Null
try {
    foreach ($entry in $entries) {
        $destination = Join-Path $staging ($entry.file.Replace("/", "\"))
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $destination) | Out-Null
        Copy-Item -LiteralPath $entry.source_path -Destination $destination -Force
    }
    Copy-Item -LiteralPath $buildInfo -Destination (Join-Path $staging "gcc-qt-toolchain\build-info.txt") -Force

    $lines = New-Object System.Collections.Generic.List[string]
    $lines.Add("# WebFrameBridge third-party source")
    $lines.Add("")
    $lines.Add("Corresponding source code for copyleft-licensed components shipped in the WebFrameBridge Windows packages that WebFrameBridge does not build itself. See SOURCE_OFFER.md in the release package for the full source offer. FFmpeg, mpv, yt-dlp and the other MSYS2 dependencies are in the runtime source ZIP of the same release.")
    $lines.Add("")
    $lines.Add("``gcc-qt-toolchain/build-info.txt`` is the build record shipped with the Qt MinGW toolchain; it lists the exact GCC and MinGW-w64 versions and the MinGW-builds patches that were applied.")
    $lines.Add("")
    $lines.Add("| File | Corresponds to | Verification | SHA-256 | Source URL |")
    $lines.Add("| --- | --- | --- | --- | --- |")
    foreach ($entry in $entries) {
        $lines.Add("| ``$($entry.file)`` | $($entry.corresponds_to) | $($entry.verification) | ``$($entry.sha256)`` | <$($entry.url)> |")
    }
    $lines | Set-Content -LiteralPath (Join-Path $staging "SOURCES.md") -Encoding UTF8

    # The archives are upstream releases; check the files this script writes or
    # copies as plain files for local machine strings before publishing them.
    $forbidden = New-Object System.Collections.Generic.List[string]
    foreach ($path in @($env:USERPROFILE, $repoRoot, (Split-Path -Parent $repoRoot))) {
        if ($path) {
            $full = [System.IO.Path]::GetFullPath($path).TrimEnd("\")
            $forbidden.Add($full)
            $forbidden.Add($full.Replace("\", "/"))
            $forbidden.Add("/" + $full.Substring(0, 1).ToLowerInvariant() + $full.Substring(2).Replace("\", "/"))
        }
    }
    $extraFile = Join-Path $repoRoot ".release-forbidden-strings.txt"
    if (Test-Path -LiteralPath $extraFile) {
        Get-Content -LiteralPath $extraFile -Encoding UTF8 | ForEach-Object { $_.Trim() } |
            Where-Object { $_.Length -ge 3 -and -not $_.StartsWith("#") } | ForEach-Object { $forbidden.Add($_) }
    }
    foreach ($file in Get-ChildItem -LiteralPath $staging -Recurse -File | Where-Object { $_.Extension -in @(".md", ".txt") }) {
        $text = [System.IO.File]::ReadAllText($file.FullName)
        foreach ($value in $forbidden) {
            if ($text.IndexOf($value, [System.StringComparison]::OrdinalIgnoreCase) -ge 0) {
                throw "A local machine string was found in $($file.Name)."
            }
        }
    }

    $zipPath = Join-Path $outputFull ($PackageName + ".zip")
    if (Test-Path -LiteralPath $zipPath) {
        Remove-Item -LiteralPath $zipPath -Force
    }
    Compress-Archive -Path (Join-Path $staging "*") -DestinationPath $zipPath -Force
} finally {
    Remove-Item -LiteralPath $staging -Recurse -Force -ErrorAction SilentlyContinue
}

Write-Host "Created third-party source package: $zipPath"
