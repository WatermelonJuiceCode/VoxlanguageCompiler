# Animation 逐帧动画（window/animation.v）

`Code.window.animation` 是 `window` 的轻量级**逐帧动画**模块：只负责按顺序播放一组已经加载好的 `window.Image` 帧，不做补间、缓动或路径动画。

这个模块不会随 `using Code.window;` 自动暴露，必须显式导入：

```vox
using Code;
using Code.window;
using Code.window.animation;
```

> 通过 `animation.` 访问：`animation.Animation`。

---

## 1. 快速上手

```vox
using Code;
using Code.window;
using Code.window.animation;

window.Image[] frames = [
    new window.Image(new File("../assets/img/rock" + (string)i + ".png"));
    int i in range(3)
];

animation.Animation anim = new animation.Animation(frames, 10.0, true);

// 每个游戏帧
anim.update(dt);
anim.draw(canvas, x, y);
// 或者居中绘制并按指定大小缩放：
// anim.drawCentered(canvas, centerX, centerY, 80, 40);
```

`new animation.Animation(frames, fps=12.0, loop=true, autoPlay=true)` 默认创建后立刻开始播放。

---

## 2. 构造与方法

### `new animation.Animation(frames, fps=12.0, loop=true, autoPlay=true)`

| 参数 | 类型 | 默认值 | 说明 |
|---|---|---|---|
| `frames` | `window.Image[]` | — | 按播放顺序排列的帧 |
| `fps` | `double` | `12.0` | 每秒播放帧数；`<= 0` 会回退为 `12.0` |
| `loop` | `bool` | `true` | 是否循环播放 |
| `autoPlay` | `bool` | `true` | 是否创建后立即播放 |

### 播放控制

| 方法 | 说明 |
|---|---|
| `play()` | 开始/继续播放；已经播完的非循环动画会从第 0 帧重新开始 |
| `pause()` | 暂停，保留当前帧 |
| `stop()` | 停止并回到第 0 帧 |
| `restart()` | 从第 0 帧重新开始播放 |

### 更新与绘制

| 方法 | 说明 |
|---|---|
| `update(dt)` | 按 `dt` 秒（`double`）推进动画，返回帧是否发生变化/循环/播放结束（`bool`） |
| `draw(win, x, y, width=0, height=0)` | 在左上角 `(x, y)` 绘制当前帧；宽或高为 `0` 保持原始尺寸 |
| `drawCentered(win, centerX, centerY, width=0, height=0)` | 以 `(centerX, centerY)` 为中心绘制当前帧 |

```vox
anim.update(dt);
anim.draw(canvas, 100, 80);
anim.drawCentered(canvas, 250, 200, 100, 100);
```

### 状态与查询

| 方法 | 返回 | 说明 |
|---|---|---|
| `getFrame()` | `window.Image` | 当前帧副本；没有帧时返回空 Image |
| `getFrameAt(index)` | `window.Image` | 按索引取帧；越界返回空 Image |
| `getFrameIndex()` | `int` | 当前帧索引，从 0 开始 |
| `getFrameCount()` | `int` | 帧总数 |
| `getWidth()` / `getHeight()` | `int` | 当前帧的像素宽高；没有帧时为 0 |
| `getFPS()` | `double` | 当前每秒帧数 |
| `getDuration()` | `double` | 完整播放一遍的秒数 |
| `isPlaying()` | `bool` | 是否正在播放 |
| `isFinished()` | `bool` | 非循环动画是否已经播放到最后一帧 |
| `isLoop()` | `bool` | 是否循环播放 |

### 修改设置

| 方法 | 说明 |
|---|---|
| `setFrames(frames)` | 替换帧列表并回到第 0 帧 |
| `setFPS(fps)` | 修改每秒帧数；`<= 0` 回退到 `12.0` |
| `setLoop(loop)` | 设置是否循环播放；重新开启循环会清除“已播完”状态 |

---

## 3. 循环与非循环

```vox
// 循环播放：适合待机、飞行等持续动画
animation.Animation fly = new animation.Animation(frames, 12.0, true);

// 不循环：适合爆炸、受击等一次性动画
animation.Animation explosion = new animation.Animation(explosionFrames, 18.0, false, false);
explosion.play(); // 需要时再开始
```

非循环动画到最后一帧后会：

```vox
explosion.isPlaying();  // false
explosion.isFinished(); // true
```

此时再次调用 `explosion.play()` 会从第 0 帧重新开始。

---

## 4. 注意

- 动画只负责逐帧切换，**不负责加载图片**；图片加载仍用 `new window.Image(...)`。
- 动画不拥有图片句柄；请在动画不再使用后再对帧图片调用 `Image.quit()`，不要在动画播放期间提前 `quit()`。
- `update(dt)` 需要每个游戏帧调用一次，`dt` 使用 `window.Clock.tick()` 的返回值即可。
- 它不会自动根据窗口大小缩放；`draw` 中传 `0` 使用图片原始尺寸，传非零宽高则缩放绘制。
