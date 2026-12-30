add_library(mff_adapter_ffmpeg STATIC
    src/ffmpeg_logging.cpp
    src/ffmpeg_media_probe.cpp
    src/ffmpeg_video_decoder.cpp
    src/ffmpeg_avio_decoder.cpp
    src/ffmpeg_audio_decoder.cpp
    src/ffmpeg_audio_filter.cpp
    src/ffmpeg_png_sink.cpp
    src/ffmpeg_playback_source.cpp
    src/ffmpeg_hw_capabilities.cpp
    src/software_scaler.cpp
    src/video_filter_graph.cpp
    src/ffmpeg_quality_analyzer.cpp
    src/ffmpeg_video_encoder.cpp
    src/ffmpeg_timeline_inspector.cpp
    src/ffmpeg_benchmark.cpp
)
add_library(mff::adapter_ffmpeg ALIAS mff_adapter_ffmpeg)

target_include_directories(mff_adapter_ffmpeg PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_link_libraries(mff_adapter_ffmpeg
    PUBLIC
        mff::domain
        ffmpeg::all
    PRIVATE
        project_warnings
)
