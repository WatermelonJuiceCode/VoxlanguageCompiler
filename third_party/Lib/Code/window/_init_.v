/-
# Window (module) / 窗口模块

High-performance cross-platform 2D window rendering, events, image, SVG, video, audio and gamepad library.
高性能跨平台 2D 窗口渲染库，覆盖事件、图片、SVG、视频、音频和手柄。

It ships ready-made constants for message types, keys, mouse buttons, cursors and joystick buttons/axes,
plus helpers for input and timing, so a small game or tool can start in a few lines.
内置消息类型、按键、鼠标按钮、光标和手柄按钮/轴的常量，以及输入和计时辅助函数。

Handy entry points: `init` for a window, `draw` for shapes / text / media, `Clock` for delta time, and `Joystick` for gamepads.
常用入口：`init` 创建窗口，`draw` 绘制图形/文字/媒体，`Clock` 提供 delta time，`Joystick` 处理手柄。
-/
using Code;
using Code.edit;
using voxWindowFor;

// =========================================================================
// =============================== 常量 =================================
// =========================================================================

// 1. 消息类型
const int QUIT = 1;
const int DROP_FILE = 2;
const int ANY_KEY = 3;
const int MOUSE_MOVE = 4;

// 2. 鼠标按钮
const int MOUSE_LEFT = 1;
const int MOUSE_RIGHT = 2;
const int MOUSE_MIDDLE = 4;

// 3. 鼠标指针类型
const int CURSOR_ARROW = 0;
const int CURSOR_IBEAM = 1;
const int CURSOR_HAND = 2;
const int CURSOR_CROSS = 3;
const int CURSOR_SIZE_NWSE = 4;
const int CURSOR_SIZE_NESW = 5;
const int CURSOR_SIZE_ALL = 6;

/- 光标类与常量：Cursor.HAND 这种写法比 CURSOR_HAND 更直观 -/
struct Cursor {
	public static const int ARROW = 0;
	public static const int IBEAM = 1;
	public static const int HAND = 2;
	public static const int CROSS = 3;
	public static const int SIZE_NWSE = 4;
	public static const int SIZE_NESW = 5;
	public static const int SIZE_ALL = 6;
}

// 4. 键盘常用按键常量
const int KEY_BACKSPACE = 8;
const int KEY_TAB = 9;
const int KEY_ENTER = 13;
const int KEY_SHIFT = 16;
const int KEY_CTRL = 17;
const int KEY_ALT = 18;
const int KEY_ESCAPE = 27;
const int KEY_SPACE = 32;
const int KEY_PAGEUP = 33;
const int KEY_PAGEDOWN = 34;
const int KEY_END = 35;
const int KEY_HOME = 36;
const int KEY_LEFT = 37;
const int KEY_UP = 38;
const int KEY_RIGHT = 39;
const int KEY_DOWN = 40;
const int KEY_DELETE = 46;

const int KEY_0 = 48, KEY_1 = 49, KEY_2 = 50, KEY_3 = 51, KEY_4 = 52;
const int KEY_5 = 53, KEY_6 = 54, KEY_7 = 55, KEY_8 = 56, KEY_9 = 57;

const int KEY_A = 65, KEY_B = 66, KEY_C = 67, KEY_D = 68, KEY_E = 69, KEY_F = 70;
const int KEY_G = 71, KEY_H = 72, KEY_I = 73, KEY_J = 74, KEY_K = 75, KEY_L = 76;
const int KEY_M = 77, KEY_N = 78, KEY_O = 79, KEY_P = 80, KEY_Q = 81, KEY_R = 82;
const int KEY_S = 83, KEY_T = 84, KEY_U = 85, KEY_V = 86, KEY_W = 87, KEY_X = 88;
const int KEY_Y = 89, KEY_Z = 90;

const int KEY_F1 = 112, KEY_F2 = 113, KEY_F3 = 114, KEY_F4 = 115, KEY_F5 = 116, KEY_F6 = 117;
const int KEY_F7 = 118, KEY_F8 = 119, KEY_F9 = 120, KEY_F10 = 121, KEY_F11 = 122, KEY_F12 = 123;

// 5. Gamepad / Joystick 手柄按钮与摇杆轴常量
const int JOY_A = 0;
const int JOY_B = 1;
const int JOY_X = 2;
const int JOY_Y = 3;
const int JOY_BACK = 4;
const int JOY_GUIDE = 5;
const int JOY_START = 6;
const int JOY_LEFT_STICK = 7;
const int JOY_RIGHT_STICK = 8;
const int JOY_LEFT_SHOULDER = 9;
const int JOY_RIGHT_SHOULDER = 10;
const int JOY_DPAD_UP = 11;
const int JOY_DPAD_DOWN = 12;
const int JOY_DPAD_LEFT = 13;
const int JOY_DPAD_RIGHT = 14;

const int JOY_AXIS_LEFT_X = 0;
const int JOY_AXIS_LEFT_Y = 1;
const int JOY_AXIS_RIGHT_X = 2;
const int JOY_AXIS_RIGHT_Y = 3;
const int JOY_AXIS_LEFT_TRIGGER = 4;
const int JOY_AXIS_RIGHT_TRIGGER = 5;

// =========================================================================
// ============================= C++ 桥接层 ==============================
// =========================================================================

extern {
	void  vox_window_system_init();
	void  vox_window_system_quit();
	int64 vox_window_create(int width, int height, string title, string iconPath, bool resizable);
	void  vox_window_set_icon(int64 handle, string iconPath);
	void  vox_window_set_fullscreen(int64 handle, bool fullscreen);
	bool  vox_window_is_fullscreen(int64 handle);
	void  vox_window_fill(int64 handle, int r, int g, int b, int a);
	uint32 vox_window_get_pixel(int64 handle, int x, int y);
	void  vox_window_set_pixel(int64 handle, int x, int y, int r, int g, int b, int a);
	List<uint32> vox_window_get_pixels(int64 handle);
	bool  vox_window_set_pixels(int64 handle, List<uint32> pixels);
	int64 vox_window_get_native_handle(int64 handle);
	void  vox_window_update(int64 handle);
	void  vox_window_set_title(int64 handle, string title);
	void  vox_window_close(int64 handle);
	bool  vox_window_should_close(int64 handle);
	bool  vox_window_poll_message(int msgType, int64 winHandle = 0);
	void  vox_window_set_manual_frame(int64 handle, bool enabled);
	bool  vox_window_manual_dragging(int64 handle);
	bool  vox_window_manual_resizing(int64 handle);
	void  vox_window_sleep(int ms);
	string vox_get_char_input();
	void  vox_set_ime_pos(int64 winHandle, int x, int y);
	void vox_window_hide(int64 handle);
    void vox_window_show(int64 handle);
    bool vox_window_is_hidden(int64 handle);
    void vox_window_set_pos(int64 handle, int x, int y);
    int  vox_window_get_width(int64 handle);
    int  vox_window_get_height(int64 handle);
    void vox_window_set_size(int64 handle, int width, int height);
    void vox_window_set_resizable(int64 handle, bool resizable);
    void vox_window_set_min_size(int64 handle, int width, int height);
    void vox_window_set_max_size(int64 handle, int width, int height);
    int  vox_window_get_min_width(int64 handle);
    int  vox_window_get_min_height(int64 handle);
    int  vox_window_get_max_width(int64 handle);
    int  vox_window_get_max_height(int64 handle);
    void vox_window_set_bordered(int64 handle, bool bordered);
    void vox_window_set_titlebar_visible(int64 handle, bool visible);
    void vox_window_set_always_on_top(int64 handle, bool on);
    void vox_window_set_opacity(int64 handle, double opacity);
    void vox_window_set_skip_taskbar(int64 handle, bool skip);
    void vox_window_set_click_through(int64 handle, bool through);

	// 剪贴板与拖放扩展事件
	void   vox_set_clipboard(string text);
	string vox_get_clipboard();
	string vox_get_drop_path();
	int    vox_get_any_key();

	// Gamepad
	int64  vox_joystick_create(int index);
	bool   vox_joystick_is_connected(int64 handle);
	string vox_joystick_get_name(int64 handle);
	bool   vox_joystick_get_button(int64 handle, int btn);
	double vox_joystick_get_axis(int64 handle, int axis);
	void   vox_joystick_rumble(int64 handle, double lowFreq, double highFreq, int durationMs);
	void   vox_joystick_destroy(int64 handle);

	// 鼠标按钮常量
	bool  vox_key_down(int keyCode);
	bool  vox_key_up(int keyCode);
	bool  vox_key_pressed(int keyCode);
	bool  vox_key_repeated(int keyCode);
	int   vox_mouse_x(int64 handle);
	int   vox_mouse_y(int64 handle);
	void  vox_mouse_set_pos(int64 handle, int x, int y);
	void  vox_mouse_show_cursor(bool show);
	void  vox_mouse_set_cursor(int cursorType);
	double vox_get_mouse_wheel_x();
    double vox_get_mouse_wheel_y();

	// 基础图元光栅化
	void  vox_draw_rect(int64 handle, int x, int y, int w, int h, int r, int g, int b, int a, bool fill, int thickness);
	void  vox_draw_round_rect(int64 handle, int x, int y, int w, int h, int radius, int r, int g, int b, int a, bool fill, int thickness);
	void  vox_draw_circle(int64 handle, int x, int y, int radius, int r, int g, int b, int a, bool fill, int thickness);
	void  vox_draw_ellipse(int64 handle, int x, int y, int rx, int ry, int r, int g, int b, int a, bool fill, int thickness);
	void  vox_draw_line(int64 handle, int x1, int y1, int x2, int y2, int r, int g, int b, int a, int thickness);
	void  vox_set_clip(int64 handle, int x, int y, int w, int h);
	void  vox_reset_clip(int64 handle);
	void  vox_draw_triangle(int64 handle, int x1, int y1, int x2, int y2, int x3, int y3, int r, int g, int b, int a, bool fill, int thickness);

	// 字体与文本测量
	int64 vox_font_create(string fontPathOrName, int size, bool bold, bool italic);
	void  vox_font_destroy(int64 fontHandle);
	int   vox_measure_text_width(int64 winHandle, string text, int64 fontHandle);
	int   vox_text_index_at_x(int64 winHandle, string text, int targetX, int64 fontHandle);
	void  vox_draw_text(int64 handle, string text, int x, int y, int r, int g, int b, int a, int64 fontHandle, bool colorEmoji = false);

	// 文本编辑基础
	int    vox_text_char_count(string str);
	string vox_text_slice(string str, int start, int end);
	string vox_text_insert(string str, int index, string insertText);
	string vox_text_erase(string str, int start, int end);
	int    vox_text_get_line_count(string text);
	string vox_text_get_line(string text, int lineIndex);

	// 撤销历史管理器
	int64  vox_history_create();
	void   vox_history_destroy(int64 id);
	void   vox_history_save(int64 id, string text, int cursor);
	bool   vox_history_can_undo(int64 id);
	bool   vox_history_can_redo(int64 id);
	string vox_history_undo_text(int64 id, string curText, int curCursor);
	int    vox_history_undo_cursor(int64 id);
	string vox_history_redo_text(int64 id, string curText, int curCursor);
	int    vox_history_redo_cursor(int64 id);

	// 图像
	int64 vox_image_load(string path);
	int   vox_image_get_width(int64 handle);
	int   vox_image_get_height(int64 handle);
	uint32 vox_image_get_pixel(int64 handle, int x, int y);
	void  vox_image_set_pixel(int64 handle, int x, int y, int r, int g, int b, int a);
	List<uint32> vox_image_get_pixels(int64 handle);
	bool  vox_image_set_pixels(int64 handle, List<uint32> pixels);
	int64 vox_image_crop(int64 handle, int x, int y, int w, int h);
	void  vox_image_destroy(int64 handle);
	void  vox_draw_image(int64 handle, int64 imgHandle, int x, int y, int w, int h);
	void  vox_draw_image_ex(int64 handle, int64 imgHandle, int x, int y, int w, int h, bool flipX, bool flipY, double angle);

	// SVG
	int64 vox_svg_load(string path);
	int   vox_svg_get_width(int64 handle);
	int   vox_svg_get_height(int64 handle);
	string vox_svg_get_raw_xml(int64 handle);
	int   vox_svg_get_element_count(int64 handle);
	void  vox_svg_destroy(int64 handle);
	void  vox_draw_svg(int64 handle, int64 svgHandle, int x, int y, int w, int h);
	void  vox_draw_svg_ex(int64 handle, int64 svgHandle, int x, int y, int w, int h, bool flipX, bool flipY, double angle);

	// 音频
	int64  vox_video_load(string path);
	void   vox_video_play(int64 handle, bool loop);
	void   vox_video_pause(int64 handle);
	void   vox_video_resume(int64 handle);
	void   vox_video_stop(int64 handle);
	void   vox_video_update(int64 handle);
	int    vox_video_get_width(int64 handle);
	int    vox_video_get_height(int64 handle);
	bool   vox_video_is_playing(int64 handle);
	void   vox_video_destroy(int64 handle);
	void   vox_draw_video(int64 winHandle, int64 videoHandle, int x, int y, int w, int h, int quality);
	int64  vox_video_get_frame(int64 handle);
	double vox_video_get_second(int64 handle);
	void   vox_video_goto(int64 handle, int64 pos, string type);
	void   vox_video_set_volume(int64 handle, double v);
	double vox_video_get_volume(int64 handle);
	void   vox_video_set_speed(int64 handle, double s);
	double vox_video_get_speed(int64 handle);
	double vox_video_get_duration(int64 handle);
	double vox_video_get_fps(int64 handle);
	bool   vox_video_get_loop(int64 handle);
	void   vox_video_set_loop(int64 handle, bool loop);
	int64  vox_video_get_frame_image(int64 handle);

	// Delta
	int64  vox_clock_create();
	void   vox_clock_destroy(int handle);
	void   vox_clock_reset(int handle);
	double vox_clock_tick(int handle, double target_fps);
}

/-
Returns the horizontal scroll offset (supports some side-wheel mice).
Returns:
 - double: horizontal wheel delta for the current frame
返回滚轮的水平偏移量（支持部分侧滚轮鼠标）。
返回：
 - double：当前帧的水平滚轮偏移量。
-/
double mouseWheelX() {
    return vox_get_mouse_wheel_x();
}

/-
Returns the vertical scroll offset (positive = up, negative = down).
Returns:
 - double: vertical wheel delta for the current frame
返回滚轮的垂直偏移量（正值向上，负值向下）。
返回：
 - double：当前帧的垂直滚轮偏移量。
-/
double mouseWheelY() {
    return vox_get_mouse_wheel_y();
}

/-
Quick check for whether the mouse is scrolling up.
Returns:
 - bool: true when this frame's vertical wheel delta is positive
快捷判断鼠标是否向上滚动。
返回：
 - bool：本帧垂直滚轮偏移量为正时返回 true。
-/
bool mouseWheelUp() {
    return vox_get_mouse_wheel_y() > 0.0;
}

/-
Quick check for whether the mouse is scrolling down.
Returns:
 - bool: true when this frame's vertical wheel delta is negative
快捷判断鼠标是否向下滚动。
返回：
 - bool：本帧垂直滚轮偏移量为负时返回 true。
-/
bool mouseWheelDown() {
    return vox_get_mouse_wheel_y() < 0.0;
}

// =========================================================================
// ============================= 基础结构体封装 =============================
// =========================================================================

/-
A small RGBA color holder with 0-255 channels.
Build one with `new Color(r, g, b, a)` or the `RGB` / `RGBA` helpers; the public fields are `r`, `g`, `b` and `a`.
一个简单的 RGBA 颜色容器，每个通道取 0-255。
用 `new Color(r, g, b, a)` 或 `RGB` / `RGBA` 辅助函数创建；公开字段是 `r`、`g`、`b`、`a`。
-/
struct Color {
	public int r;
	public int g;
	public int b;
	public int a;

	public void _init_() {
		self.r = 0; self.g = 0; self.b = 0; self.a = 255;
	}

	public void _init_(int r, int g, int b, int a=255) {
		self.r = r; self.g = g; self.b = b; self.a = a;
	}
}

/-
Builds an opaque color from an (r, g, b) tuple.
Args:
 - rgb (tuple[int, int, int]): channel values, 0-255
Returns:
 - Color: a new color with alpha 255
从一个 (r, g, b) 元组构造不透明颜色。
参数：
 - rgb (tuple[int, int, int])：通道值，0-255
返回：
 - Color：alpha 为 255 的新颜色
-/
Color RGB(int r, int g, int b) {
	return new Color(r, g, b, 255);
}

/-
Builds an opaque color from an (r, g, b) tuple.
Args:
 - rgb (tuple[int, int, int]): channel values, 0-255
Returns:
 - Color: a new color with alpha 255
从一个 (r, g, b) 元组构造不透明颜色。
参数：
 - rgb (tuple[int, int, int])：通道值，0-255
返回：
 - Color：alpha 为 255 的新颜色
-/
Color RGB(tuple[int, int, int] rgb) {
	return new Color(rgb[0], rgb[1], rgb[2]);
}

/-
Builds a color from an (r, g, b, a) tuple.
Args:
 - rgba (tuple[int, int, int, int]): channel and alpha values, 0-255
Returns:
 - Color: the new color
从一个 (r, g, b, a) 元组构造颜色。
参数：
 - rgba (tuple[int, int, int, int])：颜色和透明度值，0-255
返回：
 - Color：新颜色
-/
Color RGBA(int r, int g, int b, int a) {
	return new Color(r, g, b, a);
}

/-
Builds a color from an (r, g, b, a) tuple.
Args:
 - rgba (tuple[int, int, int, int]): channel and alpha values, 0-255
Returns:
 - Color: the new color
从一个 (r, g, b, a) 元组构造颜色。
参数：
 - rgba (tuple[int, int, int, int])：颜色和透明度值，0-255
返回：
 - Color：新颜色
-/
Color RGBA(tuple[int, int, int, int] rgba) {
	return new Color(rgba[0], rgba[1], rgba[2], rgba[3]);
}

/-
A font used for drawing text, with size and bold / italic options.
Create one with `new Font(pathOrName, size)`; pass a custom font file or "System" for the platform default. Its public fields `name`, `size`, `bold` and `italic` keep the settings you chose.
用于绘制文字的字体对象，可指定字号、粗体和斜体。
用 `new Font(pathOrName, size)` 创建；可以传自定义字体文件，也可以传 "System" 使用系统默认字体。公开字段 `name`、`size`、`bold`、`italic` 会保留你设置的参数。
-/
class Font {
	private int64 handle;
	public string name;
	public int size;
	public bool bold;
	public bool italic;

	public void _init_() {
		self.name = "System";  // 默认 System 字体；保持原样
		self.size = 18;
		self.bold = false;
		self.italic = false;
		self.handle = vox_font_create("", 18, false, false); // 延迟加载，或保持原样
	}

	public void _init_(string fontPathOrName, int size=18, bool bold=false, bool italic=false) {
		self.name = fontPathOrName;
		self.size = size;
		self.bold = bold;
		self.italic = italic;
		self.handle = vox_font_create(fontPathOrName, size, bold, italic);
	}

		/-
		Gets the native font handle.
		Returns:
		 - int64: native font handle, 0 when the font is empty
		返回底层字体句柄。
		返回：
		 - int64：字体句柄，空字体为 0
		-/
	public int64 getHandle() { return self.handle; }
		/-
		Gets the font size in points.
		Returns:
		 - int: the configured size (default 18)
		返回字号（磅）。
		返回：
		 - int：当前字号，默认 18
		-/
	public int getSize() { return self.size; }

		/-
		Resizes the native window.
		Args:
		 - width, height (int): new client size in pixels
		调整原生窗口大小。
		参数：
		 - width、height (int)：新的客户区像素尺寸
		-/
	public void setSize(int size) {
		if (size <= 0) { size = 18; }
		self.size = size;
		self.handle = vox_font_create(self.name, size, self.bold, self.italic);
	}

	/- Rebuild the native font with bold enabled or disabled. -/
	public void setBold(bool bold) {
		self.bold = bold;
		self.handle = vox_font_create(self.name, self.size, self.bold, self.italic);
	}

	/- Rebuild the native font with italic enabled or disabled. -/
	public void setItalic(bool italic) {
		self.italic = italic;
		self.handle = vox_font_create(self.name, self.size, self.bold, self.italic);
	}

	/- 字体名称 -/
	public string getName() { return self.name; }

	/-
	Releases this font's native resource and resets its handle to 0.
	释放当前字体的原生资源，并把句柄重置为 0。
	-/
	public void quit() {
		if (self.handle != 0) {
			vox_font_destroy(self.handle);
			self.handle = 0;
		}
	}
}

Font defaultFont = new Font();

// =========================================================================
// ============================= Gamepad / Joystick ========================
// =========================================================================

/-
A gamepad handle for reading buttons and axes and firing rumble.
Create one with `new Joystick(index)`; check `isConnected()` before reading inputs. Button and axis codes come from the JOY_* constants.
一个手柄对象，可读按钮、摇杆和触发震动 🎮
用 `new Joystick(index)` 创建；读取前先用 `isConnected()` 确认连接。按钮和轴的编号见 JOY_* 常量。
-/
class Joystick {
	private int64 handle;
	public int index;

	public void _init_(int index=0) {
		self.index = index;
		self.handle = vox_joystick_create(index);
	}

		/-
		Tells whether this gamepad is currently plugged in.
		Returns:
		 - bool: true when the gamepad is connected and usable
		判断手柄当前是否已连接。
		返回：
		 - bool：手柄已连接且可用时返回 true
		-/
	public bool isConnected() {
		if (self.handle != 0) return vox_joystick_is_connected(self.handle);
		return false;
	}

		/-
		Gets the gamepad's reported name.
		Returns:
		 - string: device name, or "Unknown" when it is not connected
		获取手柄上报的名称。
		返回：
		 - string：设备名称，未连接时返回 "Unknown"
		-/
	public string name() {
		if (self.handle != 0) return vox_joystick_get_name(self.handle);
		return "Unknown";
	}

		/-
		Reads a button as a pressed / released flag.
		Args:
		 - btnCode (int): one of the JOY_* button constants
		Returns:
		 - bool: true while the button is held
		读取某个按钮是否按下。
		参数：
		 - btnCode (int)：JOY_* 按钮常量之一
		返回：
		 - bool：按钮按住时返回 true
		-/
	public bool button(int btnCode) {
		if (self.handle != 0) return vox_joystick_get_button(self.handle, btnCode);
		return false;
	}

		/-
		Reads a stick or trigger axis.
		Args:
		 - axisCode (int): one of the JOY_AXIS_* constants
		Returns:
		 - double: axis value; sticks are usually -1.0 to 1.0, triggers 0.0 to 1.0
		读取摇杆或扳机轴的值。
		参数：
		 - axisCode (int)：JOY_AXIS_* 常量之一
		返回：
		 - double：轴的值；摇杆通常 -1.0 到 1.0，扳机通常 0.0 到 1.0
		-/
	public double axis(int axisCode) {
		if (self.handle != 0) return vox_joystick_get_axis(self.handle, axisCode);
		return 0.0;
	}

		/-
		Shakes the gamepad for a short while, if the device supports it.
		Args:
		 - lowFreq (double): low-frequency motor strength, 0.0 to 1.0
		 - highFreq (double): high-frequency motor strength, 0.0 to 1.0
		 - durationMs (int): how long to rumble, in milliseconds
		让手柄震动一小会儿（需要设备支持）。
		参数：
		 - lowFreq (double)：低频马达强度，0.0 到 1.0
		 - highFreq (double)：高频马达强度，0.0 到 1.0
		 - durationMs (int)：震动持续时间，毫秒
		-/
	public void rumble(double lowFreq=0.5, double highFreq=0.5, int durationMs=200) {
		if (self.handle != 0) vox_joystick_rumble(self.handle, lowFreq, highFreq, durationMs);
	}

	public void _del_() {
		if (self.handle != 0) {
			vox_joystick_destroy(self.handle);
			self.handle = 0;
		}
	}
}

// =========================================================================
// ============================ Window 窗口主对象 ==========================
// =========================================================================

/-
The main window: create it, draw into it, and close it when done.
Open one with `init(...)` or `new Window(width, height, title, iconPath, resizable)`. A typical frame polls messages, draws, then calls `update()`.
Raises:
 - SyntaxException: when the native window cannot be created
主窗口对象：创建窗口、往里绘制，结束时关闭。
用 `init(...)` 或 `new Window(width, height, title, iconPath, resizable)` 打开。一帧的典型流程是处理消息、绘制内容，再调用 `update()`。
异常：
 - SyntaxException：原生窗口创建失败时抛出
-/
class Window {
	private int64 handle;
	private int width;
	private int height;
	private string title;
	private bool closeOnEscape = true;

	public self _init_() {
		self.width = 800;
		self.height = 600;
		self.title = "Vox Window Application";
		self.handle = vox_window_create(self.width, self.height, self.title, "", true);
		if (self.handle == 0) {
		    raise SyntaxException("Failed to initialize Window context: SDL window creation failed (see stderr for SDL error)");
		}
	}

	public self _init_(int width=800, int height=600, string title="Vox Window Application", string iconPath="") {
		self.width = width;
		self.height = height;
		self.title = title;
		self.handle = vox_window_create(width, height, title, iconPath, true);
		if (self.handle == 0) {
			raise SyntaxException("Failed to initialize Window context.");
		}
	}

    public self _init_(int width=800, int height=600, string title="Vox Window Application", string iconPath = "", bool resizable) {
        self.width = width;
		self.height = height;
		self.title = title;
		self.handle = vox_window_create(self.width, self.height, self.title, iconPath, resizable);
		if (self.handle == 0) {
		    raise SyntaxException("Failed to initialize Window context: SDL window creation failed (see stderr for SDL error)");
		}
    }

	public self _init_(int width=800, int height=600, string title="Vox Window Application", bool resizable) {
        self.width = width;
		self.height = height;
		self.title = title;
		self.handle = vox_window_create(self.width, self.height, self.title, "", resizable);
		if (self.handle == 0) {
		    raise SyntaxException("Failed to initialize Window context: SDL window creation failed (see stderr for SDL error)");
		}
    }

	/- Wrap an existing native window handle without creating a new OS window. -/
	public self _init_(int64 handle, bool external) {
		self.handle = handle;
		self.width = 0;
		self.height = 0;
		self.title = "";
	}

		/-
		Gets the native window handle.
		Returns:
		 - int64: window handle, 0 when the window is not initialized
		返回底层窗口句柄。
		返回：
		 - int64：窗口句柄，未初始化时为 0
		-/
	public int64 getHandle() { return self.handle; }

	/- Gets the native OS window handle: HWND on Windows, NSWindow* on macOS, 0 elsewhere. -/
	public int64 getNativeHandle() { return vox_window_get_native_handle(self.handle); }

	/- Reads one pixel from the window frame buffer as a Color. Out-of-range coordinates return transparent black. -/
	public Color getPixel(int x, int y) {
		uint32 p = vox_window_get_pixel(self.handle, x, y);
		return new Color((int)(p & 255), (int)((p >> 8) & 255), (int)((p >> 16) & 255), (int)((p >> 24) & 255));
	}

	/- Writes one exact pixel (no blending, no clipping) into the window frame buffer. -/
	public void setPixel(int x, int y, Color color) {
		vox_window_set_pixel(self.handle, x, y, color.r, color.g, color.b, color.a);
	}

	/- Returns a snapshot of the whole window frame buffer. Each element is 0xAABBGGRR. -/
	public List<uint32> getRawPixels() { return vox_window_get_pixels(self.handle); }

	/- Replaces the whole window frame buffer; returns false when the list length is not width * height. -/
	public bool setRawPixels(List<uint32> pixels) { return vox_window_set_pixels(self.handle, pixels); }

		/-
		Gets the window width in pixels.
		Returns:
		 - int: window width
		返回窗口宽度（像素）。
		返回：
		 - int：窗口宽度
		-/
	public int getWidth() { return vox_window_get_width(self.handle); }
		/-
		Gets the window height in pixels.
		Returns:
		 - int: window height
		返回窗口高度（像素）。
		返回：
		 - int：窗口高度
		-/
	public int getHeight() { return vox_window_get_height(self.handle); }

		/-
		Resizes the native window.
		Args:
		 - width, height (int): new client size in pixels
		调整原生窗口大小。
		参数：
		 - width、height (int)：新的客户区像素尺寸
		-/
	public void setSize(int width, int height) {
		self.width = width;
		self.height = height;
		vox_window_set_size(self.handle, width, height);
	}

	/- 设置窗口最小尺寸；0 表示取消限制 -/
	public void setMinSize(int width, int height) {
		vox_window_set_min_size(self.handle, width, height);
	}

	/- 设置窗口最大尺寸；0 表示取消限制 -/
	public void setMaxSize(int width, int height) {
		vox_window_set_max_size(self.handle, width, height);
	}

	/- 一次设置最小和最大尺寸 -/
	public void setSizeLimits(int minWidth, int minHeight, int maxWidth, int maxHeight) {
		vox_window_set_min_size(self.handle, minWidth, minHeight);
		vox_window_set_max_size(self.handle, maxWidth, maxHeight);
	}

	/- 取消最小/最大尺寸限制 -/
	public void clearSizeLimits() {
		vox_window_set_min_size(self.handle, 0, 0);
		vox_window_set_max_size(self.handle, 0, 0);
	}

	public int getMinWidth() { return vox_window_get_min_width(self.handle); }
	public int getMinHeight() { return vox_window_get_min_height(self.handle); }
	public int getMaxWidth() { return vox_window_get_max_width(self.handle); }
	public int getMaxHeight() { return vox_window_get_max_height(self.handle); }

		/-
		Tells whether the user or system asked the window to close.
		Returns:
		 - bool: true when it is time to leave the main loop
		判断窗口是否被要求关闭（用户点关闭按钮或系统请求）。
		返回：
		 - bool：该退出主循环时返回 true
		-/
	public bool shouldClose() {
		if (self.handle == 0) return true;
		if (vox_window_poll_message(QUIT, self.handle)) return true;
		if (self.closeOnEscape && vox_key_pressed(KEY_ESCAPE)) return true;
		return vox_window_should_close(self.handle);
	}

		/-
		Allows the user to close the window by pressing Escape.
		Useful for borderless / taskbar-hidden desktop pets that have no close button.
		Args:
		 - enabled (bool): true to enable Escape-to-close

		允许用户按 Esc 关闭窗口（默认开启）。适合没有标题栏、没有任务栏按钮的桌宠窗口。
		参数：
		 - enabled (bool)：true 开启 Esc 关闭
		-/
	public void setCloseOnEscape(bool enabled) {
		self.closeOnEscape = enabled;
	}

	/- Enable or disable non-blocking native frame drag/resize (Windows). -/
	public void setNonBlockingFrame(bool enabled) {
		vox_window_set_manual_frame(self.handle, enabled);
	}

	public bool isDragging() {
		return vox_window_manual_dragging(self.handle);
	}

	public bool isResizing() {
		return vox_window_manual_resizing(self.handle);
	}

		/-
		Changes the window title shown in the title bar.
		Args:
		 - title (string): the new title text
		修改标题栏显示的文字。
		参数：
		 - title (string)：新的标题文字
		-/
	public void setTitle(string title) {
		self.title = title;
		vox_window_set_title(self.handle, title);
	}

	/- 修改窗口图标，支持 .ico / .png / .jpg -/
	public void setIcon(string iconPath) {
		vox_window_set_icon(self.handle, iconPath);
	}

		/-
		Switches between fullscreen and windowed mode.
		Args:
		 - fullscreen (bool): true for fullscreen, false to return to a window
		在独占全屏和窗口模式之间切换。
		参数：
		 - fullscreen (bool)：true 进入全屏，false 回到窗口
		-/
	public void setFullscreen(bool fullscreen) {
		vox_window_set_fullscreen(self.handle, fullscreen);
	}

		/-
		Hides the window without closing it.
		隐藏窗口，但不关闭它。
		-/
	public void hide() {
        vox_window_hide(self.handle);
    }
    
		/-
		Shows a window that was hidden with `hide()`.
		重新显示被 `hide()` 隐藏的窗口。
		-/
    public void show() {
        vox_window_show(self.handle);
    }
    
		/-
		Checks whether the window is currently hidden.
		Returns:
		 - bool: true when the window is hidden
		判断窗口当前是否隐藏。
		返回：
		 - bool：窗口隐藏时返回 true
		-/
    public bool isHidden() {
        return vox_window_is_hidden(self.handle);
    }
    
		/-
		Moves the window to a screen position.
		Args:
		 - x, y (int): new top-left position in screen pixels
		把窗口移动到屏幕上的指定位置。
		参数：
		 - x、y (int)：新的左上角屏幕坐标（像素）
		-/
    public void setPos(int x, int y) {
        vox_window_set_pos(self.handle, x, y);
    }

		/-
		Shows or hides the native title bar without destroying the window.
		Args:
		 - visible (bool): true to show the title bar, false to hide it
		显示或隐藏原生标题栏（窗口本身仍存在）。
		参数：
		 - visible (bool)：true 显示标题栏，false 隐藏
		-/
	public void setTitleBarVisible(bool visible) {
		vox_window_set_titlebar_visible(self.handle, visible);
	}

		/-
		Shows or hides the window border/frame (a simpler alternative to setTitleBarVisible).
		Args:
		 - bordered (bool): true for a bordered window
		显示或隐藏窗口边框（比 setTitleBarVisible 更彻底）。
		参数：
		 - bordered (bool)：true 显示边框
		-/
	public void setBordered(bool bordered) {
		vox_window_set_bordered(self.handle, bordered);
	}

		/-
		Keeps the window above normal windows.
		Args:
		 - on (bool): true to enable always-on-top
		让窗口保持在其他普通窗口上方。
		参数：
		 - on (bool)：true 开启置顶
		-/
	public void setAlwaysOnTop(bool on) {
		vox_window_set_always_on_top(self.handle, on);
	}

		/-
		Sets the window opacity.
		Args:
		 - opacity (double): 0.0 (fully transparent) to 1.0 (opaque)
		设置窗口不透明度。
		参数：
		 - opacity (double)：0.0（全透明）到 1.0（不透明）
		-/
	public void setOpacity(double opacity) {
		vox_window_set_opacity(self.handle, opacity);
	}

		/-
		Enables or disables user resizing.
		Args:
		 - resizable (bool): true to allow native resizing
		开启或关闭用户拖拽缩放。
		参数：
		 - resizable (bool)：true 允许缩放
		-/
	public void setResizable(bool resizable) {
		vox_window_set_resizable(self.handle, resizable);
	}

		/-
		Hides or restores the taskbar button (Windows).
		Args:
		 - skip (bool): true to remove the taskbar button
		隐藏或恢复任务栏按钮（Windows）。
		参数：
		 - skip (bool)：true 隐藏任务栏按钮
		-/
	public void setSkipTaskbar(bool skip) {
		vox_window_set_skip_taskbar(self.handle, skip);
	}

		/-
		Makes the window ignore mouse input (click-through), useful for desktop pets.
		Args:
		 - through (bool): true to pass clicks through the window
		让窗口忽略鼠标点击（点击穿透），适合桌宠。
		参数：
		 - through (bool)：true 让点击穿透
		-/
	public void setClickThrough(bool through) {
		vox_window_set_click_through(self.handle, through);
	}

		/-
		Checks whether the window is fullscreen.
		Returns:
		 - bool: true in fullscreen mode
		判断窗口是否处于全屏。
		返回：
		 - bool：全屏时返回 true
		-/
	public bool isFullscreen() {
		return vox_window_is_fullscreen(self.handle);
	}

		/-
		Paints the whole window with one color, usually to clear the frame. Alpha is forced fully opaque.
		Args:
		 - color (Color): background color to fill with
		用纯色铺满整个窗口，通常用来清屏。颜色的 alpha 会被强制为完全不透明。
		参数：
		 - color (Color)：填充用的背景色
		-/
	public void fill(Color color) {
		vox_window_fill(self.handle, color.r, color.g, color.b, color.a);
	}

		/-
		Updates the drawable frame from the decoder; call it every frame before drawing.
		从解码线程取最新一帧供绘制；绘制前每帧调用一次。
		-/
	public void update() {
		vox_window_update(self.handle);
	}

	/-
	Closes this window and releases its native resource.
	Use window.quit() (the free function) to close the whole window system.
	关闭当前窗口并释放其原生资源。
	关闭整个窗口系统请用顶层函数 window.quit()。
	-/
	public void quit() {
		if (self.handle != 0) {
			vox_window_close(self.handle);
			self.handle = 0;
		}
	}

		/-
		Another name for `quit()`, closing the window.
		`quit()` 的别名，关闭窗口。
		-/
	public void close() {
		self.quit();
	}
}

// =========================================================================
// ============================== 图像与媒体 ==============================
// =========================================================================

/-
A bitmap image that can be drawn into a window.
Load with `new Image("path.png")` or a `File` object, then draw with `draw.image(win, img, x, y, w, h)`. A width or height of 0 keeps the natural size.
Raises:
 - FileNotFoundException: when the image path cannot be loaded
一张可以绘制到窗口里的位图图片。
用 `new Image("path.png")` 或 `File` 对象加载，再用 `draw.image(win, img, x, y, w, h)` 绘制。宽或高传 0 表示保持原始尺寸。
异常：
 - FileNotFoundException：图片路径无法加载时抛出
-/
class Image {
	private int64 handle;

		/-
		When true, the SVG is mirrored horizontally when drawn.
		为 true 时，绘制时水平镜像这张 SVG。
		-/
	public bool flipX = false;
		/-
		When true, the SVG is mirrored vertically when drawn.
		为 true 时，绘制时垂直镜像这张 SVG。
		-/
	public bool flipY = false;
		/-
		Clockwise rotation in degrees, around the center of the draw rectangle.
		顺时针旋转角度（度），围绕绘制矩形的中心旋转。
		-/
	public double angle = 0.0;

	public void _init_() { self.handle = 0; }
	public void _init_(int64 handle) { self.handle = handle; }
	public void _init_(string path) {
		self.handle = vox_image_load(path);
		if (self.handle == 0) {
			raise FileNotFoundException("Cannot load image: " + path);
		}
	}
	public void _init_(File file) {
		self._init_(file.path());
	}
	public string _string_() return $"Image(handle={self.getHandle()})";

		/-
		Gets the native image handle.
		Returns:
		 - int64: native image handle, 0 when the image is empty
		返回底层图片句柄。
		返回：
		 - int64：图片句柄，空图片为 0
		-/
	public int64 getHandle() { return self.handle; }
		/-
		Gets the image width in pixels.
		Returns:
		 - int: image width
		返回图片宽度（像素）。
		返回：
		 - int：图片宽度
		-/
	public int getWidth() { return vox_image_get_width(self.handle); }
		/-
		Gets the image height in pixels.
		Returns:
		 - int: image height
		返回图片高度（像素）。
		返回：
		 - int：图片高度
		-/
	public int getHeight() { return vox_image_get_height(self.handle); }

	/- Reads an exact pixel from the CPU image as a Color. Out-of-range coordinates return transparent black. -/
	public Color getPixel(int x, int y) {
		uint32 p = vox_image_get_pixel(self.handle, x, y);
		return new Color((int)(p & 255), (int)((p >> 8) & 255), (int)((p >> 16) & 255), (int)((p >> 24) & 255));
	}

	/- Writes an exact pixel and rebuilds the mip maps. -/
	public void setPixel(int x, int y, Color color) {
		vox_image_set_pixel(self.handle, x, y, color.r, color.g, color.b, color.a);
	}

	/- Returns a snapshot of the CPU pixel buffer. Each element is 0xAABBGGRR. -/
	public List<uint32> getRawPixels() { return vox_image_get_pixels(self.handle); }

	/- Replaces all pixels exactly; returns false when the list length is not width * height. -/
	public bool setRawPixels(List<uint32> pixels) { return vox_image_set_pixels(self.handle, pixels); }

		/-
		Crops a region of this image into a new Image.
		Args:
		 - x, y (int): top-left corner of the region
		 - width, height (int): size of the region
		Returns:
		 - Image: a new cropped image; empty when this image has no handle
		裁剪当前图片的指定区域，返回新的 Image 实例。
		参数：
		 - x、y (int)：裁剪区域左上角
		 - width、height (int)：裁剪区域的宽高
		返回：
		 - Image：裁剪后的新图片；当前图片为空时返回空图片
		-/
	public Image crop(int x, int y, int width, int height) {
		if (self.handle == 0) return new Image();
		int64 newHandle = vox_image_crop(self.handle, x, y, width, height);
		return new Image(newHandle);
	}

		/-
		Crops a region and returns it as a new Image; same as `crop`.
		裁剪当前图片的指定区域并返回新的 Image 实例，等同于 `crop`。
		-/
	public Image slice(int x, int y, int width, int height) {
		return self.crop(x, y, width, height);
	}

		/-
		Crops this image in place and replaces its own pixels.
		Args:
		 - x, y (int): top-left corner of the region
		 - width, height (int): size of the region
		原地裁剪并直接修改自身。
		参数：
		 - x、y (int)：裁剪区域左上角
		 - width、height (int)：裁剪区域的宽高
		-/
	public void cropSelf(int x, int y, int width, int height) {
		if (self.handle == 0) return;
		int64 newHandle = vox_image_crop(self.handle, x, y, width, height);
		if (newHandle != 0) {
			vox_image_destroy(self.handle);
			self.handle = newHandle;
		}
	}

		/-
		In-place crop; same as `cropSelf`.
		原地裁剪并直接修改自身，等同于 `cropSelf`。
		-/
	public void sliceSelf(int x, int y, int width, int height) {
		self.cropSelf(x, y, width, height);
	}

	/-
	Releases this image's native resource and resets its handle to 0.
	释放当前图片的原生资源，并把句柄重置为 0。
	-/
	public void quit() {
		if (self.handle != 0) {
			vox_image_destroy(self.handle);
			self.handle = 0;
		}
	}
}

/-
A vector SVG image that stays sharp when scaled.
Load with `new SVG("path.svg")` or a `File` object, then draw with `draw.svg(win, svg, x, y, w, h)`.
Raises:
 - FileNotFoundException: when the SVG path cannot be loaded
一张矢量 SVG 图片，缩放后依然清晰。
用 `new SVG("path.svg")` 或 `File` 对象加载，再用 `draw.svg(win, svg, x, y, w, h)` 绘制 ✨
异常：
 - FileNotFoundException：SVG 路径无法加载时抛出
-/
class SVG {
	private int64 handle;

		/-
		When true, the SVG is mirrored horizontally when drawn.
		为 true 时，绘制时水平镜像这张 SVG。
		-/
	public bool flipX = false;
		/-
		When true, the SVG is mirrored vertically when drawn.
		为 true 时，绘制时垂直镜像这张 SVG。
		-/
	public bool flipY = false;
		/-
		Clockwise rotation in degrees, around the center of the draw rectangle.
		顺时针旋转角度（度），围绕绘制矩形的中心旋转。
		-/
	public double angle = 0.0;

	public void _init_() { self.handle = 0; }
	public void _init_(string path) {
		self.handle = vox_svg_load(path);
		if (self.handle == 0) {
			raise FileNotFoundException("Cannot load SVG: " + path);
		}
	}
	public void _init_(File file) {
		self._init_(file.path());
	}

		/-
		Gets the native SVG handle.
		Returns:
		 - int64: native SVG handle, 0 when the SVG is empty
		返回底层SVG句柄。
		返回：
		 - int64：SVG句柄，空SVG为 0
		-/
	public int64 getHandle() { return self.handle; }
		/-
		Gets the SVG width in pixels.
		Returns:
		 - int: SVG width
		返回SVG宽度（像素）。
		返回：
		 - int：SVG宽度
		-/
	public int getWidth() { return vox_svg_get_width(self.handle); }
		/-
		Gets the SVG height in pixels.
		Returns:
		 - int: SVG height
		返回SVG高度（像素）。
		返回：
		 - int：SVG高度
		-/
	public int getHeight() { return vox_svg_get_height(self.handle); }

	/- Returns the original SVG XML source. -/
	public string getRawXml() { return vox_svg_get_raw_xml(self.handle); }

	/- Returns the number of parsed SVG elements. -/
	public int getElementCount() { return vox_svg_get_element_count(self.handle); }

	/-
	Releases this SVG's native resource and resets its handle to 0.
	释放当前 SVG 的原生资源，并把句柄重置为 0。
	-/
	public void quit() {
		if (self.handle != 0) {
			vox_svg_destroy(self.handle);
			self.handle = 0;
		}
	}
}


/-
A video player that can be drawn inside the window.
Load with `new Video(file)` (a `File` object), start with `play()`, call `update()` each frame, then draw with `draw.video(win, vid, x, y, w, h)`.
Raises:
 - FileNotFoundException: when the video file cannot be opened
一个可以绘制到窗口里的视频播放器。
用 `new Video(file)`（`File` 对象）加载，`play()` 开始播放，每帧调用 `update()` 推进，再用 `draw.video(win, vid, x, y, w, h)` 绘制。
异常：
 - FileNotFoundException：视频文件无法打开时抛出
-/
class Video {
	private int64 handle;

	public void _init_() { self.handle = 0; }
	public void _init_(File file) {
		self.handle = vox_video_load(file.path());
		if (self.handle == 0) {
			raise FileNotFoundException("Cannot load video: " + file.path());
		}
	}

		/-
		Gets the native video handle.
		Returns:
		 - int64: video handle, 0 when the video is empty
		返回底层视频句柄。
		返回：
		 - int64：视频句柄，空视频为 0
		-/
	public int64 getHandle() { return self.handle; }
		/-
		Starts playback from the current position.
		Args:
		 - loop (bool): true restarts automatically when the video ends
		从当前位置开始播放。
		参数：
		 - loop (bool)：true 表示播完后自动从头循环
		-/
	public void play(bool loop=false) { vox_video_play(self.handle, loop); }
		/-
		Pauses playback and keeps the current position.
		暂停播放，保留当前位置。
		-/
	public void pause() { vox_video_pause(self.handle); }
		/-
		Resumes playback after `pause()`.
		在 `pause()` 之后继续播放。
		-/
	public void resume() { vox_video_resume(self.handle); }
		/-
		Stops playback and clears the paused state; the position is kept.
		停止播放并清除暂停状态，播放位置保留。
		-/
	public void stop() { vox_video_stop(self.handle); }
		/-
		Updates the drawable frame from the decoder; call it every frame before drawing.
		从解码线程取最新一帧供绘制；绘制前每帧调用一次。
		-/
	public void update() { vox_video_update(self.handle); }
		/-
		Gets the video width in pixels.
		Returns:
		 - int: video width
		返回视频宽度（像素）。
		返回：
		 - int：视频宽度
		-/
	public int getWidth() { return vox_video_get_width(self.handle); }
		/-
		Gets the video height in pixels.
		Returns:
		 - int: video height
		返回视频高度（像素）。
		返回：
		 - int：视频高度
		-/
	public int getHeight() { return vox_video_get_height(self.handle); }
		/-
		Checks whether the video is currently playing.
		Returns:
		 - bool: true while the video plays
		判断视频当前是否正在播放。
		返回：
		 - bool：正在播放时返回 true
		-/
	public bool isPlaying() { return vox_video_is_playing(self.handle); }

		/-
		Gets the approximate current frame index.
		Returns:
		 - int: frame number derived from the playback time
		获取当前大约的帧号。
		返回：
		 - int：根据播放时间推算的帧号
		-/
	public int getFrame() {
        return vox_video_get_frame(self.handle);
    }

		/-
		Gets the current playback position in seconds.
		Returns:
		 - double: position in seconds
		获取当前播放位置（秒）。
		返回：
		 - double：以秒为单位的位置
		-/
    public double getSecond() {
        return vox_video_get_second(self.handle);
    }

		/-
		Jumps to a frame or a time position.
		Args:
		 - pos (int): frame number, or seconds when type is "second" / "s"
		 - type (string): "frame" (default), "second" or "s"
		跳到指定帧或时间点。
		参数：
		 - pos (int)：帧号；type 为 "second" / "s" 时表示秒数
		 - type (string)："frame"（默认）、"second" 或 "s"
		-/
    public void goto(int pos, string type -> edit.Literal["frame", "second", "s"] & edit.Equal["frame", "second", "s"] = "frame") {
        vox_video_goto(self.handle, pos, type);
    }

		/-
		Sets the playback volume.
		Args:
		 - v (double): 0.0 = mute, 1.0 = original volume; can exceed 1.0 (clamped to 4.0)
		设置播放音量。
		参数：
		 - v (double)：0.0 静音，1.0 原始音量；可以超过 1.0（上限 4.0）
		-/
	public void setVolume(double v) {
        vox_video_set_volume(self.handle, v);
    }

		/-
		Gets the current playback volume.
		Returns:
		 - double: volume multiplier, 1.0 = original
		获取当前播放音量。
		返回：
		 - double：音量倍数，1.0 为原始音量
		-/
    public double getVolume() {
        return vox_video_get_volume(self.handle);
    }

		/-
		Sets playback speed; the pitch changes with it, like a tape.
		Args:
		 - s (double): 0.1 to 8.0, 1.0 = normal speed
		设置播放速度，音调会随之变化（类似磁带快进）。
		参数：
		 - s (double)：0.1 到 8.0，1.0 为原速
		-/
    public void setSpeed(double s) {
        vox_video_set_speed(self.handle, s);
    }

		/-
		Gets the current playback speed.
		Returns:
		 - double: speed multiplier, 1.0 = normal
		获取当前播放速度。
		返回：
		 - double：速度倍数，1.0 为原速
		-/
    public double getSpeed() {
        return vox_video_get_speed(self.handle);
    }

	/- Returns the video duration in seconds. -/
	public double getDuration() { return vox_video_get_duration(self.handle); }

	/- Returns the video frame rate. -/
	public double getFPS() { return vox_video_get_fps(self.handle); }

	/- Returns whether looping is enabled. -/
	public bool isLoop() { return vox_video_get_loop(self.handle); }

	/- Enables or disables looping. -/
	public void setLoop(bool loop) { vox_video_set_loop(self.handle, loop); }

	/- Copies the current decoded frame into a new Image (exact pixels, no scaling). -/
	public Image getFrameImage() { return new Image(vox_video_get_frame_image(self.handle)); }

	public void _del_() {
		// cleanup
		if (self.handle != 0) {
			vox_video_destroy(self.handle);
			self.handle = 0;
		}
	}
}

// =========================================================================
// ============================= 绘图静态 API (Draw) ========================
// =========================================================================

/-
Static drawing helpers for shapes, text and media; use the ready-made `draw` instance.
Every method takes the target `Window` first. Coordinates are pixels; `fill` and `thickness` control filling and outline width 🎨
静态绘图工具集：图形、文字和媒体；直接用现成的 `draw` 实例即可。
所有方法的第一个参数都是目标 `Window`。坐标单位为像素，`fill` 和 `thickness` 控制填充与线宽。
-/
class Draw {
		/-
		Draws a rectangle.
		Args:
		 - win (Window): target window
		 - x, y (int): top-left corner
		 - w, h (int): width and height
		 - color (Color): stroke or fill color
		 - fill (bool): true to fill, false to outline
		 - thickness (int): outline width when not filled
		画一个矩形。
		参数：
		 - win (Window)：目标窗口
		 - x、y (int)：左上角坐标
		 - w、h (int)：宽和高
		 - color (Color)：填充或描边颜色
		 - fill (bool)：true 填充，false 描边
		 - thickness (int)：描边时的线宽
		-/
	public static void rect(Window win, int x, int y, int w, int h, Color color, bool fill=true, int thickness=1) {
		vox_draw_rect(win.getHandle(), x, y, w, h, color.r, color.g, color.b, color.a, fill, thickness);
	}

		/-
		Draws a rectangle with rounded corners.
		Args:
		 - win (Window): target window
		 - x, y (int): top-left corner
		 - w, h (int): width and height
		 - radius (int): corner radius in pixels
		 - color (Color): fill or stroke color
		 - fill (bool): true to fill, false to outline
		 - thickness (int): outline width when not filled
		画一个圆角矩形。
		参数：
		 - win (Window)：目标窗口
		 - x、y (int)：左上角坐标
		 - w、h (int)：宽和高
		 - radius (int)：圆角半径（像素）
		 - color (Color)：填充或描边颜色
		 - fill (bool)：true 填充，false 描边
		 - thickness (int)：描边时的线宽
		-/
	public static void roundRect(Window win, int x, int y, int w, int h, int radius, Color color, bool fill=true, int thickness=1) {
		vox_draw_round_rect(win.getHandle(), x, y, w, h, radius, color.r, color.g, color.b, color.a, fill, thickness);
	}

		/-
		Draws a circle.
		Args:
		 - win (Window): target window
		 - x, y (int): center point
		 - radius (int): circle radius
		 - color (Color): fill or stroke color
		 - fill (bool): true to fill, false to outline
		 - thickness (int): outline width when not filled
		画一个圆。
		参数：
		 - win (Window)：目标窗口
		 - x、y (int)：圆心坐标
		 - radius (int)：圆的半径
		 - color (Color)：填充或描边颜色
		 - fill (bool)：true 填充，false 描边
		 - thickness (int)：描边时的线宽
		-/
	public static void circle(Window win, int x, int y, int radius, Color color, bool fill=true, int thickness=1) {
		vox_draw_circle(win.getHandle(), x, y, radius, color.r, color.g, color.b, color.a, fill, thickness);
	}

		/-
		Draws an ellipse centered at (x, y) with horizontal radius rx and vertical radius ry.
		Args:
		 - win (Window): target window
		 - x, y (int): center point
		 - rx, ry (int): horizontal and vertical radii in pixels
		 - color (Color): fill or stroke color
		 - fill (bool): true to fill, false to outline
		 - thickness (int): outline width when not filled
		画一个椭圆，圆心在 (x, y)，水平半径为 rx，垂直半径为 ry。
		参数：
		 - win (Window)：目标窗口
		 - x、y (int)：椭圆中心坐标
		 - rx、ry (int)：水平和垂直半径（像素）
		 - color (Color)：填充或描边颜色
		 - fill (bool)：true 填充，false 描边
		 - thickness (int)：描边时的线宽
		-/
	public static void ellipse(Window win, int x, int y, int rx, int ry, Color color, bool fill=true, int thickness=1) {
		vox_draw_ellipse(win.getHandle(), x, y, rx, ry, color.r, color.g, color.b, color.a, fill, thickness);
	}

		/-
		Draws a straight line between two points.
		Args:
		 - win (Window): target window
		 - x1, y1 (int): start point
		 - x2, y2 (int): end point
		 - color (Color): line color
		 - thickness (int): line width
		画一条两点之间的直线。
		参数：
		 - win (Window)：目标窗口
		 - x1、y1 (int)：起点
		 - x2、y2 (int)：终点
		 - color (Color)：线条颜色
		 - thickness (int)：线宽
		-/
	public static void line(Window win, int x1, int y1, int x2, int y2, Color color, int thickness=1) {
		vox_draw_line(win.getHandle(), x1, y1, x2, y2, color.r, color.g, color.b, color.a, thickness);
	}

		/-
		Overload 3: draws text with a specific font and optional color emoji.
		Args:
		 - win (Window): target window
		 - text (string): text to draw
		 - x, y (int): where to draw
		 - color (Color): text color
		 - font (Font): font to use
		 - colorEmoji (bool): true renders emoji in color
		重载 3：使用指定字体，并可开启彩色 Emoji（关键场景）。
		参数：
		 - win (Window)：目标窗口
		 - text (string)：要绘制的文字
		 - x、y (int)：绘制位置
		 - color (Color)：文字颜色
		 - font (Font)：使用的字体
		 - colorEmoji (bool)：true 时彩色渲染 Emoji
		-/
	public static void text(Window win, string text, int x, int y, Color color, bool colorEmoji = false) {
		vox_draw_text(win.getHandle(), text, x, y, color.r, color.g, color.b, color.a, defaultFont.getHandle(), colorEmoji);
	}

	// Dict 不是 string；给出 Vox 异常而不是 g++ 的 no matching function。
	public static void text(Window win, Dict<string, string> value, int x, int y, Color color, bool colorEmoji = false) {
		raise TypeException("draw.text() second argument must be 'string', got 'Dict<string,string>'; index the dictionary first. ^^");
	}

		/-
		Overload 3: draws text with a specific font and optional color emoji.
		Args:
		 - win (Window): target window
		 - text (string): text to draw
		 - x, y (int): where to draw
		 - color (Color): text color
		 - font (Font): font to use
		 - colorEmoji (bool): true renders emoji in color
		重载 3：使用指定字体，并可开启彩色 Emoji（关键场景）。
		参数：
		 - win (Window)：目标窗口
		 - text (string)：要绘制的文字
		 - x、y (int)：绘制位置
		 - color (Color)：文字颜色
		 - font (Font)：使用的字体
		 - colorEmoji (bool)：true 时彩色渲染 Emoji
		-/
	public static void text(Window win, string text, int x, int y, Color color, Font font) {
		vox_draw_text(win.getHandle(), text, x, y, color.r, color.g, color.b, color.a, font.getHandle(), false);
	}

		/-
		Overload 3: draws text with a specific font and optional color emoji.
		Args:
		 - win (Window): target window
		 - text (string): text to draw
		 - x, y (int): where to draw
		 - color (Color): text color
		 - font (Font): font to use
		 - colorEmoji (bool): true renders emoji in color
		重载 3：使用指定字体，并可开启彩色 Emoji（关键场景）。
		参数：
		 - win (Window)：目标窗口
		 - text (string)：要绘制的文字
		 - x、y (int)：绘制位置
		 - color (Color)：文字颜色
		 - font (Font)：使用的字体
		 - colorEmoji (bool)：true 时彩色渲染 Emoji
		-/
	public static void text(Window win, string text, int x, int y, Color color, Font font, bool colorEmoji) {
		vox_draw_text(win.getHandle(), text, x, y, color.r, color.g, color.b, color.a, font.getHandle(), colorEmoji);
	}

		/-
		Draws a triangle from three corner points.
		Args:
		 - win (Window): target window
		 - pos1, pos2, pos3 (tuple[int, int]): the three corners
		 - color (Color): fill or stroke color
		 - fill (bool): true to fill, false to outline
		 - thickness (int): outline width when not filled
		用三个顶点画一个三角形。
		参数：
		 - win (Window)：目标窗口
		 - pos1、pos2、pos3 (tuple[int, int])：三个顶点
		 - color (Color)：填充或描边颜色
		 - fill (bool)：true 填充，false 描边
		 - thickness (int)：描边时的线宽
		-/
	public static void triangle(Window win, tuple[int, int] pos1, tuple[int, int] pos2, tuple[int, int] pos3, Color color, bool fill, int thickness=3) {
		vox_draw_triangle(win.getHandle(), pos1[0], pos1[1], pos2[0], pos2[1], pos3[0], pos3[1], color.r, color.g, color.b, color.a, fill, thickness);
	}

		/-
		Measures text width with a specific font.
		Args:
		 - win (Window): target window
		 - text (string): text to measure
		 - font (Font): font to use
		Returns:
		 - int: width in pixels
		用指定字体测量文字宽度。
		参数：
		 - win (Window)：目标窗口
		 - text (string)：要测量的文字
		 - font (Font)：使用的字体
		返回：
		 - int：宽度（像素）
		-/
	public static int measureText(Window win, string text) {
		return vox_measure_text_width(win.getHandle(), text, defaultFont.getHandle());
	}

		/-
		Measures text width with a specific font.
		Args:
		 - win (Window): target window
		 - text (string): text to measure
		 - font (Font): font to use
		Returns:
		 - int: width in pixels
		用指定字体测量文字宽度。
		参数：
		 - win (Window)：目标窗口
		 - text (string)：要测量的文字
		 - font (Font)：使用的字体
		返回：
		 - int：宽度（像素）
		-/
	public static int measureText(Window win, string text, Font font) {
		return vox_measure_text_width(win.getHandle(), text, font.getHandle());
	}

	/-
	Draws an Image, honoring its `flipX`, `flipY` and `angle` fields.
	Args:
	 - win (Window): target window
	 - img (Image?): image to draw; null is ignored
	 - x, y (int): top-left corner
	 - w, h (int): draw size; 0 keeps the natural size
	绘制 Image，并自动应用其 `flipX`、`flipY` 和 `angle` 设置。
	参数：
	 - win (Window)：目标窗口
	 - img (Image?)：要绘制的图片；为 null 时跳过
	 - x、y (int)：左上角坐标
	 - w、h (int)：绘制尺寸；为 0 保持原始尺寸
	-/
	public static void image(Window win, Image? img, int x, int y, int w=0, int h=0) {
		if (img) vox_draw_image_ex(win.getHandle(), img.getHandle(), x, y, w, h, img.flipX, img.flipY, img.angle);
	}

	/-
	Draws an SVG, honoring its `flipX`, `flipY` and `angle` fields.
	Args:
	 - win (Window): target window
	 - svgObj (SVG?): SVG to draw; null is ignored
	 - x, y (int): top-left corner
	 - w, h (int): draw size; 0 keeps the natural size
	绘制 SVG，并自动应用其 `flipX`、`flipY` 和 `angle` 设置。
	参数：
	 - win (Window)：目标窗口
	 - svgObj (SVG?)：要绘制的 SVG；为 null 时跳过
	 - x、y (int)：左上角坐标
	 - w、h (int)：绘制尺寸；为 0 保持原始尺寸
	-/
	public static void svg(Window win, SVG? svgObj, int x, int y, int w=0, int h=0) {
		if (svgObj) vox_draw_svg_ex(win.getHandle(), svgObj.getHandle(), x, y, w, h, svgObj.flipX, svgObj.flipY, svgObj.angle);
	}

		/-
		Draws the current video frame inside the window.
		Args:
		 - win (Window): target window
		 - vid (Video): video to draw
		 - x, y (int): top-left corner
		 - w, h (int): draw size; 0 keeps the natural size
		 - quality (int): sampling quality, 1-100 (100 = best, default)
		绘制视频的当前帧。
		参数：
		 - win (Window)：目标窗口
		 - vid (Video)：要绘制的视频
		 - x、y (int)：左上角坐标
		 - w、h (int)：绘制尺寸；传 0 保持原始尺寸
		 - quality (int)：采样画质，1-100（100 最高，默认）
		-/
	public static void video(Window win, Video vid, int x, int y, int w=0, int h=0, int quality = 100) {
		vox_draw_video(win.getHandle(), vid.getHandle(), x, y, w, h, quality);
	}

		/-
		Restricts drawing to a rectangle until `resetClip()` is called.
		Args:
		 - win (Window): target window
		 - x, y (int): clip rectangle top-left
		 - w, h (int): clip size
		把绘制限制在一个矩形内，直到调用 `resetClip()`。
		参数：
		 - win (Window)：目标窗口
		 - x、y (int)：裁剪矩形左上角
		 - w、h (int)：裁剪区域大小
		-/
	public static void setClip(Window win, int x, int y, int w, int h) {
		vox_set_clip(win.getHandle(), x, y, w, h);
	}

		/-
		Removes the clip set by `setClip()`.
		取消 `setClip()` 设置的裁剪区域。
		-/
	public static void resetClip(Window win) {
		vox_reset_clip(win.getHandle());
	}
}

Draw draw = new Draw();

/-
A frame clock for delta time and frame limiting.
Call `tick()` once per loop; it returns the seconds since the previous call.
用于帧间隔和限帧的时钟。
每轮循环调用一次 `tick()`，返回距离上次调用的秒数。
-/
class Clock {

    int64 handle;

    public self _init_() {
        self.handle = vox_clock_create();
    }

    public void _del_() {
        vox_clock_destroy(self.handle);
    }

		/-
		Restarts the clock from zero, e.g. after a pause or a level change.
		把时钟重置为零，例如暂停或切换关卡之后。
		-/
    public void reset() {
        vox_clock_reset(self.handle);
    }

		/-
		Returns seconds since the last tick and can limit the frame rate.
		Args:
		 - targetFps (double): 0.0 = uncapped; e.g. 60 caps the loop at 60 FPS
		Returns:
		 - double: delta time in seconds
		返回距离上次 tick 的秒数，并可限制帧率。
		参数：
		 - targetFps (double)：0.0 表示不限帧；传 60 则限制在 60 帧
		返回：
		 - double：以秒为单位的帧间隔
		-/
    public double tick(double targetFps=0.0) {
        return vox_clock_tick(self.handle, targetFps);
    }
}

// =========================================================================
// ============================ 布局辅助函数 =============================
// =========================================================================

/-
Opens a new window in one call.
Args:
 - width, height (int): window size in pixels (default 800 x 600)
 - title (string): window title
 - iconPath (string): optional icon file; empty uses the default
 - resizable (bool): whether the user can resize the window
Returns:
 - Window: the created window
一行代码打开一个新窗口。
参数：
 - width、height (int)：窗口大小（像素），默认 800 x 600
 - title (string)：窗口标题
 - iconPath (string)：可选图标路径，留空用默认图标
 - resizable (bool)：是否允许用户调整窗口大小
返回：
 - Window：创建好的窗口
-/
Window init(int width=800, int height=600, string title="Vox Window Application", string iconPath="", bool resizable=true) {
	return new Window(width, height, title, iconPath, resizable);
}

/-
Shuts down the window system and closes every window.
关闭整个窗口系统，并关闭所有窗口。
-/
void quit() {
	vox_window_system_quit();
}

/-
Polls a window message; a QUIT check also pumps pending events.
Args:
 - msgType (int): message constant to check, e.g. QUIT or ANY_KEY
 - canvas (Window?): window used for QUIT checks; null checks every window
Returns:
 - bool: true when a matching message was waiting
轮询窗口消息；检查 QUIT 时会顺带处理待处理事件。
参数：
 - msgType (int)：要检查的消息常量，例如 QUIT 或 ANY_KEY
 - canvas (Window?)：用于 QUIT 检查的窗口；为 null 时检查所有窗口
返回：
 - bool：有匹配消息等待时返回 true
-/
bool message(int msgType, Window? canvas = null) {
    int64 handle = 0;
    if (canvas != null) {
        handle = canvas.getHandle();
    }
    return vox_window_poll_message(msgType, handle);
}

/-
Pauses the program for a while, handy between frames.
Args:
 - ms (int): milliseconds to sleep
让程序暂停一小会儿，放在两帧之间很方便。
参数：
 - ms (int)：休眠的毫秒数
-/
void sleep(int ms) {
	vox_window_sleep(ms);
}

/-
Gets the text typed since the last call.
Returns:
 - string: newly typed characters
获取上次调用以来输入的字符。
返回：
 - string：新输入的字符
-/
string getCharInput() {
	return vox_get_char_input();
}

/-
Copies text to the system clipboard.
Args:
 - text (string): text to copy
把文字复制到系统剪贴板。
参数：
 - text (string)：要复制的文字
-/
void setClipboard(string text) {
	vox_set_clipboard(text);
}

/-
Reads text from the system clipboard.
Returns:
 - string: clipboard text, empty when unavailable
读取系统剪贴板里的文字。
返回：
 - string：剪贴板文字，不可用时为空
-/
string getClipboard() {
	return vox_get_clipboard();
}

/-
Gets the path of the file dropped onto the window.
Returns:
 - string: dropped file path, empty when there is none
获取拖放到窗口里的文件路径。
返回：
 - string：拖入的文件路径，没有拖放时为空
-/
string dropPath() {
	return vox_get_drop_path();
}

/-
Gets the key code of any key pressed this frame; pair it with ANY_KEY.
Returns:
 - int: a key code, or 0 when no key is waiting
获取本帧任意按键的键码，和 ANY_KEY 搭配使用。
返回：
 - int：键码，没有按键时返回 0
-/
int getAnyKey() {
	return vox_get_any_key();
}

/-
Checks whether a key went down this frame (edge).
Args:
 - keyCode (int): key constant such as KEY_A, or ANY_KEY
Returns:
 - bool: true on the frame the key is pressed
ANY_KEY (3) is a pseudo code that works with all key helpers: `keyDown` / `keyUp` = any edge this frame, `pressed` = any key held, `keyRepeated` = any auto-repeat.
检查按键本帧是否刚按下（边沿）。
参数：
 - keyCode (int)：按键常量，如 KEY_A，也可以传 ANY_KEY
返回：
 - bool：按下发生的那一帧返回 true
ANY_KEY（= 3）是伪键码，下面这些函数都能用：`keyDown` / `keyUp` 表示本帧任意键的边沿，`pressed` 表示任意键保持按下，`keyRepeated` 表示任意键自动重复。
-/
bool keyDown(int keyCode) {
	return vox_key_down(keyCode);
}

/-
Checks whether a key was released this frame (edge).
Args:
 - keyCode (int): key constant, or ANY_KEY for any key
Returns:
 - bool: true on the frame the key is released
检查按键本帧是否刚抬起（边沿）。
参数：
 - keyCode (int)：按键常量，也可以传 ANY_KEY
返回：
 - bool：抬起发生的那一帧返回 true
-/
bool keyUp(int keyCode) {
	return vox_key_up(keyCode);
}

/-
Checks whether a key is currently held down (state).
Args:
 - keyCode (int): key constant, or ANY_KEY for any key
Returns:
 - bool: true while the key stays down
检查按键当前是否保持按下（状态）。
参数：
 - keyCode (int)：按键常量，也可以传 ANY_KEY
返回：
 - bool：按键保持按下时返回 true
-/
bool pressed(int keyCode) {
	return vox_key_pressed(keyCode);
}

/-
Checks whether a key triggered auto-repeat this frame.
Args:
 - keyCode (int): key constant, or ANY_KEY for any key
Returns:
 - bool: true on a repeat event
检查按键本帧是否触发自动重复。
参数：
 - keyCode (int)：按键常量，也可以传 ANY_KEY
返回：
 - bool：触发自动重复时返回 true
-/
bool keyRepeated(int keyCode) {
	return vox_key_repeated(keyCode);
}

/-
Gets the mouse X position inside the window.
Args:
 - win (Window): window to query
Returns:
 - int: horizontal position in pixels
获取鼠标在窗口内的 X 坐标。
参数：
 - win (Window)：要查询的窗口
返回：
 - int：水平坐标（像素）
-/
int mouseX(Window win) {
	return vox_mouse_x(win.getHandle());
}

/-
Gets the mouse Y position inside the window.
Args:
 - win (Window): window to query
Returns:
 - int: vertical position in pixels
获取鼠标在窗口内的 Y 坐标。
参数：
 - win (Window)：要查询的窗口
返回：
 - int：垂直坐标（像素）
-/
int mouseY(Window win) {
	return vox_mouse_y(win.getHandle());
}

/-
Moves the mouse cursor to a position inside the window.
Args:
 - win (Window): target window
 - x, y (int): position in pixels
把鼠标移动到窗口内的指定位置。
参数：
 - win (Window)：目标窗口
 - x、y (int)：位置（像素）
-/
void setMousePos(Window win, int x, int y) {
	vox_mouse_set_pos(win.getHandle(), x, y);
}

/-
Shows or hides the system cursor.
Args:
 - show (bool): true to show, false to hide
显示或隐藏系统光标。
参数：
 - show (bool)：true 显示，false 隐藏
-/
void showCursor(bool show=true) {
	vox_mouse_show_cursor(show);
}

/-
Changes the cursor shape.
Args:
 - cursorType (int): CURSOR_ARROW, CURSOR_IBEAM, CURSOR_HAND or CURSOR_CROSS
切换光标形状。
参数：
 - cursorType (int)：CURSOR_ARROW、CURSOR_IBEAM、CURSOR_HAND 或 CURSOR_CROSS
-/
void setCursor(int cursorType) {
	vox_mouse_set_cursor(cursorType);
}

void setCursorArrow()   { vox_mouse_set_cursor(Cursor.ARROW); }
void setCursorIBeam()   { vox_mouse_set_cursor(Cursor.IBEAM); }
void setCursorHand()    { vox_mouse_set_cursor(Cursor.HAND); }
void setCursorCross()   { vox_mouse_set_cursor(Cursor.CROSS); }
void setCursorSizeNWSE(){ vox_mouse_set_cursor(Cursor.SIZE_NWSE); }
void setCursorSizeNESW(){ vox_mouse_set_cursor(Cursor.SIZE_NESW); }
void setCursorSizeAll() { vox_mouse_set_cursor(Cursor.SIZE_ALL); }

/- ============================================================
   Rect：布局与命中测试用矩形
   ============================================================ -/
struct Rect {
	public int x;
	public int y;
	public int width;
	public int height;

	public self _init_() {
		self.x = 0; self.y = 0; self.width = 0; self.height = 0;
	}

	public self _init_(int x, int y, int width, int height) {
		self.x = x; self.y = y; self.width = width; self.height = height;
	}

	public int right() {
		return self.x + self.width;
	}

	public int bottom() {
		return self.y + self.height;
	}

	public int centerX() {
		return self.x + self.width / 2;
	}

	public int centerY() {
		return self.y + self.height / 2;
	}

	public bool isEmpty() {
		return self.width <= 0 || self.height <= 0;
	}

	public bool contains(int px, int py) {
		return px >= self.x && py >= self.y && px < self.right() && py < self.bottom();
	}

	public bool intersects(Rect box) {
		return self.x < box.right() && self.right() > box.x &&
		       self.y < box.bottom() && self.bottom() > box.y;
	}

	public Rect inset(int all) {
		return self.inset(all, all, all, all);
	}

	public Rect inset(int left, int top, int right, int bottom) {
		return new Rect(self.x + left, self.y + top,
		                self.width - left - right, self.height - top - bottom);
	}

	public Rect offset(int dx, int dy) {
		return new Rect(self.x + dx, self.y + dy, self.width, self.height);
	}
}

/- ============================================================
   Layout：线性排版（垂直/水平、嵌套 padding、gap、align）
   立即模式使用；每次 next() 返回一个 Rect，直接交给 draw.*
   ============================================================ -/
class Layout {
	public static const int VERTICAL = 0;
	public static const int HORIZONTAL = 1;

	public static const int ALIGN_START = 0;
	public static const int ALIGN_CENTER = 1;
	public static const int ALIGN_END = 2;
	public static const int ALIGN_STRETCH = 3;

	private int _x;
	private int _y;
	private int _w;
	private int _h;

	private int _padLeft;
	private int _padTop;
	private int _padRight;
	private int _padBottom;

	private int _contentX;
	private int _contentY;
	private int _contentW;
	private int _contentH;

	private int _direction;
	private int _align;
	private int _gap;
	private int _cursor;

	public self _init_(int x, int y, int width, int height) {
		self._x = x;
		self._y = y;
		self._w = width;
		self._h = height;
		self._padLeft = 0;
		self._padTop = 0;
		self._padRight = 0;
		self._padBottom = 0;
		self._direction = Layout.VERTICAL;
		self._align = Layout.ALIGN_START;
		self._gap = 0;
		self._cursor = 0;
		self._updateContent();
	}

	public self _init_(Window window) {
		self._init_(0, 0, window.getWidth(), window.getHeight());
	}

	private void _updateContent() {
		self._contentX = self._x + self._padLeft;
		self._contentY = self._y + self._padTop;
		self._contentW = self._w - self._padLeft - self._padRight;
		self._contentH = self._h - self._padTop - self._padBottom;
		if (self._contentW < 0) { self._contentW = 0; }
		if (self._contentH < 0) { self._contentH = 0; }
	}

	public void resize(int width, int height) {
		self._w = width;
		self._h = height;
		self._updateContent();
	}

	public void setDirection(int direction) {
		self._direction = direction;
	}

	public int getDirection() {
		return self._direction;
	}

	public void setAlign(int align) {
		self._align = align;
	}

	public void setGap(int gap) {
		self._gap = gap;
	}

	public int getGap() {
		return self._gap;
	}

	public void setPadding(int all) {
		self.setPadding(all, all, all, all);
	}

	public void setPadding(int horizontal, int vertical) {
		self.setPadding(horizontal, vertical, horizontal, vertical);
	}

	public void setPadding(int left, int top, int right, int bottom) {
		self._padLeft = left;
		self._padTop = top;
		self._padRight = right;
		self._padBottom = bottom;
		self._updateContent();
	}

	public Rect bounds() {
		return new Rect(self._x, self._y, self._w, self._h);
	}

	public Rect content() {
		return new Rect(self._contentX, self._contentY, self._contentW, self._contentH);
	}

	public int contentWidth() {
		return self._contentW;
	}

	public int contentHeight() {
		return self._contentH;
	}

	public int remaining() {
		if (self._direction == Layout.HORIZONTAL) {
			return self._contentW - self._cursor;
		}
		return self._contentH - self._cursor;
	}

	public void reset() {
		self._cursor = 0;
	}

	public void spacer(int size) {
		self._cursor = self._cursor + size;
	}

	public Rect next(int width, int height) {
		return self.next(width, height, self._align);
	}

	public Rect next(int width, int height, int align) {
		if (width < 0) { width = 0; }
		if (height < 0) { height = 0; }

		int crossW = width;
		int crossH = height;
		int outX = self._contentX;
		int outY = self._contentY;

		if (self._direction == Layout.HORIZONTAL) {
			outX = self._contentX + self._cursor;
			if (align == Layout.ALIGN_STRETCH) {
				crossH = self._contentH;
			}
			if (align == Layout.ALIGN_CENTER) {
				outY = self._contentY + (self._contentH - crossH) / 2;
			} else if (align == Layout.ALIGN_END) {
				outY = self._contentY + self._contentH - crossH;
			}
			self._cursor = self._cursor + crossW + self._gap;
		} else {
			outY = self._contentY + self._cursor;
			if (align == Layout.ALIGN_STRETCH) {
				crossW = self._contentW;
			}
			if (align == Layout.ALIGN_CENTER) {
				outX = self._contentX + (self._contentW - crossW) / 2;
			} else if (align == Layout.ALIGN_END) {
				outX = self._contentX + self._contentW - crossW;
			}
			self._cursor = self._cursor + crossH + self._gap;
		}

		return new Rect(outX, outY, crossW, crossH);
	}

	/- 占满交叉轴（垂直布局占满宽度 / 水平布局占满高度） -/
	public Rect nextFill(int heightOrWidth) {
		if (self._direction == Layout.HORIZONTAL) {
			return self.next(heightOrWidth, self._contentH);
		}
		return self.next(self._contentW, heightOrWidth);
	}

	/- 占用主轴上剩余的全部空间 -/
	public Rect nextRemaining() {
		int rest = self.remaining();
		if (rest < 0) { rest = 0; }
		if (self._direction == Layout.HORIZONTAL) {
			Rect r = self.next(rest, self._contentH);
			self._cursor = self._contentW;
			return r;
		}
		Rect r = self.next(self._contentW, rest);
		self._cursor = self._contentH;
		return r;
	}

	/- 预留一块区域，返回独立子布局（继承方向与 gap） -/
	public Layout sub(int width, int height) {
		Rect r = self.next(width, height);
		Layout child = new Layout(r.x, r.y, r.width, r.height);
		child.setDirection(self._direction);
		child.setGap(self._gap);
		return child;
	}

	/- 在垂直布局中占一条整宽横带，返回水平子布局 -/
	public Layout row(int height) {
		Rect r = self.next(self._contentW, height);
		Layout child = new Layout(r.x, r.y, r.width, r.height);
		child.setDirection(Layout.HORIZONTAL);
		child.setGap(self._gap);
		return child;
	}

	/- 在水平布局中占一条整高竖带，返回垂直子布局 -/
	public Layout column(int width) {
		Rect r = self.next(width, self._contentH);
		Layout child = new Layout(r.x, r.y, r.width, r.height);
		child.setDirection(Layout.VERTICAL);
		child.setGap(self._gap);
		return child;
	}
}

/-
A small RGBA color holder with 0-255 channels.
Build one with `new Color(r, g, b, a)` or the `RGB` / `RGBA` helpers; the public fields are `r`, `g`, `b` and `a`.
一个简单的 RGBA 颜色容器，每个通道取 0-255。
用 `new Color(r, g, b, a)` 或 `RGB` / `RGBA` 辅助函数创建；公开字段是 `r`、`g`、`b`、`a`。
-/
struct Colors {
	public static Color rgb(int r, int g, int b) {
		return new Color(r, g, b, 255);
	}

	public static Color rgba(int r, int g, int b, int a) {
		return new Color(r, g, b, a);
	}

	public static Color hex(int hex) {
		return new Color((hex >> 16) & 0xFF, (hex >> 8) & 0xFF, hex & 0xFF, 255);
	}

	// ---------- 基础 ----------
	public static Color CLEAR = new Color(0, 0, 0, 0);
	public static Color TRANSPARENT_BLACK = new Color(0, 0, 0, 0);
	public static Color BLACK = new Color(0, 0, 0);
	public static Color WHITE = new Color(255, 255, 255);
	public static Color RED = new Color(255, 0, 0);
	public static Color GREEN = new Color(0, 128, 0);
	public static Color LIME = new Color(0, 255, 0);
	public static Color BLUE = new Color(0, 0, 255);
	public static Color YELLOW = new Color(255, 255, 0);
	public static Color CYAN = new Color(0, 255, 255);
	public static Color MAGENTA = new Color(255, 0, 255);
	public static Color ORANGE = new Color(255, 165, 0);
	public static Color PURPLE = new Color(128, 0, 128);
	public static Color PINK = new Color(255, 192, 203);
	public static Color BROWN = new Color(165, 42, 42);
	public static Color GRAY = new Color(128, 128, 128);
	public static Color GREY = new Color(128, 128, 128);
	public static Color SILVER = new Color(192, 192, 192);
	public static Color MAROON = new Color(128, 0, 0);
	public static Color OLIVE = new Color(128, 128, 0);
	public static Color NAVY = new Color(0, 0, 128);
	public static Color TEAL = new Color(0, 128, 128);
	public static Color FUCHSIA = new Color(255, 0, 255);
	public static Color AQUA = new Color(0, 255, 255);

	// ---------- 边框 ----------
	public static Color DARK_RED = new Color(139, 0, 0);
	public static Color DARK_GREEN = new Color(0, 100, 0);
	public static Color DARK_BLUE = new Color(0, 0, 139);
	public static Color DARK_GRAY = new Color(64, 64, 64);
	public static Color DARK_GREY = new Color(64, 64, 64);
	public static Color LIGHT_GRAY = new Color(211, 211, 211);
	public static Color LIGHT_GREY = new Color(211, 211, 211);
	public static Color LIGHT_BLUE = new Color(173, 216, 230);
	public static Color LIGHT_GREEN = new Color(144, 238, 144);
	public static Color LIGHT_YELLOW = new Color(255, 255, 224);
	public static Color LIGHT_PINK = new Color(255, 182, 193);
	public static Color LIGHT_CYAN = new Color(224, 255, 255);
	public static Color DEEP_SKY_BLUE = new Color(0, 191, 255);
	public static Color SKY_BLUE = new Color(135, 206, 235);
	public static Color ROYAL_BLUE = new Color(65, 105, 225);
	public static Color STEEL_BLUE = new Color(70, 130, 180);
	public static Color SLATE_BLUE = new Color(106, 90, 205);
	public static Color MIDNIGHT_BLUE = new Color(25, 25, 112);
	public static Color CADET_BLUE = new Color(95, 158, 160);
	public static Color CORNFLOWER_BLUE = new Color(100, 149, 237);
	public static Color DODGER_BLUE = new Color(30, 144, 255);
	public static Color ALICE_BLUE = new Color(240, 248, 255);

	// ---------- 强调色 ----------
	public static Color FOREST_GREEN = new Color(34, 139, 34);
	public static Color SEA_GREEN = new Color(46, 139, 87);
	public static Color SPRING_GREEN = new Color(0, 255, 127);
	public static Color LIME_GREEN = new Color(50, 205, 50);
	public static Color LAWN_GREEN = new Color(124, 252, 0);
	public static Color CHARTREUSE = new Color(127, 255, 0);
	public static Color GREEN_YELLOW = new Color(173, 255, 47);
	public static Color OLIVE_DRAB = new Color(107, 142, 35);
	public static Color DARK_OLIVE_GREEN = new Color(85, 107, 47);
	public static Color YELLOW_GREEN = new Color(154, 205, 50);
	public static Color PALE_GREEN = new Color(152, 251, 152);
	public static Color MINT_CREAM = new Color(245, 255, 250);
	public static Color HONEYDEW = new Color(240, 255, 240);

	// ---------- 状态色 ----------
	public static Color ORANGE_RED = new Color(255, 69, 0);
	public static Color DARK_ORANGE = new Color(255, 140, 0);
	public static Color GOLDEN_ROD = new Color(218, 165, 32);
	public static Color GOLD = new Color(255, 215, 0);
	public static Color KHAKI = new Color(240, 230, 140);
	public static Color BEIGE = new Color(245, 245, 220);
	public static Color IVORY = new Color(255, 255, 240);
	public static Color TOMATO = new Color(255, 99, 71);
	public static Color CORAL = new Color(255, 127, 80);
	public static Color SALMON = new Color(250, 128, 114);
	public static Color LIGHT_SALMON = new Color(255, 160, 122);
	public static Color CRIMSON = new Color(220, 20, 60);
	public static Color FIRE_BRICK = new Color(178, 34, 34);
	public static Color CHOCOLATE = new Color(210, 105, 30);
	public static Color PERU = new Color(205, 133, 63);
	public static Color TAN = new Color(210, 180, 140);
	public static Color WHEAT = new Color(245, 222, 179);

	// ---------- 文字与背景 ----------
	public static Color VIOLET = new Color(238, 130, 238);
	public static Color INDIGO = new Color(75, 0, 130);
	public static Color PLUM = new Color(221, 160, 221);
	public static Color ORCHID = new Color(218, 112, 214);
	public static Color THISTLE = new Color(216, 191, 216);
	public static Color LAVENDER = new Color(230, 230, 250);
	public static Color HOT_PINK = new Color(255, 105, 180);
	public static Color DEEP_PINK = new Color(255, 20, 147);
	public static Color PALE_VIOLET_RED = new Color(219, 112, 147);
	public static Color MEDIUM_VIOLET_RED = new Color(199, 21, 133);
	public static Color MEDIUM_PURPLE = new Color(147, 112, 219);
	public static Color REBECCA_PURPLE = new Color(102, 51, 153);

	// ---------- 面板 ----------
	public static Color TURQUOISE = new Color(64, 224, 208);
	public static Color MEDIUM_TURQUOISE = new Color(72, 209, 204);
	public static Color DARK_TURQUOISE = new Color(0, 206, 209);
	public static Color AQUAMARINE = new Color(127, 255, 212);
	public static Color POWDER_BLUE = new Color(176, 224, 230);
	public static Color LIGHT_STEEL_BLUE = new Color(176, 196, 222);

	// ---------- 中性 / 灰色 ----------
	public static Color SNOW = new Color(255, 250, 250);
	public static Color WHITE_SMOKE = new Color(245, 245, 245);
	public static Color GAINSBORO = new Color(220, 220, 220);
	public static Color DIM_GRAY = new Color(105, 105, 105);
	public static Color DIM_GREY = new Color(105, 105, 105);
	public static Color SLATE_GRAY = new Color(112, 128, 144);
	public static Color SLATE_GREY = new Color(112, 128, 144);
	public static Color LIGHT_SLATE_GRAY = new Color(119, 136, 153);
	public static Color DARK_SLATE_GRAY = new Color(47, 79, 79);
	public static Color CHARCOAL = new Color(54, 54, 54);
	public static Color ONYX = new Color(24, 24, 24);
	public static Color SMOKE = new Color(34, 34, 34);

	// ---------- RGBA / 半透明 ----------
	public static Color BLACK_25 = new Color(0, 0, 0, 64);
	public static Color BLACK_50 = new Color(0, 0, 0, 128);
	public static Color BLACK_75 = new Color(0, 0, 0, 192);
	public static Color WHITE_25 = new Color(255, 255, 255, 64);
	public static Color WHITE_50 = new Color(255, 255, 255, 128);
	public static Color WHITE_75 = new Color(255, 255, 255, 192);
	public static Color RED_50 = new Color(255, 0, 0, 128);
	public static Color GREEN_50 = new Color(0, 128, 0, 128);
	public static Color BLUE_50 = new Color(0, 0, 255, 128);
	public static Color ACCENT_50 = new Color(64, 160, 255, 128);
	public static Color SHADOW = new Color(0, 0, 0, 96);
	public static Color OVERLAY = new Color(0, 0, 0, 160);
	public static Color FROST = new Color(255, 255, 255, 32);

	// ---------- UI 组件 ----------
	public static Color BG = new Color(25, 25, 25);
	public static Color DARK_BG = new Color(25, 25, 25);
	public static Color BACKGROUND = new Color(25, 25, 25);
	public static Color DARK_SURFACE = new Color(30, 30, 33);
	public static Color SURFACE = new Color(35, 35, 38);
	public static Color PANEL = new Color(45, 45, 50);
	public static Color BORDER = new Color(70, 70, 75);
	public static Color TEXT = new Color(230, 230, 230);
	public static Color TEXT_MUTED = new Color(150, 150, 155);
	public static Color TEXT_DISABLED = new Color(100, 100, 105);
	public static Color PRIMARY = new Color(64, 160, 255);
	public static Color SECONDARY = new Color(160, 160, 170);
	public static Color ACCENT = new Color(255, 120, 64);
	public static Color SUCCESS = new Color(76, 175, 80);
	public static Color WARNING = new Color(255, 180, 0);
	public static Color DANGER = new Color(220, 60, 60);
	public static Color ERROR_COLOR = new Color(220, 60, 60);
	public static Color INFO = new Color(64, 160, 255);
	public static Color LINK = new Color(100, 170, 255);
	public static Color HOVER = new Color(255, 255, 255, 20);
	public static Color PRESSED = new Color(0, 0, 0, 40);
	public static Color DISABLED = new Color(80, 80, 85);
}

using Code.window.audio;
using Code.window.ui;
using Code.window.screen;
