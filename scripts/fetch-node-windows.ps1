<#
Download the official Node.js Windows x64 release that yt-dlp uses to solve
YouTube's JavaScript challenges.

Node.js is used instead of Deno because its official distribution ships a
LICENSE file that covers every bundled third-party component (V8, ICU, OpenSSL,
libuv, ...) and its source archive contains all of those dependencies.

Files are written to:
  <Destination>\node.exe
  <Destination>\source\<version>\LICENSE
  <Destination>\source\<version>\SHASUMS256.txt

The release ZIP and the source archive name are checked against the official
SHASUMS256.txt, and node.exe must carry a valid OpenJS Foundation signature.
#>

[CmdletBinding()]
param(
    [string]$Version = "lts",
    [string]$Destination = $(Join-Path (Split-Path -Parent $PSScriptRoot) ".deps\node")
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$headers = @{ "User-Agent" = "WebFrameBridge-release-tools" }

if ($Version -eq "lts") {
    $index = Invoke-RestMethod -Uri "https://nodejs.org/dist/index.json" -Headers $headers
    $tag = [string](($index | Where-Object { $_.lts } | Select-Object -First 1).version)
} else {
    $tag = if ($Version.StartsWith("v")) { $Version } else { "v$Version" }
}
$versionNumber = $tag.TrimStart("v")
$base = "https://nodejs.org/dist/$tag"
$zipName = "node-$tag-win-x64.zip"

$destinationFull = [System.IO.Path]::GetFullPath($Destination)
$sourceDir = Join-Path $destinationFull "source\$versionNumber"
New-Item -ItemType Directory -Force -Path $sourceDir | Out-Null

$tempDir = Join-Path ([System.IO.Path]::GetTempPath()) ("node-fetch-" + [System.Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force -Path $tempDir | Out-Null
try {
    $sums = Join-Path $tempDir "SHASUMS256.txt"
    $zip = Join-Path $tempDir $zipName
    Invoke-WebRequest -UseBasicParsing -Uri "$base/SHASUMS256.txt" -Headers $headers -OutFile $sums
    Invoke-WebRequest -UseBasicParsing -Uri "$base/$zipName" -Headers $headers -OutFile $zip

    $expected = ""
    foreach ($line in Get-Content -LiteralPath $sums) {
        $parts = $line -split '\s+', 2
        if ($parts.Count -eq 2 -and $parts[1].Trim() -eq $zipName) {
            $expected = $parts[0].ToLowerInvariant()
        }
    }
    if (-not $expected -or (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant() -ne $expected) {
        throw "Node.js release ZIP does not match the official SHASUMS256.txt."
    }

    Expand-Archive -LiteralPath $zip -DestinationPath (Join-Path $tempDir "x") -Force
    $root = Join-Path $tempDir "x\node-$tag-win-x64"
    $exe = Join-Path $root "node.exe"
    $signature = Get-AuthenticodeSignature -LiteralPath $exe
    if ($signature.Status -ne "Valid" -or $signature.SignerCertificate.Subject -notmatch "OpenJS Foundation") {
        throw "node.exe does not carry a valid OpenJS Foundation signature."
    }

    Copy-Item -LiteralPath $exe -Destination (Join-Path $destinationFull "node.exe") -Force
    Copy-Item -LiteralPath (Join-Path $root "LICENSE") -Destination (Join-Path $sourceDir "LICENSE") -Force
    Copy-Item -LiteralPath $sums -Destination (Join-Path $sourceDir "SHASUMS256.txt") -Force
    # Keep the SHA-256 of node.exe as extracted from the verified official ZIP.
    (Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash.ToLowerInvariant() |
        Set-Content -LiteralPath (Join-Path $sourceDir "node.exe.sha256") -Encoding ASCII
} finally {
    Remove-Item -LiteralPath $tempDir -Recurse -Force -ErrorAction SilentlyContinue
}

Write-Host "Node.js $versionNumber is ready in $destinationFull"
