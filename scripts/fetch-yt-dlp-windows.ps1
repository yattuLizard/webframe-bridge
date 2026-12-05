<#
Download the official yt-dlp Windows executable together with the files needed
to redistribute it: the matching source tarball and THIRD_PARTY_LICENSES.txt.

The PyInstaller-bundled yt-dlp.exe contains GPLv3+ code, so the combined
executable is distributed under GPL-3.0-or-later. Public packages therefore
ship its third-party license list and offer the matching source tarball.

Files are written to:
  <Destination>\yt-dlp.exe
  <Destination>\source\<version>\yt-dlp.tar.gz
  <Destination>\source\<version>\THIRD_PARTY_LICENSES.txt

yt-dlp.exe and yt-dlp.tar.gz are verified against the release SHA2-256SUMS.
#>

[CmdletBinding()]
param(
    [string]$Version = "latest",
    [string]$Destination = $(Join-Path (Split-Path -Parent $PSScriptRoot) ".deps\yt-dlp"),
    [switch]$SourceOnly
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$headers = @{ "User-Agent" = "WebFrameBridge-release-tools" }

function Get-ReleaseTag {
    param([string]$RequestedVersion)
    if ($RequestedVersion -ne "latest") {
        return $RequestedVersion
    }
    $release = Invoke-RestMethod -Uri "https://api.github.com/repos/yt-dlp/yt-dlp/releases/latest" -Headers $headers
    return [string]$release.tag_name
}

function Save-Url {
    param(
        [Parameter(Mandatory = $true)][string]$Url,
        [Parameter(Mandatory = $true)][string]$Path
    )
    Invoke-WebRequest -UseBasicParsing -Uri $Url -Headers $headers -OutFile $Path
}

function Assert-Sha256 {
    param(
        [Parameter(Mandatory = $true)][string]$Path,
        [Parameter(Mandatory = $true)][string]$AssetName,
        [Parameter(Mandatory = $true)][string]$SumsPath
    )
    $expected = ""
    foreach ($line in Get-Content -LiteralPath $SumsPath) {
        $parts = $line -split '\s+', 2
        if ($parts.Count -eq 2 -and $parts[1].Trim() -eq $AssetName) {
            $expected = $parts[0].ToLowerInvariant()
        }
    }
    if ([string]::IsNullOrWhiteSpace($expected)) {
        throw "SHA2-256SUMS does not list $AssetName."
    }
    $actual = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($actual -ne $expected) {
        throw "SHA-256 mismatch for ${AssetName}: expected $expected, got $actual"
    }
}

$tag = Get-ReleaseTag $Version
$releaseBase = "https://github.com/yt-dlp/yt-dlp/releases/download/$tag"
$destinationFull = [System.IO.Path]::GetFullPath($Destination)
$sourceDir = Join-Path $destinationFull "source\$tag"
New-Item -ItemType Directory -Force -Path $sourceDir | Out-Null

$tempDir = Join-Path ([System.IO.Path]::GetTempPath()) ("yt-dlp-fetch-" + [System.Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force -Path $tempDir | Out-Null
try {
    $sums = Join-Path $tempDir "SHA2-256SUMS"
    Save-Url -Url "$releaseBase/SHA2-256SUMS" -Path $sums

    $tarball = Join-Path $tempDir "yt-dlp.tar.gz"
    Save-Url -Url "$releaseBase/yt-dlp.tar.gz" -Path $tarball
    Assert-Sha256 -Path $tarball -AssetName "yt-dlp.tar.gz" -SumsPath $sums

    $thirdParty = Join-Path $tempDir "THIRD_PARTY_LICENSES.txt"
    Save-Url -Url "https://raw.githubusercontent.com/yt-dlp/yt-dlp/$tag/THIRD_PARTY_LICENSES.txt" -Path $thirdParty

    if (-not $SourceOnly) {
        $exe = Join-Path $tempDir "yt-dlp.exe"
        Save-Url -Url "$releaseBase/yt-dlp.exe" -Path $exe
        Assert-Sha256 -Path $exe -AssetName "yt-dlp.exe" -SumsPath $sums
        Copy-Item -LiteralPath $exe -Destination (Join-Path $destinationFull "yt-dlp.exe") -Force
    }

    Copy-Item -LiteralPath $sums -Destination (Join-Path $sourceDir "SHA2-256SUMS") -Force
    Copy-Item -LiteralPath $tarball -Destination (Join-Path $sourceDir "yt-dlp.tar.gz") -Force
    Copy-Item -LiteralPath $thirdParty -Destination (Join-Path $sourceDir "THIRD_PARTY_LICENSES.txt") -Force
} finally {
    Remove-Item -LiteralPath $tempDir -Recurse -Force -ErrorAction SilentlyContinue
}

Write-Host "yt-dlp $tag files are ready in $destinationFull"
