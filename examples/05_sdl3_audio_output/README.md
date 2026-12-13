# Example 05: `05_sdl3_audio_output`

Real-time PCM audio playback via **SDL3 `SDL_AudioStream`** (`Sdl3AudioSink`) backed by FFmpeg `SwrContext` (`swr_alloc_set_opts2` + modern `AVChannelLayout`) resampling to 48 kHz Stereo S16LE.

---

## Build & Run (English)

```powershell
# Windows
.\build.bat 05_sdl3_audio_output

# Play full audio stream through default speaker
.\build\examples\05_sdl3_audio_output\05_sdl3_audio_output.exe "C:\path\to\video.mp4"

# Play 10 seconds starting from 15.0s
.\build\examples\05_sdl3_audio_output\05_sdl3_audio_output.exe "C:\path\to\video.mp4" --start 15 --max-sec 10
```

```bash
# Headless Linux smoke test (dummy audio driver)
SDL_AUDIODRIVER=dummy ./build/examples/05_sdl3_audio_output/05_sdl3_audio_output test_clip.mp4 --max-sec 1.0 --fast
```

---

## 빌드 및 실행 방법 (한국어)

```powershell
# Windows 빌드
.\build.bat 05_sdl3_audio_output

# 기본 오디오 출력 장치로 실시간 재생
.\build\examples\05_sdl3_audio_output\05_sdl3_audio_output.exe "C:\path\to\video.mp4"

# 15초 지점부터 10초간 재생
.\build\examples\05_sdl3_audio_output\05_sdl3_audio_output.exe "C:\path\to\video.mp4" --start 15 --max-sec 10
```

```bash
# 헤드리스 리눅스 스모크 테스트
SDL_AUDIODRIVER=dummy ./build/examples/05_sdl3_audio_output/05_sdl3_audio_output test_clip.mp4 --max-sec 1.0 --fast
```

### 핵심 포인트
- **SDL3 `SDL_AudioStream` 푸시 모델**: 콜백 기반 구형 SDL2 방식 대신 `SDL_OpenAudioDeviceStream()` + `SDL_PutAudioStreamData()` + `SDL_GetAudioStreamQueued()`로 스레드 안전하고 깔끔하게 재생합니다.
- **오디오 마스터 클럭 기반**: `queued_duration_sec()`로 스피커 버퍼에 남은 지연 시간을 정확히 계산해 `06_sdl3_av_sync`의 오디오 마스터 클럭 기준점으로 사용합니다.
