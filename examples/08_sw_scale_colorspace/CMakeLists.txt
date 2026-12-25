add_executable(08_sw_scale_colorspace main.cpp)
target_link_libraries(08_sw_scale_colorspace PRIVATE
    mff::domain
    mff::adapter_ffmpeg
    project_warnings
)
mff_copy_runtime_dlls(08_sw_scale_colorspace)
