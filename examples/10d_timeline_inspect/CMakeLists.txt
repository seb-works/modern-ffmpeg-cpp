add_executable(10d_timeline_inspect
    main.cpp
)

target_link_libraries(10d_timeline_inspect
    PRIVATE
        mff::adapter_ffmpeg
        project_warnings
)

mff_copy_runtime_dlls(10d_timeline_inspect)
