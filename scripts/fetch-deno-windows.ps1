<#
Download the official Deno Windows x64 release that yt-dlp uses to solve
YouTube's JavaScript challenges, together with its license.

Files are written to:
  <Destination>\deno.exe
  <Destination>\source\<version>\LICENSE.md
  <Destination>\source\<version>\deno-x86_64-pc-windows-msvc.sha256sum

The release ZIP is verified against the published .zip.sha256sum, and deno.exe
against the published .sha256sum.
#>

[CmdletBinding()]
param(
    [string]$Version = "latest",
    [string]$Destination = $(Join-Path (Split-Path -Parent $PSScriptRoot) ".deps\deno")
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$headers = @{ "User-Agent" = "WebFrameBridge-release-tools" }

function Get-PublishedHash {
    param([Parameter(Mandatory = $true)][string]$Path)
    $text = (Get-Content -LiteralPath $Path -Raw)
    $match = [regex]::Match($text, '\b([0-9a-fA-F]{64})\b')
    if (-not $match.Success) {
        throw "No SHA-256 value was found in $Path."
    }
    return $match.Groups[1].Value.ToLowerInvariant()
}

if ($Version -eq "latest") {
    $release = Invoke-RestMethod -Uri "https://api.github.com/repos/denoland/deno/releases/latest" -Headers $headers
    $tag = [string]$release.tag_name
} else {
    $tag = if ($Version.StartsWith("v")) { $Version } else { "v$Version" }
}
$versionNumber = $tag.TrimStart("v")
$base = "https://github.com/denoland/deno/releases/download/$tag"
$asset = "deno-x86_64-pc-windows-msvc"

$destinationFull = [System.IO.Path]::GetFullPath($Destination)
$sourceDir = Join-Path $destinationFull "source\$versionNumber"
New-Item -ItemType Directory -Force -Path $sourceDir | Out-Null

$tempDir = Join-Path ([System.IO.Path]::GetTempPath()) ("deno-fetch-" + [System.Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force -Path $tempDir | Out-Null
try {
    $zip = Join-Path $tempDir "$asset.zip"
    $zipSum = Join-Path $tempDir "$asset.zip.sha256sum"
    $exeSum = Join-Path $tempDir "$asset.sha256sum"
    Invoke-WebRequest -UseBasicParsing -Uri "$base/$asset.zip" -Headers $headers -OutFile $zip
    Invoke-WebRequest -UseBasicParsing -Uri "$base/$asset.zip.sha256sum" -Headers $headers -OutFile $zipSum
    Invoke-WebRequest -UseBasicParsing -Uri "$base/$asset.sha256sum" -Headers $headers -OutFile $exeSum

    if ((Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant() -ne (Get-PublishedHash $zipSum)) {
        throw "Deno release ZIP does not match its published SHA-256."
    }
    Expand-Archive -LiteralPath $zip -DestinationPath (Join-Path $tempDir "x") -Force
    $exe = Join-Path $tempDir "x\deno.exe"
    if ((Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash.ToLowerInvariant() -ne (Get-PublishedHash $exeSum)) {
        throw "deno.exe does not match its published SHA-256."
    }

    $license = Join-Path $tempDir "LICENSE.md"
    Invoke-WebRequest -UseBasicParsing -Uri "https://raw.githubusercontent.com/denoland/deno/$tag/LICENSE.md" -Headers $headers -OutFile $license

    Copy-Item -LiteralPath $exe -Destination (Join-Path $destinationFull "deno.exe") -Force
    Copy-Item -LiteralPath $exeSum -Destination (Join-Path $sourceDir "$asset.sha256sum") -Force
    Copy-Item -LiteralPath $license -Destination (Join-Path $sourceDir "LICENSE.md") -Force
} finally {
    Remove-Item -LiteralPath $tempDir -Recurse -Force -ErrorAction SilentlyContinue
}

Write-Host "Deno $versionNumber is ready in $destinationFull"
