add_executable(mff_unit_tests unit_tests.cpp)
target_link_libraries(mff_unit_tests PRIVATE
    mff::domain
    mff::application
    mff::adapter_ffmpeg
    mff::adapter_file
    mff::adapter_mcp
    project_warnings
)
mff_copy_runtime_dlls(mff_unit_tests)

add_test(NAME mff_unit_tests COMMAND mff_unit_tests)
