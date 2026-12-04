#ifndef VOX_WINDOW_FOR_H
#define VOX_WINDOW_FOR_H

#include <cstdint>
#include <string>
#include <vector>
#include <map>
#include <iostream>
#include <fstream>
#include <chrono>
#include <thread>
#include <cstring>
#include <sstream>
#include <cmath>
#include <algorithm>
#include <cctype>
#include <mutex>
#include <atomic>
#include <deque>
#include <ft2build.h>
#include FT_FREETYPE_H

#include "vox_runtime.h"

// 引入跨平台 SDL3 及 OpenGL
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <SDL3/SDL_system.h>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#if defined(RGB)
#undef RGB
#endif

#if defined(RGBA)
#undef RGBA
#endif

#if defined(min)
#undef min
#endif

#if defined(max)
#undef max
#endif
#endif

// 放在所有 #include 之后
#ifdef roundRect
#undef roundRect
#endif

#ifndef VOX_NO_STB_IMPL
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#else
#include "stb_image.h"
#include "stb_truetype.h"
#endif

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
#include <libavutil/imgutils.h>
#include <libavutil/error.h>
#include <libavutil/opt.h>
}

inline double vox_math_sin(double x) { return std::sin(x); }
inline double vox_math_cos(double x) { return std::cos(x); }
inline double vox_math_pi() { return 3.14159265358979323846; }


// =========================================================================
// ========================= 基础结构体定义 =================================
// =========================================================================

struct VoxClipRect {
	bool enabled = false;
	int x = 0, y = 0, w = 0, h = 0;
};

struct VoxImageInstance {
	int width = 0;
	int height = 0;
	std::vector<uint32_t> pixels; // 格式: RGBA (0xAABBGGRR)
};

struct VoxSvgElement {
	enum Type { RECT, CIRCLE, ELLIPSE, LINE, POLYGON, PATH } type;
	float x = 0, y = 0, w = 0, h = 0, rx = 0, ry = 0;
	float cx = 0, cy = 0, r = 0;
	float x1 = 0, y1 = 0, x2 = 0, y2 = 0;
	struct Point { float x, y; };
	std::vector<Point> points;
	std::string pathData;
	uint32_t fillColor = 0xFF000000;
	bool hasFill = false;
	uint32_t strokeColor = 0;
	bool hasStroke = false;
	float strokeWidth = 1.0f;
};

struct VoxSvgInstance {
	std::string rawXml;
	float viewWidth = 100.0f;
	float viewHeight = 100.0f;
	float minX = 0.0f;
    float minY = 0.0f;
	std::vector<VoxSvgElement> elements;
};

struct VoxFontInstance {
    std::string name;
    int size = 18;
    bool bold = false;
    bool italic = false;

	// 持久化保存字体数据，防止内存加载后析构
	std::vector<unsigned char> ttfBuffer; 

    FT_Face face = nullptr;
    bool isLoaded = false;
    int ascent = 0;  // 1/64 像素单位
    int descent = 0; // 1/64 像素单位
    int lineGap = 0; // 1/64 像素单位
};

// =========================================================================
// ========================= 跨平台 Gamepad / Joystick =====================
// =========================================================================

struct VoxGamepadInstance {
	SDL_Gamepad* gamepad = nullptr;
	int deviceIndex = 0;
};

// =========================================================================
// ========================= 跨平台 Video 视频实例 =========================
// =========================================================================

static void vox_free_input_smart(AVFormatContext** fmtCtx, AVIOContext** avio, void** opaque, bool isMem);

struct VoxVideoInstance {
    std::string path;
    int width = 0;
    int height = 0;
    double fps = 30.0;
    double duration = 0.0;

    std::atomic<bool> isPlaying{false};
    std::atomic<bool> isLoop{false};
    std::atomic<bool> isPaused{false};
    std::atomic<bool> threadRunning{false};
    std::atomic<bool> hasNewFrame{false};

    std::mutex bufferMutex;
    std::vector<uint32_t> frontBuffer; // 0xAABBGGRR
    std::vector<uint32_t> backBuffer;

    std::thread decodeThread;

    // 内存资源打包支持
    std::vector<char> memVideoData;

    // FFmpeg 上下文
    AVFormatContext* fmtCtx = nullptr;
    AVCodecContext*  codecCtx = nullptr;
    int              videoStreamIndex = -1;

	// ---------- 音频 ----------
	// ---------- 音画同步 ----------
	std::atomic<int64_t> audioBytesPushed{0};   // 累计推给 SDL 的音频字节
	double audioStartPts  = -1.0;                // 第一个音频帧的 PTS（秒）
	double videoStartPts  = -1.0;                // 第一个视频帧的 PTS（秒）
	double audioTimeBaseSec = 1.0 / 1000.0;      // 音频流时间基
	double videoTimeBaseSec = 1.0 / 1000.0;      // 视频流时间基
	double wallStartSec   = -1.0;                // 无音频时的挂钟起点
	double maxVideoLag    = 0.10;                // 视频落后 >100ms 就丢帧
	// ---------- 查询与控制 ----------
	std::atomic<double> currentPtsSec{0.0};      // 当前显示帧的 PTS（秒）
	std::atomic<bool>   seekRequested{false};     // 主线程置 true，解码线程消费
	std::atomic<double> seekTargetSec{0.0};       // seek 目标（秒）
	// ---------- 音量与倍速 ----------
	std::atomic<float> volume{1.0f};   // 0.0 ~ N，1.0 原始音量
	std::atomic<float> speed{1.0f};    // 0.1 ~ 8.0，1.0 原速

    AVCodecContext*  audioCodecCtx = nullptr;
    int              audioStreamIndex = -1;
    SwrContext*      swrCtx = nullptr;
    SDL_AudioStream* audioStream = nullptr;
    int              audioSampleRate = 48000;   // 输出采样率
    int              audioChannels   = 2;        // 输出声道（固定立体声）

    // 自定义 IO 需要额外持有这两个资源，析构时释放（现在全平台通用）
    AVIOContext*     customAvio = nullptr;
    void*            customOpaque = nullptr;  // VoxIOHandle* 或 VoxMemIOHandle*

    void close() {
        threadRunning = false;
        isPlaying = false;
        if (decodeThread.joinable()) decodeThread.join();

        if (codecCtx) { avcodec_free_context(&codecCtx); codecCtx = nullptr; }
		if (audioStream)  { SDL_DestroyAudioStream(audioStream); audioStream = nullptr; }
		if (swrCtx)       { swr_free(&swrCtx); }
		if (audioCodecCtx){ avcodec_free_context(&audioCodecCtx); }

        bool isMem = !memVideoData.empty();
        vox_free_input_smart(&fmtCtx, &customAvio, &customOpaque, isMem);
    }

    ~VoxVideoInstance() { close(); }
};

// =========================================================================
// ========================= 游戏时钟 Timer ================================
// =========================================================================
struct VoxClockInstance {
    double last_time = -1.0; // 上一帧的时间戳（秒）
};

// =========================================================================
// ======================== SDL3 窗口与光栅上下文 ==========================
// =========================================================================

struct VoxWinInstance {
	SDL_Window* window = nullptr;
	SDL_GLContext glContext = nullptr;
	int width = 0;
	int height = 0;
	std::vector<uint32_t> bufferPixels;
	GLuint textureId = 0; // 保留以备后用

	bool shouldQuit = false;
	int mouseX = 0;
	int mouseY = 0;
	int appliedCursor = -1;
	bool isFullscreen = false;
	VoxClipRect clip;

	// Windows 原生标题栏/边框拖动会进入系统 modal loop，阻塞游戏循环。
	// 这里用消息钩子改成每帧自绘拖动，默认开启；可调用 setNonBlockingFrame(false) 关闭。
	bool manualFrame = true;
	int manualMode = 0; // 1=move, 2..9=resize
	int manualMouseStartX = 0;
	int manualMouseStartY = 0;
	int manualWinX = 0;
	int manualWinY = 0;
	int manualWinW = 0;
	int manualWinH = 0;
#ifdef _WIN32
	WNDPROC origWndProc = nullptr;
#endif

	// 🌟 跨平台渲染核心 (替代 glBegin/glEnd)
	SDL_Renderer* renderer = nullptr;
	SDL_Texture* pixelTexture = nullptr;

	void initTexture() {
		if (!pixelTexture && renderer) {
			pixelTexture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, width, height);
			SDL_SetTextureScaleMode(pixelTexture, SDL_SCALEMODE_LINEAR);
		}
	}

	void resizeBuffer(int newW, int newH) {
		if (newW <= 0 || newH <= 0) return;
		width = newW;
		height = newH;

		// 用 assign 而不是 resize：每次都重新分配 + 全部填黑
		bufferPixels.assign((size_t)width * height, 0xFF000000);

		// 同步重建纹理，避免纹理尺寸和 buffer 尺寸不一致
		if (pixelTexture) {
			SDL_DestroyTexture(pixelTexture);
			pixelTexture = nullptr;
		}
		if (renderer) {
			pixelTexture = SDL_CreateTexture(
				renderer, SDL_PIXELFORMAT_RGBA32,
				SDL_TEXTUREACCESS_STREAMING, width, height);
			if (pixelTexture) {
				SDL_SetTextureScaleMode(pixelTexture, SDL_SCALEMODE_LINEAR);
			}
		}
	}

	void destroy() {
		if (textureId != 0) {
			glDeleteTextures(1, &textureId);
			textureId = 0;
		}
		if (glContext) {
			SDL_GL_DestroyContext(glContext);
			glContext = nullptr;
		}
		if (window) {
			SDL_DestroyWindow(window);
			window = nullptr;
		}
	}
};

// =========================================================================
// ==================== 全局状态访问器（解决静态初始化顺序） =================
// =========================================================================

inline std::map<int64_t, VoxWinInstance*>&  vox_a_windows()  { static std::map<int64_t, VoxWinInstance*>  m; return m; }
inline std::map<int64_t, VoxFontInstance*>& vox_a_fonts()    { static std::map<int64_t, VoxFontInstance*> m; return m; }
inline std::map<int64_t, VoxImageInstance*>& vox_a_images()  { static std::map<int64_t, VoxImageInstance*> m; return m; }
inline std::map<int64_t, VoxSvgInstance*>&  vox_a_svgs()     { static std::map<int64_t, VoxSvgInstance*>  m; return m; }
inline std::map<int64_t, VoxVideoInstance*>& vox_a_videos()  { static std::map<int64_t, VoxVideoInstance*> m; return m; }
inline std::map<int64_t, VoxGamepadInstance*>& vox_a_gamepads(){ static std::map<int64_t, VoxGamepadInstance*> m; return m; }

inline std::map<int64_t, VoxClockInstance*>& vox_a_clocks() { static std::map<int64_t, VoxClockInstance*> m; return m; }
inline int64_t& vox_a_clockIdCounter() { static int64_t c = 1; return c; }

inline int64_t& vox_a_winIdCounter()      { static int64_t c = 1; return c; }
inline int64_t& vox_a_fontIdCounter()     { static int64_t c = 1; return c; }
inline int64_t& vox_a_imgIdCounter()      { static int64_t c = 1; return c; }
inline int64_t& vox_a_svgIdCounter()      { static int64_t c = 1; return c; }
inline int64_t& vox_a_musicIdCounter()    { static int64_t c = 1; return c; }
inline int64_t& vox_a_soundIdCounter()    { static int64_t c = 1; return c; }
inline int64_t& vox_a_videoIdCounter()    { static int64_t c = 1; return c; }
inline int64_t& vox_a_gamepadIdCounter()  { static int64_t c = 1; return c; }
inline int64_t& vox_a_historyIdCounter()  { static int64_t c = 1; return c; }

inline bool&          vox_a_lastQuitSignal()   { static bool v = false; return v; }
inline std::string&   vox_a_charInputBuffer()  { static std::string v; return v; }
inline int&           vox_a_currentFrameCursor(){ static int v = 0; return v; }
inline std::string&   vox_a_lastDropPath()     { static std::string v; return v; }
inline bool&          vox_a_hasDropFile()      { static bool v = false; return v; }
inline bool&          vox_a_hasMouseMove()     { static bool v = false; return v; }
inline int&           vox_a_lastAnyKeyDown()   { static int v = 0; return v; }
inline uint64_t&      vox_a_lastPollFrameTime(){ static uint64_t v = 0; return v; }

inline bool (&vox_a_keysDownOnce())[512]        { static bool a[512] = {}; return a; }
inline bool (&vox_a_keysUpOnce())[512]          { static bool a[512] = {}; return a; }
inline bool (&vox_a_keysPressed())[512]         { static bool a[512] = {}; return a; }
inline uint64_t (&vox_a_keyPressStartTimes())[512]{ static uint64_t a[512] = {}; return a; }
inline uint64_t (&vox_a_keyLastRepeatTimes())[512]{ static uint64_t a[512] = {}; return a; }

inline double& vox_a_mouseWheelX() { static double v = 0.0; return v; }
inline double& vox_a_mouseWheelY() { static double v = 0.0; return v; }

// -------- 宏桥接：旧名字自动展开成访问器 --------
#define g_mouseWheelX vox_a_mouseWheelX()
#define g_mouseWheelY vox_a_mouseWheelY()
#define g_windows          vox_a_windows()
#define g_fonts            vox_a_fonts()
#define g_images           vox_a_images()
#define g_svgs             vox_a_svgs()
#define g_videos           vox_a_videos()
#define g_gamepads         vox_a_gamepads()

#define g_winIdCounter     vox_a_winIdCounter()
#define g_fontIdCounter    vox_a_fontIdCounter()
#define g_imgIdCounter     vox_a_imgIdCounter()
#define g_svgIdCounter     vox_a_svgIdCounter()
#define g_musicIdCounter   vox_a_musicIdCounter()
#define g_soundIdCounter   vox_a_soundIdCounter()
#define g_videoIdCounter   vox_a_videoIdCounter()
#define g_gamepadIdCounter vox_a_gamepadIdCounter()
#define g_historyIdCounter vox_a_historyIdCounter()

#define g_lastQuitSignal   vox_a_lastQuitSignal()
#define g_charInputBuffer  vox_a_charInputBuffer()
#define g_currentFrameCursor vox_a_currentFrameCursor()
#define g_lastDropPath     vox_a_lastDropPath()
#define g_hasDropFile      vox_a_hasDropFile()
#define g_hasMouseMove     vox_a_hasMouseMove()
#define g_lastAnyKeyDown   vox_a_lastAnyKeyDown()
#define g_lastPollFrameTime vox_a_lastPollFrameTime()
#define g_eventsPolledThisFrame vox_a_eventsPolledThisFrame()
inline bool& vox_a_eventsPolledThisFrame() { static bool b = false; return b; }

#define g_keysDownOnce        vox_a_keysDownOnce()
#define g_keysUpOnce          vox_a_keysUpOnce()
#define g_keysPressed         vox_a_keysPressed()
#define g_keyPressStartTimes  vox_a_keyPressStartTimes()
#define g_keyLastRepeatTimes  vox_a_keyLastRepeatTimes()

#define g_clocks           vox_a_clocks()
#define g_clockIdCounter   vox_a_clockIdCounter()


inline uint64_t vox_current_time_ms() {
	return (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::steady_clock::now().time_since_epoch()).count();
}

inline void vox_record_key_down(int vk) {
	if (vk >= 0 && vk < 512) {
		g_lastAnyKeyDown = vk;
		if (!g_keysPressed[vk]) {
			g_keysDownOnce[vk] = true;
			g_keyPressStartTimes[vk] = vox_current_time_ms();
			g_keyLastRepeatTimes[vk] = g_keyPressStartTimes[vk];
		}
		g_keysPressed[vk] = true;
	}
}

inline void vox_record_key_up(int vk) {
	if (vk >= 0 && vk < 512) {
		g_keysPressed[vk] = false;
		g_keysUpOnce[vk] = true;
		g_keyPressStartTimes[vk] = 0;
		g_keyLastRepeatTimes[vk] = 0;
	}
}

static inline int vox_sdl_key_to_vox_vk(SDL_Keycode key) {
	if (key >= SDLK_A && key <= SDLK_Z) return 65 + (key - SDLK_A);
	if (key >= SDLK_0 && key <= SDLK_9) return 48 + (key - SDLK_0);
	switch (key) {
		case SDLK_BACKSPACE: return 8;
		case SDLK_TAB:       return 9;
		case SDLK_RETURN:    return 13;
		case SDLK_KP_ENTER:  return 13;
		case SDLK_LSHIFT:
		case SDLK_RSHIFT:    return 16;
		case SDLK_LCTRL:
		case SDLK_RCTRL:     return 17;
		case SDLK_LALT:
		case SDLK_RALT:      return 18;
		case SDLK_ESCAPE:    return 27;
		case SDLK_SPACE:     return 32;
		case SDLK_PAGEUP:    return 33;
		case SDLK_PAGEDOWN:  return 34;
		case SDLK_END:       return 35;
		case SDLK_HOME:      return 36;
		case SDLK_LEFT:      return 37;
		case SDLK_UP:        return 38;
		case SDLK_RIGHT:     return 39;
		case SDLK_DOWN:      return 40;
		case SDLK_DELETE:    return 46;
		case SDLK_F1:        return 112;
		case SDLK_F2:        return 113;
		case SDLK_F3:        return 114;
		case SDLK_F4:        return 115;
		case SDLK_F5:        return 116;
		case SDLK_F6:        return 117;
		case SDLK_F7:        return 118;
		case SDLK_F8:        return 119;
		case SDLK_F9:        return 120;
		case SDLK_F10:       return 121;
		case SDLK_F11:       return 122;
		case SDLK_F12:       return 123;
		default: return (int)key;
	}
}

inline double vox_get_mouse_wheel_x() { return g_mouseWheelX; }
inline double vox_get_mouse_wheel_y() { return g_mouseWheelY; }

// =========================================================================
// ============================== 系统生命周期 =============================
// =========================================================================

#ifdef _WIN32
static VoxWinInstance* vox_window_by_hwnd(HWND hwnd) {
	for (auto& pair : g_windows) {
		VoxWinInstance* inst = pair.second;
		if (!inst || !inst->window) continue;
		HWND h = (HWND)SDL_GetPointerProperty(
			SDL_GetWindowProperties(inst->window),
			SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
		if (h == hwnd) return inst;
	}
	return nullptr;
}

// 拦截原生标题栏/边框按下，禁止 DefWindowProc 进入 modal move/size loop。
static LRESULT CALLBACK vox_window_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
	VoxWinInstance* inst = vox_window_by_hwnd(hwnd);
	if (inst && inst->manualFrame && msg == WM_NCLBUTTONDOWN) {
		int mode = 0;
		switch (wParam) {
			case HTCAPTION:      mode = 1; break;
			case HTLEFT:         mode = 2; break;
			case HTRIGHT:        mode = 3; break;
			case HTTOP:          mode = 4; break;
			case HTTOPLEFT:      mode = 5; break;
			case HTTOPRIGHT:     mode = 6; break;
			case HTBOTTOM:       mode = 7; break;
			case HTBOTTOMLEFT:   mode = 8; break;
			case HTBOTTOMRIGHT:  mode = 9; break;
		}
		if (mode != 0 && (mode == 1 || !IsZoomed(hwnd))) {
			POINT pt;
			GetCursorPos(&pt);
			RECT r;
			GetWindowRect(hwnd, &r);
			if (mode == 1 && IsZoomed(hwnd)) {
				int grabX = pt.x - r.left;
				int grabY = pt.y - r.top;
				int maxW = r.right - r.left;
				ShowWindow(hwnd, SW_RESTORE);
				RECT nr;
				GetWindowRect(hwnd, &nr);
				int nw = nr.right - nr.left;
				int nh = nr.bottom - nr.top;
				int nx = pt.x - (maxW > 0 ? (grabX * nw / maxW) : nw / 2);
				int ny = pt.y - grabY;
				if (ny < 0) ny = 0;
				SetWindowPos(hwnd, NULL, nx, ny, nw, nh,
					SWP_NOZORDER | SWP_NOACTIVATE);
				GetWindowRect(hwnd, &r);
			}
			inst->manualMode = mode;
			inst->manualMouseStartX = pt.x;
			inst->manualMouseStartY = pt.y;
			inst->manualWinX = r.left;
			inst->manualWinY = r.top;
			inst->manualWinW = r.right - r.left;
			inst->manualWinH = r.bottom - r.top;
			SetForegroundWindow(hwnd);
			SetActiveWindow(hwnd);
			return 0; // do not let DefWindowProc enter the modal loop
		}
	}
	if (inst && inst->origWndProc) {
		return CallWindowProc(inst->origWndProc, hwnd, msg, wParam, lParam);
	}
	return DefWindowProc(hwnd, msg, wParam, lParam);
}
static bool vox_window_apply_snap(HWND hwnd) {
	POINT p;
	GetCursorPos(&p);
	MONITORINFO mi;
	mi.cbSize = sizeof(mi);
	if (!GetMonitorInfo(MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST), &mi)) return false;
	RECT wa = mi.rcWork;
	const int edge = 8;
	bool top = p.y <= wa.top + edge;
	bool bottom = p.y >= wa.bottom - edge;
	bool left = p.x <= wa.left + edge;
	bool right = p.x >= wa.right - edge;

	int w = wa.right - wa.left;
	int h = wa.bottom - wa.top;
	int x = wa.left;
	int y = wa.top;
	int nw = w;
	int nh = h;

	if (top && left) {
		nw = w / 2; nh = h / 2;
	} else if (top && right) {
		x = wa.left + w / 2; nw = w / 2; nh = h / 2;
	} else if (bottom && left) {
		y = wa.top + h / 2; nw = w / 2; nh = h / 2;
	} else if (bottom && right) {
		x = wa.left + w / 2; y = wa.top + h / 2; nw = w / 2; nh = h / 2;
	} else if (left) {
		nw = w / 2;
	} else if (right) {
		x = wa.left + w / 2; nw = w / 2;
	} else if (top) {
		ShowWindow(hwnd, SW_MAXIMIZE);
		return true;
	} else {
		return false;
	}

	SetWindowPos(hwnd, NULL, x, y, nw, nh,
		SWP_NOZORDER | SWP_NOACTIVATE);
	return true;
}

inline void vox_window_sync_size(VoxWinInstance* inst) {
	if (!inst || !inst->window) return;
	int w = inst->width;
	int h = inst->height;
	SDL_GetWindowSizeInPixels(inst->window, &w, &h);
	if (w != inst->width || h != inst->height) {
		inst->resizeBuffer(w, h);
	}
}

inline void vox_window_manual_update(VoxWinInstance* inst) {
#ifdef _WIN32
	if (!inst || !inst->window || inst->manualMode == 0) return;
	HWND hwnd = (HWND)SDL_GetPointerProperty(
		SDL_GetWindowProperties(inst->window),
		SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
	if (!hwnd) { inst->manualMode = 0; return; }

	if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) == 0) {
		if (inst->manualMode == 1) vox_window_apply_snap(hwnd);
		vox_window_sync_size(inst);
		inst->manualMode = 0;
		return;
	}

	POINT p;
	GetCursorPos(&p);
	int dx = p.x - inst->manualMouseStartX;
	int dy = p.y - inst->manualMouseStartY;

	int x = inst->manualWinX;
	int y = inst->manualWinY;
	int w = inst->manualWinW;
	int h = inst->manualWinH;

	if (inst->manualMode == 1) {
		x += dx;
		y += dy;
		SetWindowPos(hwnd, NULL, x, y, 0, 0,
			SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
		vox_window_sync_size(inst);
		return;
	}

	switch (inst->manualMode) {
		case 2: x += dx; w -= dx; break;
		case 3: w += dx; break;
		case 4: y += dy; h -= dy; break;
		case 5: x += dx; y += dy; w -= dx; h -= dy; break;
		case 6: y += dy; w += dx; h -= dy; break;
		case 7: h += dy; break;
		case 8: x += dx; w -= dx; h += dy; break;
		case 9: w += dx; h += dy; break;
		default: inst->manualMode = 0; return;
	}

	const int minW = 160;
	const int minH = 100;
	if (w < minW) {
		if (inst->manualMode == 2 || inst->manualMode == 5 || inst->manualMode == 8) {
			x = inst->manualWinX + (inst->manualWinW - minW);
		}
		w = minW;
	}
	if (h < minH) {
		if (inst->manualMode == 4 || inst->manualMode == 5 || inst->manualMode == 6) {
			y = inst->manualWinY + (inst->manualWinH - minH);
		}
		h = minH;
	}
	SetWindowPos(hwnd, NULL, x, y, w, h,
		SWP_NOZORDER | SWP_NOACTIVATE);
	vox_window_sync_size(inst);
#endif
}
#endif

#ifndef _WIN32
inline void vox_window_manual_update(VoxWinInstance*) {}
#endif

inline void vox_window_system_init() {
	static bool inited = false;
	if (!inited) {
		if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD) == 0) {
			inited = true;
		}
	}
}

inline void vox_window_system_quit() {
	for (auto& pair : g_windows) {
		if (pair.second) {
			pair.second->destroy();
			delete pair.second;
		}
	}
	g_windows.clear();

	for (auto& pair : g_gamepads) {
		if (pair.second) {
			if (pair.second->gamepad) SDL_CloseGamepad(pair.second->gamepad);
			delete pair.second;
		}
	}
	g_gamepads.clear();

	for (auto& pair : g_fonts) {
        if (pair.second) {
            if (pair.second->face) {
                FT_Done_Face(pair.second->face);
            }
            delete pair.second;
        }
    }
	g_fonts.clear();

	for (auto& pair : g_images) { if (pair.second) delete pair.second; }
	g_images.clear();

	for (auto& pair : g_svgs) { if (pair.second) delete pair.second; }
	g_svgs.clear();

	for (auto& pair : g_videos) { if (pair.second) delete pair.second; }
	g_videos.clear();

	for (auto& pair : g_clocks) { if (pair.second) delete pair.second; }
	g_clocks.clear();

	SDL_Quit();
}

inline bool vox_window_should_close(int64_t handle) {
	auto it = g_windows.find(handle);
	if (it != g_windows.end() && it->second) {
		return it->second->shouldQuit;
	}
	return false;
}

inline void vox_window_set_manual_frame(int64_t handle, bool enabled) {
	auto it = g_windows.find(handle);
	if (it != g_windows.end() && it->second) {
		it->second->manualFrame = enabled;
		if (!enabled) it->second->manualMode = 0;
	}
}

inline bool vox_window_manual_dragging(int64_t handle) {
	auto it = g_windows.find(handle);
	return it != g_windows.end() && it->second && it->second->manualMode == 1;
}

inline bool vox_window_manual_resizing(int64_t handle) {
	auto it = g_windows.find(handle);
	return it != g_windows.end() && it->second &&
	       it->second->manualMode >= 2 && it->second->manualMode <= 9;
}

inline void vox_window_manual_update(VoxWinInstance* inst);

inline bool vox_window_poll_message(int msgType, int64_t winHandle = 0) {
	if (msgType == 1) { // QUIT
        // ★ 核心：一帧内只清空一次全局输入状态，但所有窗口都能读取到
        if (!g_eventsPolledThisFrame) {
            g_eventsPolledThisFrame = true;
            
            g_mouseWheelX = 0.0;
            g_mouseWheelY = 0.0;
            std::memset(g_keysDownOnce, 0, sizeof(g_keysDownOnce));
            std::memset(g_keysUpOnce, 0, sizeof(g_keysUpOnce));
            g_charInputBuffer.clear();
            g_currentFrameCursor = 0;
            g_hasDropFile = false;
            g_hasMouseMove = false;
            g_lastAnyKeyDown = 0;

            SDL_Event event;
            while (SDL_PollEvent(&event)) {
				switch (event.type) {
					case SDL_EVENT_QUIT: {
						// 全局强制退出 (Alt+F4)
						g_lastQuitSignal = true;
						for (auto& pair : g_windows) {
							if (pair.second) pair.second->shouldQuit = true;
						}
						break;
					}
					case SDL_EVENT_WINDOW_CLOSE_REQUESTED: {
						for (auto& pair : g_windows) {
							if (pair.second && pair.second->window && SDL_GetWindowID(pair.second->window) == event.window.windowID) {
								// 只标记对应窗口的退出状态，不引发全局退出
								pair.second->shouldQuit = true;
							}
						}
						break;
					}
					case SDL_EVENT_WINDOW_FOCUS_LOST: {
						// ★ 只释放按键长按状态，绝不清空这一帧的单次点击状态
						for (int i = 0; i < 512; i++) {
							g_keysPressed[i] = false;
						}
						break;
					}
					case SDL_EVENT_WINDOW_RESIZED:
					case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
						for (auto& pair : g_windows) {
							if (pair.second && pair.second->window && SDL_GetWindowID(pair.second->window) == event.window.windowID) {
								pair.second->resizeBuffer(event.window.data1, event.window.data2);
							}
						}
						break;
					case SDL_EVENT_MOUSE_MOTION:
						g_hasMouseMove = true;
						for (auto& pair : g_windows) {
							if (pair.second && pair.second->window && SDL_GetWindowID(pair.second->window) == event.window.windowID) {
								pair.second->mouseX = (int)event.motion.x;
								pair.second->mouseY = (int)event.motion.y;
							}
						}
						break;
					case SDL_EVENT_MOUSE_WHEEL: {
						// SDL3 中，y > 0 是向上滚，y < 0 是向下滚
						g_mouseWheelX += event.wheel.x;
						g_mouseWheelY += event.wheel.y;
						break;
					}
					case SDL_EVENT_MOUSE_BUTTON_DOWN: {
						int vk = 1;
						if (event.button.button == SDL_BUTTON_LEFT) vk = 1;
						else if (event.button.button == SDL_BUTTON_RIGHT) vk = 2;
						else if (event.button.button == SDL_BUTTON_MIDDLE) vk = 4;
						vox_record_key_down(vk);
						
						// ★ 核心：按下鼠标时，强制把当前坐标同步到对应窗口
						for (auto& p : g_windows) {
							if (p.second && p.second->window && SDL_GetWindowID(p.second->window) == event.button.windowID) {
								p.second->mouseX = (int)event.button.x;
								p.second->mouseY = (int)event.button.y;
							}
						}
						break;
					}
					case SDL_EVENT_MOUSE_BUTTON_UP: {
						int vk = 1;
						if (event.button.button == SDL_BUTTON_LEFT) vk = 1;
						else if (event.button.button == SDL_BUTTON_RIGHT) vk = 2;
						else if (event.button.button == SDL_BUTTON_MIDDLE) vk = 4;
						vox_record_key_up(vk);

						// ★ 核心：抬起鼠标时同样同步
						for (auto& p : g_windows) {
							if (p.second && p.second->window && SDL_GetWindowID(p.second->window) == event.button.windowID) {
								p.second->mouseX = (int)event.button.x;
								p.second->mouseY = (int)event.button.y;
							}
						}
						break;
					}
					case SDL_EVENT_KEY_DOWN: {
						int vk = vox_sdl_key_to_vox_vk(event.key.key);
						vox_record_key_down(vk);
						break;
					}
					case SDL_EVENT_KEY_UP: {
						int vk = vox_sdl_key_to_vox_vk(event.key.key);
						vox_record_key_up(vk);
						break;
					}
					case SDL_EVENT_TEXT_INPUT: {
						if (event.text.text) {
							g_charInputBuffer.append(event.text.text);
						}
						break;
					}
					case SDL_EVENT_DROP_FILE: {
						if (event.drop.data) {
							g_lastDropPath = event.drop.data;
							g_hasDropFile = true;
						}
						break;
					}
					case SDL_EVENT_FINGER_DOWN: {
						SDL_Window* win = SDL_GetWindowFromID(event.tfinger.windowID);
						for (auto& p : g_windows) {
							if (p.second && p.second->window == win) {
								int w = p.second->width, h = p.second->height;
								p.second->mouseX = (int)(event.tfinger.x * w);
								p.second->mouseY = (int)(event.tfinger.y * h);
								vox_record_key_down(1); 
								break;
							}
						}
						break;
					}
					case SDL_EVENT_FINGER_MOTION: {
						SDL_Window* win = SDL_GetWindowFromID(event.tfinger.windowID);
						for (auto& p : g_windows) {
							if (p.second && p.second->window == win) {
								p.second->mouseX = (int)(event.tfinger.x * p.second->width);
								p.second->mouseY = (int)(event.tfinger.y * p.second->height);
								break;
							}
						}
						break;
					}
					case SDL_EVENT_FINGER_UP: {
						vox_record_key_up(1); 
						break;
					}
					default:
						break;
				}
			}
		}

		// Apply pending native move/resize before the game draws, so the
		// back-buffer is resized before this frame's content is rendered.
		for (auto& pair : g_windows) {
			vox_window_manual_update(pair.second);
		}

		if (winHandle != 0) {
			// 只检查指定窗口
			auto it = g_windows.find(winHandle);
			if (it != g_windows.end() && it->second) {
				if (it->second->shouldQuit) {
					it->second->shouldQuit = false;
					return true;
				}
			}
			return false;
		} else {
			// 全局检查
			if (g_lastQuitSignal) {
				g_lastQuitSignal = false;
				return true;
			}
			for (auto& p : g_windows) {
				if (p.second && p.second->shouldQuit) {
					p.second->shouldQuit = false;
					return true;
				}
			}
			return false;
		}
	} else if (msgType == 2) {
		return g_hasDropFile;
	} else if (msgType == 3) {
		return g_lastAnyKeyDown != 0;
	} else if (msgType == 4) {
		return g_hasMouseMove;
	}
	return false;
}

// =========================================================================
// 强制泵一次事件（供自绘模态循环用：MessageBox / ColorPicker 拖拽等）
//
// 为什么需要：g_eventsPolledThisFrame 只在 vox_clock_tick() 里复位。
// 模态循环里没有 clock.tick()，window.message 从第二帧起就不会再
// SDL_PollEvent，导致 mouseX/mouseY/keysPressed 全部冻结、
// Windows 消息也不处理（窗口"未响应"）。
// =========================================================================
inline bool vox_pump_os_messages() {
    g_eventsPolledThisFrame = false;      // ★ 打开门闸
    return vox_window_poll_message(1, 0); // ★ 复用现成的泵 + 顺便返回"是否要关窗"
}

inline vox::String vox_get_drop_path() {
	return vox::String(g_lastDropPath);
}

inline int vox_get_any_key() {
	return g_lastAnyKeyDown;
}

// =========================================================================
// ============================= 系统剪贴板 =================================
// =========================================================================

inline void vox_set_clipboard(vox::String text) {
	SDL_SetClipboardText(text.raw().c_str());
}

inline vox::String vox_get_clipboard() {
	char* txt = SDL_GetClipboardText();
	if (txt) {
		std::string res(txt);
		SDL_free(txt);
		return vox::String(res);
	}
	return vox::String("");
}

// =========================================================================
// ======================= Gamepad / Joystick 控制器 =======================
// =========================================================================

inline int64_t vox_joystick_create(int index) {
	vox_window_system_init();
	int count = 0;
	SDL_JoystickID* joysticks = SDL_GetGamepads(&count);
	SDL_Gamepad* gp = nullptr;
	if (joysticks && index >= 0 && index < count) {
		gp = SDL_OpenGamepad(joysticks[index]);
	}
	if (joysticks) SDL_free(joysticks);

	VoxGamepadInstance* inst = new VoxGamepadInstance();
	inst->gamepad = gp;
	inst->deviceIndex = index;

	int64_t id = g_gamepadIdCounter++;
	g_gamepads[id] = inst;
	return id;
}

inline bool vox_joystick_is_connected(int64_t handle) {
	auto it = g_gamepads.find(handle);
	if (it == g_gamepads.end() || !it->second || !it->second->gamepad) return false;
	return SDL_GamepadConnected(it->second->gamepad);
}

inline vox::String vox_joystick_get_name(int64_t handle) {
	auto it = g_gamepads.find(handle);
	if (it == g_gamepads.end() || !it->second || !it->second->gamepad) return vox::String("Unknown");
	const char* name = SDL_GetGamepadName(it->second->gamepad);
	return vox::String(name ? name : "Gamepad");
}

inline bool vox_joystick_get_button(int64_t handle, int btn) {
	auto it = g_gamepads.find(handle);
	if (it == g_gamepads.end() || !it->second || !it->second->gamepad) return false;
	return SDL_GetGamepadButton(it->second->gamepad, (SDL_GamepadButton)btn) != 0;
}

inline double vox_joystick_get_axis(int64_t handle, int axis) {
	auto it = g_gamepads.find(handle);
	if (it == g_gamepads.end() || !it->second || !it->second->gamepad) return 0.0;
	int16_t val = SDL_GetGamepadAxis(it->second->gamepad, (SDL_GamepadAxis)axis);
	return (double)val / 32767.0;
}

inline void vox_joystick_rumble(int64_t handle, double lowFreq, double highFreq, int durationMs) {
	auto it = g_gamepads.find(handle);
	if (it == g_gamepads.end() || !it->second || !it->second->gamepad) return;
	uint16_t low = (uint16_t)(std::clamp(lowFreq, 0.0, 1.0) * 65535);
	uint16_t high = (uint16_t)(std::clamp(highFreq, 0.0, 1.0) * 65535);
	SDL_RumbleGamepad(it->second->gamepad, low, high, (uint32_t)durationMs);
}

inline void vox_joystick_destroy(int64_t handle) {
	auto it = g_gamepads.find(handle);
	if (it != g_gamepads.end()) {
		if (it->second) {
			if (it->second->gamepad) SDL_CloseGamepad(it->second->gamepad);
			delete it->second;
		}
		g_gamepads.erase(it);
	}
}

inline void vox_window_sleep(int ms) {
	if (ms > 0) {
		SDL_Delay(ms);
	}
}

// ---- 时钟控制 ----
inline int64_t vox_clock_create() {
    VoxClockInstance* clk = new VoxClockInstance();
    int64_t id = g_clockIdCounter++;
    g_clocks[id] = clk;
    return id;
}

inline void vox_clock_destroy(int64_t handle) {
    // ⚠️ 和 Video 一样，Vox 编译器可能会拷贝 Clock 对象并销毁临时对象，
    // 这里如果真删了，游戏里的 clock.handle 就会失效，永远返回 0。
    // 统一由 vox_window_system_quit 清理。
    (void)handle;
}

inline void vox_clock_reset(int64_t handle) {
    auto it = g_clocks.find(handle);
    if (it != g_clocks.end() && it->second) {
        it->second->last_time = -1.0;
    }
}

// 返回 dt（秒）。如果 target_fps > 0，则阻塞直到达到目标帧时间。
inline double vox_clock_tick(int64_t handle, double target_fps) {
	g_eventsPolledThisFrame = false;
    auto it = g_clocks.find(handle);
    if (it == g_clocks.end() || !it->second) return 0.0;
    VoxClockInstance* clk = it->second;

    using namespace std::chrono;
    auto now = steady_clock::now();
    double now_sec = duration<double>(now.time_since_epoch()).count();

    // 第一次调用，初始化时间并返回 0
    if (clk->last_time < 0.0) {
        clk->last_time = now_sec;
        return 0.0;
    }

    double dt = now_sec - clk->last_time;

    if (target_fps > 0.0) {
        double target_dt = 1.0 / target_fps;
        
        // 如果跑得太快，精确休眠补足差额
        if (dt < target_dt) {
            auto target_time = now + duration_cast<steady_clock::duration>(duration<double>(target_dt - dt));
            std::this_thread::sleep_until(target_time);
            
            // 重新获取精确时间
            now = steady_clock::now();
            now_sec = duration<double>(now.time_since_epoch()).count();
            dt = now_sec - clk->last_time;
        }

        // ★ 修正长时间运行的累积误差：
        // 不要直接让 last_time = now_sec（会累积误差），而是按理论时间步长累加
        clk->last_time += target_dt;

        // 但如果因为系统卡顿导致大幅落后（比如加载大文件），直接重置防"追帧风暴"
        if (now_sec - clk->last_time > target_dt * 2.0) {
            clk->last_time = now_sec;
        }
    } else {
        // 不限帧（target_fps <= 0），直接更新为当前时间
        clk->last_time = now_sec;
    }

	// ★ 核心：限制最大 dt，防止拖拽窗口恢复后“追帧风暴”
    // 0.1 秒代表 10 帧/秒，如果系统阻塞超过 100ms，直接视为 1 帧
    if (dt > 0.1) {
        dt = 1.0 / 60.0; // 强制重置为标准的 60FPS 帧间隔
        // 同时重置底层的时间记录，防止下次计算又出错
        clk->last_time = now_sec; 
    }

    return dt;
}

inline vox::String vox_get_char_input() {
	return vox::String(g_charInputBuffer);
}

inline void vox_set_ime_pos(int64_t winHandle, int x, int y) {
	auto it = g_windows.find(winHandle);
	if (it != g_windows.end() && it->second && it->second->window) {
		SDL_Rect rect = { x, y, 1, 20 };
		SDL_SetTextInputArea(it->second->window, &rect, 0);
	}
}

// ---- 系统原生弹窗 ----
inline vox::String vox_system_messagebox(int64_t winHandle, int type, vox::String title, vox::String message, vox::List<vox::String> buttons) {
    SDL_MessageBoxData data = {};
    data.flags = (SDL_MessageBoxFlags)type;
    data.title = title.raw().c_str();
    data.message = message.raw().c_str();
    data.numbuttons = buttons.size();
    
    // 转换按钮列表
    SDL_MessageBoxButtonData* btnData = new SDL_MessageBoxButtonData[buttons.size()];
    for (int i = 0; i < buttons.size(); i++) {
        btnData[i].buttonID = i;
        btnData[i].text = buttons[i].raw().c_str();
        btnData[i].flags = 0; // 可以设置默认按钮等
    }
    data.buttons = btnData;
    
    // 关联父窗口
    auto it = g_windows.find(winHandle);
    if (it != g_windows.end() && it->second) {
        data.window = it->second->window;
    } else {
        data.window = nullptr;
    }

    int buttonid = -1;
    bool success = SDL_ShowMessageBox(&data, &buttonid);
    delete[] btnData;
    
    if (success && buttonid >= 0 && buttonid < buttons.size()) {
        return buttons[buttonid];
    }
    return vox::String("TYPE_OFF"); 
}

// =========================================================================
// ========================= 撤销与重做历史管理器 ==========================
// =========================================================================

struct VoxSnapshotItem {
	std::string text;
	int cursor = 0;
};

struct VoxInputHistoryManager {
	std::vector<VoxSnapshotItem> undoStack;
	std::vector<VoxSnapshotItem> redoStack;
};

// ★ 因为 VoxInputHistoryManager 在这个位置才定义，所以它的访问器和宏
//   必须放在这里。其余访问器（不依赖此类型的）都在文件前半段。
inline std::map<int64_t, VoxInputHistoryManager*>& vox_a_histories() {
    static std::map<int64_t, VoxInputHistoryManager*> m;
    return m;
}
#define g_histories vox_a_histories()

inline int64_t vox_history_create() {
	VoxInputHistoryManager* mgr = new VoxInputHistoryManager();
	mgr->undoStack.push_back({"", 0});
	int64_t id = g_historyIdCounter++;
	g_histories[id] = mgr;
	return id;
}

inline void vox_history_destroy(int64_t id) {
	auto it = g_histories.find(id);
	if (it != g_histories.end()) {
		if (it->second) delete it->second;
		g_histories.erase(it);
	}
}

inline void vox_history_save(int64_t id, vox::String text, int cursor) {
	auto it = g_histories.find(id);
	if (it == g_histories.end() || !it->second) return;
	VoxInputHistoryManager* mgr = it->second;

	std::string s = text.raw();
	if (mgr->undoStack.empty() || mgr->undoStack.back().text != s) {
		mgr->undoStack.push_back({s, cursor});
		if (mgr->undoStack.size() > 60) {
			mgr->undoStack.erase(mgr->undoStack.begin());
		}
		mgr->redoStack.clear();
	}
}

inline bool vox_history_can_undo(int64_t id) {
	auto it = g_histories.find(id);
	return it != g_histories.end() && it->second && it->second->undoStack.size() > 1;
}

inline bool vox_history_can_redo(int64_t id) {
	auto it = g_histories.find(id);
	return it != g_histories.end() && it->second && !it->second->redoStack.empty();
}

inline vox::String vox_history_undo_text(int64_t id, vox::String curText, int curCursor) {
	auto it = g_histories.find(id);
	if (it == g_histories.end() || !it->second || it->second->undoStack.size() <= 1) return curText;
	VoxInputHistoryManager* mgr = it->second;

	mgr->redoStack.push_back({curText.raw(), curCursor});
	mgr->undoStack.pop_back();
	return vox::String(mgr->undoStack.back().text);
}

inline int vox_history_undo_cursor(int64_t id) {
	auto it = g_histories.find(id);
	if (it == g_histories.end() || !it->second || it->second->undoStack.empty()) return 0;
	return it->second->undoStack.back().cursor;
}

inline vox::String vox_history_redo_text(int64_t id, vox::String curText, int curCursor) {
	auto it = g_histories.find(id);
	if (it == g_histories.end() || !it->second || it->second->redoStack.empty()) return curText;
	VoxInputHistoryManager* mgr = it->second;

	VoxSnapshotItem item = mgr->redoStack.back();
	mgr->redoStack.pop_back();
	mgr->undoStack.push_back(item);
	return vox::String(item.text);
}

inline int vox_history_redo_cursor(int64_t id) {
	auto it = g_histories.find(id);
	if (it == g_histories.end() || !it->second || it->second->undoStack.empty()) return 0;
	return it->second->undoStack.back().cursor;
}

// =========================================================================
// ========================= 字符串与 UTF-8 辅助函数 =======================
// =========================================================================

static inline size_t vox_utf8_next_char_len(const std::string& s, size_t i) {
	unsigned char c = (unsigned char)s[i];
	if (c < 0x80) return 1;
	if ((c >> 5) == 0x6) return 2;
	if ((c >> 4) == 0xE) return 3;
	if ((c >> 3) == 0x1E) return 4;
	return 1;
}

static inline uint32_t vox_utf8_decode_codepoint(const std::string& s, size_t& i) {
	unsigned char c = (unsigned char)s[i];
	if (c < 0x80) {
		i += 1;
		return c;
	} else if ((c >> 5) == 0x6 && i + 1 < s.size()) {
		uint32_t cp = ((c & 0x1F) << 6) | ((unsigned char)s[i + 1] & 0x3F);
		i += 2;
		return cp;
	} else if ((c >> 4) == 0xE && i + 2 < s.size()) {
		uint32_t cp = ((c & 0x0F) << 12) | (((unsigned char)s[i + 1] & 0x3F) << 6) | ((unsigned char)s[i + 2] & 0x3F);
		i += 3;
		return cp;
	} else if ((c >> 3) == 0x1E && i + 3 < s.size()) {
		uint32_t cp = ((c & 0x07) << 18) | (((unsigned char)s[i + 1] & 0x3F) << 12) | (((unsigned char)s[i + 2] & 0x3F) << 6) | ((unsigned char)s[i + 3] & 0x3F);
		i += 4;
		return cp;
	}
	i += 1;
	return c;
}

static inline std::vector<std::string> vox_utf8_explode(const std::string& str) {
	std::vector<std::string> chars;
	size_t i = 0;
	while (i < str.size()) {
		size_t len = vox_utf8_next_char_len(str, i);
		if (i + len > str.size()) len = str.size() - i;
		chars.push_back(str.substr(i, len));
		i += len;
	}
	return chars;
}

inline int vox_text_char_count(vox::String str) {
	return (int)vox_utf8_explode(str.raw()).size();
}

inline vox::String vox_text_slice(vox::String str, int start, int end) {
	auto chars = vox_utf8_explode(str.raw());
	int len = (int)chars.size();
	if (start < 0) start = 0;
	if (end > len) end = len;
	if (start >= end) return vox::String("");
	std::string res = "";
	for (int i = start; i < end; ++i) {
		res += chars[i];
	}
	return vox::String(res);
}

inline vox::String vox_text_insert(vox::String str, int index, vox::String insertText) {
	auto chars = vox_utf8_explode(str.raw());
	int len = (int)chars.size();
	if (index < 0) index = 0;
	if (index > len) index = len;
	std::string res = "";
	for (int i = 0; i < index; ++i) res += chars[i];
	res += insertText.raw();
	for (int i = index; i < len; ++i) res += chars[i];
	return vox::String(res);
}

inline vox::String vox_text_erase(vox::String str, int start, int end) {
	auto chars = vox_utf8_explode(str.raw());
	int len = (int)chars.size();
	if (start < 0) start = 0;
	if (end > len) end = len;
	if (start >= end) return str;
	std::string res = "";
	for (int i = 0; i < start; ++i) res += chars[i];
	for (int i = end; i < len; ++i) res += chars[i];
	return vox::String(res);
}

static inline std::vector<std::string> vox_split_by_newline(const std::string& s) {
	std::vector<std::string> lines;
	std::string cur = "";
	for (size_t i = 0; i < s.size(); ++i) {
		if (s[i] == '\r') continue;
		if (s[i] == '\n') {
			lines.push_back(cur);
			cur.clear();
		} else {
			cur += s[i];
		}
	}
	lines.push_back(cur);
	return lines;
}

inline int vox_text_get_line_count(vox::String text) {
	return (int)vox_split_by_newline(text.raw()).size();
}

inline vox::String vox_text_get_line(vox::String text, int lineIndex) {
	auto lines = vox_split_by_newline(text.raw());
	if (lineIndex >= 0 && lineIndex < (int)lines.size()) {
		return vox::String(lines[lineIndex]);
	}
	return vox::String("");
}

// =========================================================================
// ============================== 键盘与鼠标 ==============================
// =========================================================================

// ANY_KEY 是 Vox 侧的伪键码（const int ANY_KEY = 3，同时复用作
// message(ANY_KEY) 的“本帧有任意按键按下”）。它不对应任何真实 VK，
// 因此这里在三个查询函数里统一做特殊处理，而不是去查 g_keysXxx[3]。
static constexpr int VOX_ANY_KEY_CODE = 3;

inline bool vox_any_key_down_once() {
    for (int i = 0; i < 512; ++i) if (g_keysDownOnce[i]) return true;
    return false;
}

inline bool vox_any_key_up_once() {
    for (int i = 0; i < 512; ++i) if (g_keysUpOnce[i]) return true;
    return false;
}

inline bool vox_any_key_held() {
    for (int i = 0; i < 512; ++i) if (g_keysPressed[i]) return true;
    return false;
}

inline bool vox_key_down(int keyCode) {
    if (keyCode == VOX_ANY_KEY_CODE) return vox_any_key_down_once();
    if (keyCode >= 0 && keyCode < 512) return g_keysDownOnce[keyCode];
    return false;
}

inline bool vox_key_up(int keyCode) {
    if (keyCode == VOX_ANY_KEY_CODE) return vox_any_key_up_once();
    if (keyCode >= 0 && keyCode < 512) return g_keysUpOnce[keyCode];
    return false;
}

inline bool vox_key_pressed(int keyCode) {
    if (keyCode == VOX_ANY_KEY_CODE) return vox_any_key_held();
    if (keyCode >= 0 && keyCode < 512) return g_keysPressed[keyCode];
    return false;
}

inline bool vox_key_repeated(int keyCode) {
	if (keyCode == VOX_ANY_KEY_CODE) {
		for (int i = 0; i < 512; ++i) {
			if (g_keysDownOnce[i]) return true;
			if (g_keysPressed[i]) {
				uint64_t now = vox_current_time_ms();
				if (now - g_keyPressStartTimes[i] >= 400 &&
					now - g_keyLastRepeatTimes[i] >= 35) {
					g_keyLastRepeatTimes[i] = now;
					return true;
				}
			}
		}
		return false;
	}
	if (keyCode < 0 || keyCode >= 512) return false;
	if (g_keysDownOnce[keyCode]) return true;
	if (g_keysPressed[keyCode]) {
		uint64_t now = vox_current_time_ms();
		uint64_t duration = now - g_keyPressStartTimes[keyCode];
		if (duration >= 400) {
			if (now - g_keyLastRepeatTimes[keyCode] >= 35) {
				g_keyLastRepeatTimes[keyCode] = now;
				return true;
			}
		}
	}
	return false;
}

inline int vox_mouse_x(int64_t handle) {
	auto it = g_windows.find(handle);
	if (it != g_windows.end() && it->second) {
		return it->second->mouseX;
	}
	return 0;
}

inline int vox_mouse_y(int64_t handle) {
	auto it = g_windows.find(handle);
	if (it != g_windows.end() && it->second) {
		return it->second->mouseY;
	}
	return 0;
}

inline void vox_mouse_set_pos(int64_t handle, int x, int y) {
	auto it = g_windows.find(handle);
	if (it != g_windows.end() && it->second && it->second->window) {
		SDL_WarpMouseInWindow(it->second->window, (float)x, (float)y);
		it->second->mouseX = x;
		it->second->mouseY = y;
	}
}

inline void vox_mouse_show_cursor(bool show) {
	if (show) SDL_ShowCursor();
	else SDL_HideCursor();
}

inline void vox_mouse_set_cursor(int cursorType) {
	g_currentFrameCursor = cursorType;
}

inline void vox_apply_frame_cursor(VoxWinInstance* inst) {
	if (!inst || !inst->window) return;

	static SDL_Cursor* arrowCur = nullptr;
	static SDL_Cursor* ibeamCur = nullptr;
	static SDL_Cursor* handCur = nullptr;
	static SDL_Cursor* crossCur = nullptr;
	static SDL_Cursor* nwseCur = nullptr;
	static SDL_Cursor* neswCur = nullptr;
	static SDL_Cursor* sizeAllCur = nullptr;

	if (!arrowCur) arrowCur = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_DEFAULT);
	if (!ibeamCur) ibeamCur = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_TEXT);
	if (!handCur)  handCur  = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER);
	if (!crossCur) crossCur = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR);
	if (!nwseCur)  nwseCur  = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NWSE_RESIZE);
	if (!neswCur)  neswCur  = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NESW_RESIZE);
	if (!sizeAllCur) sizeAllCur = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_MOVE);

	if (inst->appliedCursor != g_currentFrameCursor) {
		SDL_Cursor* cur = arrowCur;
		switch (g_currentFrameCursor) {
			case 1: cur = ibeamCur; break;
			case 2: cur = handCur;  break;
			case 3: cur = crossCur; break;
			case 4: cur = nwseCur;  break;
			case 5: cur = neswCur;  break;
			case 6: cur = sizeAllCur; break;
			default: cur = arrowCur; break;
		}
		SDL_SetCursor(cur);
		inst->appliedCursor = g_currentFrameCursor;
	}

	g_currentFrameCursor = 0;
}

// =========================================================================
// ============================= 窗口管理实现 ==============================
// =========================================================================

inline int64_t vox_window_create(int width, int height, vox::String title, vox::String iconPath, bool resizable = true) {
	vox_window_system_init();

	// 基础 Flags（高 DPI）
	SDL_WindowFlags windowFlags = (SDL_WindowFlags)(SDL_WINDOW_HIGH_PIXEL_DENSITY);
	
	// ★ 核心：如果 resizable 为 true，才追加允许缩放的 Flag
	if (resizable) {
		windowFlags = (SDL_WindowFlags)(windowFlags | SDL_WINDOW_RESIZABLE);
	}

	SDL_Window* win = SDL_CreateWindow(title.raw().c_str(), width, height, windowFlags);
	if (!win) return 0;

	// 🌟 为每个窗口创建独立的 Renderer (底层自动选 GLES/Metal/Vulkan)
	SDL_Renderer* rend = SDL_CreateRenderer(win, nullptr);
	if (!rend) {
		SDL_DestroyWindow(win);
		return 0;
	}

	// ★ 开启垂直同步（VSync），彻底消除画面撕裂和残影
    SDL_SetRenderVSync(rend, 1); 

	SDL_StartTextInput(win);

	VoxWinInstance* inst = new VoxWinInstance();
	inst->window = win;
	inst->renderer = rend;
	inst->glContext = nullptr; // 不再需要 GL Context
	inst->resizeBuffer(width, height);
	inst->initTexture();

	int64_t id = g_winIdCounter++;
	g_windows[id] = inst;

#ifdef _WIN32
	HWND hwnd = (HWND)SDL_GetPointerProperty(
		SDL_GetWindowProperties(win),
		SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
	if (hwnd) {
		inst->origWndProc = (WNDPROC)SetWindowLongPtrW(
			hwnd, GWLP_WNDPROC, (LONG_PTR)vox_window_proc);
	}
#endif

	return id;
}

// ============================= 窗口状态控制 ==============================

inline void vox_window_hide(int64_t handle) {
    auto it = g_windows.find(handle);
    if (it != g_windows.end() && it->second && it->second->window) {
        SDL_HideWindow(it->second->window);
        // 只清空长按，防止切回时角色一直走
        for (int i = 0; i < 512; i++) {
            g_keysPressed[i] = false;
        }
        g_currentFrameCursor = 0; 
    }
}

inline bool vox_window_is_hidden(int64_t handle) {
    auto it = g_windows.find(handle);
    if (it != g_windows.end() && it->second && it->second->window) {
        return (SDL_GetWindowFlags(it->second->window) & SDL_WINDOW_HIDDEN) != 0;
    }
    return true;
}

inline void vox_window_show(int64_t handle) {
    auto it = g_windows.find(handle);
    if (it != g_windows.end() && it->second && it->second->window) {
        SDL_ShowWindow(it->second->window);
        SDL_RaiseWindow(it->second->window); // 强制置顶

        // ★ 核心：针对 Windows 强制夺取系统焦点
#if defined(_WIN32)
        // 获取底层的 Win32 窗口句柄
        HWND hwnd = (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(it->second->window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
        if (hwnd) {
            SetForegroundWindow(hwnd); // 强行激活该窗口
            SetActiveWindow(hwnd);
        }
#endif
    }
}

inline int vox_window_get_width(int64_t handle) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second || !it->second->window) return 0;
    int w = it->second->width;
    SDL_GetWindowSizeInPixels(it->second->window, &w, nullptr);
    return w;
}

inline int vox_window_get_height(int64_t handle) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second || !it->second->window) return 0;
    int h = it->second->height;
    SDL_GetWindowSizeInPixels(it->second->window, nullptr, &h);
    return h;
}

inline void vox_window_set_size(int64_t handle, int w, int h) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second || !it->second->window) return;
    if (w <= 0 || h <= 0) return;
    SDL_SetWindowSize(it->second->window, w, h);
    vox_window_sync_size(it->second);
}

inline void vox_window_set_resizable(int64_t handle, bool resizable) {
    auto it = g_windows.find(handle);
    if (it != g_windows.end() && it->second && it->second->window) {
        SDL_SetWindowResizable(it->second->window, resizable);
    }
}

inline void vox_window_set_bordered(int64_t handle, bool bordered) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second || !it->second->window) return;
    SDL_SetWindowBordered(it->second->window, bordered);
    vox_window_sync_size(it->second);
}

inline void vox_window_set_titlebar_visible(int64_t handle, bool visible) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second || !it->second->window) return;
#ifdef _WIN32
    HWND hwnd = (HWND)SDL_GetPointerProperty(
        SDL_GetWindowProperties(it->second->window),
        SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
    if (!hwnd) return;
    LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    if (visible) style |= WS_CAPTION;
    else         style &= ~WS_CAPTION;
    SetWindowLongPtrW(hwnd, GWL_STYLE, style);
    SetWindowPos(hwnd, NULL, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    vox_window_sync_size(it->second);
#else
    SDL_SetWindowBordered(it->second->window, visible);
#endif
}

inline void vox_window_set_always_on_top(int64_t handle, bool on) {
    auto it = g_windows.find(handle);
    if (it != g_windows.end() && it->second && it->second->window) {
        SDL_SetWindowAlwaysOnTop(it->second->window, on);
    }
}

inline void vox_window_set_opacity(int64_t handle, double opacity) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second || !it->second->window) return;
    if (opacity < 0.0) opacity = 0.0;
    if (opacity > 1.0) opacity = 1.0;
    SDL_SetWindowOpacity(it->second->window, (float)opacity);
}

inline void vox_window_set_skip_taskbar(int64_t handle, bool skip) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second || !it->second->window) return;
#ifdef _WIN32
    HWND hwnd = (HWND)SDL_GetPointerProperty(
        SDL_GetWindowProperties(it->second->window),
        SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
    if (!hwnd) return;
    LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if (skip) ex |= WS_EX_TOOLWINDOW;
    else      ex &= ~WS_EX_TOOLWINDOW;
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex);
    // 切换 tool window 后需要刷新一次窗口，任务栏按钮才会立即消失/恢复
    ShowWindow(hwnd, SW_HIDE);
    ShowWindow(hwnd, SW_SHOW);
#else
    (void)skip;
#endif
}

inline void vox_window_set_click_through(int64_t handle, bool through) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second || !it->second->window) return;
#ifdef _WIN32
    HWND hwnd = (HWND)SDL_GetPointerProperty(
        SDL_GetWindowProperties(it->second->window),
        SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
    if (!hwnd) return;
    LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if (through) ex |= (WS_EX_LAYERED | WS_EX_TRANSPARENT);
    else         ex &= ~(WS_EX_LAYERED | WS_EX_TRANSPARENT);
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex);
#else
    (void)through;
#endif
}

// 顺便加上动态修改窗口位置（用于做无边框拖拽）
inline void vox_window_set_pos(int64_t handle, int x, int y) {
    auto it = g_windows.find(handle);
    if (it != g_windows.end() && it->second && it->second->window) {
        SDL_SetWindowPosition(it->second->window, x, y);
    }
}

inline void vox_window_set_fullscreen(int64_t handle, bool fullscreen) {
	auto it = g_windows.find(handle);
	if (it == g_windows.end() || !it->second || !it->second->window) return;
	VoxWinInstance* win = it->second;

	if (win->isFullscreen == fullscreen) return;
	SDL_SetWindowFullscreen(win->window, fullscreen);
	win->isFullscreen = fullscreen;
}

inline bool vox_window_is_fullscreen(int64_t handle) {
	auto it = g_windows.find(handle);
	if (it != g_windows.end() && it->second) {
		return it->second->isFullscreen;
	}
	return false;
}

inline void vox_window_fill(int64_t handle, int r, int g, int b, int a) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second) return;

    VoxWinInstance* inst = it->second;
    // ★ 强制 Alpha 为 255（不透明），防止 Vox 默认 RGB 产生透明黑
    uint32_t color = (255u << 24) | 
                     ((uint32_t)(uint8_t)b << 16) |
                     ((uint32_t)(uint8_t)g << 8)  |
                     ((uint32_t)(uint8_t)r);

    std::fill(inst->bufferPixels.begin(), inst->bufferPixels.end(), color);
}

inline void vox_window_update(int64_t handle) {
	auto it = g_windows.find(handle);
	if (it == g_windows.end() || !it->second || !it->second->window) return;

	VoxWinInstance* inst = it->second;
	vox_apply_frame_cursor(inst);

	// 重新查询高分屏缩放后的实际像素尺寸
	int fbW = inst->width, fbH = inst->height;
	SDL_GetWindowSizeInPixels(inst->window, &fbW, &fbH);

	if (fbW != inst->width || fbH != inst->height) {
		inst->resizeBuffer(fbW, fbH);
	}

	//  极速把 CPU 内存像素直接推入 GPU 纹理
	if (inst->pixelTexture) {
		SDL_UpdateTexture(inst->pixelTexture, NULL, inst->bufferPixels.data(), inst->width * sizeof(uint32_t));
	}

	SDL_SetRenderDrawColor(inst->renderer, 0, 0, 0, 255);
	SDL_RenderClear(inst->renderer);
	
	if (inst->pixelTexture) {
		SDL_RenderTexture(inst->renderer, inst->pixelTexture, NULL, NULL);
	}
	
	SDL_RenderPresent(inst->renderer);

	// ★ 帧结束 → 允许下一帧重新收事件。
	//   这样任何循环只要画了 update() 就能自动收到鼠标/键盘，
	//   不必再手动调 vox_pump_os_messages()。
	g_eventsPolledThisFrame = false;
}

inline void vox_window_set_title(int64_t handle, vox::String title) {
	auto it = g_windows.find(handle);
	if (it != g_windows.end() && it->second && it->second->window) {
		SDL_SetWindowTitle(it->second->window, title.raw().c_str());
	}
}

inline void vox_window_close(int64_t handle) {
	auto it = g_windows.find(handle);
	if (it != g_windows.end()) {
		if (it->second) {
			it->second->destroy();
			delete it->second;
		}
		g_windows.erase(it);
	}
}

// =========================================================================
// ============================ 光栅化基础图形 =============================
// =========================================================================

static inline void vox_put_pixel_blend(VoxWinInstance* inst, int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
	if (!inst || x < 0 || y < 0 || x >= inst->width || y >= inst->height) return;
	if (inst->clip.enabled) {
		if (x < inst->clip.x || x >= inst->clip.x + inst->clip.w ||
			y < inst->clip.y || y >= inst->clip.y + inst->clip.h) return;
	}
	if (a == 0) return;

	size_t idx = (size_t)y * inst->width + x;
	if (a == 255) {
		inst->bufferPixels[idx] = 0xFF000000 | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
		return;
	}

	uint32_t dst = inst->bufferPixels[idx];
	uint8_t dstR = dst & 0xFF;
	uint8_t dstG = (dst >> 8) & 0xFF;
	uint8_t dstB = (dst >> 16) & 0xFF;

	float alpha = a / 255.0f;
	float invAlpha = 1.0f - alpha;

	uint8_t outR = (uint8_t)(r * alpha + dstR * invAlpha);
	uint8_t outG = (uint8_t)(g * alpha + dstG * invAlpha);
	uint8_t outB = (uint8_t)(b * alpha + dstB * invAlpha);

	inst->bufferPixels[idx] = 0xFF000000 | ((uint32_t)outB << 16) | ((uint32_t)outG << 8) | (uint32_t)outR;
}

// 基于亚像素覆盖率的抗锯齿像素写入
static inline void vox_put_pixel_aa(VoxWinInstance* inst, int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a, float cover) {
    if (!inst || cover <= 0.0f) return;
    if (cover > 1.0f) cover = 1.0f;
    
    // 将覆盖率叠加到原本的 Alpha 通道上
    uint8_t finalA = (uint8_t)(a * cover);
    vox_put_pixel_blend(inst, x, y, r, g, b, finalA);
}

inline void vox_draw_rect(int64_t handle, int x, int y, int w, int h, int r, int g, int b, int a, bool fill, int thickness) {
	auto it = g_windows.find(handle);
	if (it == g_windows.end() || !it->second || w <= 0 || h <= 0) return;
	VoxWinInstance* win = it->second;

	if (fill) {
		for (int cy = y; cy < y + h; ++cy) {
			for (int cx = x; cx < x + w; ++cx) {
				vox_put_pixel_blend(win, cx, cy, (uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)a);
			}
		}
	} else {
		for (int t = 0; t < thickness; ++t) {
			for (int cx = x + t; cx < x + w - t; ++cx) {
				vox_put_pixel_blend(win, cx, y + t, (uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)a);
				vox_put_pixel_blend(win, cx, y + h - 1 - t, (uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)a);
			}
			for (int cy = y + t; cy < y + h - t; ++cy) {
				vox_put_pixel_blend(win, x + t, cy, (uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)a);
				vox_put_pixel_blend(win, x + w - 1 - t, cy, (uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)a);
			}
		}
	}
}

inline void vox_draw_round_rect(int64_t handle, int x, int y, int w, int h, int radius, int r, int g, int b, int a, bool fill, int thickness) {
	auto it = g_windows.find(handle);
	if (it == g_windows.end() || !it->second || w <= 0 || h <= 0) return;
	VoxWinInstance* win = it->second;

	int rClamped = radius;
	if (rClamped * 2 > w) rClamped = w / 2;
	if (rClamped * 2 > h) rClamped = h / 2;
	if (rClamped <= 0) {
		vox_draw_rect(handle, x, y, w, h, r, g, b, a, fill, thickness);
		return;
	}

    float rSq = (float)(rClamped * rClamped);
    float innerR = (float)(rClamped - thickness);
    float innerRSq = innerR * innerR;
    if (innerRSq < 0) innerRSq = 0;

	for (int cy = y; cy < y + h; ++cy) {
		for (int cx = x; cx < x + w; ++cx) {
			int dx = 0, dy = 0;
			if (cx < x + rClamped) dx = (x + rClamped) - cx;
			else if (cx >= x + w - rClamped) dx = cx - (x + w - rClamped - 1);

			if (cy < y + rClamped) dy = (y + rClamped) - cy;
			else if (cy >= y + h - rClamped) dy = cy - (y + h - rClamped - 1);

            float cover = 1.0f;

            // 如果进入了圆角区域（x和y都超出直线范围）
			if (dx > 0 && dy > 0) {
                float distSq = (float)(dx * dx + dy * dy);
				if (fill) {
                    if (distSq > rSq + rClamped) continue;
                    if (distSq > rSq) {
                        float dist = std::sqrt(distSq);
                        cover = rClamped + 1.0f - dist;
                    }
                } else {
                    if (distSq > rSq + rClamped || distSq < innerRSq - rClamped) continue;
                    float dist = std::sqrt(distSq);
                    float outerCover = rClamped + 1.0f - dist;
                    float innerCover = dist - (innerR - 1.0f);
                    cover = std::min(outerCover, innerCover);
                }
			} else {
                if (!fill) {
                    bool isEdge = (cx < x + thickness || cx >= x + w - thickness ||
                                   cy < y + thickness || cy >= y + h - thickness);
                    if (!isEdge) continue;
                }
            }

            if (cover > 0.0f) {
                if (cover > 1.0f) cover = 1.0f;
                vox_put_pixel_aa(win, cx, cy, (uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)a, cover);
            }
		}
	}
}

inline void vox_draw_circle(int64_t handle, int x, int y, int radius, int r, int g, int b, int a, bool fill, int thickness) {
	auto it = g_windows.find(handle);
	if (it == g_windows.end() || !it->second || radius <= 0) return;
	VoxWinInstance* win = it->second;

	float rSq = (float)(radius * radius);
	float innerRSq = (float)((radius - thickness) * (radius - thickness));
	if (innerRSq < 0) innerRSq = 0;

	// 扩大 1 像素的扫描范围，用于处理抗锯齿边缘
	for (int dy = -radius - 1; dy <= radius + 1; ++dy) {
		for (int dx = -radius - 1; dx <= radius + 1; ++dx) {
			float distSq = (float)(dx * dx + dy * dy);
			
			if (fill) {
				// 填充圆：计算覆盖面积
				float cover = 1.0f;
				if (distSq > rSq) {
					// 平滑边缘：距离边缘 1 像素内衰减
					float dist = std::sqrt(distSq);
					if (dist > radius + 1.0f) continue;
					cover = radius + 1.0f - dist;
				}
				vox_put_pixel_aa(win, x + dx, y + dy, (uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)a, cover);
			} else {
				// 描边圆
				if (distSq <= rSq + radius && distSq >= innerRSq - radius) {
					float dist = std::sqrt(distSq);
					float cover = 0.0f;
					
					// 外边缘
					float outerCover = radius + 1.0f - dist;
					// 内边缘
					float innerRadius = radius - thickness;
					float innerCover = dist - (innerRadius - 1.0f);

					cover = std::min(outerCover, innerCover);
					if (cover > 1.0f) cover = 1.0f;
					
					if (cover > 0) {
						vox_put_pixel_aa(win, x + dx, y + dy, (uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)a, cover);
					}
				}
			}
		}
	}
}

inline void vox_draw_line(int64_t handle, int x1, int y1, int x2, int y2, int r, int g, int b, int a, int thickness) {
	auto it = g_windows.find(handle);
	if (it == g_windows.end() || !it->second) return;
	VoxWinInstance* win = it->second;

    // 为避免多重循环带来的性能损耗，如果是粗线条，仅绘制主心骨并加粗，边缘依然使用抗锯齿
    int halfT = thickness / 2;

    auto plot = [&](int x, int y, float c) {
        for (int ox = -halfT; ox <= halfT; ++ox) {
            for (int oy = -halfT; oy <= halfT; ++oy) {
                vox_put_pixel_aa(win, x + ox, y + oy, (uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)a, c);
            }
        }
    };

    auto ipart = [](float x) { return (int)std::floor(x); };
    auto round = [](float x) { return (int)std::floor(x + 0.5f); };
    auto fpart = [](float x) { return x - std::floor(x); };
    auto rfpart = [&](float x) { return 1.0f - fpart(x); };

    bool steep = std::abs(y2 - y1) > std::abs(x2 - x1);
    if (steep) {
        std::swap(x1, y1);
        std::swap(x2, y2);
    }
    if (x1 > x2) {
        std::swap(x1, x2);
        std::swap(y1, y2);
    }

    float dx = (float)(x2 - x1);
    float dy = (float)(y2 - y1);
    float gradient = (dx == 0.0f) ? 1.0f : dy / dx;

    // 处理第一个端点
    float xend = round((float)x1);
    float yend = y1 + gradient * (xend - x1);
    float xgap = rfpart((float)x1 + 0.5f);
    int xpxl1 = (int)xend;
    int ypxl1 = ipart(yend);
    
    if (steep) {
        plot(ypxl1, xpxl1, rfpart(yend) * xgap);
        plot(ypxl1 + 1, xpxl1, fpart(yend) * xgap);
    } else {
        plot(xpxl1, ypxl1, rfpart(yend) * xgap);
        plot(xpxl1, ypxl1 + 1, fpart(yend) * xgap);
    }
    
    float intery = yend + gradient;

    // 处理第二个端点
    xend = round((float)x2);
    yend = y2 + gradient * (xend - x2);
    xgap = fpart((float)x2 + 0.5f);
    int xpxl2 = (int)xend;
    int ypxl2 = ipart(yend);
    
    if (steep) {
        plot(ypxl2, xpxl2, rfpart(yend) * xgap);
        plot(ypxl2 + 1, xpxl2, fpart(yend) * xgap);
    } else {
        plot(xpxl2, ypxl2, rfpart(yend) * xgap);
        plot(xpxl2, ypxl2 + 1, fpart(yend) * xgap);
    }

    // 处理中间
    if (steep) {
        for (int x = xpxl1 + 1; x <= xpxl2 - 1; ++x) {
            plot(ipart(intery), x, rfpart(intery));
            plot(ipart(intery) + 1, x, fpart(intery));
            intery += gradient;
        }
    } else {
        for (int x = xpxl1 + 1; x <= xpxl2 - 1; ++x) {
            plot(x, ipart(intery), rfpart(intery));
            plot(x, ipart(intery) + 1, fpart(intery));
            intery += gradient;
        }
    }
}

inline void vox_draw_triangle(int64_t handle, int x1, int y1, int x2, int y2, int x3, int y3, int r, int g, int b, int a, bool fill, int thickness) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second) return;
    VoxWinInstance* win = it->second;

    if (fill) {
        // 1. 找到包围盒，减少遍历范围
        int minX = std::min({x1, x2, x3});
        int maxX = std::max({x1, x2, x3});
        int minY = std::min({y1, y2, y3});
        int maxY = std::max({y1, y2, y3});

        // 计算三角形有向面积的两倍 (叉乘)
        auto edge = [](int ax, int ay, int bx, int by, int px, int py) {
            return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
        };

        int area = edge(x1, y1, x2, y2, x3, y3);
        // 如果面积为正，说明顶点顺序不同，为了统一，内部判断时不区分顺逆时针
        if (area != 0) {
            bool isCCW = area > 0;

            for (int y = minY; y <= maxY; ++y) {
                for (int x = minX; x <= maxX; ++x) {
                    int w0 = edge(x1, y1, x2, y2, x, y);
                    int w1 = edge(x2, y2, x3, y3, x, y);
                    int w2 = edge(x3, y3, x1, y1, x, y);

                    // 点在三角形内的条件：三个叉乘结果符号相同
                    bool inside = isCCW ? (w0 >= 0 && w1 >= 0 && w2 >= 0) 
                                        : (w0 <= 0 && w1 <= 0 && w2 <= 0);
                    
                    if (inside) {
                        vox_put_pixel_blend(win, x, y, (uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)a);
                    }
                }
            }
        }
    } else {
        // 2. 描边模式：直接画三条抗锯齿线段
        vox_draw_line(handle, x1, y1, x2, y2, r, g, b, a, thickness);
        vox_draw_line(handle, x2, y2, x3, y3, r, g, b, a, thickness);
        vox_draw_line(handle, x3, y3, x1, y1, r, g, b, a, thickness);
    }
}


inline void vox_set_clip(int64_t handle, int x, int y, int w, int h) {
	auto it = g_windows.find(handle);
	if (it != g_windows.end() && it->second) {
		it->second->clip.enabled = true;
		it->second->clip.x = x;
		it->second->clip.y = y;
		it->second->clip.w = w;
		it->second->clip.h = h;
	}
}

inline void vox_reset_clip(int64_t handle) {
	auto it = g_windows.find(handle);
	if (it != g_windows.end() && it->second) {
		it->second->clip.enabled = false;
	}
}

// 生成 HSV 调色板（横轴色相，纵轴饱和度）
inline int64_t vox_image_create_hsv_palette(int w, int h) {
    VoxImageInstance* img = new VoxImageInstance();
    img->width = w; img->height = h;
    img->pixels.resize(w * h);
    for (int y = 0; y < h; ++y) {
        float s = 1.0f - (float)y / (h > 1 ? h - 1 : 1); 
        for (int x = 0; x < w; ++x) {
            float hue = (float)x / (w > 1 ? w - 1 : 1) * 360.0f; 
            float c = s;
            float hp = hue / 60.0f;
            float x_val = c * (1.0f - std::abs(std::fmod(hp, 2.0f) - 1.0f));
            float r = 0, g = 0, b = 0;
            if (hp < 1) { r = c; g = x_val; b = 0; }
            else if (hp < 2) { r = x_val; g = c; b = 0; }
            else if (hp < 3) { r = 0; g = c; b = x_val; }
            else if (hp < 4) { r = 0; g = x_val; b = c; }
            else if (hp < 5) { r = x_val; g = 0; b = c; }
            else { r = c; g = 0; b = x_val; }
            
            // ★ 补上 m（基础亮度）！由于 V=1，m = 1 - c
            float m = 1.0f - c;
            uint8_t R = (uint8_t)((r + m) * 255), G = (uint8_t)((g + m) * 255), B = (uint8_t)((b + m) * 255);
            
            img->pixels[y * w + x] = 0xFF000000 | (B << 16) | (G << 8) | R;
        }
    }
    int64_t id = g_imgIdCounter++;
    g_images[id] = img;
    return id;
}

// 生成单色亮度图（根据传入的 RGB 基础色，从上到下渐变到黑）
inline int64_t vox_image_create_value_bar(int w, int h, int r, int g, int b) {
    VoxImageInstance* img = new VoxImageInstance();
    img->width = w; img->height = h;
    img->pixels.resize(w * h);
    for (int y = 0; y < h; ++y) {
        float v = 1.0f - (float)y / (h > 1 ? h - 1 : 1);
        uint8_t R = (uint8_t)(r * v), G = (uint8_t)(g * v), B = (uint8_t)(b * v);
        for (int x = 0; x < w; ++x) {
            img->pixels[y * w + x] = 0xFF000000 | (B << 16) | (G << 8) | R;
        }
    }
    int64_t id = g_imgIdCounter++;
    g_images[id] = img;
    return id;
}

// 销毁生成的图像（避免每次滑动亮度条导致内存泄漏）
inline void vox_image_destroy_handle(int64_t handle) {
    auto it = g_images.find(handle);
    if (it != g_images.end()) {
        if (it->second) delete it->second;
        g_images.erase(it);
    }
}

// =========================================================================
// ============================= 图像 (Image) ==============================
// =========================================================================

inline int64_t vox_image_load(vox::String path) {
	std::string p = path.raw();
	if (p.size() >= 2 && ((p.front() == '"' && p.back() == '"') || (p.front() == '\'' && p.back() == '\''))) {
		p = p.substr(1, p.size() - 2);
	}

	int w = 0, h = 0, channels = 0;
	unsigned char* data = nullptr;
	std::vector<char> memData;

	// 1. 检查是否在打包资源中
	if (vox_get_bundled_resource(p, memData)) {
		data = stbi_load_from_memory((unsigned char*)memData.data(), (int)memData.size(), &w, &h, &channels, 4);
	} else {
		// 2. 从磁盘读取
		data = stbi_load(p.c_str(), &w, &h, &channels, 4);
	}

	if (!data) {
		std::cerr << "[Image Error] Failed to load image: " << p << std::endl;
		return 0;
	}

	VoxImageInstance* img = new VoxImageInstance();
	img->width = w;
	img->height = h;
	img->pixels.resize(w * h);

	for (int i = 0; i < w * h; ++i) {
		uint8_t r = data[i * 4 + 0];
		uint8_t g = data[i * 4 + 1];
		uint8_t b = data[i * 4 + 2];
		uint8_t a = data[i * 4 + 3];
		img->pixels[i] = ((uint32_t)a << 24) | ((uint32_t)b << 16) | ((uint32_t)g << 8) | r;
	}

	stbi_image_free(data);

	int64_t id = g_imgIdCounter++;
	g_images[id] = img;
	return id;
}

inline int vox_image_get_width(int64_t handle) {
	auto it = g_images.find(handle);
	return (it != g_images.end() && it->second) ? it->second->width : 0;
}

inline int vox_image_get_height(int64_t handle) {
	auto it = g_images.find(handle);
	return (it != g_images.end() && it->second) ? it->second->height : 0;
}

inline void vox_image_destroy(int64_t handle) {
	auto it = g_images.find(handle);
	if (it != g_images.end()) {
		if (it->second) delete it->second;
		g_images.erase(it);
	}
}

inline int64_t vox_image_crop(int64_t handle, int x, int y, int w, int h) {
	auto it = g_images.find(handle);
	if (it == g_images.end() || !it->second || w <= 0 || h <= 0) return 0;

	VoxImageInstance* src = it->second;

	// 边界限制
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if (x >= src->width || y >= src->height || w <= 0 || h <= 0) return 0;
	if (x + w > src->width) w = src->width - x;
	if (y + h > src->height) h = src->height - y;

	VoxImageInstance* cropped = new VoxImageInstance();
	cropped->width = w;
	cropped->height = h;
	cropped->pixels.resize((size_t)w * h);

	for (int dy = 0; dy < h; ++dy) {
		for (int dx = 0; dx < w; ++dx) {
			size_t srcIdx = (size_t)(y + dy) * src->width + (x + dx);
			size_t dstIdx = (size_t)dy * w + dx;
			cropped->pixels[dstIdx] = src->pixels[srcIdx];
		}
	}

	int64_t id = g_imgIdCounter++;
	g_images[id] = cropped;
	return id;
}

inline void vox_draw_image(int64_t handle, int64_t imgHandle, int x, int y, int w, int h) {
	auto it = g_windows.find(handle);
	auto imgIt = g_images.find(imgHandle);
	if (it == g_windows.end() || !it->second || imgIt == g_images.end() || !imgIt->second) return;

	VoxWinInstance* win = it->second;
	VoxImageInstance* img = imgIt->second;

	int drawW = (w > 0) ? w : img->width;
	int drawH = (h > 0) ? h : img->height;

	for (int dy = 0; dy < drawH; ++dy) {
		int srcY = (dy * img->height) / drawH;
		for (int dx = 0; dx < drawW; ++dx) {
			int srcX = (dx * img->width) / drawW;
			uint32_t c = img->pixels[(size_t)srcY * img->width + srcX];
			uint8_t r = c & 0xFF;
			uint8_t g = (c >> 8) & 0xFF;
			uint8_t b = (c >> 16) & 0xFF;
			uint8_t a = (c >> 24) & 0xFF;
			vox_put_pixel_blend(win, x + dx, y + dy, r, g, b, a);
		}
	}
}

// ★ 带方向（翻转 + 顺时针旋转）的图片绘制。
//   flipX/flipY 在图片本地空间翻转，angle 围绕绘制矩形中心旋转（单位：度）。
inline void vox_draw_image_ex(int64_t handle, int64_t imgHandle,
                              int x, int y, int w, int h,
                              bool flipX, bool flipY, double angleDeg) {
	auto it = g_windows.find(handle);
	auto imgIt = g_images.find(imgHandle);
	if (it == g_windows.end() || !it->second || imgIt == g_images.end() || !imgIt->second) return;

	VoxWinInstance* win = it->second;
	VoxImageInstance* img = imgIt->second;

	int drawW = (w > 0) ? w : img->width;
	int drawH = (h > 0) ? h : img->height;
	if (drawW <= 0 || drawH <= 0 || img->width <= 0 || img->height <= 0) return;

	// 无旋转：直接翻转采样
	if (std::fabs(angleDeg) < 1e-9) {
		for (int dy = 0; dy < drawH; ++dy) {
			int sy = (int)((int64_t)dy * img->height / drawH);
			if (flipY) sy = img->height - 1 - sy;
			for (int dx = 0; dx < drawW; ++dx) {
				int sx = (int)((int64_t)dx * img->width / drawW);
				if (flipX) sx = img->width - 1 - sx;
				if (sx < 0 || sx >= img->width || sy < 0 || sy >= img->height) continue;
				uint32_t c = img->pixels[(size_t)sy * img->width + sx];
				uint8_t r = c & 0xFF;
				uint8_t g = (c >> 8) & 0xFF;
				uint8_t b = (c >> 16) & 0xFF;
				uint8_t a = (c >> 24) & 0xFF;
				vox_put_pixel_blend(win, x + dx, y + dy, r, g, b, a);
			}
		}
		return;
	}

	const double rad = angleDeg * 3.14159265358979323846 / 180.0;
	const double ca = std::cos(rad);
	const double sa = std::sin(rad);

	const double cx = x + drawW * 0.5;
	const double cy = y + drawH * 0.5;
	const double hw = drawW * 0.5;
	const double hh = drawH * 0.5;

	// 旋转后包围盒（逆变换时只需要落在旋转矩形内的目标像素）
	double minX = 1e30, minY = 1e30, maxX = -1e30, maxY = -1e30;
	const double cornersX[4] = { -hw, hw, hw, -hw };
	const double cornersY[4] = { -hh, -hh, hh, hh };
	for (int k = 0; k < 4; ++k) {
		double px = ca * cornersX[k] - sa * cornersY[k] + cx;
		double py = sa * cornersX[k] + ca * cornersY[k] + cy;
		minX = std::min(minX, px); maxX = std::max(maxX, px);
		minY = std::min(minY, py); maxY = std::max(maxY, py);
	}

	const int x0 = (int)std::floor(minX) - 1;
	const int y0 = (int)std::floor(minY) - 1;
	const int x1 = (int)std::ceil(maxX) + 1;
	const int y1 = (int)std::ceil(maxY) + 1;

	for (int py = y0; py <= y1; ++py) {
		for (int px = x0; px <= x1; ++px) {
			double dxp = (px + 0.5) - cx;
			double dyp = (py + 0.5) - cy;

			// 逆旋转回绘制矩形的本地坐标
			double u =  ca * dxp + sa * dyp;
			double v = -sa * dxp + ca * dyp;

			double nx = u / drawW + 0.5;
			double ny = v / drawH + 0.5;
			if (nx < 0.0 || nx >= 1.0 || ny < 0.0 || ny >= 1.0) continue;

			if (flipX) nx = 1.0 - nx;
			if (flipY) ny = 1.0 - ny;

			int sx = (int)(nx * img->width);
			int sy = (int)(ny * img->height);
			if (sx < 0) sx = 0;
			if (sx >= img->width)  sx = img->width - 1;
			if (sy < 0) sy = 0;
			if (sy >= img->height) sy = img->height - 1;

			uint32_t c = img->pixels[(size_t)sy * img->width + sx];
			uint8_t r = c & 0xFF;
			uint8_t g = (c >> 8) & 0xFF;
			uint8_t b = (c >> 16) & 0xFF;
			uint8_t a = (c >> 24) & 0xFF;
			vox_put_pixel_blend(win, px, py, r, g, b, a);
		}
	}
}

// =========================================================================
// =============================== SVG 支持 ================================
// =========================================================================

static inline uint32_t vox_parse_svg_color(const std::string& colorStr) {
	std::string s = colorStr;
	s.erase(std::remove_if(s.begin(), s.end(), ::isspace), s.end());
	if (s == "none" || s.empty()) return 0;
	if (s == "red") return 0xFFFF0000;
	if (s == "green") return 0xFF00FF00;
	if (s == "blue") return 0xFF0000FF;
	if (s == "white") return 0xFFFFFFFF;
	if (s == "black") return 0xFF000000;
	if (s == "yellow") return 0xFFFFFF00;

	if (s[0] == '#') {
		std::string hex = s.substr(1);
		if (hex.length() == 3) {
			std::string fullHex = "";
			for (char c : hex) { fullHex += c; fullHex += c; }
			hex = fullHex;
		}
		if (hex.length() == 6) {
			unsigned int r = 0, g = 0, b = 0;
			if (sscanf(hex.c_str(), "%02x%02x%02x", &r, &g, &b) == 3) {
				return 0xFF000000 | (b << 16) | (g << 8) | r;
			}
		} else if (hex.length() == 8) {
			unsigned int r = 0, g = 0, b = 0, a = 0;
			if (sscanf(hex.c_str(), "%02x%02x%02x%02x", &r, &g, &b, &a) == 4) {
				return (a << 24) | (b << 16) | (g << 8) | r;
			}
		}
	} else if (s.rfind("rgb(", 0) == 0) {
		int r = 0, g = 0, b = 0;
		if (sscanf(s.c_str(), "rgb(%d,%d,%d)", &r, &g, &b) >= 3) {
			return 0xFF000000 | ((b & 0xFF) << 16) | ((g & 0xFF) << 8) | (r & 0xFF);
		}
	}
	return 0xFF000000;
}

static inline std::string vox_get_svg_attr(const std::string& tag, const std::string& attrName) {
	std::string search1 = attrName + "=\"";
	size_t pos = tag.find(search1);
	if (pos != std::string::npos) {
		pos += search1.length();
		size_t endPos = tag.find("\"", pos);
		return (endPos == std::string::npos) ? "" : tag.substr(pos, endPos - pos);
	}
	std::string search2 = attrName + "='";
	pos = tag.find(search2);
	if (pos != std::string::npos) {
		pos += search2.length();
		size_t endPos = tag.find("'", pos);
		return (endPos == std::string::npos) ? "" : tag.substr(pos, endPos - pos);
	}
	std::string style = (attrName == "style")
		? std::string()
		: vox_get_svg_attr(tag, "style");
	if (!style.empty()) {
		size_t sPos = style.find(attrName + ":");
		if (sPos != std::string::npos) {
			sPos += attrName.length() + 1;
			size_t sEnd = style.find(";", sPos);
			std::string val = (sEnd == std::string::npos) ? style.substr(sPos) : style.substr(sPos, sEnd - sPos);
			val.erase(std::remove_if(val.begin(), val.end(), ::isspace), val.end());
			return val;
		}
	}
	return "";
}

static inline void vox_eval_cubic_bezier(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, std::vector<VoxSvgElement::Point>& outPts, int segments = 12) {
	for (int i = 1; i <= segments; ++i) {
		float t = (float)i / (float)segments;
		float it = 1.0f - t;
		float px = it * it * it * x0 + 3.0f * it * it * t * x1 + 3.0f * it * t * t * x2 + t * t * t * x3;
		float py = it * it * it * y0 + 3.0f * it * it * t * y1 + 3.0f * it * t * t * y2 + t * t * t * y3;
		outPts.push_back({ px, py });
	}
}

static inline std::vector<std::vector<VoxSvgElement::Point>> vox_parse_svg_path_contours(const std::string& d) {
	std::vector<std::vector<VoxSvgElement::Point>> contours;
	std::vector<VoxSvgElement::Point> curContour;

	float curX = 0, curY = 0;
	float startX = 0, startY = 0;
	size_t i = 0;
	size_t len = d.length();
	char lastCmd = 'M';

	auto skipW = [&]() {
		while (i < len && (d[i] == ' ' || d[i] == ',' || d[i] == '\t' || d[i] == '\r' || d[i] == '\n')) i++;
	};

	auto readFloat = [&]() -> float {
		skipW();
		if (i >= len) return 0.0f;
		size_t start = i;
		if (d[i] == '+' || d[i] == '-') i++;
		bool hasDot = false;
		while (i < len && ((d[i] >= '0' && d[i] <= '9') || (!hasDot && d[i] == '.'))) {
			if (d[i] == '.') hasDot = true;
			i++;
		}
		if (i == start) return 0.0f;
		try {
			return std::stof(d.substr(start, i - start));
		} catch (...) { return 0.0f; }
	};

	while (i < len) {
		skipW();
		if (i >= len) break;
		char c = d[i];
		if (std::isalpha((unsigned char)c)) {
			lastCmd = c;
			i++;
		}

		if (lastCmd == 'M' || lastCmd == 'm') {
			float px = readFloat();
			float py = readFloat();
			if (lastCmd == 'm') { px += curX; py += curY; }
			curX = px; curY = py;
			startX = px; startY = py;
			if (!curContour.empty()) {
				contours.push_back(curContour);
				curContour.clear();
			}
			curContour.push_back({ curX, curY });
			lastCmd = (lastCmd == 'M') ? 'L' : 'l';
		} else if (lastCmd == 'L' || lastCmd == 'l') {
			float px = readFloat();
			float py = readFloat();
			if (lastCmd == 'l') { px += curX; py += curY; }
			curX = px; curY = py;
			curContour.push_back({ curX, curY });
		} else if (lastCmd == 'H' || lastCmd == 'h') {
			float px = readFloat();
			if (lastCmd == 'h') px += curX;
			curX = px;
			curContour.push_back({ curX, curY });
		} else if (lastCmd == 'V' || lastCmd == 'v') {
			float py = readFloat();
			if (lastCmd == 'v') py += curY;
			curY = py;
			curContour.push_back({ curX, curY });
		} else if (lastCmd == 'C' || lastCmd == 'c') {
			float x1 = readFloat(), y1 = readFloat();
			float x2 = readFloat(), y2 = readFloat();
			float x3 = readFloat(), y3 = readFloat();
			if (lastCmd == 'c') {
				x1 += curX; y1 += curY;
				x2 += curX; y2 += curY;
				x3 += curX; y3 += curY;
			}
			vox_eval_cubic_bezier(curX, curY, x1, y1, x2, y2, x3, y3, curContour);
			curX = x3; curY = y3;
		} else if (lastCmd == 'Z' || lastCmd == 'z') {
			curX = startX; curY = startY;
			curContour.push_back({ curX, curY });
			if (!curContour.empty()) {
				contours.push_back(curContour);
				curContour.clear();
			}
		} else {
			i++;
		}
	}

	if (!curContour.empty()) {
		contours.push_back(curContour);
	}
	return contours;
}

static inline void vox_fill_polygon(VoxWinInstance* win, const std::vector<VoxSvgElement::Point>& pts, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
	if (pts.size() < 3 || !win) return;
	int minY = win->height, maxY = 0;
	for (const auto& p : pts) {
		int py = (int)p.y;
		if (py < minY) minY = py;
		if (py > maxY) maxY = py;
	}
	if (minY < 0) minY = 0;
	if (maxY >= win->height) maxY = win->height - 1;

	for (int y = minY; y <= maxY; ++y) {
		std::vector<int> nodeX;
		size_t j = pts.size() - 1;
		for (size_t i = 0; i < pts.size(); ++i) {
			if ((pts[i].y < (float)y && pts[j].y >= (float)y) || (pts[j].y < (float)y && pts[i].y >= (float)y)) {
				int nx = (int)(pts[i].x + ((float)y - pts[i].y) / (pts[j].y - pts[i].y) * (pts[j].x - pts[i].x));
				nodeX.push_back(nx);
			}
			j = i;
		}
		std::sort(nodeX.begin(), nodeX.end());
		for (size_t i = 0; i + 1 < nodeX.size(); i += 2) {
			int x1 = nodeX[i];
			int x2 = nodeX[i + 1];
			for (int cx = x1; cx <= x2; ++cx) {
				vox_put_pixel_blend(win, cx, y, r, g, b, a);
			}
		}
	}
}

inline int64_t vox_svg_load(vox::String path) {
	std::string p = path.raw();
	if (p.size() >= 2 && ((p.front() == '"' && p.back() == '"') || (p.front() == '\'' && p.back() == '\''))) {
		p = p.substr(1, p.size() - 2);
	}

	std::string xml;
	std::vector<char> memData;

	if (vox_get_bundled_resource(p, memData)) {
		xml.assign(memData.begin(), memData.end());
	} else {
		std::ifstream file(p);
		if (!file.is_open()) {
			std::cerr << "[SVG Error] Cannot open file: " << p << std::endl;
			return 0;
		}
		std::stringstream buffer;
		buffer << file.rdbuf();
		xml = buffer.str();
	}

	VoxSvgInstance* svg = new VoxSvgInstance();
	svg->rawXml = xml;
	svg->viewWidth = 100.0f;
	svg->viewHeight = 100.0f;

	std::string vb = vox_get_svg_attr(xml, "viewBox");
	if (!vb.empty()) {
		float minX, minY, w, h;
		if (sscanf(vb.c_str(), "%f %f %f %f", &minX, &minY, &w, &h) >= 4) {
			svg->viewWidth = w;
			svg->viewHeight = h;
            svg->minX = minX;
            svg->minY = minY;
		}
	} else {
		std::string wStr = vox_get_svg_attr(xml, "width");
		std::string hStr = vox_get_svg_attr(xml, "height");
		if (!wStr.empty()) svg->viewWidth = std::stof(wStr);
		if (!hStr.empty()) svg->viewHeight = std::stof(hStr);
	}

	size_t pos = 0;
	while ((pos = xml.find("<", pos)) != std::string::npos) {
		size_t endPos = xml.find(">", pos);
		if (endPos == std::string::npos) break;
		std::string tag = xml.substr(pos, endPos - pos + 1);
		pos = endPos + 1;

		if (tag.rfind("<rect", 0) == 0) {
			VoxSvgElement el;
			el.type = VoxSvgElement::RECT;
			std::string x = vox_get_svg_attr(tag, "x");
			std::string y = vox_get_svg_attr(tag, "y");
			std::string w = vox_get_svg_attr(tag, "width");
			std::string h = vox_get_svg_attr(tag, "height");
			std::string rx = vox_get_svg_attr(tag, "rx");
			std::string fill = vox_get_svg_attr(tag, "fill");
			std::string stroke = vox_get_svg_attr(tag, "stroke");
			std::string sw = vox_get_svg_attr(tag, "stroke-width");

			el.x = x.empty() ? 0 : std::stof(x);
			el.y = y.empty() ? 0 : std::stof(y);
			el.w = w.empty() ? 0 : std::stof(w);
			el.h = h.empty() ? 0 : std::stof(h);
			el.rx = rx.empty() ? 0 : std::stof(rx);
			el.ry = el.rx;
			el.hasFill = (fill != "none");
			el.fillColor = fill.empty() ? 0xFF000000 : vox_parse_svg_color(fill);
			el.hasStroke = (!stroke.empty() && stroke != "none");
			el.strokeColor = stroke.empty() ? 0 : vox_parse_svg_color(stroke);
			el.strokeWidth = sw.empty() ? 1.0f : std::stof(sw);
			svg->elements.push_back(el);
		} else if (tag.rfind("<circle", 0) == 0) {
			VoxSvgElement el;
			el.type = VoxSvgElement::CIRCLE;
			std::string cx = vox_get_svg_attr(tag, "cx");
			std::string cy = vox_get_svg_attr(tag, "cy");
			std::string r = vox_get_svg_attr(tag, "r");
			std::string fill = vox_get_svg_attr(tag, "fill");
			std::string stroke = vox_get_svg_attr(tag, "stroke");
			std::string sw = vox_get_svg_attr(tag, "stroke-width");

			el.cx = cx.empty() ? 0 : std::stof(cx);
			el.cy = cy.empty() ? 0 : std::stof(cy);
			el.r = r.empty() ? 0 : std::stof(r);
			el.hasFill = (fill != "none");
			el.fillColor = fill.empty() ? 0xFF000000 : vox_parse_svg_color(fill);
			el.hasStroke = (!stroke.empty() && stroke != "none");
			el.strokeColor = stroke.empty() ? 0 : vox_parse_svg_color(stroke);
			el.strokeWidth = sw.empty() ? 1.0f : std::stof(sw);
			svg->elements.push_back(el);
		} else if (tag.rfind("<line", 0) == 0) {
			VoxSvgElement el;
			el.type = VoxSvgElement::LINE;
			std::string x1 = vox_get_svg_attr(tag, "x1");
			std::string y1 = vox_get_svg_attr(tag, "y1");
			std::string x2 = vox_get_svg_attr(tag, "x2");
			std::string y2 = vox_get_svg_attr(tag, "y2");
			std::string stroke = vox_get_svg_attr(tag, "stroke");
			std::string sw = vox_get_svg_attr(tag, "stroke-width");

			el.x1 = x1.empty() ? 0 : std::stof(x1);
			el.y1 = y1.empty() ? 0 : std::stof(y1);
			el.x2 = x2.empty() ? 0 : std::stof(x2);
			el.y2 = y2.empty() ? 0 : std::stof(y2);
			el.hasStroke = (stroke != "none");
			el.strokeColor = stroke.empty() ? 0xFF000000 : vox_parse_svg_color(stroke);
			el.strokeWidth = sw.empty() ? 1.0f : std::stof(sw);
			svg->elements.push_back(el);
		} else if (tag.rfind("<path", 0) == 0) {
			std::string d = vox_get_svg_attr(tag, "d");
			if (!d.empty()) {
				std::string fill = vox_get_svg_attr(tag, "fill");
				std::string stroke = vox_get_svg_attr(tag, "stroke");
				std::string sw = vox_get_svg_attr(tag, "stroke-width");

				auto contours = vox_parse_svg_path_contours(d);
				for (const auto& contour : contours) {
					VoxSvgElement el;
					el.type = VoxSvgElement::PATH;
					el.points = contour;
					el.hasFill = (fill != "none");
					el.fillColor = fill.empty() ? 0xFF000000 : vox_parse_svg_color(fill);
					el.hasStroke = (!stroke.empty() && stroke != "none");
					el.strokeColor = stroke.empty() ? 0 : vox_parse_svg_color(stroke);
					el.strokeWidth = sw.empty() ? 1.0f : std::stof(sw);
					svg->elements.push_back(el);
				}
			}
		}
	}


	// ★ 纯正包围盒计算，恢复归位
	float minX = 999999.0f, minY = 999999.0f;
	float maxX = -999999.0f, maxY = -999999.0f;
	bool hasGeometry = false;

	for (const auto& el : svg->elements) {
		if (el.type == VoxSvgElement::RECT) {
			hasGeometry = true;
			if (el.x < minX) minX = el.x;
			if (el.y < minY) minY = el.y;
			if (el.x + el.w > maxX) maxX = el.x + el.w;
			if (el.y + el.h > maxY) maxY = el.y + el.h;
		} else if (el.type == VoxSvgElement::CIRCLE) {
			hasGeometry = true;
			if (el.cx - el.r < minX) minX = el.cx - el.r;
			if (el.cy - el.r < minY) minY = el.cy - el.r;
			if (el.cx + el.r > maxX) maxX = el.cx + el.r;
			if (el.cy + el.r > maxY) maxY = el.cy + el.r;
		} else if (el.type == VoxSvgElement::LINE) {
			hasGeometry = true;
			if (el.x1 < minX) minX = el.x1;
			if (el.y1 < minY) minY = el.y1;
			if (el.x2 < minX) minX = el.x2;
			if (el.y2 < minY) minY = el.y2;
			if (el.x1 > maxX) maxX = el.x1;
			if (el.y1 > maxY) maxY = el.y1;
			if (el.x2 > maxX) maxX = el.x2;
			if (el.y2 > maxY) maxY = el.y2;
		} else if (el.type == VoxSvgElement::PATH) {
			hasGeometry = true;
			for (const auto& pt : el.points) {
				if (pt.x < minX) minX = pt.x;
				if (pt.y < minY) minY = pt.y;
				if (pt.x > maxX) maxX = pt.x;
				if (pt.y > maxY) maxY = pt.y;
			}
		}
	}

	if (hasGeometry && minX != 999999.0f) {
		svg->minX = minX;
		svg->minY = minY;
		svg->viewWidth = (maxX - minX);
		svg->viewHeight = (maxY - minY);
		if (svg->viewWidth < 1.0f) svg->viewWidth = 1.0f;
		if (svg->viewHeight < 1.0f) svg->viewHeight = 1.0f;
	}

	int64_t id = g_svgIdCounter++;
	g_svgs[id] = svg;

	return id;
}

inline int vox_svg_get_width(int64_t handle) {
	auto it = g_svgs.find(handle);
	return (it != g_svgs.end() && it->second) ? (int)it->second->viewWidth : 0;
}

inline int vox_svg_get_height(int64_t handle) {
	auto it = g_svgs.find(handle);
	return (it != g_svgs.end() && it->second) ? (int)it->second->viewHeight : 0;
}

inline void vox_svg_destroy(int64_t handle) {
	auto it = g_svgs.find(handle);
	if (it != g_svgs.end()) {
		if (it->second) delete it->second;
		g_svgs.erase(it);
	}
}

inline void vox_draw_svg(int64_t handle, int64_t svgHandle, int x, int y, int w, int h) {
	auto winIt = g_windows.find(handle);
	auto svgIt = g_svgs.find(svgHandle);
	if (winIt == g_windows.end() || !winIt->second || svgIt == g_svgs.end() || !svgIt->second) return;

	VoxWinInstance* win = winIt->second;
	VoxSvgInstance* svg = svgIt->second;

	float scaleX = (w > 0) ? ((float)w / svg->viewWidth) : 1.0f;
	float scaleY = (h > 0) ? ((float)h / svg->viewHeight) : 1.0f;

	float offsetX = x - svg->minX * scaleX;
	float offsetY = y - svg->minY * scaleY;

	for (const auto& el : svg->elements) {
		if (el.type == VoxSvgElement::RECT) {
			int rx = (int)std::round(offsetX + el.x * scaleX);
			int ry = (int)std::round(offsetY + el.y * scaleY);
			int rw = (int)std::round(el.w * scaleX);
			int rh = (int)std::round(el.h * scaleY);
			int rRadius = (int)std::round(el.rx * scaleX);

			if (el.hasFill) {
				uint8_t cr = el.fillColor & 0xFF;
				uint8_t cg = (el.fillColor >> 8) & 0xFF;
				uint8_t cb = (el.fillColor >> 16) & 0xFF;
				uint8_t ca = (el.fillColor >> 24) & 0xFF;
				if (rRadius > 0) {
					vox_draw_round_rect(handle, rx, ry, rw, rh, rRadius, cr, cg, cb, ca, true, 1);
				} else {
					vox_draw_rect(handle, rx, ry, rw, rh, cr, cg, cb, ca, true, 1);
				}
			}
			if (el.hasStroke) {
				uint8_t sr = el.strokeColor & 0xFF;
				uint8_t sg = (el.strokeColor >> 8) & 0xFF;
				uint8_t sb = (el.strokeColor >> 16) & 0xFF;
				uint8_t sa = (el.strokeColor >> 24) & 0xFF;
				int thick = (int)std::round(el.strokeWidth * ((scaleX + scaleY) / 2.0f));
				if (thick < 1) thick = 1;
				if (rRadius > 0) {
					vox_draw_round_rect(handle, rx, ry, rw, rh, rRadius, sr, sg, sb, sa, false, thick);
				} else {
					vox_draw_rect(handle, rx, ry, rw, rh, sr, sg, sb, sa, false, thick);
				}
			}
		} else if (el.type == VoxSvgElement::CIRCLE) {
			int cx = (int)std::round(offsetX + el.cx * scaleX);
			int cy = (int)std::round(offsetY + el.cy * scaleY);
			int cr = (int)std::round(el.r * ((scaleX + scaleY) / 2.0f));

			if (el.hasFill) {
				uint8_t r = el.fillColor & 0xFF;
				uint8_t g = (el.fillColor >> 8) & 0xFF;
				uint8_t b = (el.fillColor >> 16) & 0xFF;
				uint8_t a = (el.fillColor >> 24) & 0xFF;
				vox_draw_circle(handle, cx, cy, cr, r, g, b, a, true, 1);
			}
			if (el.hasStroke) {
				uint8_t r = el.strokeColor & 0xFF;
				uint8_t g = (el.strokeColor >> 8) & 0xFF;
				uint8_t b = (el.strokeColor >> 16) & 0xFF;
				uint8_t a = (el.strokeColor >> 24) & 0xFF;
				int thick = (int)std::round(el.strokeWidth * ((scaleX + scaleY) / 2.0f));
				if (thick < 1) thick = 1;
				vox_draw_circle(handle, cx, cy, cr, r, g, b, a, false, thick);
			}
		} else if (el.type == VoxSvgElement::LINE) {
			int x1 = (int)std::round(offsetX + el.x1 * scaleX);
			int y1 = (int)std::round(offsetY + el.y1 * scaleY);
			int x2 = (int)std::round(offsetX + el.x2 * scaleX);
			int y2 = (int)std::round(offsetY + el.y2 * scaleY);
			if (el.hasStroke) {
				uint8_t r = el.strokeColor & 0xFF;
				uint8_t g = (el.strokeColor >> 8) & 0xFF;
				uint8_t b = (el.strokeColor >> 16) & 0xFF;
				uint8_t a = (el.strokeColor >> 24) & 0xFF;
				int thick = (int)std::round(el.strokeWidth * ((scaleX + scaleY) / 2.0f));
				if (thick < 1) thick = 1;
				vox_draw_line(handle, x1, y1, x2, y2, r, g, b, a, thick);
			}
		} else if (el.type == VoxSvgElement::PATH) {
			if (el.points.size() < 2) continue;
			std::vector<VoxSvgElement::Point> transformedPts;
			transformedPts.reserve(el.points.size());
			for (const auto& pt : el.points) {
				transformedPts.push_back({
					offsetX + pt.x * scaleX,
					offsetY + pt.y * scaleY
				});
			}

			if (el.hasFill) {
				uint8_t r = el.fillColor & 0xFF;
				uint8_t g = (el.fillColor >> 8) & 0xFF;
				uint8_t b = (el.fillColor >> 16) & 0xFF;
				uint8_t a = (el.fillColor >> 24) & 0xFF;
				vox_fill_polygon(win, transformedPts, r, g, b, a);
			}

			if (el.hasStroke) {
				uint8_t r = el.strokeColor & 0xFF;
				uint8_t g = (el.strokeColor >> 8) & 0xFF;
				uint8_t b = (el.strokeColor >> 16) & 0xFF;
				uint8_t a = (el.strokeColor >> 24) & 0xFF;
				int thick = (int)std::round(el.strokeWidth * ((scaleX + scaleY) / 2.0f));
				if (thick < 1) thick = 1;
				for (size_t i = 0; i + 1 < transformedPts.size(); ++i) {
					int px1 = (int)std::round(transformedPts[i].x);
					int py1 = (int)std::round(transformedPts[i].y);
					int px2 = (int)std::round(transformedPts[i + 1].x);
					int py2 = (int)std::round(transformedPts[i + 1].y);
					vox_draw_line(handle, px1, py1, px2, py2, r, g, b, a, thick);
				}
			}
		}
	}
}

// ★ 带方向（翻转 + 顺时针旋转）的 SVG 绘制。
//   无变换时直接复用原实现，保证像素级行为一致。
inline void vox_draw_svg_ex(int64_t handle, int64_t svgHandle,
                            int x, int y, int w, int h,
                            bool flipX, bool flipY, double angleDeg) {
	if (!flipX && !flipY && std::fabs(angleDeg) < 1e-9) {
		vox_draw_svg(handle, svgHandle, x, y, w, h);
		return;
	}

	auto winIt = g_windows.find(handle);
	auto svgIt = g_svgs.find(svgHandle);
	if (winIt == g_windows.end() || !winIt->second || svgIt == g_svgs.end() || !svgIt->second) return;

	VoxWinInstance* win = winIt->second;
	VoxSvgInstance* svg = svgIt->second;

	const float drawW = (w > 0) ? (float)w : svg->viewWidth;
	const float drawH = (h > 0) ? (float)h : svg->viewHeight;
	const float centerX = x + drawW * 0.5f;
	const float centerY = y + drawH * 0.5f;

	const double rad = angleDeg * 3.14159265358979323846 / 180.0;
	const float ca = (float)std::cos(rad);
	const float sa = (float)std::sin(rad);

	const float scaleX = (svg->viewWidth  > 0) ? drawW / svg->viewWidth  : 1.0f;
	const float scaleY = (svg->viewHeight > 0) ? drawH / svg->viewHeight : 1.0f;
	const float scale  = (scaleX + scaleY) * 0.5f;

	auto mapPt = [&](float lx, float ly) -> VoxSvgElement::Point {
		float nx = (svg->viewWidth  > 0) ? (lx - svg->minX) / svg->viewWidth  : 0.0f;
		float ny = (svg->viewHeight > 0) ? (ly - svg->minY) / svg->viewHeight : 0.0f;
		if (flipX) nx = 1.0f - nx;
		if (flipY) ny = 1.0f - ny;

		float px = nx * drawW - drawW * 0.5f;
		float py = ny * drawH - drawH * 0.5f;
		return { centerX + ca * px - sa * py,
		         centerY + sa * px + ca * py };
	};

	auto splitColor = [](uint32_t c, uint8_t& r, uint8_t& g, uint8_t& b, uint8_t& a) {
		r = c & 0xFF;
		g = (c >> 8) & 0xFF;
		b = (c >> 16) & 0xFF;
		a = (c >> 24) & 0xFF;
	};

	auto strokePolyline = [&](const std::vector<VoxSvgElement::Point>& pts,
	                          bool closed, int thick,
	                          uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
		if (pts.size() < 2) return;
		const std::size_t n = pts.size();
		const std::size_t edges = closed ? n : n - 1;
		for (std::size_t i = 0; i < edges; ++i) {
			const auto& p1 = pts[i];
			const auto& p2 = pts[(i + 1) % n];
			vox_draw_line(handle,
			              (int)std::round(p1.x), (int)std::round(p1.y),
			              (int)std::round(p2.x), (int)std::round(p2.y),
			              r, g, b, a, thick);
		}
	};

	for (const auto& el : svg->elements) {
		uint8_t fr = 0, fg = 0, fb = 0, fa = 0;
		uint8_t sr = 0, sg = 0, sb = 0, sa = 0;
		if (el.hasFill)   splitColor(el.fillColor, fr, fg, fb, fa);
		if (el.hasStroke) splitColor(el.strokeColor, sr, sg, sb, sa);

		int thick = (int)std::round(el.strokeWidth * scale);
		if (thick < 1) thick = 1;

		if (el.type == VoxSvgElement::RECT) {
			float radius = (el.rx > 0) ? el.rx : el.ry;

			// 无旋转：翻转只会平移矩形，仍是轴对齐矩形
			if (std::fabs(angleDeg) < 1e-9) {
				VoxSvgElement::Point a = mapPt(el.x, el.y);
				VoxSvgElement::Point b = mapPt(el.x + el.w, el.y + el.h);
				int rx = (int)std::round(std::min(a.x, b.x));
				int ry = (int)std::round(std::min(a.y, b.y));
				int rw = (int)std::round(std::fabs(b.x - a.x));
				int rh = (int)std::round(std::fabs(b.y - a.y));
				int rRadius = (int)std::round(radius * scale);
				if (rw > 0 && rh > 0) {
					if (el.hasFill) {
						if (rRadius > 0) vox_draw_round_rect(handle, rx, ry, rw, rh, rRadius, fr, fg, fb, fa, true, 1);
						else             vox_draw_rect(handle, rx, ry, rw, rh, fr, fg, fb, fa, true, 1);
					}
					if (el.hasStroke) {
						if (rRadius > 0) vox_draw_round_rect(handle, rx, ry, rw, rh, rRadius, sr, sg, sb, sa, false, thick);
						else             vox_draw_rect(handle, rx, ry, rw, rh, sr, sg, sb, sa, false, thick);
					}
				}
			} else {
				std::vector<VoxSvgElement::Point> pts;
				if (radius > 0.01f) {
					float rr = std::min(radius, std::min(el.w, el.h) * 0.5f);
					const int seg = 6;
					auto arc = [&](float ccx, float ccy, float a0, float a1) {
						for (int i = 0; i <= seg; ++i) {
							float t = a0 + (a1 - a0) * (float)i / (float)seg;
							pts.push_back(mapPt(ccx + rr * std::cos(t), ccy + rr * std::sin(t)));
						}
					};
					arc(el.x + rr,            el.y + rr,            3.14159265f, 4.71238898f);
					arc(el.x + el.w - rr,     el.y + rr,            4.71238898f, 6.28318531f);
					arc(el.x + el.w - rr,     el.y + el.h - rr,     0.0f,        1.57079633f);
					arc(el.x + rr,            el.y + el.h - rr,     1.57079633f, 3.14159265f);
				} else {
					pts.push_back(mapPt(el.x,         el.y));
					pts.push_back(mapPt(el.x + el.w,  el.y));
					pts.push_back(mapPt(el.x + el.w,  el.y + el.h));
					pts.push_back(mapPt(el.x,         el.y + el.h));
				}

				if (el.hasFill && pts.size() >= 3) {
					vox_fill_polygon(win, pts, fr, fg, fb, fa);
				}
				if (el.hasStroke) {
					strokePolyline(pts, true, thick, sr, sg, sb, sa);
				}
			}
		} else if (el.type == VoxSvgElement::CIRCLE) {
			VoxSvgElement::Point c = mapPt(el.cx, el.cy);
			int cr = (int)std::round(el.r * scale);
			int icx = (int)std::round(c.x);
			int icy = (int)std::round(c.y);
			if (el.hasFill)   vox_draw_circle(handle, icx, icy, cr, fr, fg, fb, fa, true, 1);
			if (el.hasStroke) vox_draw_circle(handle, icx, icy, cr, sr, sg, sb, sa, false, thick);
		} else if (el.type == VoxSvgElement::ELLIPSE) {
			float erx = (el.rx > 0) ? el.rx : el.r;
			float ery = (el.ry > 0) ? el.ry : el.r;
			if (erx <= 0 || ery <= 0) continue;
			std::vector<VoxSvgElement::Point> pts;
			for (int i = 0; i < 32; ++i) {
				float t = 6.28318531f * (float)i / 32.0f;
				pts.push_back(mapPt(el.cx + erx * std::cos(t), el.cy + ery * std::sin(t)));
			}
			if (el.hasFill && pts.size() >= 3) vox_fill_polygon(win, pts, fr, fg, fb, fa);
			if (el.hasStroke) strokePolyline(pts, true, thick, sr, sg, sb, sa);
		} else if (el.type == VoxSvgElement::LINE) {
			VoxSvgElement::Point p1 = mapPt(el.x1, el.y1);
			VoxSvgElement::Point p2 = mapPt(el.x2, el.y2);
			if (el.hasStroke) {
				vox_draw_line(handle,
				              (int)std::round(p1.x), (int)std::round(p1.y),
				              (int)std::round(p2.x), (int)std::round(p2.y),
				              sr, sg, sb, sa, thick);
			}
		} else if (el.type == VoxSvgElement::POLYGON || el.type == VoxSvgElement::PATH) {
			if (el.points.size() < 2) continue;
			std::vector<VoxSvgElement::Point> pts;
			pts.reserve(el.points.size());
			for (const auto& pt : el.points) {
				pts.push_back(mapPt(pt.x, pt.y));
			}
			if (el.hasFill && pts.size() >= 3) {
				vox_fill_polygon(win, pts, fr, fg, fb, fa);
			}
			if (el.hasStroke) {
				strokePolyline(pts, el.type == VoxSvgElement::POLYGON, thick, sr, sg, sb, sa);
			}
		}
	}
}

// =========================================================================
// ============================ 音乐与音频播放 =============================
// =========================================================================

inline int64_t vox_music_load(vox::String path) {
	return g_musicIdCounter++;
}
inline void vox_music_play(int64_t handle, bool loop) {}
inline void vox_music_pause(int64_t handle) {}
inline void vox_music_resume(int64_t handle) {}
inline void vox_music_stop(int64_t handle) {}
inline void vox_music_set_volume(int64_t handle, int volume) {}
inline void vox_music_destroy(int64_t handle) {}

inline int64_t vox_sound_load(vox::String path) {
	return g_soundIdCounter++;
}
inline void vox_sound_play(int64_t handle) {}
inline void vox_sound_stop(int64_t handle) {}
inline void vox_sound_destroy(int64_t handle) {}

// =========================================================================
// ================= 跨平台字体与文本光栅化 (FreeType 方案) =================
// =========================================================================

#if defined(_WIN32)
static inline std::wstring vox_to_wstring(const std::string& str) {
	if (str.empty()) return L"";
	int len = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, NULL, 0);
	std::wstring wstr(len, 0);
	MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, &wstr[0], len);
	if (!wstr.empty() && wstr.back() == L'\0') wstr.pop_back();
	return wstr;
}
#endif

static inline bool vox_try_load_font_file(VoxFontInstance* font, const std::string& path) {
    static FT_Library ftLib = nullptr;
    if (!ftLib) {
        FT_Error initErr = FT_Init_FreeType(&ftLib);
        if (initErr) {
            return false;
        }
    }

    FT_Face face;
    FT_Error err = -1;
    std::vector<char> memData;

    if (vox_get_bundled_resource(path, memData)) {
        font->ttfBuffer.assign(memData.begin(), memData.end());
        err = FT_New_Memory_Face(ftLib, font->ttfBuffer.data(), (FT_Long)font->ttfBuffer.size(), 0, &face);
        if (err != 0) {
            return false;
        }
    } else {
        err = FT_New_Face(ftLib, path.c_str(), 0, &face);
        if (err != 0) {
            return false;
        }
    }

    font->face = face;
    FT_Set_Pixel_Sizes(face, 0, font->size);
    font->isLoaded = true;
    font->ascent = face->size->metrics.ascender;
    font->descent = face->size->metrics.descender;
    font->lineGap = face->size->metrics.height;
    
    return true;
}

static inline std::string vox_find_system_font(const std::string& requestedName, bool bold, bool italic) {
#if defined(_WIN32)
	if (requestedName.find("Font") == std::string::npos) {
		return "C:\\Windows\\Fonts\\msyh.ttc"; // 尝试雅黑
	}
#elif defined(__APPLE__)
	// macOS / iOS
	if (requestedName.find("PingFang") != std::string::npos || requestedName.find("System") != std::string::npos) {
		return "/System/Library/Fonts/PingFang.ttc";
	}
	if (requestedName.find("Arial") != std::string::npos) {
		return "/System/Library/Fonts/Helvetica.ttc";
	}
#elif defined(__ANDROID__)
	return "/system/fonts/NotoSansCJK-Regular.ttc"; // Android 通用字体
#elif defined(__linux__)
	// Linux / Ubuntu / 树莓派
	return "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
#endif
	return "";
}

inline int64_t vox_font_create(vox::String fontPathOrName, int size, bool bold, bool italic) {
    VoxFontInstance* font = new VoxFontInstance();
    font->name = fontPathOrName.raw();
    font->size = size > 0 ? size : 18;
    font->bold = bold;
    font->italic = italic;

    std::string p = font->name;
    bool loaded = false;

    if (p.find(".ttf") != std::string::npos || p.find(".otf") != std::string::npos || p.find(".ttc") != std::string::npos) {
        loaded = vox_try_load_font_file(font, p);
    }

    if (!loaded) {
        std::string fallback = vox_find_system_font(p, bold, italic);
        if (!fallback.empty()) {
            loaded = vox_try_load_font_file(font, fallback);
        }
    }

    if (!loaded) {
        std::cerr << "[Font] Critical Warning: All loading paths have failed. Text will not be displayed!\n";
    }

    int64_t id = g_fontIdCounter++;
    g_fonts[id] = font;
    return id;
}

inline void vox_font_destroy(int64_t fontHandle) {
    // ⚠️ 防析构误杀！由 vox_window_system_quit 统一清理。
}

inline int vox_measure_text_width(int64_t winHandle, vox::String text, int64_t fontHandle) {
    std::string s = text.raw();
    if (s.empty()) return 0;

    auto fit = g_fonts.find(fontHandle);
    if (fit == g_fonts.end() || !fit->second || !fit->second->isLoaded) return 0;

    VoxFontInstance* font = fit->second;
    float totalWidth = 0.0f;
    size_t i = 0;

    while (i < s.size()) {
        uint32_t cp = vox_utf8_decode_codepoint(s, i);
        if (FT_Load_Char(font->face, cp, FT_LOAD_DEFAULT) == 0) {
            totalWidth += (float)(font->face->glyph->advance.x >> 6);
        }
    }
    return (int)std::ceil(totalWidth);
}

inline void vox_draw_text(int64_t handle, vox::String text, int x, int y, int r, int g, int b, int a, int64_t fontHandle, bool colorEmoji = false) {
    std::string s = text.raw();
    if (s.empty()) return;

    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second) return;
    VoxWinInstance* win = it->second;

    auto fit = g_fonts.find(fontHandle);
    if (fit == g_fonts.end() || !fit->second || !fit->second->isLoaded) return;

    VoxFontInstance* font = fit->second;
    FT_Face face = font->face;

    // 懒加载 Windows 系统自带的彩色 Emoji 后备字体
    static FT_Face fallbackEmojiFace = nullptr;
    static int fallbackSize = -1;
    if (!fallbackEmojiFace) {
        static FT_Library ftLib = nullptr;
        if (!ftLib) FT_Init_FreeType(&ftLib);
        FT_New_Face(ftLib, "C:/Windows/Fonts/seguiemj.ttf", 0, &fallbackEmojiFace);
    }
    
    // 如果 Emoji 字体大小与主字体不匹配，调整它的大小
    if (fallbackEmojiFace && fallbackSize != font->size) {
        FT_Set_Pixel_Sizes(fallbackEmojiFace, 0, font->size);
        fallbackSize = font->size;
    }

    float baselineY = (float)y + (font->ascent >> 6);
    float curX = (float)x;

    size_t i = 0;
    while (i < s.size()) {
        uint32_t cp = vox_utf8_decode_codepoint(s, i);

        // 强制渲染像素数据，并允许加载彩色位图
        FT_Int32 loadFlags = FT_LOAD_DEFAULT | FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT;
		if (colorEmoji) {
			loadFlags |= FT_LOAD_COLOR;
		}
        if (colorEmoji) {
            loadFlags |= FT_LOAD_COLOR;
        }

        // 1. 先查一下主字体里有没有这个字符（如果返回 0 代表没有）
        bool charExistsInMainFont = (FT_Get_Char_Index(face, cp) != 0);

        // 2. 加载主字体
        FT_Load_Char(face, cp, loadFlags);
        FT_Face activeFace = face;

        // 3. 如果主字体没有，且这是 Emoji，则使用后备 Emoji 字体加载
        if (!charExistsInMainFont && fallbackEmojiFace && (cp >= 0x1F000 || (cp >= 0x2600 && cp <= 0x27BF))) {
            FT_Load_Char(fallbackEmojiFace, cp, loadFlags | FT_LOAD_COLOR);
            activeFace = fallbackEmojiFace;
        }

        FT_GlyphSlot slot = activeFace->glyph;
        FT_Bitmap& bitmap = slot->bitmap;

        int drawX = (int)curX + slot->bitmap_left;
        int drawY = (int)baselineY - slot->bitmap_top;

        // 3. 开始绘制像素
        if (bitmap.rows > 0 && bitmap.width > 0 && bitmap.buffer != nullptr) {
            if (bitmap.pixel_mode == FT_PIXEL_MODE_BGRA) {
                // 彩色 Emoji 渲染：直接使用位图自身的颜色，忽略外部传入的 RGB
                for (int row = 0; row < (int)bitmap.rows; ++row) {
                    uint8_t* src = bitmap.buffer + row * bitmap.pitch;
                    for (int col = 0; col < (int)bitmap.width; ++col) {
                        uint8_t b_val = src[col * 4 + 0];
                        uint8_t g_val = src[col * 4 + 1];
                        uint8_t r_val = src[col * 4 + 2];
                        uint8_t a_val = src[col * 4 + 3];
                        
                        if (a_val > 0) {
                            vox_put_pixel_blend(win, drawX + col, drawY + row, r_val, g_val, b_val, a_val);
                        }
                    }
                }
            } else {
                // 普通文字渲染：使用传入的颜色与灰度遮罩进行混合
                for (int row = 0; row < (int)bitmap.rows; ++row) {
                    uint8_t* src = bitmap.buffer + row * bitmap.pitch;
                    for (int col = 0; col < (int)bitmap.width; ++col) {
                        uint8_t alphaMask = src[col];
                        if (alphaMask > 0) {
                            uint8_t finalA = (uint8_t)((alphaMask * a) / 255);
                            vox_put_pixel_blend(win, drawX + col, drawY + row, (uint8_t)r, (uint8_t)g, (uint8_t)b, finalA);
                        }
                    }
                }
            }
        }

        curX += (float)(slot->advance.x >> 6);
    }
}

inline int vox_text_index_at_x(int64_t winHandle, vox::String text, int targetX, int64_t fontHandle) {
	if (targetX <= 0) return 0;
	auto chars = vox_utf8_explode(text.raw());
	if (chars.empty()) return 0;

	std::string cur = "";
	for (size_t i = 0; i < chars.size(); ++i) {
		cur += chars[i];
		int w = vox_measure_text_width(winHandle, vox::String(cur), fontHandle);
		if (w >= targetX) {
			return (int)i;
		}
	}
	return (int)chars.size();
}

// =========================================================================
// ============================= 视频 (Video) ==============================
// =========================================================================

#ifdef _WIN32
// ---------- 中文/UTF-8 路径适配 ----------
struct VoxIOHandle {
    FILE* fp = nullptr;
};

static std::wstring vox_u8_to_w(const std::string& s) {
    if (s.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (len <= 0) return L"";
    std::wstring w(len - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], len);
    return w;
}

static int vox_io_read(void* opaque, uint8_t* buf, int buf_size) {
    VoxIOHandle* h = (VoxIOHandle*)opaque;
    size_t n = fread(buf, 1, (size_t)buf_size, h->fp);
    if (n == 0) {
        if (feof(h->fp))   return AVERROR_EOF;
        if (ferror(h->fp)) return AVERROR(EIO);
    }
    return (int)n;
}

static int64_t vox_io_seek(void* opaque, int64_t offset, int whence) {
    VoxIOHandle* h = (VoxIOHandle*)opaque;
    if (whence == AVSEEK_SIZE) {
        int64_t cur = _ftelli64(h->fp);
        if (_fseeki64(h->fp, 0, SEEK_END) != 0) return -1;
        int64_t size = _ftelli64(h->fp);
        _fseeki64(h->fp, cur, SEEK_SET);
        return size;
    }
    if (_fseeki64(h->fp, offset, whence) != 0) return -1;
    return _ftelli64(h->fp);
}

// 用宽字符打开 + 挂自定义 AVIO，把 outFmt 填好；返回 0 成功
static int vox_open_input_utf8(AVFormatContext** outFmt,
                               const std::string& u8Path,
                               AVIOContext** outAvio,
                               void** outOpaque) {
    std::wstring wp = vox_u8_to_w(u8Path);
    FILE* fp = _wfopen(wp.c_str(), L"rb");
    if (!fp) {
        std::cerr << "[Video] _wfopen 失败: " << u8Path << "\n";
        return AVERROR(ENOENT);
    }

    AVFormatContext* fmt = avformat_alloc_context();
    if (!fmt) { fclose(fp); return AVERROR(ENOMEM); }

    const int kBuf = 64 * 1024;
    uint8_t* iobuf = (uint8_t*)av_malloc(kBuf);
    VoxIOHandle* h = new VoxIOHandle();
    h->fp = fp;

    AVIOContext* avio = avio_alloc_context(
        iobuf, kBuf, 0, h, vox_io_read, nullptr, vox_io_seek);
    if (!avio) {
        fclose(fp); delete h; av_free(iobuf);
        avformat_free_context(fmt);
        return AVERROR(ENOMEM);
    }
    fmt->pb = avio;
    fmt->flags |= AVFMT_FLAG_CUSTOM_IO;

    int ret = avformat_open_input(&fmt, nullptr, nullptr, nullptr);
    if (ret < 0) {
        char eb[256]; av_strerror(ret, eb, sizeof(eb));
        std::cerr << "[Video] avformat_open_input 失败: " << eb << "\n";
        if (avio->buffer) av_freep(&avio->buffer);
        avio_context_free(&avio);
        fclose(fp); delete h;
        return ret;
    }

    *outFmt    = fmt;
    *outAvio   = avio;
    *outOpaque = h;
    return 0;
}
#endif

// 后台线程：读取 → 解码 → 转 RGBA → 写入 backBuffer
// ============ 音画同步辅助函数 ============

// 计算音频已播放的秒数。没有音频时返回 -1。
static double vox_audio_elapsed_sec(VoxVideoInstance* vid) {
    if (!vid->audioStream || vid->audioStartPts < 0.0) return -1.0;
    int64_t pushed = vid->audioBytesPushed.load(std::memory_order_relaxed);
    int     queued = SDL_GetAudioStreamQueued(vid->audioStream);
    int64_t played = pushed - (int64_t)queued;
    if (played < 0) played = 0;
    double bytesPerSec = (double)vid->audioSampleRate * 2.0 * 4.0; // 2 声道 · float32

    // ★ 倍速下，输入字节的消耗速度变为 bytesPerSec × speed
    double speed = (double)vid->speed.load();
    if (speed < 0.01) speed = 1.0;
    return (double)played / (bytesPerSec * speed);
}

// 处理一个音频帧：重采样 → 推 SDL，累积字节数
static void vox_process_audio_frame(VoxVideoInstance* vid, AVFrame* aframe) {
    if (!vid->swrCtx || !vid->audioStream) return;

    // 记录第一个音频帧的 PTS 作为音频时间轴起点
    if (vid->audioStartPts < 0.0 && aframe->pts != AV_NOPTS_VALUE) {
        vid->audioStartPts = (double)aframe->pts * vid->audioTimeBaseSec;
    }

    int outSamples = swr_get_out_samples(vid->swrCtx, aframe->nb_samples);
    if (outSamples <= 0) return;
    int maxBytes = outSamples * 2 * 4;

    static thread_local std::vector<uint8_t> buf;
    if ((int)buf.size() < maxBytes) buf.resize(maxBytes);

    uint8_t* outPtr[1] = { buf.data() };
    int got = swr_convert(vid->swrCtx, outPtr, outSamples,
                          (const uint8_t**)aframe->data, aframe->nb_samples);
    if (got <= 0) return;

    int byteCount = got * 2 * 4;

    // 音频缓冲区超过 ~0.5 秒就等一下，防止爆内存
    // （也为了让 audioElapsed 更准确反映"正在播"的进度）
    const int maxQueued = (int)((double)vid->audioSampleRate * 2.0 * 4.0 * 0.5);
    int guard = 0;
    while (vid->threadRunning && SDL_GetAudioStreamQueued(vid->audioStream) > maxQueued) {
        std::this_thread::sleep_for(std::chrono::milliseconds(3));
        if (++guard > 200) break; // 最多等 0.6 秒
    }

    SDL_PutAudioStreamData(vid->audioStream, buf.data(), byteCount);
    vid->audioBytesPushed.fetch_add(byteCount, std::memory_order_relaxed);
}

// 把一帧 AVFrame 缩放/转格式后写入 backBuffer
static void vox_render_video_frame(VoxVideoInstance* vid, AVFrame* frame,
                                   SwsContext* sws, AVFrame* rgba) {
    if (av_frame_make_writable(rgba) < 0) return;

    sws_scale(sws, frame->data, frame->linesize, 0, vid->codecCtx->height,
              rgba->data, rgba->linesize);

    const int W = vid->width, H = vid->height;
    std::lock_guard<std::mutex> lock(vid->bufferMutex);
    const uint8_t* src = rgba->data[0];
    const int   stride = rgba->linesize[0];
    uint32_t*   dst    = vid->backBuffer.data();
    for (int y = 0; y < H; ++y) {
        const uint8_t* row = src + (size_t)y * stride;
        uint32_t* drow = dst + (size_t)y * W;
        for (int x = 0; x < W; ++x) {
            uint8_t r = row[x*4 + 0];
            uint8_t g = row[x*4 + 1];
            uint8_t b = row[x*4 + 2];
            drow[x] = 0xFF000000u | ((uint32_t)b << 16) | ((uint32_t)g << 8) | r;
        }
    }
    vid->hasNewFrame = true;
}

// 自定义内存 IO 句柄
struct VoxMemIOHandle {
    const char* data;
    int64_t size;
    int64_t pos;
};

static int vox_mem_read(void* opaque, uint8_t* buf, int buf_size) {
    VoxMemIOHandle* h = (VoxMemIOHandle*)opaque;
    int64_t remaining = h->size - h->pos;
    if (remaining <= 0) return AVERROR_EOF;
    int readSize = (int)(remaining < buf_size ? remaining : buf_size);
    memcpy(buf, h->data + h->pos, readSize);
    h->pos += readSize;
    return readSize;
}

static int64_t vox_mem_seek(void* opaque, int64_t offset, int whence) {
    VoxMemIOHandle* h = (VoxMemIOHandle*)opaque;
    int64_t newPos = 0;
    if (whence == AVSEEK_SIZE) return h->size;
    if (whence == SEEK_SET) newPos = offset;
    else if (whence == SEEK_CUR) newPos = h->pos + offset;
    else if (whence == SEEK_END) newPos = h->size + offset;
    if (newPos < 0 || newPos > h->size) return -1;
    h->pos = newPos;
    return h->pos;
}

// 统一的智能打开器
static int vox_open_input_smart(AVFormatContext** outFmt, const std::string& path, 
                                std::vector<char>& memData, AVIOContext** outAvio, void** outOpaque, bool& isMem) {
    isMem = false;
    
    // 1. 检查内存
    if (vox_get_bundled_resource(path, memData)) {
        isMem = true;
        AVFormatContext* fmt = avformat_alloc_context();
        if (!fmt) return AVERROR(ENOMEM);

        const int kBuf = 64 * 1024;
        uint8_t* iobuf = (uint8_t*)av_malloc(kBuf);
        VoxMemIOHandle* h = new VoxMemIOHandle();
        h->data = memData.data(); // 绑定到 vid 持有的 memVideoData 的底层数组
        h->size = memData.size();
        h->pos = 0;

        AVIOContext* avio = avio_alloc_context(iobuf, kBuf, 0, h, vox_mem_read, nullptr, vox_mem_seek);
        fmt->pb = avio;
        fmt->flags |= AVFMT_FLAG_CUSTOM_IO;

        int ret = avformat_open_input(&fmt, nullptr, nullptr, nullptr);
        if (ret < 0) {
            if (avio->buffer) av_freep(&avio->buffer);
            avio_context_free(&avio);
            delete h;
            return ret;
        }
        *outFmt = fmt;
        *outAvio = avio;
        *outOpaque = h;
        return 0;
    }

    // 2. 磁盘
#ifdef _WIN32
    return vox_open_input_utf8(outFmt, path, outAvio, outOpaque);
#else
    return avformat_open_input(outFmt, path.c_str(), nullptr, nullptr);
#endif
}

// 统一的释放逻辑（在 VoxVideoInstance::close() 或 load 失败时调用）
static void vox_free_input_smart(AVFormatContext** fmtCtx, AVIOContext** avio, void** opaque, bool isMem) {
    if (!*fmtCtx) return;

    if (isMem) {
        avformat_close_input(fmtCtx);
        if (avio && *avio) {
            if ((*avio)->buffer) av_freep(&(*avio)->buffer);
            avio_context_free(avio);
        }
        if (opaque && *opaque) {
            delete (VoxMemIOHandle*)(*opaque);
            *opaque = nullptr;
        }
    } else {
        avformat_close_input(fmtCtx);
        if (avio && *avio) {
            if ((*avio)->buffer) av_freep(&(*avio)->buffer);
            avio_context_free(avio);
        }
        if (opaque && *opaque) {
#ifdef _WIN32
            VoxIOHandle* h = (VoxIOHandle*)(*opaque);
            if (h->fp) fclose(h->fp);
            delete h;
#endif
            *opaque = nullptr;
        }
    }
}

// ============ 主解码线程 ============
static void vox_video_decode_loop(VoxVideoInstance* vid) {
    AVFormatContext* fmt    = vid->fmtCtx;
    AVCodecContext*  cctx   = vid->codecCtx;
    const int        vindex = vid->videoStreamIndex;
    const int        W = vid->width, H = vid->height;

    AVPacket* pkt    = av_packet_alloc();
    AVFrame*  frame  = av_frame_alloc();
    AVFrame*  aframe = av_frame_alloc();
    AVFrame*  rgba   = av_frame_alloc();
    rgba->format = AV_PIX_FMT_RGBA;
    rgba->width  = W;
    rgba->height = H;
    if (av_frame_get_buffer(rgba, 32) < 0) {
        av_frame_free(&rgba); av_frame_free(&frame);
        av_frame_free(&aframe); av_packet_free(&pkt);
        return;
    }

    SwsContext* sws = sws_getContext(
        cctx->width, cctx->height, cctx->pix_fmt,
        W, H, AV_PIX_FMT_RGBA,
        SWS_BILINEAR, nullptr, nullptr, nullptr);
    if (!sws) {
        av_frame_free(&rgba); av_frame_free(&frame);
        av_frame_free(&aframe); av_packet_free(&pkt);
        return;
    }

    // 视频帧队列（按 PTS 排好序）
    std::deque<AVFrame*> videoQueue;
    const size_t maxQueueSize = 12;   // 大约 0.2-0.4 秒

    // 时间函数
    auto wallNow = []() -> double {
        return std::chrono::duration<double>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
    };

    // 重置同步状态（首次播放 / 循环时）
    vid->audioStartPts  = -1.0;
    vid->videoStartPts  = -1.0;
    vid->wallStartSec   = -1.0;

    int frameCount = 0;
    bool eofReached = false;

	// ---------- 处理 seek 请求 ----------
	if (vid->seekRequested.exchange(false)) {
		double targetSec = vid->seekTargetSec.load();
		int64_t targetTs = (int64_t)(targetSec * AV_TIME_BASE);

		int seekRet = av_seek_frame(fmt, -1, targetTs, AVSEEK_FLAG_BACKWARD);
		if (seekRet >= 0) {
			avcodec_flush_buffers(cctx);
			if (vid->audioCodecCtx) avcodec_flush_buffers(vid->audioCodecCtx);

			// 清空视频帧队列
			for (auto* f : videoQueue) av_frame_free(&f);
			videoQueue.clear();

			// 重置时间轴 —— 就像刚启动一样，让后续第一个音频/视频帧
			// 各自成为新时间轴起点
			vid->audioStartPts    = -1.0;
			vid->videoStartPts    = -1.0;
			vid->wallStartSec     = -1.0;
			vid->audioBytesPushed = 0;
			vid->currentPtsSec    = targetSec;
			eofReached = false;
		} else {
			char eb[128]; av_strerror(seekRet, eb, sizeof(eb));
			std::cerr << "[Video] seek failed: " << eb << "\n";
		}
	}

    while (vid->threadRunning) {
        // ---------- 暂停：清空队列，等 ----------
        if (!vid->isPlaying || vid->isPaused) {
            for (auto* f : videoQueue) av_frame_free(&f);
            videoQueue.clear();
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        // ---------- 读包 + 解码 ----------
        bool didWork = false;

        if (!eofReached && videoQueue.size() < maxQueueSize) {
            int readRet = av_read_frame(fmt, pkt);
            if (readRet < 0) {
                // EOF
                if (vid->isLoop) {
                    av_seek_frame(fmt, vindex, 0, AVSEEK_FLAG_BACKWARD);
                    avcodec_flush_buffers(cctx);
                    if (vid->audioCodecCtx) avcodec_flush_buffers(vid->audioCodecCtx);
                    // 重置同步时间轴
                    vid->audioStartPts   = -1.0;
                    vid->videoStartPts   = -1.0;
                    vid->wallStartSec    = -1.0;
                    // 先记下清空前的 queued，再清，让 pushed 减去正确的量
					int queuedBefore = vid->audioStream ? SDL_GetAudioStreamQueued(vid->audioStream) : 0;
					if (vid->audioStream) SDL_ClearAudioStream(vid->audioStream);
					vid->audioBytesPushed.fetch_sub(queuedBefore);
                    // SDL 音频流也清一下，避免旧数据干扰
                    if (vid->audioStream) SDL_ClearAudioStream(vid->audioStream);
                    eofReached = false;
                } else {
                    eofReached = true;
                }
            } else {
                if (pkt->stream_index == vindex) {
                    avcodec_send_packet(cctx, pkt);
                    while (avcodec_receive_frame(cctx, frame) == 0) {
                        AVFrame* copy = av_frame_clone(frame);
                        if (copy) videoQueue.push_back(copy);
                        av_frame_unref(frame);
                    }
                    didWork = true;
                } else if (vid->audioCodecCtx && pkt->stream_index == vid->audioStreamIndex) {
                    avcodec_send_packet(vid->audioCodecCtx, pkt);
                    while (avcodec_receive_frame(vid->audioCodecCtx, aframe) == 0) {
                        vox_process_audio_frame(vid, aframe);
                        av_frame_unref(aframe);
                    }
                    didWork = true;
                }
                av_packet_unref(pkt);
            }
        }

        // ---------- 计算音频进度 ----------
        double audioElapsed = vox_audio_elapsed_sec(vid);

        // 没有音频流 → 用挂钟作为 fallback
        if (audioElapsed < 0.0) {
            if (vid->wallStartSec < 0.0) vid->wallStartSec = wallNow();
            audioElapsed = wallNow() - vid->wallStartSec;
        }

        // ---------- 按音频进度显示队头视频帧 ----------
        bool rendered = false;
        while (!videoQueue.empty() && !rendered) {
            AVFrame* f = videoQueue.front();

            double pts = (f->pts != AV_NOPTS_VALUE)
                       ? (double)f->pts * vid->videoTimeBaseSec
                       : 0.0;

            if (vid->videoStartPts < 0.0) vid->videoStartPts = pts;
            double speed = (double)vid->speed.load();
            if (speed < 0.01) speed = 1.0;
            double videoElapsed = (pts - vid->videoStartPts) / speed;  // ★ 除以倍速
            double diff = videoElapsed - audioElapsed;

            if (diff > 0.005) {
                // 还没到显示时间，等下一轮
                break;
            }
            if (diff < -vid->maxVideoLag) {
                // 落后太多，丢帧
                av_frame_free(&f);
                videoQueue.pop_front();
                continue;
            }

            // 显示这一帧
            vox_render_video_frame(vid, f, sws, rgba);
            vid->currentPtsSec.store(pts);   // ★ 记录当前帧时间
            av_frame_free(&f);
            videoQueue.pop_front();
            rendered = true;

            frameCount++;
        }

        // ---------- 队列空 + EOF → 停 ----------
        if (eofReached && videoQueue.empty()) {
            vid->isPlaying = false;
            break;
        }

        // ---------- 短暂睡眠避免忙等 ----------
        if (!rendered && !didWork) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    }

    // 清理
    for (auto* f : videoQueue) av_frame_free(&f);
    videoQueue.clear();
    sws_freeContext(sws);
    av_frame_free(&rgba);
    av_frame_free(&frame);
    av_frame_free(&aframe);
    av_packet_free(&pkt);
}

// ---- load：打开文件、拿真实宽高和帧率 ----
inline int64_t vox_video_load(vox::String path) {
    static std::once_flag logOnce;
    std::call_once(logOnce, []{ av_log_set_level(AV_LOG_ERROR); });

    std::string p = path.raw();
    if (p.size() >= 2 && ((p.front()=='"' && p.back()=='"') || (p.front()=='\'' && p.back()=='\'')))
        p = p.substr(1, p.size() - 2);

    VoxVideoInstance* vid = new VoxVideoInstance();
    vid->path = p;

    AVFormatContext* fmt = nullptr;
    AVIOContext*    avio = nullptr;
    void*           opaque = nullptr;
    bool            isMem = false;

    int ret = vox_open_input_smart(&fmt, p, vid->memVideoData, &avio, &opaque, isMem);

    if (ret < 0) {
        std::cerr << "[Video] 打开失败\n";
        delete vid;
        return 0;
    }
    if (avformat_find_stream_info(fmt, nullptr) < 0) {
        vox_free_input_smart(&fmt, &avio, &opaque, isMem);
        delete vid;
        return 0;
    }
    int vstream = av_find_best_stream(fmt, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    if (vstream < 0) {
        std::cerr << "[Video] 找不到视频流\n";
        vox_free_input_smart(&fmt, &avio, &opaque, isMem);
        delete vid;
        return 0;
    }

    const AVCodec* codec = avcodec_find_decoder(fmt->streams[vstream]->codecpar->codec_id);
    if (!codec) { 
        vox_free_input_smart(&fmt, &avio, &opaque, isMem);
        delete vid;
        return 0; 
    }
    AVCodecContext* cctx = avcodec_alloc_context3(codec);
    avcodec_parameters_to_context(cctx, fmt->streams[vstream]->codecpar);
    if (avcodec_open2(cctx, codec, nullptr) < 0) {
        avcodec_free_context(&cctx);
        vox_free_input_smart(&fmt, &avio, &opaque, isMem);
        delete vid;
        return 0;
    }

    vid->fmtCtx = fmt;
    vid->codecCtx = cctx;
    vid->videoStreamIndex = vstream;
    vid->width  = cctx->width;
    vid->height = cctx->height;

    vid->customAvio   = avio;
    vid->customOpaque = opaque;

	// ---------- 打开音频流 ----------
    int astream = av_find_best_stream(fmt, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
    if (astream >= 0) {
        const AVCodec* acodec = avcodec_find_decoder(fmt->streams[astream]->codecpar->codec_id);
        if (acodec) {
            AVCodecContext* acctx = avcodec_alloc_context3(acodec);
            avcodec_parameters_to_context(acctx, fmt->streams[astream]->codecpar);
            if (avcodec_open2(acctx, acodec, nullptr) >= 0) {
                vid->audioCodecCtx = acctx;
                vid->audioStreamIndex = astream;
                vid->audioSampleRate = acctx->sample_rate > 0 ? acctx->sample_rate : 48000;

                // 重采样：源格式 → F32 立体声 / 源采样率
                AVChannelLayout outLayout = AV_CHANNEL_LAYOUT_STEREO;
                int swrRet = swr_alloc_set_opts2(
                    &vid->swrCtx,
                    &outLayout, AV_SAMPLE_FMT_FLT, vid->audioSampleRate,
                    &acctx->ch_layout, acctx->sample_fmt, acctx->sample_rate,
                    0, nullptr);
                if (swrRet >= 0 && swr_init(vid->swrCtx) >= 0) {
                    SDL_AudioSpec spec;
                    spec.format   = SDL_AUDIO_F32;
                    spec.channels = 2;
                    spec.freq     = vid->audioSampleRate;
                    vid->audioStream = SDL_OpenAudioDeviceStream(
                        SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
                    if (vid->audioStream) {
                        SDL_ResumeAudioStreamDevice(vid->audioStream);
                    }
                }
            }
        }
    }
	//

	// 记录音视频流的时间基（用于把 PTS 转成秒）
    vid->videoTimeBaseSec = av_q2d(fmt->streams[vstream]->time_base);
    if (vid->audioStreamIndex >= 0) {
        vid->audioTimeBaseSec = av_q2d(fmt->streams[vid->audioStreamIndex]->time_base);
    }

    AVRational fr = fmt->streams[vstream]->avg_frame_rate;
    vid->fps = (fr.num > 0 && fr.den > 0) ? (double)fr.num / fr.den : 30.0;

    if (fmt->duration != AV_NOPTS_VALUE)
        vid->duration = (double)fmt->duration / AV_TIME_BASE;

    size_t sz = (size_t)vid->width * vid->height;
    vid->frontBuffer.assign(sz, 0xFF000000);
    vid->backBuffer .assign(sz, 0xFF000000);

    int64_t id = g_videoIdCounter++;
    g_videos[id] = vid;
    return id;
}

// ---- play：启动解码线程 ----
inline void vox_video_play(int64_t handle, bool loop) {
    auto it = g_videos.find(handle);
    if (it == g_videos.end() || !it->second) {
        return;
    }
    VoxVideoInstance* vid = it->second;

    vid->isLoop    = loop;
    vid->isPaused  = false;
    vid->isPlaying = true;

    if (!vid->threadRunning.exchange(true)) {
        vid->decodeThread = std::thread(vox_video_decode_loop, vid);
    }
}

inline void vox_video_pause(int64_t handle) {
    auto it = g_videos.find(handle);
    if (it != g_videos.end() && it->second) it->second->isPaused = true;
}
inline void vox_video_resume(int64_t handle) {
    auto it = g_videos.find(handle);
    if (it != g_videos.end() && it->second) it->second->isPaused = false;
}
inline void vox_video_stop(int64_t handle) {
    auto it = g_videos.find(handle);
    if (it != g_videos.end() && it->second) {
        it->second->isPlaying = false;
        it->second->isPaused  = false;
    }
}

inline void vox_video_update(int64_t handle) {
    auto it = g_videos.find(handle);
    if (it == g_videos.end() || !it->second) return;
    VoxVideoInstance* vid = it->second;

    if (vid->hasNewFrame.exchange(false)) {
        static int n = 0;
        std::lock_guard<std::mutex> lock(vid->bufferMutex);
        std::swap(vid->frontBuffer, vid->backBuffer);
    }
}

inline int  vox_video_get_width (int64_t h) {
    auto it = g_videos.find(h); return (it!=g_videos.end()&&it->second)?it->second->width :0;
}
inline int  vox_video_get_height(int64_t h) {
    auto it = g_videos.find(h); return (it!=g_videos.end()&&it->second)?it->second->height:0;
}
inline bool vox_video_is_playing(int64_t h) {
    auto it = g_videos.find(h);
    return (it!=g_videos.end()&&it->second) ? (it->second->isPlaying && !it->second->isPaused) : false;
}

inline void vox_video_destroy(int64_t handle) {
    // `_del_` 类现在是 shared_ptr 语义：只有最后一个引用释放时才会调用到这里，
    // 因此可以安全地真正销毁 VoxVideoInstance（不会再误删临时拷贝）。
    auto it = g_videos.find(handle);
    if (it != g_videos.end()) {
        if (it->second) delete it->second;
        g_videos.erase(it);
    }
}
// w, h: 目标绘制尺寸（<= 0 表示用视频原尺寸）
// quality: 画质，1 - 100。100 = 每个目标像素独立采样（最高画质）；
//          50  = 每 2x2 目标像素采样一次（快 ~4 倍，轻微像素化）；
//          25  = 每 4x4 采样一次（快 ~16 倍，明显像素化）。
//          quality 只能降低采样密度，不能超过 100。
inline void vox_draw_video(int64_t winHandle, int64_t videoHandle,
                           int x, int y, int w, int h, int quality = 100) {
    auto winIt = g_windows.find(winHandle);
    auto vidIt = g_videos .find(videoHandle);
    if (winIt==g_windows.end()||!winIt->second||
        vidIt==g_videos .end()||!vidIt->second) return;

    VoxWinInstance*   win = winIt->second;
    VoxVideoInstance* vid = vidIt->second;

    int drawW = (w > 0) ? w : vid->width;
    int drawH = (h > 0) ? h : vid->height;
    if (drawW <= 0 || drawH <= 0) return;

    // 画质限制在 1-100，算出采样步长
    if (quality <   1) quality =   1;
    if (quality > 100) quality = 100;
    int step = 100 / quality;      // 100→1, 50→2, 25→4, 1→100
    if (step < 1) step = 1;

    std::vector<uint32_t> frame;
    {
        std::lock_guard<std::mutex> lock(vid->bufferMutex);
        frame = vid->frontBuffer;
    }
    if (frame.empty()) return;

    int startX = std::max(0, -x), endX = std::min(drawW, win->width  - x);
    int startY = std::max(0, -y), endY = std::min(drawH, win->height - y);
    if (startX >= endX || startY >= endY) return;

    for (int dy = startY; dy < endY; dy += step) {
        int srcY = (dy * vid->height) / drawH;
        for (int dx = startX; dx < endX; dx += step) {
            int srcX = (dx * vid->width) / drawW;
            uint32_t c = frame[(size_t)srcY * vid->width + srcX];
            uint8_t  r =  c        & 0xFF;
            uint8_t  g = (c >> 8)  & 0xFF;
            uint8_t  b = (c >> 16) & 0xFF;
            uint8_t  a = (c >> 24) & 0xFF;

            // 把同一个采样值填到 step*step 的方块里
            int yEnd = std::min(dy + step, endY);
            int xEnd = std::min(dx + step, endX);
            for (int sy = dy; sy < yEnd; ++sy) {
                for (int sx = dx; sx < xEnd; ++sx) {
                    vox_put_pixel_blend(win, x + sx, y + sy, r, g, b, a);
                }
            }
        }
    }
}
// ---- 查询当前帧号（近似，基于 PTS × fps）----
inline int64_t vox_video_get_frame(int64_t handle) {
    auto it = g_videos.find(handle);
    if (it == g_videos.end() || !it->second) return 0;
    VoxVideoInstance* vid = it->second;
    double sec = vid->currentPtsSec.load();
    double fps = vid->fps > 0 ? vid->fps : 30.0;
    return (int64_t)(sec * fps);
}

// ---- 查询当前时间（秒，double）----
inline double vox_video_get_second(int64_t handle) {
    auto it = g_videos.find(handle);
    if (it == g_videos.end() || !it->second) return 0.0;
    return it->second->currentPtsSec.load();
}

// ---- 跳转 ----
// pos: 帧号或秒数
// type: "frame"（默认）或 "second"
inline void vox_video_goto(int64_t handle, int64_t pos,
                           vox::String type = vox::String("frame")) {
    auto it = g_videos.find(handle);
    if (it == g_videos.end() || !it->second) return;
    VoxVideoInstance* vid = it->second;

    std::string t = type.raw();
    double targetSec;
    if (t == "second" || t == "s") {
        targetSec = (double)pos;
    } else {
        // 默认按帧
        targetSec = (vid->fps > 0) ? (double)pos / vid->fps : 0.0;
    }
    if (targetSec < 0.0) targetSec = 0.0;
    if (vid->duration > 0.0 && targetSec > vid->duration)
        targetSec = vid->duration;

    vid->seekTargetSec = targetSec;
    vid->seekRequested = true;
}
// ---- 音量 ----
// v: 0.0 = 静音，1.0 = 原始音量，可以超过 1.0（建议上限 4.0）
inline void vox_video_set_volume(int64_t handle, double v) {
    auto it = g_videos.find(handle);
    if (it == g_videos.end() || !it->second) return;
    VoxVideoInstance* vid = it->second;

    float fv = (float)v;
    if (fv < 0.0f) fv = 0.0f;
    if (fv > 4.0f) fv = 4.0f;

    vid->volume.store(fv);
    if (vid->audioStream) {
        SDL_SetAudioStreamGain(vid->audioStream, fv);
    }
}

inline double vox_video_get_volume(int64_t handle) {
    auto it = g_videos.find(handle);
    if (it == g_videos.end() || !it->second) return 1.0;
    return (double)it->second->volume.load();
}

// ---- 倍速 ----
// s: 0.1 ~ 8.0，1.0 = 原速。会变调（类似磁带快进）。
inline void vox_video_set_speed(int64_t handle, double s) {
    auto it = g_videos.find(handle);
    if (it == g_videos.end() || !it->second) return;
    VoxVideoInstance* vid = it->second;

    float fs = (float)s;
    if (fs < 0.1f) fs = 0.1f;
    if (fs > 8.0f) fs = 8.0f;

    vid->speed.store(fs);
    if (vid->audioStream) {
        SDL_SetAudioStreamFrequencyRatio(vid->audioStream, fs);
    }
}

inline double vox_video_get_speed(int64_t handle) {
    auto it = g_videos.find(handle);
    if (it == g_videos.end() || !it->second) return 1.0;
    return (double)it->second->speed.load();
}
#endif // VOX_WINDOW_FOR_H