<#
.SYNOPSIS
    Download official prebuilt Windows dynamic libraries (DLL + headers + .lib)
    for modern-ffmpeg-cpp into .\third_party\ (gitignored).

.DESCRIPTION
    - FFmpeg LGPL Shared (BtbN/FFmpeg-Builds, officially linked from ffmpeg.org)
    - SDL3 VC Devel      (libsdl-org/SDL official GitHub Releases)

.EXAMPLE
    .\scripts\setup-deps.ps1
    .\scripts\setup-deps.ps1 -Only sdl3
    .\scripts\setup-deps.ps1 -InstallRoot D:\tools -Force
#>

[CmdletBinding()]
param(
    [string]$InstallRoot = "",
    [ValidateSet("all", "ffmpeg", "sdl3")]
    [string]$Only = "all",
    [switch]$Force
)

$ErrorActionPreference = "Stop"

if ([string]::IsNullOrWhiteSpace($InstallRoot)) {
    $repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
    $InstallRoot = Join-Path $repoRoot "third_party"
}

New-Item -ItemType Directory -Force -Path $InstallRoot | Out-Null

function Install-FfmpegLgpl {
    $dest = Join-Path $InstallRoot "ffmpeg"
    $headerCheck = Join-Path $dest "include\libavformat\avformat.h"
    if ((Test-Path $headerCheck) -and (-not $Force)) {
        Write-Host "[SKIP] FFmpeg LGPL already present at $dest (use -Force to reinstall)"
        return
    }

    Write-Host "[1/2] Fetching official FFmpeg LGPL Shared release metadata (BtbN/FFmpeg-Builds)..."
    $rel = Invoke-RestMethod -Uri "https://api.github.com/repos/BtbN/FFmpeg-Builds/releases/latest" -Headers @{ "User-Agent" = "modern-ffmpeg-cpp-setup" }
    $asset = $rel.assets | Where-Object { $_.name -match "^ffmpeg-n8\.\d+-latest-win64-lgpl-shared-.*\.zip$" } | Select-Object -First 1
    if (-not $asset) {
        $asset = $rel.assets | Where-Object { $_.name -match "win64-lgpl-shared.*\.zip$" } | Select-Object -First 1
    }
    if (-not $asset) {
        throw "Could not find a win64-lgpl-shared zip asset in BtbN/FFmpeg-Builds latest release."
    }

    $zipPath = Join-Path $env:TEMP $asset.name
    $tmpDir  = Join-Path $env:TEMP ("extract_ffmpeg_" + [guid]::NewGuid().ToString("N"))

    Write-Host "      Downloading $($asset.name)..."
    Invoke-WebRequest -Uri $asset.browser_download_url -OutFile $zipPath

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
    Write-Host "[OK]  FFmpeg LGPL Shared ready at $dest ($dllCount DLLs)"
}

function Install-Sdl3Vc {
    $dest = Join-Path $InstallRoot "sdl3"
    $headerCheck = Join-Path $dest "include\SDL3\SDL.h"
    $dllCheck    = Join-Path $dest "lib\x64\SDL3.dll"
    if ((Test-Path $headerCheck) -and (Test-Path $dllCheck) -and (-not $Force)) {
        Write-Host "[SKIP] SDL3 VC already present at $dest (use -Force to reinstall)"
        return
    }

    Write-Host "[2/2] Fetching official SDL3 VC Devel release metadata (libsdl-org/SDL)..."
    $rel = Invoke-RestMethod -Uri "https://api.github.com/repos/libsdl-org/SDL/releases/latest" -Headers @{ "User-Agent" = "modern-ffmpeg-cpp-setup" }
    $asset = $rel.assets | Where-Object { $_.name -match "^SDL3-devel-.*-VC\.zip$" } | Select-Object -First 1
    if (-not $asset) {
        throw "Could not find SDL3-devel-*-VC.zip in libsdl-org/SDL latest release."
    }

    $zipPath = Join-Path $env:TEMP $asset.name
    $tmpDir  = Join-Path $env:TEMP ("extract_sdl3_" + [guid]::NewGuid().ToString("N"))

    Write-Host "      Downloading $($asset.name) ($($rel.tag_name))..."
    Invoke-WebRequest -Uri $asset.browser_download_url -OutFile $zipPath

    Write-Host "      Extracting to $dest..."
    Expand-Archive -Path $zipPath -DestinationPath $tmpDir -Force
    $inner = Get-ChildItem -Path $tmpDir -Directory | Select-Object -First 1
    if (Test-Path $dest) { Remove-Item -Recurse -Force $dest }
    Move-Item -Path $inner.FullName -Destination $dest
    Remove-Item -Recurse -Force $tmpDir, $zipPath -ErrorAction SilentlyContinue

    if ((-not (Test-Path $headerCheck)) -or (-not (Test-Path $dllCheck))) {
        throw "SDL3 verification failed: missing headers or SDL3.dll under $dest"
    }
    Write-Host "[OK]  SDL3 VC Shared ($($rel.tag_name)) ready at $dest"
}

if ($Only -eq "all" -or $Only -eq "ffmpeg") {
    Install-FfmpegLgpl
}
if ($Only -eq "all" -or $Only -eq "sdl3") {
    Install-Sdl3Vc
}

Write-Host ""
Write-Host "All requested official DLL dependencies are ready under: $InstallRoot"
Write-Host "Next: run .\build.bat"
