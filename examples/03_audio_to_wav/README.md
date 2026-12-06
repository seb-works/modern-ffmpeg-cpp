# Example 03: `03_audio_to_wav`

Extract and resample the audio stream from any video/audio file into a standard **RIFF/WAVE (PCM S16LE)** file using modern `libswresample` (`swr_alloc_set_opts2` + `AVChannelLayout`) and a pure C++20 `WavFileSink`.

---

## Build & Run (English)

```powershell
.\build.bat 03_audio_to_wav

# Default: 48kHz Stereo WAV
.\build\examples\03_audio_to_wav\03_audio_to_wav.exe "path\to\video.mp4" .\out_stereo.wav

# Speech AI / whisper.cpp ready: 16kHz Mono WAV (10 seconds starting at 10s, v0.1.1)
.\build\examples\03_audio_to_wav\03_audio_to_wav.exe "path\to\video.mp4" .\out_16k.wav --16k-mono --start 10 --max-sec 10 --json
```

---

## 빌드 및 실행 방법 (한국어)

```powershell
.\build.bat 03_audio_to_wav

# 기본 실행: 48kHz Stereo WAV 저장
.\build\examples\03_audio_to_wav\03_audio_to_wav.exe "C:\경로\영상.mp4" .\out_stereo.wav

# 음성 AI(whisper.cpp 등) 입력 규격: 16kHz Mono WAV (10초부터 10초간 추출, v0.1.1)
.\build\examples\03_audio_to_wav\03_audio_to_wav.exe "C:\경로\영상.mp4" .\out_16k.wav --16k-mono --start 10 --max-sec 10 --json
```

### 핵심 포인트
- **최신 `libswresample` API**: Deprecated된 `swr_alloc_set_opts` 대신 `swr_alloc_set_opts2` + `AVChannelLayout`을 사용해 5.1 서라운드 오디오도 스테레오/모노로 깔끔하게 다운믹스합니다.
- **리샘플러 드레인**: EOF 시 디코더 플러시뿐 아니라 `swr_convert(..., nullptr, 0)`로 리샘플러 내부 잔여 샘플까지 빠짐없이 기록합니다.
- **순수 C++ `WavFileSink`**: FFmpeg 헤더 없이 `mff::domain::IAudioSink`만 구현해 재사용성을 극대화했습니다.
