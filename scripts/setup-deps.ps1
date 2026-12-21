<#
.SYNOPSIS
    Download pinned official prebuilt Windows dynamic libraries (DLL + headers + .lib)
    with SHA-256 verification for modern-ffmpeg-cpp into .\third_party\ (gitignored).

.DESCRIPTION
    - FFmpeg LGPL-3.0 Shared (BtbN/FFmpeg-Builds 2-year retained monthly build)
    - SDL3 VC Devel (libsdl-org/SDL official GitHub Release)

.EXAMPLE
    .\scripts\setup-deps.ps1
    .\scripts\setup-deps.ps1 -Only sdl3
    .\scripts\setup-deps.ps1 -InstallRoot C:\deps -Force
#>

[CmdletBinding()]
param(
    [string]$InstallRoot = "",
    [ValidateSet("all", "ffmpeg", "sdl3")]
    [string]$Only = "all",
    [switch]$Force
)

$ErrorActionPreference = "Stop"

# Pinned official dependency versions & verified SHA-256 digests (kept in sync with THIRD_PARTY_NOTICES.md & CI/Release)
$FFMPEG_TAG    = "autobuild-2026-11-30-12-45"
$FFMPEG_FILE   = "ffmpeg-n8.1.3-1018-g945159fc5b-win64-lgpl-shared-8.1.zip"
$FFMPEG_URL    = "https://github.com/BtbN/FFmpeg-Builds/releases/download/$FFMPEG_TAG/$FFMPEG_FILE"
$FFMPEG_SHA256 = "EE25BBE9F737686B2184FF119CADA3F3DB3371E73D9A5839C63FEAEE84537D4E"

$SDL3_TAG      = "release-3.4.22"
$SDL3_FILE     = "SDL3-devel-3.4.22-VC.zip"
$SDL3_URL      = "https://github.com/libsdl-org/SDL/releases/download/$SDL3_TAG/$SDL3_FILE"
$SDL3_SHA256   = "8E2ABF2C6A0D91593B1CC9AF6DA5368F916DA7FC8DEFAE1BB1921247BA30954B"

if ([string]::IsNullOrWhiteSpace($InstallRoot)) {
    $repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
    $InstallRoot = Join-Path $repoRoot "third_party"
}

New-Item -ItemType Directory -Force -Path $InstallRoot | Out-Null

function Assert-Sha256 {
    param(
        [Parameter(Mandatory = $true)][string]$FilePath,
        [Parameter(Mandatory = $true)][string]$ExpectedSha256,
        [Parameter(Mandatory = $true)][string]$Label
    )
    $actual = (Get-FileHash -Path $FilePath -Algorithm SHA256).Hash.ToUpperInvariant()
    $expected = $ExpectedSha256.ToUpperInvariant()
    if ($actual -ne $expected) {
        throw "SHA-256 verification failed for $Label!`n  Expected: $expected`n  Actual  : $actual"
    }
    Write-Host "      [SHA-256 OK] $actual"
}

function Install-FfmpegLgpl {
    $dest = Join-Path $InstallRoot "ffmpeg"
    $headerCheck = Join-Path $dest "include\libavformat\avformat.h"
    if ((Test-Path $headerCheck) -and (-not $Force)) {
        Write-Host "[SKIP] FFmpeg LGPL already present at $dest (use -Force to reinstall)"
        return
    }

    $zipPath = Join-Path $env:TEMP $FFMPEG_FILE
    $tmpDir  = Join-Path $env:TEMP ("extract_ffmpeg_" + [guid]::NewGuid().ToString("N"))

    Write-Host "[1/2] Downloading pinned FFmpeg LGPL-3.0 Shared ($FFMPEG_TAG)..."
    Write-Host "      $FFMPEG_URL"
    Invoke-WebRequest -Uri $FFMPEG_URL -OutFile $zipPath
    Assert-Sha256 -FilePath $zipPath -ExpectedSha256 $FFMPEG_SHA256 -Label $FFMPEG_FILE

    Write-Host "      Extracting to $dest..."
    Expand-Archive -Path $zipPath -DestinationPath $tmpDir -Force
    $inner = Get-ChildItem -Path $tmpDir -Directory | Select-Object -First 1
    if (Test-Path $dest) { Remove-Item -Recurse -Force $dest }
    Move-Item -Path $inner.FullName -Destination $dest
    Remove-Item -Recurse -Force $tmpDir, $zipPath -ErrorAction SilentlyContinue

    if (-not (Test-Path $headerCheck)) {
        throw "FFmpeg verification failed: missing $headerCheck"
    }
    $dllCount = (Get-ChildItem -Path (Join-Path $dest "bin") -Filter "*.dll").Count
    Write-Host "[OK]  FFmpeg LGPL-3.0 Shared ready at $dest ($dllCount DLLs)"
}

function Install-Sdl3Vc {
    $dest = Join-Path $InstallRoot "sdl3"
    $headerCheck = Join-Path $dest "include\SDL3\SDL.h"
    $dllCheck    = Join-Path $dest "lib\x64\SDL3.dll"
    if ((Test-Path $headerCheck) -and (Test-Path $dllCheck) -and (-not $Force)) {
        Write-Host "[SKIP] SDL3 VC already present at $dest (use -Force to reinstall)"
        return
    }

    $zipPath = Join-Path $env:TEMP $SDL3_FILE
    $tmpDir  = Join-Path $env:TEMP ("extract_sdl3_" + [guid]::NewGuid().ToString("N"))

    Write-Host "[2/2] Downloading pinned SDL3 VC Devel ($SDL3_TAG)..."
    Write-Host "      $SDL3_URL"
    Invoke-WebRequest -Uri $SDL3_URL -OutFile $zipPath
    Assert-Sha256 -FilePath $zipPath -ExpectedSha256 $SDL3_SHA256 -Label $SDL3_FILE

    Write-Host "      Extracting to $dest..."
    Expand-Archive -Path $zipPath -DestinationPath $tmpDir -Force
    $inner = Get-ChildItem -Path $tmpDir -Directory | Select-Object -First 1
    if (Test-Path $dest) { Remove-Item -Recurse -Force $dest }
    Move-Item -Path $inner.FullName -Destination $dest
    Remove-Item -Recurse -Force $tmpDir, $zipPath -ErrorAction SilentlyContinue

    if ((-not (Test-Path $headerCheck)) -or (-not (Test-Path $dllCheck))) {
        throw "SDL3 verification failed: missing headers or SDL3.dll under $dest"
    }
    Write-Host "[OK]  SDL3 VC Shared ($SDL3_TAG) ready at $dest"
}

if ($Only -eq "all" -or $Only -eq "ffmpeg") {
    Install-FfmpegLgpl
}
if ($Only -eq "all" -or $Only -eq "sdl3") {
    Install-Sdl3Vc
}

Write-Host ""
Write-Host "All pinned official DLL dependencies verified & ready under: $InstallRoot"
Write-Host "See THIRD_PARTY_NOTICES.md for LGPL-3.0 / Zlib license notices and Corresponding Source details."
Write-Host "Next: run .\build.bat"
