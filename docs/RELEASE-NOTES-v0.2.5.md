# Release Notes — `modern-ffmpeg-cpp v0.2.5`

> **Release Date**: 2026-12-24 · **Branch**: `release/v0.2.5` · **Tag**: `v0.2.5`

## Highlights

1. **Step-by-Step Beginner Learning Path ([`docs/TUTORIAL-PATH.md`](./TUTORIAL-PATH.md))**
   - Bilingual EN/KR 3-track learning path (Core Decoding → Production Extensions & MCP → Native SDL3 Player) built around the **3-File Reading Rule** so Clean Architecture beginners never get lost opening `examples/*/main.cpp`.
2. **All 10 Example READMEs Standardized (`Part A — English` / `Part B — 한국어`)**
   - Standardized `01_media_info`, `02a_video_decode_png`, `02b_hw_decode`, `02c_custom_avio`, `03_audio_to_wav`, `04_sdl3_video_render`, `05_sdl3_audio_output`, `06_sdl3_av_sync`, `07_sdl3_seek_resync`, and `mcp_server` with symmetric English & Korean explanations, direct `src/adapters/` FFmpeg implementation links, common pitfalls, and `Prev`/`Next` navigation.
3. **Automated Code-Doc Sync Gates in [`scripts/check-docs.mjs`](../scripts/check-docs.mjs)**
   - Enforces recursive `docs/` checks, `CMakeLists.txt` ↔ Linux `apt` package sync (`libavfilter-dev` included), example README EN/KR parity + `src/adapters/` direct links, `llms.txt` version sync, and `site/index.html` asset checks in CI.

---

## Choosing This Version

- **Portable Win64 binary (no compiler)**: download `modern-ffmpeg-cpp-v0.2.5-win64.zip` from this release.
- **Version branch (hotfixes only)**:
  ```bash
  git clone -b release/v0.2.5 https://github.com/seb-works/modern-ffmpeg-cpp.git
  ```
- **Exact immutable tag**:
  ```bash
  git clone --branch v0.2.5 --depth 1 https://github.com/seb-works/modern-ffmpeg-cpp.git
  ```

---

## Bundled Third-Party Notices & Corresponding Source

- **`modern-ffmpeg-cpp` source code**: MIT License (`LICENSE` / `LICENSE-MIT.txt`, Copyright (c) 2026 `seb-works`).
- **FFmpeg shared DLLs** (`avcodec-62.dll`, `avdevice-62.dll`, `avfilter-11.dll`, `avformat-62.dll`, `avutil-60.dll`, `swresample-6.dll`, `swscale-9.dll`):
  - License: **GNU LGPL v3.0** (`licenses/LGPL-3.0.txt` + `licenses/GPL-3.0.txt`, built with `--enable-version3`, no `--enable-gpl`, no `--enable-nonfree`).
  - Pinned package: `ffmpeg-n8.1.3-1018-g945159fc5b-win64-lgpl-shared-8.1.zip` (`BtbN/FFmpeg-Builds` tag `autobuild-2026-11-30-12-45`)
  - Archive SHA-256: `ee25bbe9f737686b2184ff119cada3f3db3371e73d9a5839c63feaee84537d4e`
  - **Corresponding Source (FFmpeg `release/8.1`)**: `https://github.com/FFmpeg/FFmpeg/tree/945159fc5ba05803b630b64bfe62ace6d50b85ad`
  - **Build Scripts & Recipes (`BtbN/FFmpeg-Builds`)**: `https://github.com/BtbN/FFmpeg-Builds/tree/c749f2e6531ef8ff4b83c5babe7af739d5243aa6`
  - Dynamically linked and user-replaceable per LGPL-3.0 §4(d)(1).
- **SDL3** (`SDL3.dll`):
  - License: **zlib License** (`licenses/SDL3-ZLIB.txt`)
  - Pinned package: `SDL3-devel-3.4.22-VC.zip` (`libsdl-org/SDL` tag `release-3.4.22`)
  - Archive SHA-256: `8e2abf2c6a0d91593b1cc9af6da5368f916da7fc8defae1bb1921247ba30954b`
  - Source: `https://github.com/libsdl-org/SDL/tree/release-3.4.22`
- **Full details & transitive static library appendix**: see [`THIRD_PARTY_NOTICES.md`](../THIRD_PARTY_NOTICES.md).
