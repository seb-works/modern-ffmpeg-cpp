add_executable(07_sdl3_seek_resync main.cpp)
target_link_libraries(07_sdl3_seek_resync PRIVATE
    mff::application
    mff::adapter_ffmpeg
    mff::adapter_sdl3
    project_warnings
)
mff_copy_runtime_dlls(07_sdl3_seek_resync)
mff_copy_sdl3_dll(07_sdl3_seek_resync)
