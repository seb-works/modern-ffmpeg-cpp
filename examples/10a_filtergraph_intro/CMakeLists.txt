add_executable(10a_filtergraph_intro
    main.cpp
)

target_link_libraries(10a_filtergraph_intro
    PRIVATE
        mff::adapter_ffmpeg
        project_warnings
)

mff_copy_runtime_dlls(10a_filtergraph_intro)
