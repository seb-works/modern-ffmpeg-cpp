# Example 02c: `02c_custom_avio`

Decode video directly from an **in-memory buffer (`IByteStream`)** via FFmpeg's custom **`AVIOContext` (`AVFMT_FLAG_CUSTOM_IO`)** without passing any filesystem path or URL to FFmpeg.

This is the exact pattern required for encrypted media containers, DRM/secure playback, custom HTTP caches, or archive-embedded videos.

---

## Build & Run (English)

```powershell
.\build.bat 02c_custom_avio
.\build\examples\02c_custom_avio\02c_custom_avio.exe "path\to\video.mp4"
.\build\examples\02c_custom_avio\02c_custom_avio.exe "path\to\video.mp4" --save-png .\out_avio_png --json
```

---

## 빌드 및 실행 방법 (한국어)

```powershell
.\build.bat 02c_custom_avio
.\build\examples\02c_custom_avio\02c_custom_avio.exe "C:\경로\영상.mp4"
.\build\examples\02c_custom_avio\02c_custom_avio.exe "C:\경로\영상.mp4" --save-png .\out_avio_png --json
```

### 핵심 포인트
- **완벽한 도메인 추상화**: `mff::domain::IByteStream`(`read`, `seek`, `size`)만 구현하면 메모리 버퍼, 복호화 스트림, 커스텀 네트워크 버퍼 모두 동일하게 디코딩됩니다.
- **안전한 `AVIOContext` 해제**: FFmpeg가 내부적으로 `avio->buffer`를 재할당할 수 있으므로, 반드시 `fmt_ctx`를 먼저 닫은 뒤 `av_freep(&avio->buffer)` → `avio_context_free(&avio)` 순서로 RAII 해제해야 누수가 없습니다.
