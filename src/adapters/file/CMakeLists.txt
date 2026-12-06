add_library(mff_adapter_file STATIC
    src/memory_byte_stream.cpp
    src/wav_file_sink.cpp
)
add_library(mff::adapter_file ALIAS mff_adapter_file)

target_include_directories(mff_adapter_file PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
# Pure C++20 adapter: depends ONLY on mff::domain (zero FFmpeg / SDL3 headers)
target_link_libraries(mff_adapter_file
    PUBLIC
        mff::domain
    PRIVATE
        project_warnings
)
