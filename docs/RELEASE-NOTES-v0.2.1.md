# Release Notes — `modern-ffmpeg-cpp v0.2.1` (Draft)

> **Status**: Release Candidate (prepared in working tree; pending approval before branching `release/v0.2.1`, tagging `v0.2.1`, and publishing).

## Highlights

1. **Formal License & Third-Party Notice Compliance (`MIT` + `LGPL-3.0` + `Zlib`)**
   - Added [`THIRD_PARTY_NOTICES.md`](../THIRD_PARTY_NOTICES.md) and verbatim upstream license texts in [`licenses/`](../licenses/) (`LGPL-3.0.txt`, `GPL-3.0.txt`, `SDL3-ZLIB.txt`).
   - Verified directly against the bundled `avutil-60.dll` configure flags: built with `--enable-version3` (**LGPL-3.0**), **without** `--enable-gpl` and **without** `--enable-nonfree`.
   - Every portable Win64 release bundle now includes `LICENSE-MIT.txt`, `THIRD_PARTY_NOTICES.md`, `licenses/{LGPL-3.0,GPL-3.0,SDL3-ZLIB}.txt`, and updated `QUICKSTART.txt`, enforced by automated checks in CI and `release.yml`.
2. **Pinned Official Dependencies with Mandatory SHA-256 Verification**
   - Eliminated floating `latest` URLs across `scripts/setup-deps.ps1`, `.github/workflows/ci.yml`, and `.github/workflows/release.yml`.
   - Pinned FFmpeg to the 2-year retained monthly `BtbN/FFmpeg-Builds` release `autobuild-2026-11-30-12-45` and SDL3 to official `libsdl-org/SDL` `release-3.4.22`, with SHA-256 verification on every download.
3. **Version Consistency & Release Branch Policy**
   - Unified runtime version reporting (`0.2.1`) via `mff::domain::kVersion`, fixing the stale `"0.1.1"` string in `mff-mcp-server` (`initialize` -> `serverInfo.version`) and syncing the SDL3 OSD header.
   - Introduced per-version release branches (`release/v0.2.1`) alongside `main` and immutable `v0.2.1` tags, documented in `README.md` and `README.ko.md`.

---

## Choosing This Version

- **Portable Win64 binary (no compiler)**: download `modern-ffmpeg-cpp-v0.2.1-win64.zip` from this release.
- **Version branch (hotfixes only)**:
  ```bash
  git clone -b release/v0.2.1 https://github.com/seb-works/modern-ffmpeg-cpp.git
  ```
- **Exact immutable tag**:
  ```bash
  git clone --branch v0.2.1 --depth 1 https://github.com/seb-works/modern-ffmpeg-cpp.git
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
- **System Runtimes**: Windows MSVC C/C++ Runtime (`vcruntime140.dll`, `msvcp140.dll`, UCRT) is dynamically linked and not bundled.
- **Full details**: see [`THIRD_PARTY_NOTICES.md`](../THIRD_PARTY_NOTICES.md).
