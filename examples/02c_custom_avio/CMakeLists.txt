add_executable(02c_custom_avio main.cpp)
target_link_libraries(02c_custom_avio PRIVATE
    mff::application
    mff::adapter_ffmpeg
    mff::adapter_file
    project_warnings
)
mff_copy_runtime_dlls(02c_custom_avio)
