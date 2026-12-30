add_executable(10e_decode_seek_bench
    main.cpp
)

target_link_libraries(10e_decode_seek_bench
    PRIVATE
        mff::adapter_ffmpeg
        project_warnings
)

mff_copy_runtime_dlls(10e_decode_seek_bench)
