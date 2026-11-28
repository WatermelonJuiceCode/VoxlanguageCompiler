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

## 5. 当前实现状态（重要）

2.1.0 版本的 `window` 后端里，音频的 C++ 绑定（`vox_music_*` / `vox_sound_*`）仍是**预留占位实现**：

- `new audio.Music(...)` / `new audio.Sound(...)` 会返回有效句柄，不会抛异常；
- `play()` / `pause()` 等调用是安全的，但**暂时不会真正发声**；
- 接口本身已经稳定，后续版本接入真实音频后端时，上层 Vox 代码无需修改。

如果现在就需要声音，可以关注后续版本更新，或使用外部音频方案。

---

## 6. 常见问题

**Q：`new audio.Music("bgm.mp3")` 报参数类型错误？**  
A：构造函数只接受 `File`，请写成 `new audio.Music(new File("bgm.mp3"))`。

**Q：循环播放怎么设置？**  
A：`music.play(loop=true)`；`Sound.play()` 的 `loop` 参数也接受，但音效通常用不到。

**Q：音量范围是多少？**  
A：`setVolume(int)` 是整数音量，具体 0–100 还是 0–255 由音频后端决定；需要立刻静音请用 `stop()` / `pause()`。
