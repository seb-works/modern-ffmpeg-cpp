add_executable(10c_encode_mux
    main.cpp
)

target_link_libraries(10c_encode_mux
    PRIVATE
        mff::adapter_ffmpeg
        project_warnings
)

mff_copy_runtime_dlls(10c_encode_mux)
