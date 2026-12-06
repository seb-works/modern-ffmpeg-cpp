add_executable(01_media_info main.cpp)
target_link_libraries(01_media_info PRIVATE
    mff::application
    mff::adapter_ffmpeg
    project_warnings
)
mff_copy_runtime_dlls(01_media_info)
