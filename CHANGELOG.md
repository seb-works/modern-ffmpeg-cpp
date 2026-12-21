# Changelog (`modern-ffmpeg-cpp`)

All notable changes to this project are documented in this file.

## Release Branch & Versioning Policy

`modern-ffmpeg-cpp` uses:
- **`main`**: active development branch.
- **`release/vX.Y.Z`**: per-version release branch frozen at release time (updated only for critical hotfixes).
- **`vX.Y.Z` tag + GitHub Release**: immutable snapshot and portable Win64 bundle with full license & third-party notices.

---

## [0.2.1] — Release Candidate (Pending Approval)

### Added
- **Formal Third-Party License & Notice System**:
  - Added [THIRD_PARTY_NOTICES.md](./THIRD_PARTY_NOTICES.md) separating project MIT source code from bundled FFmpeg (`LGPL-3.0-only`) and SDL3 (`Zlib`) shared DLLs, with exact upstream Corresponding Source commits, `BtbN/FFmpeg-Builds` script commit, embedded `--configure` proof, and system runtime boundaries.
  - Added verbatim upstream license texts under `licenses/`: [LGPL-3.0.txt](./licenses/LGPL-3.0.txt), [GPL-3.0.txt](./licenses/GPL-3.0.txt) (required by LGPL-3.0 §4(b)), and [SDL3-ZLIB.txt](./licenses/SDL3-ZLIB.txt).
  - Added [docs/RELEASE-NOTES-v0.2.1.md](./docs/RELEASE-NOTES-v0.2.1.md) release notes template with complete compliance notices.
- **Version Branching & Selection Guide**:
  - Documented `main` + `release/vX.Y.Z` + `vX.Y.Z` tag + GitHub Release workflow in [README.md](./README.md) and [README.ko.md](./README.ko.md).
  - Enabled GitHub Actions CI triggers on `release/v*` branches.
- **Automated Compliance & Version Consistency Gate**:
  - Extended [scripts/check-docs.mjs](./scripts/check-docs.mjs) to fail if `LICENSE`, `THIRD_PARTY_NOTICES.md`, `licenses/{LGPL-3.0,GPL-3.0,SDL3-ZLIB}.txt`, or `CHANGELOG.md` are missing/invalid, if `release.yml` omits required notices or uses floating `latest` URLs, or if `CMakeLists.txt` and `version.hpp` disagree.
  - Extended [.github/workflows/release.yml](./.github/workflows/release.yml) to assert `--enable-gpl` / `--enable-nonfree` absence at bundle time and fail if any required notice or license file is missing from the release stage.

### Changed
- **Pinned Upstream Dependencies + SHA-256 Verification**:
  - Replaced floating `latest` URLs in [scripts/setup-deps.ps1](./scripts/setup-deps.ps1), [.github/workflows/ci.yml](./.github/workflows/ci.yml), and [.github/workflows/release.yml](./.github/workflows/release.yml) with pinned official artifacts and mandatory SHA-256 checks:
    - FFmpeg LGPL-3.0 Shared: `BtbN/FFmpeg-Builds` `autobuild-2026-11-30-12-45` (`ffmpeg-n8.1.3-1018-g945159fc5b-win64-lgpl-shared-8.1.zip`, 2-year retained monthly build).
    - SDL3 VC Devel & Source: `libsdl-org/SDL` `release-3.4.22`.
- **Single-Source Version String (`0.2.1`)**:
  - Added [src/domain/include/mff/domain/version.hpp](./src/domain/include/mff/domain/version.hpp) (`mff::domain::kVersion = "0.2.1"`).
  - Updated `mff-mcp-server` `initialize` response (`serverInfo.version`, previously hardcoded `0.1.1`) and `Sdl3VideoSink` OSD banner to read `mff::domain::kVersion`.

---

## [0.2.0] — 2026-12-21
- Added SDL3 native player examples (`04_sdl3_video_render`, `05_sdl3_audio_output`, `06_sdl3_av_sync`, `07_sdl3_seek_resync`), `mff::adapter_sdl3`, `PlaybackEngine`, `FfmpegPlaybackSource`, real-time `Tab`/`I` OSD overlay, dynamic BT.709/BT.2020/BT.601 YUV texture colorspace, zero-drop seek & paused seek preview, and 15-second demo GIF in README & GitHub Pages.

## [0.1.1] — 2026-12-13
- Added flexible seek/resize extraction options (`timestamps_sec`, `start_sec`/`end_sec`, `interval_sec`, `even_spread`, `max_width`), input validation, CMake `CTest` (`mff_unit_tests`), 12-case QA script, automated Win64 Release zip, and GitHub Pages showcase.

## [0.1.0] — 2026-12-06
- Initial Clean Architecture C++20 FFmpeg core (`01_media_info`, `02a_video_decode_png`, `02b_hw_decode`, `02c_custom_avio`, `03_audio_to_wav`) and single-binary native C++20 MCP server (`mff-mcp-server`).
