# Mediterranean — False Call

**Ложный зов** is a self-contained 66-second Russian trailer. Three bell strikes mark a survivor. A false alarm sends the watch south while Lea waits in the north. A second call comes from beneath the water.

The 28 shots combine a bronze bell rendered in a dedicated DirectX 11 shader, a route drawn on the game atlas, the working character editor and staged gameplay. The capture tool advances the campaigns and combat encounters from isolated simulation snapshots. Its camera moves, slow motion, grading, opening and title are specific to this film. The two narration parts stay in the trailer.

## Rebuild on Windows

Use a Release build configured with `BUILD_TESTING=ON`, the normal client asset pack, the Windows SDK, Media Foundation, a DirectX 11 device, Windows PowerShell and Python with NumPy. The default game build skips the trailer target.

The local recording folder `build-audio-recordings` needs `Fantasy Choir 1.wav`, `Fantasy Choir 3.wav`, `bell.wav`, `fireball.wav` and `handbow-release.wav`. These are the uncompressed source files. See [audio credits](../assets/audio/CREDITS.md) for the original recordings including César da Rocha’s orchestral music. Supply another source directory with `--sources` if needed. The scripts fetch nothing.

Run these steps from the repository root. Substitute the path to your CMake build for `build-movement\wild-native` if needed. Multi-configuration generators may put the executable under `Release`.

```powershell
cmake --build build-movement\wild-native --config Release --target BellsTrailer
.\scripts\trailer-voices.ps1
python scripts\bells-score.py
.\build-movement\wild-native\BellsTrailer.exe build-trailer-bells\proof tools\BellsGrade.hlsl --proof
.\build-movement\wild-native\BellsTrailer.exe build-trailer-bells\release tools\BellsGrade.hlsl
```

The first audio step uses the installed Russian Microsoft Pavel and Irina voices to synthesize 14 takes. To use actors instead, place individual mono PCM WAV files in `build-trailer-bells/dialogue`, from `line-00.wav` through `line-13.wav`, and skip the synthesis step. Match the text and timing in [the script](../scripts/trailer-lines.json). Check the playback speeds in [the mix](../scripts/bells-score.py) when changing voices.

## Review

- The optional proof pass saves three thumbnails for each shot. Append a zero-based shot index after `--proof` to inspect one cut.
- The score pass writes a listening copy in `mix.wav` and a stereo 48 kHz soundtrack in `release/music.pcm`. The final capture adds combat sounds on their simulation cues.
- The master is `build-trailer-bells/release/Mediterranean-False-Call-RU.mp4`, 1,584 frames at 1920 × 1080, 24 fps, H.264 with AAC stereo. Keep the matching UTF-8 SRT beside the video for optional Russian captions.
- Review the atlas at 9.5 s, the editor at 21 s, the class sequence at 35.5 s, the quiet break at 44.5 s, the quay at 47.5 s and the end title at 60 s. The capture also saves one full-resolution still per shot.

## Local screening copy

The delivered movie, optional subtitles and title still live together in `trailers/False-Call`. Git ignores this folder so the movie stays out of normal pushes. It is separate from the temporary build tree. Preserve this directory when cleaning local builds. A rerender only writes to the build tree and leaves the screening copy alone.
