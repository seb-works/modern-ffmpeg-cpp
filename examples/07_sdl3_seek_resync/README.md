# Example 07: `07_sdl3_seek_resync`

Full interactive native C++20 media player combining **YUV420P GPU rendering**, **real-time Telemetry OSD (`Tab`/`I`)**, **Audio Master Clock A/V sync**, **Pause/Resume (`Space`)**, and **clean Seek & Resync (`Left`/`Right` ±5s)** with generation-serial queue flushing (`av_seek_frame` + `avcodec_flush_buffers` + `SDL_ClearAudioStream` + clock reset).

---

## Build & Run (English)

```powershell
# Windows
.\build.bat 07_sdl3_seek_resync

# Interactive player (Left/Right: +/-5s seek, Space: Pause, Tab/I: OSD, Esc/Q: Quit)
.\build\examples\07_sdl3_seek_resync\07_sdl3_seek_resync.exe "C:\path\to\1080p_video.mp4"

# Start at 30s with 10s seek step
.\build\examples\07_sdl3_seek_resync\07_sdl3_seek_resync.exe "C:\path\to\1080p_video.mp4" --start 30 --seek-step 10
```

```bash
# Headless Linux smoke test with programmatic seek & resync verification
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/examples/07_sdl3_seek_resync/07_sdl3_seek_resync \
  test_clip.mp4 --auto-seek-after 5 --auto-seek-to 1.0 --max-frames 15 --fast
```

---

## 빌드 및 실행 방법 (한국어)

```powershell
# Windows 빌드
.\build.bat 07_sdl3_seek_resync

# 인터랙티브 플레이어 실행 (좌/우 화살표: ±5초 탐색, Space: 일시정지, Tab/I: OSD 토글, Esc/Q: 종료)
.\build\examples\07_sdl3_seek_resync\07_sdl3_seek_resync.exe "C:\path\to\1080p_video.mp4"

# 30초 지점부터 시작 + 탐색 단위 10초 지정
.\build\examples\07_sdl3_seek_resync\07_sdl3_seek_resync.exe "C:\path\to\1080p_video.mp4" --start 30 --seek-step 10
```

```bash
# 헤드리스 리눅스 자동 Seek & 재동기화 스모크 테스트
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/examples/07_sdl3_seek_resync/07_sdl3_seek_resync \
  test_clip.mp4 --auto-seek-after 5 --auto-seek-to 1.0 --max-frames 15 --fast
```

### Seek & 재동기화 5단계 시퀀스
1. `Left`/`Right` 입력 시 목표 PTS를 미디어 길이 `[0, duration]` 범위로 안전하게 클램프하고 비디오/오디오 큐 세대(`serial`)를 즉시 증가시켜 구버전 프레임 유입을 차단합니다.
2. Producer 스레드가 `av_seek_frame(..., AVSEEK_FLAG_BACKWARD)`로 가장 가까운 이전 키프레임으로 이동합니다.
3. 비디오·오디오 디코더에 `avcodec_flush_buffers()`를 호출해 이전 GOP의 참조 프레임/잔여 버퍼를 비웁니다.
4. 목표 PTS 직전까지 빠르게 디코딩(fast-forward)하여 정확한 프레임 위치에 맞춥니다.
5. `SDL_ClearAudioStream()`으로 잔여 오디오를 비우고 `PlaybackClock::reset(actual_pts)`로 오디오 마스터 클럭을 새 위치에 재동기화합니다.
