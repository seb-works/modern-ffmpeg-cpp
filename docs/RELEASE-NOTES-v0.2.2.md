# Release Notes — `modern-ffmpeg-cpp v0.2.2` (Draft)

> **Status**: Release Candidate (prepared in working tree; pending approval before branching `release/v0.2.2`, tagging `v0.2.2`, and publishing).

## Highlights

1. **Parser & C-Boundary Safety Hardening**
   - `MiniJsonParser`: enforced maximum nesting depth (`64`), strict RFC 8259 number validation, and full UTF-16 surrogate pair decoding (rejecting lone surrogates).
   - `FfmpegAvioVideoDecoder`: wrapped `avio_read_callback` and `avio_seek_callback` in `noexcept` + `try/catch` so `IByteStream` exceptions never cross FFmpeg C frames (converted cleanly to `AVERROR(EIO)`).
2. **`mff-mcp-server` Sandbox (`--allow-dir`) & Network Open Timeout Guard**
   - Added repeatable `--allow-dir <PATH>` option to restrict `uri`, `output_dir`, and `output_path` to approved directories (blocking `../` traversal, sibling-prefix tricks, and network URI schemes in sandbox mode). Default behavior remains backward-compatible when omitted; `--allow-dir` is now recommended in `README` and `mcp_config.example.json`.
   - Added `--version` and `--help` flags to `mff-mcp-server`.
   - Added a 15-second `AVIOInterruptCB` deadline + `rw_timeout`/`timeout` options in `open_input()` for network URLs (`http://`, `https://`, `rtsp://`, etc.) to prevent indefinite hangs during open/probe.
3. **Playback Engine Seek & Decode Error Polish**
   - Reset `SwrContext` (`swr_close` + `swr_init`) during `FfmpegPlaybackSource::seek()` to eliminate stale resampler FIFO samples across seeks.
   - Propagated actual `avcodec_send_packet()` decode errors instead of silently ignoring them (with proper drain-and-retry on `AVERROR(EAGAIN)`).
4. **Build Hygiene & Expanded Third-Party Notice Appendix**
   - Removed hardcoded personal fallback paths from `build.bat`.
   - Added **Appendix A** to [`THIRD_PARTY_NOTICES.md`](../THIRD_PARTY_NOTICES.md) listing directly enabled static libraries inside the pinned `BtbN/FFmpeg-Builds` DLLs with their license families and explicitly marking unverified indirect sub-dependencies.

---

## Choosing This Version

- **Portable Win64 binary (no compiler)**: download `modern-ffmpeg-cpp-v0.2.2-win64.zip` from this release.
- **Version branch (hotfixes only)**:
  ```bash
  git clone -b release/v0.2.2 https://github.com/seb-works/modern-ffmpeg-cpp.git
  ```
- **Exact immutable tag**:
  ```bash
  git clone --branch v0.2.2 --depth 1 https://github.com/seb-works/modern-ffmpeg-cpp.git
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
