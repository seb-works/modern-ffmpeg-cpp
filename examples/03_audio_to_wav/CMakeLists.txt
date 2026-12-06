add_executable(03_audio_to_wav main.cpp)
target_link_libraries(03_audio_to_wav PRIVATE
    mff::application
    mff::adapter_ffmpeg
    mff::adapter_file
    project_warnings
)
mff_copy_runtime_dlls(03_audio_to_wav)
