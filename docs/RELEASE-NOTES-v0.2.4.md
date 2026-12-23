# Release Notes — `modern-ffmpeg-cpp v0.2.4`

> **Release Date**: 2026-12-24 · **Branch**: `release/v0.2.4` · **Tag**: `v0.2.4`

## Highlights

1. **Hardware Decode & Failure Diagnostics Guide ([`docs/HW-DECODE-GUIDE.md`](./HW-DECODE-GUIDE.md))**
   - Bilingual (`Part A — English` / `Part B — 한국어`) guide documenting the 5-step FFmpeg 7/8+ hardware decode sequence, per-backend matrix (`D3D11VA`, `CUDA`, `VAAPI`, `VideoToolbox`, `SW`), transparent validation-status disclosure, `--verbose`/`--hw-device`/`hw_attempts` diagnostic reading, and common failure fixes.
2. **Complete-Beginner FFmpeg 7/8+ Concepts Guide ([`docs/FFMPEG-CONCEPTS.md`](./FFMPEG-CONCEPTS.md))**
   - Bilingual mental model replacing Doxygen guesswork: ASCII media pipeline diagram, roles of all 6 `libav*` libraries, 6 core beginner concepts (Container vs. Codec, `AVPacket` vs. `AVFrame`, `PTS`/`DTS`/`time_base`, Keyframes/GOP/`AVSEEK_FLAG_BACKWARD`, `EAGAIN`/Flush loop, YUV vs. RGB & BT.601/709), and a legacy FFmpeg 3/4 → 7/8+ API cheat sheet.
3. **Symptom-First FAQ & Troubleshooting ([`docs/FAQ-TROUBLESHOOTING.md`](./FAQ-TROUBLESHOOTING.md))**
   - Bilingual troubleshooting reference covering Linux `libavfilter-dev` & optional SDL3 builds, Windows DLL copying, HW fallback & 4K PCIe readback, headless SDL3 dummy drivers, MCP `--allow-dir` sandboxing, and MIT/LGPL commercial redistribution rules.

---

## Choosing This Version

- **Portable Win64 binary (no compiler)**: download `modern-ffmpeg-cpp-v0.2.4-win64.zip` from this release.
- **Version branch (hotfixes only)**:
  ```bash
  git clone -b release/v0.2.4 https://github.com/seb-works/modern-ffmpeg-cpp.git
  ```
- **Exact immutable tag**:
  ```bash
  git clone --branch v0.2.4 --depth 1 https://github.com/seb-works/modern-ffmpeg-cpp.git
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
