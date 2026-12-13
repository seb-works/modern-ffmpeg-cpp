# Example 06: `06_sdl3_av_sync`

Multithreaded **Audio Master Clock A/V synchronization** player (`PlaybackEngine` + `FfmpegPlaybackSource` + `Sdl3VideoSink` + `Sdl3AudioSink`) with bounded queues, late-frame dropping, and live A/V drift (`ms`) displayed in the `Tab`/`I` OSD overlay.

---

## Build & Run (English)

```powershell
# Windows
.\build.bat 06_sdl3_av_sync

# Play video + audio synchronized to the Audio Master Clock (Tab/I: OSD, Space: Pause, Esc/Q: Quit)
.\build\examples\06_sdl3_av_sync\06_sdl3_av_sync.exe "C:\path\to\video.mp4"
```

```bash
# Headless Linux smoke test (dummy video & audio drivers)
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/examples/06_sdl3_av_sync/06_sdl3_av_sync test_clip.mp4 --max-frames 20 --fast
```

---

## 빌드 및 실행 방법 (한국어)

```powershell
# Windows 빌드
.\build.bat 06_sdl3_av_sync

# 오디오 마스터 클럭 기반 영상/음성 동기화 재생 (Tab/I: OSD, Space: 일시정지, Esc/Q: 종료)
.\build\examples\06_sdl3_av_sync\06_sdl3_av_sync.exe "C:\path\to\video.mp4"
```

```bash
# 헤드리스 리눅스 스모크 테스트
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/examples/06_sdl3_av_sync/06_sdl3_av_sync test_clip.mp4 --max-frames 20 --fast
```

### 핵심 포인트
- **3-스레드 파이프라인**: Producer(FFmpeg 단일 소유권) → Bounded Video/Audio Queue → Audio Consumer(`SDL_AudioStream`) + Main Video Render 루프(OS 창 이벤트 호환).
- **오디오 마스터 클럭**: 오디오 소비자 스레드가 `buf.pts_sec - audio_output->queued_duration_sec()`로 `PlaybackClock`을 기준 갱신하고, 비디오 루프는 `frame.pts_sec - clock.now_sec()` 차이에 따라 대기(>5ms) 또는 지연 프레임 드롭(<-100ms)을 수행합니다.
- **실시간 Drift 모니터링**: OSD에서 `PTS`, `Clock`, `Drift (ms)`, `Dropped` 카운터를 실시간으로 확인할 수 있습니다.
