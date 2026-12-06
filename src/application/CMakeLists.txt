add_library(mff_application INTERFACE)
add_library(mff::application ALIAS mff_application)

target_include_directories(mff_application INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
# Strictly depends ONLY on mff::domain (zero FFmpeg / SDL3 headers allowed)
target_link_libraries(mff_application INTERFACE mff::domain)
