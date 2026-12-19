# Audio Playback (2.4.0)

Before 2.4.0, the `Music` / `Sound` backend was a placeholder: objects could be created but produced no sound. 2.4.0 adds FFmpeg decoding and SDL3 output.

```vox
using Code;
using Code.window;

window.audio.Music bgm = new window.audio.Music(new File("assets/sound/background.ogg"));
bgm.setVolume(80);
bgm.play(true);

bgm.pause();
bgm.resume();
bgm.stop();
bgm.destroy();
```

- OGG Vorbis (`.ogg`), MP3, WAV, FLAC and other FFmpeg-supported formats are decoded;
- Audio is decoded to stereo float32 PCM at its source sample rate and played through SDL3;
- `Music.play(loop=true)` loops; `pause()` keeps the position; `resume()` continues; `stop()` rewinds;
- `Sound.play()` restarts from the beginning and plays once;
- `setVolume(0..100)` controls gain (100 = original volume).
