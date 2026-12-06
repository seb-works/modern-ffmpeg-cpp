@echo off
setlocal enabledelayedexpansion

REM One-command Windows MSVC + Ninja + Official Prebuilt DLLs build helper
REM Usage:
REM   .\build.bat                    (build all examples)
REM   .\build.bat 01_media_info      (build a specific target)

set "TARGET=%~1"
if "%TARGET%"=="--clean" (
    if exist "build" rmdir /s /q build
    set "TARGET=%~2"
)

REM Force English MSVC diagnostics so Ninja accurately tracks /showIncludes header deps on non-English Windows
set "VSLANG=1033"

REM 1. Locate Visual Studio (BuildTools / Community / Professional / Enterprise)
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo [ERROR] vswhere.exe not found. Please install Visual Studio 2022 Build Tools ^(C++ workload^).
    exit /b 1
)

for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
    set "VS_PATH=%%i"
)

if "%VS_PATH%"=="" (
    echo [ERROR] MSVC C++ Build Tools not found.
    exit /b 1
)

call "%VS_PATH%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 (
    echo [ERROR] Failed to initialize MSVC x64 environment.
    exit /b 1
)

REM 2. Resolve FFMPEG_DIR (Env -> .\third_party\ffmpeg -> D:\tools\ffmpeg)
if "%FFMPEG_DIR%"=="" (
    if exist "third_party\ffmpeg\include\libavformat\avformat.h" (
        set "FFMPEG_DIR=%CD%\third_party\ffmpeg"
    ) else if exist "D:\tools\ffmpeg\include\libavformat\avformat.h" (
        set "FFMPEG_DIR=D:\tools\ffmpeg"
    ) else (
        echo [ERROR] FFmpeg LGPL shared dev package not found.
        echo         Run: powershell -ExecutionPolicy Bypass -File scripts\setup-deps.ps1
        exit /b 1
    )
)

REM 3. Resolve optional SDL3_DIR (Env -> .\third_party\sdl3 -> D:\tools\sdl3)
set "SDL3_CMAKE_ARG="
if "%SDL3_DIR%"=="" (
    if exist "third_party\sdl3\include\SDL3\SDL.h" (
        set "SDL3_DIR=%CD%\third_party\sdl3"
    ) else if exist "D:\tools\sdl3\include\SDL3\SDL.h" (
        set "SDL3_DIR=D:\tools\sdl3"
    )
)
if not "%SDL3_DIR%"=="" (
    set "SDL3_CMAKE_ARG=-DSDL3_DIR=%SDL3_DIR:\=/%"
)

REM 4. Configure & Build
if not exist "build\build.ninja" (
    cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DFFMPEG_DIR="%FFMPEG_DIR:\=/%" %SDL3_CMAKE_ARG%
    if errorlevel 1 exit /b 1
)

if "%TARGET%"=="" (
    cmake --build build
) else (
    cmake --build build --target %TARGET%
)
if errorlevel 1 exit /b 1

echo.
echo [OK] Build succeeded!
if "%TARGET%"=="" (
    echo      Executables are under: build\examples\^<example_name^>\^<example_name^>.exe
) else (
    echo      Executable: build\examples\%TARGET%\%TARGET%.exe
)
endlocal
