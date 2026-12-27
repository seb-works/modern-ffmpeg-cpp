add_executable(10b_filtergraph_analysis
    main.cpp
)

target_link_libraries(10b_filtergraph_analysis
    PRIVATE
        mff::adapter_ffmpeg
        project_warnings
)

mff_copy_runtime_dlls(10b_filtergraph_analysis)
