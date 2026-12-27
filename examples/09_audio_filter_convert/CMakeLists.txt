add_executable(09_audio_filter_convert main.cpp)
target_link_libraries(09_audio_filter_convert PRIVATE
    mff::domain
    mff::adapter_ffmpeg
    mff::adapter_file
    project_warnings
)
mff_copy_runtime_dlls(09_audio_filter_convert)
