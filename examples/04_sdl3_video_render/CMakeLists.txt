add_executable(04_sdl3_video_render main.cpp)
target_link_libraries(04_sdl3_video_render PRIVATE
    mff::application
    mff::adapter_ffmpeg
    mff::adapter_sdl3
    project_warnings
)
mff_copy_runtime_dlls(04_sdl3_video_render)
mff_copy_sdl3_dll(04_sdl3_video_render)
