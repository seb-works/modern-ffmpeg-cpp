add_executable(06_sdl3_av_sync main.cpp)
target_link_libraries(06_sdl3_av_sync PRIVATE
    mff::application
    mff::adapter_ffmpeg
    mff::adapter_sdl3
    project_warnings
)
mff_copy_runtime_dlls(06_sdl3_av_sync)
mff_copy_sdl3_dll(06_sdl3_av_sync)
