add_library(mff_adapter_sdl3 STATIC
    src/sdl3_video_sink.cpp
    src/sdl3_audio_sink.cpp
)
add_library(mff::adapter_sdl3 ALIAS mff_adapter_sdl3)

target_include_directories(mff_adapter_sdl3 PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
# Strictly depends ONLY on mff::domain + sdl3::shared (ZERO FFmpeg headers)
target_link_libraries(mff_adapter_sdl3
    PUBLIC
        mff::domain
        sdl3::shared
    PRIVATE
        project_warnings
)
