# Release Notes — `modern-ffmpeg-cpp v0.2.6`

> **Release Date**: 2026-12-24 · **Branch**: `release/v0.2.6` · **Tag**: `v0.2.6`

## Highlights

1. **Task & FFmpeg API Reverse Index ([`docs/COOKBOOK-INDEX.md`](./COOKBOOK-INDEX.md))**
   - Bilingual (`Part A — English` / `Part B — 한국어`) reverse index mapping 12 real-world developer tasks ("I want to...") and core FFmpeg 7/8+ / SDL3 APIs directly to runnable examples and CI-verified `src/adapters/` implementation files.
2. **Interactive Cookbook & Guide Search Hub on GitHub Pages ([`site/index.html`](../site/index.html))**
   - Upgraded the live GitHub Pages site (`seb-works.github.io/modern-ffmpeg-cpp`) with a zero-dependency client-side search bar and topic tag filters (`Beginner`, `HWAccel`, `AVIO`, `Audio`, `SDL3`, `A/V Sync & Seek`, `MCP`, `RAII`), updated `v0.2.6`–`v3.0` roadmap, and Official MCP Registry / Glama links.
3. **Discoverability & Automated Quality Gate Completion**
   - Expanded GitHub repository topics (`hwaccel`, `d3d11va`, `vaapi`, `cuda`, `videotoolbox`, `av-sync`, `video-player`, `libavformat`, `cpp-tutorial`) for easier search discovery.
   - Added `docs/COOKBOOK-INDEX.md` and `site/index.html` freshness assertions to [`scripts/check-docs.mjs`](../scripts/check-docs.mjs), completing the `v0.2.3`–`v0.2.6` beginner documentation sprint ahead of `v0.3.x`.

---

## Choosing This Version

- **Portable Win64 binary (no compiler)**: download `modern-ffmpeg-cpp-v0.2.6-win64.zip` from this release.
- **Version branch (hotfixes only)**:
  ```bash
  git clone -b release/v0.2.6 https://github.com/seb-works/modern-ffmpeg-cpp.git
  ```
- **Exact immutable tag**:
  ```bash
  git clone --branch v0.2.6 --depth 1 https://github.com/seb-works/modern-ffmpeg-cpp.git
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
