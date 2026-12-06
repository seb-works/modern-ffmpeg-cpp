add_library(mff_adapter_mcp STATIC
    src/mcp_server.cpp
)
add_library(mff::adapter_mcp ALIAS mff_adapter_mcp)

target_include_directories(mff_adapter_mcp PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_link_libraries(mff_adapter_mcp
    PUBLIC
        mff::application
        mff::adapter_ffmpeg
        mff::adapter_file
    PRIVATE
        project_warnings
)
