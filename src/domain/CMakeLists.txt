add_library(mff_domain INTERFACE)
add_library(mff::domain ALIAS mff_domain)

target_include_directories(mff_domain INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_compile_features(mff_domain INTERFACE cxx_std_20)
