# Audio 音频（window/audio.v）

`Code.window.audio` 提供背景音乐（`Music`）与音效（`Sound`）两个类。

```vox
using Code;
using Code.window.audio;
```

> 音频对象都通过 `audio.` 访问：`audio.Music`、`audio.Sound`。

---

## 1. 快速上手

```vox
using Code;
using Code.window.audio;

// 背景音乐
audio.Music bgm = new audio.Music(new File("assets/bgm.mp3"));
bgm.setVolume(80);
bgm.play(loop=true);

// 音效
audio.Sound hit = new audio.Sound(new File("assets/hit.wav"));
hit.play();

// 退出时释放
bgm.destroy();
hit.destroy();
```

> 构造参数是 **`File`**，不是字符串。  
> 可以写成 `new audio.Music(new File("bgm.mp3"))`，路径解析与 `File` 一致。

---

## 2. `audio.Music`（背景音乐）

### 2.1 构造

```vox
audio.Music music = new audio.Music(new File("bgm.mp3"));
audio.Music empty = new audio.Music();          // 空对象，handle = 0
```

| 方法 | 说明 |
|---|---|
| `play(bool loop = false)` | 播放；`loop = true` 循环 |
| `pause()` | 暂停 |
| `resume()` | 从暂停处继续 |
| `stop()` | 停止（通常回到开头） |
| `setVolume(int volume)` | 设置音量（整数，具体范围由音频后端决定） |
| `destroy()` | 释放音乐资源 |

所有方法在空对象（`handle == 0`）上调用都会安全地什么都不做。

### 2.2 示例：主菜单音乐

```vox
audio.Music menuBgm = new audio.Music(new File("assets/menu.ogg"));
menuBgm.setVolume(60);
menuBgm.play(loop=true);

// 进入游戏时切换
menuBgm.stop();
audio.Music gameBgm = new audio.Music(new File("assets/game.ogg"));
gameBgm.play(loop=true);
```

---

## 3. `audio.Sound`（音效）

### 3.1 构造

```vox
audio.Sound sound = new audio.Sound(new File("hit.wav"));
audio.Sound empty = new audio.Sound();
```

| 方法 | 说明 |
|---|---|
| `play(bool loop = false)` | 播放（音效通常不循环） |
| `stop()` | 停止 |
| `destroy()` | 释放音效资源 |

### 3.2 示例：点击/碰撞音效

```vox
audio.Sound click = new audio.Sound(new File("assets/click.wav"));

if (button.isClicked(canvas)) {
    click.play();
}
```

---

## 4. 资源生命周期

`Music` / `Sound` 没有 `_del_`，不会自动释放，建议在退出时显式调用：

```vox
window.quit();          // 或 canvas.quit();
bgm.destroy();
hit.destroy();
```

如果你的程序长期运行并反复创建音频对象，忘记 `destroy()` 会持续占用后端句柄。

---

## 5. 实现状态（2.4.0）

从 2.4.0 开始，`vox_music_*` / `vox_sound_*` 已接入真实音频后端：

- 使用 FFmpeg 解码，支持 OGG Vorbis、MP3、WAV、FLAC 等 FFmpeg 可解码的音频格式；OGG（`.ogg`）可以正常识别和播放；
- 通过 SDL3 的默认播放设备输出声音；
- `play(bool loop=false)`、`pause()`、`resume()`、`stop()`、`setVolume(int)`、`destroy()` 都会真实生效；
- `Music` 暂停后从原位置继续；`stop()` 后回到开头；`loop=true` 循环播放；
- `Sound` 适合短音效；每次 `play()` 从头播放一次；
- `setVolume(volume)` 使用 0–100 的整数范围（超出会被限制到该范围），100 为原始音量。

如果 `Music` / `Sound` 构造时报 `FileNotFoundException: Cannot load audio: ...`，通常是文件路径错误、格式不受 FFmpeg 支持，或系统无法打开播放设备。
## 6. 常见问题

**Q：`new audio.Music("bgm.mp3")` 报参数类型错误？**  
A：构造函数只接受 `File`，请写成 `new audio.Music(new File("bgm.mp3"))`。

**Q：循环播放怎么设置？**  
A：`music.play(loop=true)`；`Sound.play()` 的 `loop` 参数也接受，但音效通常用不到。

**Q：音量范围是多少？**  
A：`setVolume(int)` 使用 0–100 的整数音量；需要立刻静音请用 `stop()` / `pause()`。


## 7. 底层访问（2.5.0）

- `Music.getHandle()` / `Sound.getHandle()`：底层音频句柄。
- `getDuration()`、`getFrameCount()`、`getSampleRate()`、`getChannels()`：已解码音频的长度、帧数、采样率、声道数。
- `getVolume()`；`Sound.setVolume(int)`：音量读写。
- `Music.isPlaying()` / `isPaused()`；`Sound.isPlaying()`：当前播放状态。
- `Music.getRawSamples()` / `Sound.getRawSamples()`：全部解码为双声道交错 `float` PCM 的 `List<float>` 快照。
