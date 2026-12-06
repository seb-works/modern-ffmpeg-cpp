add_executable(02b_hw_decode main.cpp)
target_link_libraries(02b_hw_decode PRIVATE
    mff::application
    mff::adapter_ffmpeg
    project_warnings
)
mff_copy_runtime_dlls(02b_hw_decode)
