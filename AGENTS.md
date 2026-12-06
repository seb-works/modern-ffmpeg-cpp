# AGENTS.md — AI Coding Agent Guidelines (`modern-ffmpeg-cpp`)

This repository is designed to be **AI-agent friendly** and strictly enforces **Clean Architecture (Ports & Adapters)** in Modern C++20.

## Mandatory Architecture Rules
1. **Strict Layer Boundaries**:
   - `src/domain/` (`mff::domain`): Pure C++20 STL only. **NEVER** include `<libav*>`, `<SDL3/*>`, or OS/UI headers.
   - `src/application/` (`mff::application`): Depends ONLY on `mff::domain`. **NEVER** include external library headers.
   - `src/adapters/ffmpeg/` (`mff::adapter_ffmpeg`): Isolates all FFmpeg (`libav*`) calls and RAII wrappers.
   - `src/adapters/sdl3/` (`mff::adapter_sdl3`): Isolates all SDL3 (`SDL_Texture`, `SDL_AudioStream`, `SDL_GPU`, OSD) calls.
   - `examples/`: Thin composition roots (50–150 lines) that wire adapters into use cases.
2. **Zero Deprecated FFmpeg APIs**:
   - Never use `av_register_all`, `avcodec_decode_video2`, `AVPicture`, `frame->key_frame`, `channels`/`channel_layout` bitmask, or C99 `av_err2str`.
   - Always use `avcodec_send_packet`/`avcodec_receive_frame`, `AVChannelLayout`, `AV_FRAME_FLAG_KEY`, `swr_alloc_set_opts2`, and `mff::adapters::ffmpeg::error_string()`.
3. **Official Prebuilt Dynamic Libraries Only (DLL / `.so` / `.dylib`)**:
   - Never add `FetchContent` for FFmpeg or SDL3. Never commit `.dll`, `.lib`, `.so`, or media binaries.
   - Dependencies resolve in order: CMake/Env (`FFMPEG_DIR`, `SDL3_DIR`) → `./third_party/<lib>` → system `pkg-config`/`find_package`.
4. **CLI Machine-Readability**:
   - Part 1 and Part 3 CLI tools should support `--json` structured output alongside human-readable text so AI agents and MCP bridges can consume them reliably.
5. **Quality Bar**:
   - Build cleanly with MSVC `/W4` and GCC/Clang `-Wall -Wextra -Wpedantic` with **zero warnings**.
   - Every new example must include a bilingual (EN/KR) `README.md` with build/run instructions and a CI smoke test in `.github/workflows/ci.yml`.
   - Always pass `node scripts/check-docs.mjs` (enforced automatically by `.git/hooks/pre-push` and CI) before pushing.
