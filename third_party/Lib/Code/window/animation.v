/-
## Animation (module) / 逐帧动画模块

A small frame-by-frame sprite animation helper for Vox Window.
It only sequences preloaded `window.Image` frames; it does not load files,
interpolate, tween or draw anything by itself.

Vox Window 的轻量级逐帧动画工具。它只负责按顺序播放已经加载好的
`window.Image` 帧，不负责加载文件、补间插值或自动绘制。

Import explicitly:

```vox
using Code.window.animation;
```

逐帧动画不会随 `using Code.window;` 一起导入，必须显式写：
`using Code.window.animation;`，然后通过 `animation.` 访问。
-/

/-
A lightweight frame-by-frame sprite animation.

Create it from an array of `window.Image` frames, call `update(dt)` once per
frame and `draw(win, x, y)` to draw the current frame. The animation does not
own the images: keep them alive and call `Image.quit()` on them when finished.

轻量级逐帧精灵动画。用一组 `window.Image` 帧创建，每帧调用 `update(dt)`，
再用 `draw(win, x, y)` 绘制当前帧。动画不拥有图片资源：请保持图片存活，
结束时自行对每个 Image 调用 `quit()`。
-/
class Animation {
	private window.Image[] _frames;
	private double _fps = 12.0;
	private double _elapsed = 0.0;
	private int _frameIndex = 0;
	private bool _loop = true;
	private bool _playing = false;
	private bool _finished = false;

		/-
		Creates an animation from image frames.
		Args:
		 - frames (Image[]): frames in play order
		 - fps (double): frames per second; values <= 0 fall back to 12.0
		 - loop (bool): true to loop forever, false to stop on the last frame
		 - autoPlay (bool): true to start playing immediately
		用图片帧创建动画。
		参数：
		 - frames (Image[])：按播放顺序排列的帧
		 - fps (double)：每秒播放多少帧；<= 0 时回退为 12.0
		 - loop (bool)：true 循环播放，false 在最后一帧停止
		 - autoPlay (bool)：true 创建后立即开始播放
		-/
	public self _init_(window.Image[] frames, double fps=12.0, bool loop=true, bool autoPlay=true) {
		self._frames = frames;
		self._fps = fps;
		if (self._fps <= 0.0) self._fps = 12.0;
		self._elapsed = 0.0;
		self._frameIndex = 0;
		self._loop = loop;
		self._finished = false;
		self._playing = autoPlay && self._frames.size() > 0;
	}

		/-
		Starts or resumes playback. If a non-looping animation has finished,
		play() restarts it from frame 0.
		开始或继续播放。非循环动画已经播完时，play() 会从第 0 帧重新开始。
		-/
	public void play() {
		if (self._frames.size() == 0) return;
		if (self._finished) {
			self._frameIndex = 0;
			self._elapsed = 0.0;
			self._finished = false;
		}
		self._playing = true;
	}

		/-
		Pauses playback, keeping the current frame.
		暂停播放，保持当前帧不变。
		-/
	public void pause() {
		self._playing = false;
	}

		/-
		Stops playback and returns to frame 0.
		停止播放并回到第 0 帧。
		-/
	public void stop() {
		self._playing = false;
		self._frameIndex = 0;
		self._elapsed = 0.0;
		self._finished = false;
	}

		/-
		Restarts playback from frame 0.
		从第 0 帧重新开始播放。
		-/
	public void restart() {
		self.stop();
		self.play();
	}

		/-
		Advances the animation by dt seconds. Call it once per game frame.
		Returns:
		 - bool: true when the frame index advanced, wrapped or finished
		按 dt 秒推进动画，每个游戏帧调用一次。
		返回：
		 - bool：帧索引发生前进、循环回到开头或播完时返回 true
		-/
	public bool update(double dt) {
		if (!self._playing || self._frames.size() == 0 || dt <= 0.0 || self._fps <= 0.0) return false;
		self._elapsed += dt;
		double frameTime = 1.0 / self._fps;
		bool changed = false;
		int steps = 0;
		while (self._elapsed + 0.000001 >= frameTime && steps < 1000000) {
			self._elapsed -= frameTime;
			steps++;
			if (self._frameIndex + 1 < self._frames.size()) {
				self._frameIndex++;
				changed = true;
			} else if (self._loop) {
				self._frameIndex = 0;
				changed = true;
			} else {
				self._playing = false;
				self._finished = true;
				self._elapsed = 0.0;
				changed = true;
				break;
			}
		}
		return changed;
	}

		/-
		Draws the current frame at the top-left position (x, y).
		Args:
		 - win (Window): target window
		 - x, y (int): top-left corner
		 - width, height (int): draw size; 0 uses the frame's natural size
		在左上角 (x, y) 绘制当前帧。
		参数：
		 - win (Window)：目标窗口
		 - x、y (int)：左上角坐标
		 - width、height (int)：绘制尺寸；0 使用帧的原始尺寸
		-/
	public void draw(window.Window win, int x, int y, int width=0, int height=0) {
		if (self._frames.size() == 0) return;
		window.draw.image(win, self._frames[self._frameIndex], x, y, width, height);
	}

		/-
		Draws the current frame centered at (centerX, centerY).
		以 (centerX, centerY) 为中心绘制当前帧。
		-/
	public void drawCentered(window.Window win, int centerX, int centerY, int width=0, int height=0) {
		if (self._frames.size() == 0) return;
		window.Image frame = self._frames[self._frameIndex];
		int dw = width;
		int dh = height;
		if (dw == 0) dw = frame.getWidth();
		if (dh == 0) dh = frame.getHeight();
		window.draw.image(win, frame, centerX - dw / 2, centerY - dh / 2, dw, dh);
	}

		/-
		Replaces the frame list and resets playback to frame 0.
		替换帧列表，并把播放位置重置到第 0 帧。
		-/
	public void setFrames(window.Image[] frames) {
		self._frames = frames;
		self._frameIndex = 0;
		self._elapsed = 0.0;
		self._finished = false;
		if (self._frames.size() == 0) self._playing = false;
	}

		/-
		Sets the playback speed in frames per second.
		设置播放速度（每秒帧数）。
		-/
	public void setFPS(double fps) {
		if (fps > 0.0) self._fps = fps;
		else self._fps = 12.0;
	}

		/-
		Sets whether the animation loops. Turning looping on clears the
		finished flag of an animation that reached its last frame.
		设置是否循环播放。重新开启循环会清除已播完标记。
		-/
	public void setLoop(bool loop) {
		self._loop = loop;
		if (loop) self._finished = false;
	}

		/-
		Gets the playback speed in frames per second.
		获取每秒帧数。
		-/
	public double getFPS() const { return self._fps; }

		/-
		Gets the number of frames.
		获取帧数量。
		-/
	public int getFrameCount() const { return self._frames.size(); }

		/-
		Gets the current zero-based frame index.
		获取当前帧的零基索引。
		-/
	public int getFrameIndex() const { return self._frameIndex; }

		/-
		Gets a copy of the current frame. Returns an empty Image when there are
		no frames.
		获取当前帧的副本；没有帧时返回空 Image。
		-/
	public window.Image getFrame() const {
		if (self._frames.size() == 0) return new window.Image();
		return self._frames[self._frameIndex];
	}

		/-
		Gets a copy of a frame by index. Returns an empty Image when the index
		is out of range.
		按索引获取帧的副本；越界时返回空 Image。
		-/
	public window.Image getFrameAt(int index) const {
		if (index < 0 || index >= self._frames.size()) return new window.Image();
		return self._frames[index];
	}

		/-
		Gets the current frame width in pixels (0 when there are no frames).
		获取当前帧的像素宽度（没有帧时为 0）。
		-/
	public int getWidth() const {
		if (self._frames.size() == 0) return 0;
		return self._frames[self._frameIndex].getWidth();
	}

		/-
		Gets the current frame height in pixels (0 when there are no frames).
		获取当前帧的像素高度（没有帧时为 0）。
		-/
	public int getHeight() const {
		if (self._frames.size() == 0) return 0;
		return self._frames[self._frameIndex].getHeight();
	}

		/-
		Gets the total duration of one loop in seconds.
		获取完整播放一遍的秒数。
		-/
	public double getDuration() const {
		if (self._frames.size() == 0 || self._fps <= 0.0) return 0.0;
		return self._frames.size() / self._fps;
	}

		/-
		Checks whether the animation is currently playing.
		判断动画是否正在播放。
		-/
	public bool isPlaying() const { return self._playing; }

		/-
		Checks whether a non-looping animation has reached its last frame.
		判断非循环动画是否已经播放到最后一帧。
		-/
	public bool isFinished() const { return self._finished; }

		/-
		Checks whether looping is enabled.
		判断是否开启循环播放。
		-/
	public bool isLoop() const { return self._loop; }
}
