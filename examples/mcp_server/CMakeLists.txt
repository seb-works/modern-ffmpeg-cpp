add_executable(mff-mcp-server main.cpp)
target_link_libraries(mff-mcp-server PRIVATE
    mff::adapter_mcp
    project_warnings
)
mff_copy_runtime_dlls(mff-mcp-server)
