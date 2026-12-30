cmake_minimum_required(VERSION 3.20)
project(modern_ffmpeg_cpp VERSION 0.4.3 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ==============================================================================
# External Open-Source Dependencies (Official Prebuilt Dynamic Libraries Only)
# Resolution order per library:
#   1) CMake cache variable (-DFFMPEG_DIR=..., -DSDL3_DIR=...)
#   2) Environment variable ($ENV{FFMPEG_DIR}, $ENV{SDL3_DIR})
#   3) Project-local gitignored folder (${CMAKE_SOURCE_DIR}/third_party/<lib>)
#   4) System package manager (pkg-config / find_package on Linux/macOS)
# ==============================================================================

# --- 1. FFmpeg (Required, LGPL Shared) ---
set(FFMPEG_DIR "" CACHE PATH "Path to official FFmpeg shared dev root (include/, lib/, bin/)")
if(NOT FFMPEG_DIR AND DEFINED ENV{FFMPEG_DIR} AND NOT "$ENV{FFMPEG_DIR}" STREQUAL "")
    set(FFMPEG_DIR "$ENV{FFMPEG_DIR}")
elseif(NOT FFMPEG_DIR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ffmpeg/include/libavformat/avformat.h")
    set(FFMPEG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ffmpeg")
endif()

add_library(ffmpeg::all INTERFACE IMPORTED)

if(FFMPEG_DIR)
    message(STATUS "Using FFmpeg shared library from: ${FFMPEG_DIR}")
    set(FFMPEG_INCLUDE_DIR "${FFMPEG_DIR}/include")
    set(FFMPEG_LIB_DIR "${FFMPEG_DIR}/lib")

    set(_ffmpeg_components avformat avcodec avutil swscale swresample avfilter)
    set(_ffmpeg_libs "")
    foreach(_comp IN LISTS _ffmpeg_components)
        find_library(FFMPEG_${_comp}_LIB
            NAMES ${_comp}
            PATHS "${FFMPEG_LIB_DIR}"
            NO_DEFAULT_PATH
            REQUIRED
        )
        list(APPEND _ffmpeg_libs "${FFMPEG_${_comp}_LIB}")
    endforeach()

    target_include_directories(ffmpeg::all INTERFACE "${FFMPEG_INCLUDE_DIR}")
    target_link_libraries(ffmpeg::all INTERFACE ${_ffmpeg_libs})
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET
        libavformat
        libavcodec
        libavutil
        libswscale
        libswresample
        libavfilter
    )
    target_link_libraries(ffmpeg::all INTERFACE PkgConfig::FFMPEG)
endif()

# --- 2. SDL3 (Optional until Part 2/3, Official VC Devel Shared DLL) ---
set(SDL3_DIR "" CACHE PATH "Path to official SDL3 VC devel root (include/, lib/x64/)")
if(NOT SDL3_DIR AND DEFINED ENV{SDL3_DIR} AND NOT "$ENV{SDL3_DIR}" STREQUAL "")
    set(SDL3_DIR "$ENV{SDL3_DIR}")
elseif(NOT SDL3_DIR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/sdl3/include/SDL3/SDL.h")
    set(SDL3_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/sdl3")
endif()

set(MFF_HAS_SDL3 FALSE)
set(MFF_SDL3_DLL "")
if(SDL3_DIR AND EXISTS "${SDL3_DIR}/include/SDL3/SDL.h")
    find_library(MFF_SDL3_LIB
        NAMES SDL3
        PATHS "${SDL3_DIR}/lib/x64" "${SDL3_DIR}/lib"
        NO_DEFAULT_PATH
    )
    if(MFF_SDL3_LIB)
        get_filename_component(MFF_SDL3_LIB_DIR "${MFF_SDL3_LIB}" DIRECTORY)
        add_library(sdl3::shared INTERFACE IMPORTED)
        target_include_directories(sdl3::shared INTERFACE "${SDL3_DIR}/include")
        target_link_libraries(sdl3::shared INTERFACE "${MFF_SDL3_LIB}")
        if(UNIX AND NOT APPLE)
            target_link_options(sdl3::shared INTERFACE "-Wl,-rpath,${MFF_SDL3_LIB_DIR}")
        endif()
        if(EXISTS "${SDL3_DIR}/lib/x64/SDL3.dll")
            set(MFF_SDL3_DLL "${SDL3_DIR}/lib/x64/SDL3.dll")
        elseif(EXISTS "${SDL3_DIR}/bin/SDL3.dll")
            set(MFF_SDL3_DLL "${SDL3_DIR}/bin/SDL3.dll")
        endif()
        set(MFF_HAS_SDL3 TRUE)
        message(STATUS "Using SDL3 shared library from: ${SDL3_DIR}")
    endif()
else()
    find_package(SDL3 QUIET CONFIG)
    if(SDL3_FOUND)
        add_library(sdl3::shared INTERFACE IMPORTED)
        target_link_libraries(sdl3::shared INTERFACE SDL3::SDL3)
        set(MFF_HAS_SDL3 TRUE)
        message(STATUS "Using system SDL3 shared library via find_package(SDL3)")
    endif()
endif()

# Compiler warnings
add_library(project_warnings INTERFACE)
if(MSVC)
    target_compile_options(project_warnings INTERFACE /W4 /utf-8)
else()
    target_compile_options(project_warnings INTERFACE -Wall -Wextra -Wpedantic)
endif()

# Helper: copy FFmpeg (+ optional SDL3) runtime DLLs next to executables on Windows
function(mff_copy_runtime_dlls target_name)
    if(WIN32 AND FFMPEG_DIR AND EXISTS "${FFMPEG_DIR}/bin")
        file(GLOB _ffmpeg_dlls "${FFMPEG_DIR}/bin/*.dll")
        if(_ffmpeg_dlls)
            add_custom_command(TARGET ${target_name} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    ${_ffmpeg_dlls}
                    "$<TARGET_FILE_DIR:${target_name}>"
                COMMENT "Copying FFmpeg runtime DLLs for ${target_name}"
            )
        endif()
    endif()
endfunction()

function(mff_copy_sdl3_dll target_name)
    if(WIN32 AND MFF_SDL3_DLL AND EXISTS "${MFF_SDL3_DLL}")
        add_custom_command(TARGET ${target_name} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${MFF_SDL3_DLL}"
                "$<TARGET_FILE_DIR:${target_name}>"
            COMMENT "Copying SDL3 runtime DLL for ${target_name}"
        )
    endif()
endfunction()

# Clean Architecture Layers (enforced inward dependencies)
add_subdirectory(src/domain)
add_subdirectory(src/application)
add_subdirectory(src/adapters/file)
add_subdirectory(src/adapters/ffmpeg)
add_subdirectory(src/adapters/mcp)
if(MFF_HAS_SDL3)
    add_subdirectory(src/adapters/sdl3)
endif()

# Release v0.1.x — Pure C++20 Core Examples + Native MCP Server
add_subdirectory(examples/01_media_info)
add_subdirectory(examples/02a_video_decode_png)
add_subdirectory(examples/02b_hw_decode)
add_subdirectory(examples/02c_custom_avio)
add_subdirectory(examples/03_audio_to_wav)
add_subdirectory(examples/mcp_server)

# Release v0.2.0 — Pure C++20 Native Playback (SDL3 + Real-time OSD + A/V Sync + Seek)
if(MFF_HAS_SDL3)
    add_subdirectory(examples/04_sdl3_video_render)
    add_subdirectory(examples/05_sdl3_audio_output)
    add_subdirectory(examples/06_sdl3_av_sync)
    add_subdirectory(examples/07_sdl3_seek_resync)
else()
    message(STATUS "SDL3 not detected — skipping v0.2.0 SDL3 player examples (04..07). Set SDL3_DIR or install SDL3 to enable.")
endif()

# Release v0.3.x — Software Scaling, Audio Filters & Video Filter Graphs
add_subdirectory(examples/08_sw_scale_colorspace)
add_subdirectory(examples/09_audio_filter_convert)
add_subdirectory(examples/10a_filtergraph_intro)
add_subdirectory(examples/10b_filtergraph_analysis)

# Release v0.4.x — Encoding/Muxing, Timeline Inspection & Benchmarks
add_subdirectory(examples/10c_encode_mux)
add_subdirectory(examples/10d_timeline_inspect)
add_subdirectory(examples/10e_decode_seek_bench)

# Automated Unit Tests (CTest)
enable_testing()
add_subdirectory(tests)
