# Low-level GUI Access (2.5.0)

These methods give common `window` GUI classes precise pixel, frame, metadata and raw-handle access for low-level or pixel-exact work.

## Pixel format

`Window.getRawPixels` / `Image.getRawPixels` return `List<uint32>`. Each element is packed as `0xAABBGGRR` (R in the low byte, then G, B, A). `getPixel` / `setPixel` work with `window.Color` so you do not need bit operations.

## Window

```vox
window.Window win = window.init(320, 180, "Low level", resizable=false);
win.fill(window.Colors.BLACK);
win.setPixel(10, 20, window.Colors.RED); // direct write, no blending or clipping
window.Color c = win.getPixel(10, 20);
List<uint32> pixels = win.getRawPixels();
Debug.log(win.setRawPixels(pixels));   // length must equal width * height
win.update();                          // present the modified frame
```

- `getPixel(x, y)`: reads a frame-buffer pixel; out-of-range returns transparent black.
- `setPixel(x, y, color)`: writes the exact RGBA value directly; out-of-range is ignored.
- `getRawPixels()`: copies the entire frame buffer.
- `setRawPixels(pixels)`: replaces the whole frame; returns `false` when the length is wrong.
- `getNativeHandle()`: native OS window handle (HWND on Windows, NSWindow* on macOS, currently 0 elsewhere).

## Image

```vox
window.Image img = new window.Image(new File("sprite.png"));
window.Color c = img.getPixel(0, 0);
img.setPixel(0, 0, window.Colors.RED);
List<uint32> raw = img.getRawPixels();
Debug.log(img.setRawPixels(raw));
```

- `getPixel` / `setPixel`: single-pixel access; `setPixel` rebuilds the mip maps.
- `getRawPixels` / `setRawPixels`: full `0xAABBGGRR` pixel list; `setRawPixels` requires `width * height` elements and returns `true` on success.

## Video

```vox
window.Video video = new window.Video(new File("movie.mp4"));
Debug.log(video.getDuration(), video.getFPS(), video.isLoop());
video.setLoop(true);
window.Image frame = video.getFrameImage(); // exact snapshot of the current decoded frame
```

- `getDuration()`: seconds.
- `getFPS()`: frame rate.
- `isLoop()` / `setLoop(bool)`: query or change looping.
- `getFrameImage()`: copies the current `frontBuffer` into a new `Image` usable with the pixel APIs; returns an empty `Image` before the first frame or for an empty video.

## SVG

- `getRawXml()`: original SVG XML string.
- `getElementCount()`: number of parsed SVG elements.

## Music and Sound

```vox
window.audio.Music music = new window.audio.Music(new File("bgm.ogg"));
Debug.log(music.getHandle(), music.getDuration(), music.getSampleRate());
Debug.log(music.getChannels(), music.getFrameCount(), music.getVolume());
List<float> samples = music.getRawSamples(); // interleaved stereo float PCM snapshot
```

- `getHandle()`: raw audio handle.
- `getDuration()`, `getFrameCount()`, `getSampleRate()`, `getChannels()`.
- `getVolume()`; `Sound` also supports `setVolume`.
- `Music.isPlaying()` / `isPaused()`; `Sound.isPlaying()`.
- `getRawSamples()`: snapshot of all decoded PCM as `List<float>` (interleaved left/right channels).

See also: [Point<T> Pointers](Point%20Pointers.md)
