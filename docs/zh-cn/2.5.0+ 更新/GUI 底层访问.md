# GUI 类底层访问（2.5.0）

这一批方法给 `window` 常用 GUI 类提供精确的像素、帧、元数据和原始句柄访问，供需要底层控制或像素级处理的场景使用。

## 像素格式

`Window.getRawPixels` / `Image.getRawPixels` 返回 `List<uint32>`，每个元素按 `0xAABBGGRR` 打包：最低字节是 R，依次是 G、B、最高字节是 A。`getPixel` / `setPixel` 使用 `window.Color`，不需要手写位运算。

## Window

```vox
window.Window win = window.init(320, 180, "Low level", resizable=false);
win.fill(window.Colors.BLACK);
win.setPixel(10, 20, window.Colors.RED); // 直接写帧缓冲，不混合、不裁剪
window.Color c = win.getPixel(10, 20);
List<uint32> pixels = win.getRawPixels();
Debug.log(win.setRawPixels(pixels));   // 长度必须等于 width * height
win.update();                          // 写完后需要刷新到窗口
```

- `getPixel(x, y)`：读取帧缓冲像素；越界返回全透明黑色。
- `setPixel(x, y, color)`：直接写入精确的 RGBA 值；越界忽略。
- `getRawPixels()`：复制整个帧缓冲。
- `setRawPixels(pixels)`：整帧替换；长度不匹配返回 `false`。
- `getNativeHandle()`：原生系统窗口句柄（Windows 为 HWND，macOS 为 NSWindow*，其它平台当前返回 0）。

## Image

```vox
window.Image img = new window.Image(new File("sprite.png"));
window.Color c = img.getPixel(0, 0);
img.setPixel(0, 0, window.Colors.RED);
List<uint32> raw = img.getRawPixels();
Debug.log(img.setRawPixels(raw));
```

- `getPixel` / `setPixel`：单像素读写；`setPixel` 会重建 mipmap。
- `getRawPixels` / `setRawPixels`：整张图的 `0xAABBGGRR` 像素列表；`setRawPixels` 长度必须等于 `width * height`，成功返回 `true`。

## Video

```vox
window.Video video = new window.Video(new File("movie.mp4"));
Debug.log(video.getDuration(), video.getFPS(), video.isLoop());
video.setLoop(true);
window.Image frame = video.getFrameImage(); // 当前解码帧的精确快照（不缩放）
```

- `getDuration()`：秒。
- `getFPS()`：帧率。
- `isLoop()` / `setLoop(bool)`：查询和修改循环播放。
- `getFrameImage()`：把当前 `frontBuffer` 复制成新的 `Image`，可继续使用图片的像素 API；首帧未就绪或空视频返回空 `Image`。

## SVG

- `getRawXml()`：返回原始 SVG XML 字符串。
- `getElementCount()`：返回已解析的 SVG 元素数量。

## Music 与 Sound

```vox
window.audio.Music music = new window.audio.Music(new File("bgm.ogg"));
Debug.log(music.getHandle(), music.getDuration(), music.getSampleRate());
Debug.log(music.getChannels(), music.getFrameCount(), music.getVolume());
List<float> samples = music.getRawSamples(); // 双声道交错 float PCM 快照
```

- `getHandle()`：底层音频句柄。
- `getDuration()`、`getFrameCount()`、`getSampleRate()`、`getChannels()`。
- `getVolume()`；`Sound` 也支持 `setVolume`。
- `Music.isPlaying()` / `isPaused()`；`Sound.isPlaying()`。
- `getRawSamples()`：全部解码 PCM 的 `List<float>` 快照（左、右声道交错）。

相关文档：[Point<T> 指针](指针%20Point.md)
