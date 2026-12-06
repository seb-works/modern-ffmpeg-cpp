<#
.SYNOPSIS
    One-click local automated QA suite for modern-ffmpeg-cpp (v0.1.1).
    Runs: doc/security gate + build + CTest unit tests + happy & negative integration tests.

.EXAMPLE
    .\scripts\run-qa.ps1
    .\scripts\run-qa.ps1 -VideoPath ..\bbb_sunflower_1080p_30fps_normal.mp4
#>

[CmdletBinding()]
param(
    [string]$VideoPath = ""
)

$ErrorActionPreference = "Stop"
$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
Set-Location $repoRoot

$results = @()
function Run-Case([string]$Id, [string]$Desc, [scriptblock]$Block) {
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    try {
        & $Block
        $sw.Stop()
        $script:results += [PSCustomObject]@{ ID = $Id; Status = "PASS"; Ms = [math]::Round($sw.Elapsed.TotalMilliseconds, 0); Description = $Desc }
        Write-Host "[PASS] $Id — $Desc" -ForegroundColor Green
    } catch {
        $sw.Stop()
        $script:results += [PSCustomObject]@{ ID = $Id; Status = "FAIL"; Ms = [math]::Round($sw.Elapsed.TotalMilliseconds, 0); Description = "$Desc ($($_.Exception.Message))" }
        Write-Host "[FAIL] $Id — $Desc : $($_.Exception.Message)" -ForegroundColor Red
    }
}

# 0. Pick or synthesize test video
if ([string]::IsNullOrWhiteSpace($VideoPath)) {
    $bbb = Join-Path (Split-Path $repoRoot -Parent) "bbb_sunflower_1080p_30fps_normal.mp4"
    if (Test-Path $bbb) {
        $VideoPath = $bbb
    } else {
        $VideoPath = Join-Path $repoRoot "test_media\qa_sample.mp4"
        New-Item -ItemType Directory -Force -Path (Split-Path $VideoPath -Parent) | Out-Null
        $ffExe = if ($env:FFMPEG_DIR -and (Test-Path (Join-Path $env:FFMPEG_DIR "bin\ffmpeg.exe"))) {
            Join-Path $env:FFMPEG_DIR "bin\ffmpeg.exe"
        } elseif (Test-Path (Join-Path $repoRoot "third_party\ffmpeg\bin\ffmpeg.exe")) {
            Join-Path $repoRoot "third_party\ffmpeg\bin\ffmpeg.exe"
        } else {
            "ffmpeg"
        }
        & $ffExe -hide_banner -loglevel error -y -f lavfi -i testsrc=duration=35:size=640x360:rate=30 -f lavfi -i sine=frequency=440:duration=35 -g 30 -c:v mpeg4 -c:a aac $VideoPath
    }
}

$tmpQa = Join-Path $env:TEMP ("mff_qa_" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force -Path $tmpQa | Out-Null

try {
    Run-Case "QA-01" "Doc & security pre-push gate (check-docs.mjs)" {
        node scripts\check-docs.mjs | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "check-docs.mjs failed" }
    }

    Run-Case "QA-02" "Build all targets via build.bat" {
        cmd /c "build.bat" | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "build.bat failed" }
    }

    Run-Case "QA-03" "CMake CTest unit tests (mff_unit_tests)" {
        ctest --test-dir build --output-on-failure
        if ($LASTEXITCODE -ne 0) { throw "ctest failed" }
    }

    Run-Case "QA-04" "01_media_info --json valid output" {
        $out = .\build\examples\01_media_info\01_media_info.exe $VideoPath --json
        if ($LASTEXITCODE -ne 0) { throw "exit $LASTEXITCODE" }
        $j = $out | ConvertFrom-Json
        if ($j.streams.Count -lt 1) { throw "no streams" }
    }

    Run-Case "QA-05" "02a_video_decode_png --timestamps 10,20,30 --max-width 640" {
        $dir = Join-Path $tmpQa "ts_png"
        $out = .\build\examples\02a_video_decode_png\02a_video_decode_png.exe $VideoPath $dir --timestamps 10,20,30 --max-width 640 --json
        if ($LASTEXITCODE -ne 0) { throw "exit $LASTEXITCODE" }
        $j = $out | ConvertFrom-Json
        if ($j.frames -ne 3) { throw "expected 3 frames, got $($j.frames)" }
        if ($j.width -gt 640) { throw "width not resized: $($j.width)" }
    }

    Run-Case "QA-06" "02a_video_decode_png --even 4 frames across video" {
        $dir = Join-Path $tmpQa "even_png"
        $out = .\build\examples\02a_video_decode_png\02a_video_decode_png.exe $VideoPath $dir 4 --even --max-width 640 --json
        if ($LASTEXITCODE -ne 0) { throw "exit $LASTEXITCODE" }
        $j = $out | ConvertFrom-Json
        if ($j.frames -ne 4) { throw "expected 4 frames, got $($j.frames)" }
    }

    Run-Case "QA-07" "02b_hw_decode auto + vaapi SW fallback" {
        $out = .\build\examples\02b_hw_decode\02b_hw_decode.exe $VideoPath --mode vaapi --frames 2 --json
        if ($LASTEXITCODE -ne 0) { throw "exit $LASTEXITCODE" }
        $j = $out | ConvertFrom-Json
        if (-not $j.fell_back_to_sw) { throw "expected SW fallback for vaapi on Windows" }
    }

    Run-Case "QA-08" "02c_custom_avio in-memory decode" {
        $sample = Join-Path $repoRoot "test_media\sample.mp4"
        if (-not (Test-Path $sample)) { $sample = $VideoPath }
        $out = .\build\examples\02c_custom_avio\02c_custom_avio.exe $sample --frames 2 --json
        if ($LASTEXITCODE -ne 0) { throw "exit $LASTEXITCODE" }
        $j = $out | ConvertFrom-Json
        if ($j.frames -lt 1) { throw "no frames decoded" }
    }

    Run-Case "QA-09" "03_audio_to_wav --start 10 --max-sec 3 --16k-mono" {
        $wav = Join-Path $tmpQa "seek_16k.wav"
        $out = .\build\examples\03_audio_to_wav\03_audio_to_wav.exe $VideoPath $wav --start 10 --max-sec 3 --16k-mono --json
        if ($LASTEXITCODE -ne 0) { throw "exit $LASTEXITCODE" }
        $j = $out | ConvertFrom-Json
        if ($j.output_sample_rate -ne 16000 -or $j.output_channels -ne 1) { throw "wrong audio format" }
        if (-not (Test-Path $wav)) { throw "wav missing" }
    }

    Run-Case "QA-10" "Negative edge case: out-of-range timestamp cleanly rejected" {
        $dir = Join-Path $tmpQa "neg_png"
        cmd /c ".\build\examples\02a_video_decode_png\02a_video_decode_png.exe `"$VideoPath`" `"$dir`" --timestamps 999999 >nul 2>&1"
        if ($LASTEXITCODE -eq 0) { throw "expected non-zero exit code for out-of-duration timestamp" }
    }

    Run-Case "QA-11" "Negative edge case: inverted range (end < start) cleanly rejected" {
        $dir = Join-Path $tmpQa "inv_png"
        cmd /c ".\build\examples\02a_video_decode_png\02a_video_decode_png.exe `"$VideoPath`" `"$dir`" --start 30 --end 10 >nul 2>&1"
        if ($LASTEXITCODE -eq 0) { throw "expected non-zero exit code for inverted range" }
    }

    Run-Case "QA-12" "Live MCP server: timestamps_sec [10,20,30] + max_width 640 + audio start_sec 10" {
        $vEsc = (Resolve-Path $VideoPath).Path.Replace('\', '/')
        $dEsc = (Join-Path $tmpQa "mcp_ts").Replace('\', '/')
        $wEsc = (Join-Path $tmpQa "mcp_seek.wav").Replace('\', '/')
        $reqs = @(
            '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2024-11-05"}}',
            '{"jsonrpc":"2.0","method":"notifications/initialized"}',
            ('{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"extract_keyframes","arguments":{"uri":"' + $vEsc + '","output_dir":"' + $dEsc + '","timestamps_sec":[10,20,30],"max_width":640,"hw_accel":"auto"}}}'),
            ('{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"extract_audio_wav","arguments":{"uri":"' + $vEsc + '","output_path":"' + $wEsc + '","start_sec":10,"max_seconds":3,"sample_rate":16000,"channels":1}}}'),
            ('{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"extract_keyframes","arguments":{"uri":"' + $vEsc + '","timestamps_sec":[-5]}}}')
        )
        $resps = ($reqs -join "`n") | .\build\examples\mcp_server\mff-mcp-server.exe
        if ($LASTEXITCODE -ne 0) { throw "mcp exited $LASTEXITCODE" }
        if ($resps.Count -ne 4) { throw "expected 4 responses, got $($resps.Count)" }
        $r2 = ($resps[1] | ConvertFrom-Json).result
        $r3 = ($resps[2] | ConvertFrom-Json).result
        $r4 = ($resps[3] | ConvertFrom-Json).result
        if ($r2.isError) { throw "extract_keyframes failed: $($r2.content[0].text)" }
        if ($r3.isError) { throw "extract_audio_wav failed: $($r3.content[0].text)" }
        if (-not $r4.isError) { throw "expected negative timestamp to return isError=true" }
        $p2 = $r2.content[0].text | ConvertFrom-Json
        if ($p2.frames -ne 3 -or $p2.width -gt 640) { throw "unexpected MCP keyframe result: $($r2.content[0].text)" }
    }
} finally {
    Remove-Item -Recurse -Force $tmpQa -ErrorAction SilentlyContinue
}

Write-Host "`n=== QA SUMMARY ==="
$results | Format-Table -AutoSize
$failed = @($results | Where-Object { $_.Status -eq "FAIL" }).Count
if ($failed -gt 0) {
    Write-Host "`n$failed QA CASE(S) FAILED!" -ForegroundColor Red
    exit 1
}
Write-Host "ALL $($results.Count) QA CASES PASSED!" -ForegroundColor Green
