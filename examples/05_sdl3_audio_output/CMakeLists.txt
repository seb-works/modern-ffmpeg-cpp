add_executable(05_sdl3_audio_output main.cpp)
target_link_libraries(05_sdl3_audio_output PRIVATE
    mff::application
    mff::adapter_ffmpeg
    mff::adapter_sdl3
    project_warnings
)
mff_copy_runtime_dlls(05_sdl3_audio_output)
mff_copy_sdl3_dll(05_sdl3_audio_output)
