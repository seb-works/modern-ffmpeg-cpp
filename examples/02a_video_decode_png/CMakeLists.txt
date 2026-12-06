add_executable(02a_video_decode_png main.cpp)
target_link_libraries(02a_video_decode_png PRIVATE
    mff::application
    mff::adapter_ffmpeg
    project_warnings
)
mff_copy_runtime_dlls(02a_video_decode_png)
