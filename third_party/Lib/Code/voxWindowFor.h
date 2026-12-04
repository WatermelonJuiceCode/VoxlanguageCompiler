#ifndef VOX_WINDOW_FOR_H
#define VOX_WINDOW_FOR_H

#include <cstdint>
#include <string>
#include <vector>
#include <map>
#include <iostream>
#include <chrono>
#include <thread>
#include <cstring>
#include <sstream>

#include "vox_runtime.h"

#ifdef _WIN32
#include <windows.h>

#undef RGB
#undef RGBA
#undef min
#undef max
#undef CreateWindow
#undef GetMessage

#define VOX_GDI_RGB(r, g, b) ((COLORREF)(((BYTE)(r) | ((WORD)((BYTE)(g)) << 8)) | (((DWORD)(BYTE)(b)) << 16)))

// GDI+ Flat API 结构体与函数指针
struct GdiplusStartupInput {
	uint32_t GdiplusVersion = 1;
	void* DebugEventCallback = nullptr;
	BOOL SuppressBackgroundThread = FALSE;
	BOOL SuppressExternalCodecs = FALSE;
};

typedef int (WINAPI *FnGdiplusStartup)(ULONG_PTR*, const GdiplusStartupInput*, void*);
typedef void (WINAPI *FnGdiplusShutdown)(ULONG_PTR);
typedef int (WINAPI *FnGdipCreateBitmapFromFile)(const WCHAR*, void**);
typedef int (WINAPI *FnGdipDisposeImage)(void*);
typedef int (WINAPI *FnGdipGetImageWidth)(void*, UINT*);
typedef int (WINAPI *FnGdipGetImageHeight)(void*, UINT*);
typedef int (WINAPI *FnGdipCreateFromHDC)(HDC, void**);
typedef int (WINAPI *FnGdipDeleteGraphics)(void*);
typedef int (WINAPI *FnGdipSetInterpolationMode)(void*, int);
typedef int (WINAPI *FnGdipDrawImageRectRectI)(void*, void*, int, int, int, int, int, int, int, int, int, void*, void*, void*);
typedef MCIERROR (WINAPI *FnMciSendStringA)(LPCSTR, LPSTR, UINT, HWND);

static HMODULE g_hGdiplus = nullptr;
static HMODULE g_hWinmm = nullptr;
static ULONG_PTR g_gdiplusToken = 0;

static FnGdiplusStartup g_fnGdiplusStartup = nullptr;
static FnGdiplusShutdown g_fnGdiplusShutdown = nullptr;
static FnGdipCreateBitmapFromFile g_fnGdipCreateBitmapFromFile = nullptr;
static FnGdipDisposeImage g_fnGdipDisposeImage = nullptr;
static FnGdipGetImageWidth g_fnGdipGetImageWidth = nullptr;
static FnGdipGetImageHeight g_fnGdipGetImageHeight = nullptr;
static FnGdipCreateFromHDC g_fnGdipCreateFromHDC = nullptr;
static FnGdipDeleteGraphics g_fnGdipDeleteGraphics = nullptr;
static FnGdipSetInterpolationMode g_fnGdipSetInterpolationMode = nullptr;
static FnGdipDrawImageRectRectI g_fnGdipDrawImageRectRectI = nullptr;
static FnMciSendStringA g_fnMciSendStringA = nullptr;

struct VoxImageInstance {
	void* bmp = nullptr;
	int width = 0;
	int height = 0;
};

struct VoxWinInstance {
	HWND hwnd = nullptr;
	HDC hdc = nullptr;
	HDC memDC = nullptr;
	HBITMAP hBitmap = nullptr;
	void* bufferPixels = nullptr;
	void* graphics = nullptr; // 常驻复用 Graphics 句柄
	int width = 0;
	int height = 0;
	bool shouldQuit = false;

	int mouseX = 0;
	int mouseY = 0;

	void releaseGraphics() {
		if (graphics && g_fnGdipDeleteGraphics) {
			g_fnGdipDeleteGraphics(graphics);
			graphics = nullptr;
		}
	}

	void createGraphics() {
		releaseGraphics();
		if (memDC && g_fnGdipCreateFromHDC) {
			g_fnGdipCreateFromHDC(memDC, &graphics);
			if (graphics && g_fnGdipSetInterpolationMode) {
				g_fnGdipSetInterpolationMode(graphics, 0); // 默认高性能模式
			}
		}
	}

	void resizeBuffer(int newW, int newH) {
		if (newW <= 0 || newH <= 0) return;
		if (newW == width && newH == height && bufferPixels != nullptr) return;

		releaseGraphics();

		width = newW;
		height = newH;

		if (hBitmap) {
			DeleteObject(hBitmap);
			hBitmap = nullptr;
		}

		BITMAPINFO bmi = {};
		bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		bmi.bmiHeader.biWidth = width;
		bmi.bmiHeader.biHeight = -height; // Top-down
		bmi.bmiHeader.biPlanes = 1;
		bmi.bmiHeader.biBitCount = 32;
		bmi.bmiHeader.biCompression = BI_RGB;

		bufferPixels = nullptr;
		hBitmap = CreateDIBSection(memDC, &bmi, DIB_RGB_COLORS, &bufferPixels, nullptr, 0);
		SelectObject(memDC, hBitmap);

		createGraphics();
	}
};

static std::map<int64_t, VoxWinInstance*> g_windows;
static std::map<int64_t, HFONT> g_fonts;
static std::map<int64_t, VoxImageInstance*> g_images;

static int64_t g_winIdCounter = 1;
static int64_t g_fontIdCounter = 1;
static int64_t g_imgIdCounter = 1;
static int64_t g_musicIdCounter = 1;
static int64_t g_soundIdCounter = 1;

static bool g_lastQuitSignal = false;

static bool g_keysDownOnce[256] = { false };
static bool g_keysUpOnce[256] = { false };
static bool g_keysPressed[256] = { false };

inline void vox_record_key_down(int vk) {
	if (vk >= 0 && vk < 256) {
		if (!g_keysPressed[vk]) {
			g_keysDownOnce[vk] = true;
		}
		g_keysPressed[vk] = true;
	}
}

inline void vox_record_key_up(int vk) {
	if (vk >= 0 && vk < 256) {
		g_keysPressed[vk] = false;
		g_keysUpOnce[vk] = true;
	}
}

inline LRESULT CALLBACK VoxWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
	switch (msg) {
		case WM_SIZE: {
			int newW = LOWORD(lParam);
			int newH = HIWORD(lParam);
			for (auto& pair : g_windows) {
				if (pair.second && pair.second->hwnd == hwnd) {
					pair.second->resizeBuffer(newW, newH);
				}
			}
			return 0;
		}
		case WM_ERASEBKGND:
			return 1;

		case WM_MOUSEMOVE: {
			int mx = (short)LOWORD(lParam);
			int my = (short)HIWORD(lParam);
			for (auto& pair : g_windows) {
				if (pair.second && pair.second->hwnd == hwnd) {
					pair.second->mouseX = mx;
					pair.second->mouseY = my;
				}
			}
			return 0;
		}

		// 鼠标按键
		case WM_LBUTTONDOWN: vox_record_key_down(1); return 0;
		case WM_LBUTTONUP:   vox_record_key_up(1);   return 0;
		case WM_RBUTTONDOWN: vox_record_key_down(2); return 0;
		case WM_RBUTTONUP:   vox_record_key_up(2);   return 0;
		case WM_MBUTTONDOWN: vox_record_key_down(4); return 0;
		case WM_MBUTTONUP:   vox_record_key_up(4);   return 0;

		// 键盘按键
		case WM_KEYDOWN:
		case WM_SYSKEYDOWN: {
			int vk = (int)wParam;
			vox_record_key_down(vk);
			return 0;
		}
		case WM_KEYUP:
		case WM_SYSKEYUP: {
			int vk = (int)wParam;
			vox_record_key_up(vk);
			return 0;
		}

		case WM_CLOSE: {
			g_lastQuitSignal = true;
			for (auto& pair : g_windows) {
				if (pair.second && pair.second->hwnd == hwnd) {
					pair.second->shouldQuit = true;
				}
			}
			DestroyWindow(hwnd);   // ← 加这行
			return 0;
		}
		case WM_DESTROY: {
			g_lastQuitSignal = true;
			PostQuitMessage(0);    // ← 加这行
			return 0;
		}
		default:
			return DefWindowProc(hwnd, msg, wParam, lParam);
	}
}
#endif

// ===================== 系统管理 =====================
inline void vox_window_system_init() {
#ifdef _WIN32
	static bool registered = false;
	if (!registered) {
		if (!g_hWinmm) {
			g_hWinmm = LoadLibraryA("winmm.dll");
			if (g_hWinmm) {
				g_fnMciSendStringA = (FnMciSendStringA)GetProcAddress(g_hWinmm, "mciSendStringA");
			}
		}

		if (!g_hGdiplus) {
			g_hGdiplus = LoadLibraryA("gdiplus.dll");
			if (g_hGdiplus) {
				g_fnGdiplusStartup = (FnGdiplusStartup)GetProcAddress(g_hGdiplus, "GdiplusStartup");
				g_fnGdiplusShutdown = (FnGdiplusShutdown)GetProcAddress(g_hGdiplus, "GdiplusShutdown");
				g_fnGdipCreateBitmapFromFile = (FnGdipCreateBitmapFromFile)GetProcAddress(g_hGdiplus, "GdipCreateBitmapFromFile");
				g_fnGdipDisposeImage = (FnGdipDisposeImage)GetProcAddress(g_hGdiplus, "GdipDisposeImage");
				g_fnGdipGetImageWidth = (FnGdipGetImageWidth)GetProcAddress(g_hGdiplus, "GdipGetImageWidth");
				g_fnGdipGetImageHeight = (FnGdipGetImageHeight)GetProcAddress(g_hGdiplus, "GdipGetImageHeight");
				g_fnGdipCreateFromHDC = (FnGdipCreateFromHDC)GetProcAddress(g_hGdiplus, "GdipCreateFromHDC");
				g_fnGdipDeleteGraphics = (FnGdipDeleteGraphics)GetProcAddress(g_hGdiplus, "GdipDeleteGraphics");
				g_fnGdipSetInterpolationMode = (FnGdipSetInterpolationMode)GetProcAddress(g_hGdiplus, "GdipSetInterpolationMode");
				g_fnGdipDrawImageRectRectI = (FnGdipDrawImageRectRectI)GetProcAddress(g_hGdiplus, "GdipDrawImageRectRectI");

				if (g_fnGdiplusStartup) {
					GdiplusStartupInput input;
					g_fnGdiplusStartup(&g_gdiplusToken, &input, nullptr);
				}
			}
		}

		WNDCLASSA wc = {};
		wc.lpfnWndProc = VoxWndProc;
		wc.hInstance = GetModuleHandle(nullptr);
		wc.lpszClassName = "VoxWindowClass";
		wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
		wc.style = CS_HREDRAW | CS_VREDRAW;
		RegisterClassA(&wc);
		registered = true;
	}
#endif
}

inline void vox_window_system_quit() {
#ifdef _WIN32
	for (auto& pair : g_windows) {
		if (pair.second) {
			pair.second->releaseGraphics();
			if (pair.second->hwnd) DestroyWindow(pair.second->hwnd);
			delete pair.second;
		}
	}
	g_windows.clear();

	for (auto& pair : g_fonts) {
		if (pair.second) {
			DeleteObject(pair.second);
		}
	}
	g_fonts.clear();

	for (auto& pair : g_images) {
		if (pair.second) {
			if (pair.second->bmp && g_fnGdipDisposeImage) {
				g_fnGdipDisposeImage(pair.second->bmp);
			}
			delete pair.second;
		}
	}
	g_images.clear();

	if (g_fnMciSendStringA) {
		g_fnMciSendStringA("close all", nullptr, 0, nullptr);
	}

	if (g_fnGdiplusShutdown && g_gdiplusToken != 0) {
		g_fnGdiplusShutdown(g_gdiplusToken);
		g_gdiplusToken = 0;
	}

	if (g_hGdiplus) {
		FreeLibrary(g_hGdiplus);
		g_hGdiplus = nullptr;
	}
	if (g_hWinmm) {
		FreeLibrary(g_hWinmm);
		g_hWinmm = nullptr;
	}
#endif
}

inline bool vox_window_poll_message(int msgType) {
#ifdef _WIN32
	std::memset(g_keysDownOnce, 0, sizeof(g_keysDownOnce));
	std::memset(g_keysUpOnce, 0, sizeof(g_keysUpOnce));

	MSG msg;
	while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
		TranslateMessage(&msg);
		DispatchMessage(&msg);
	}
	if (msgType == 1) {
		if (g_lastQuitSignal) {
			g_lastQuitSignal = false;
			return true;
		}
	}
#endif
	return false;
}

inline void vox_window_sleep(int ms) {
	if (ms > 0) {
		std::this_thread::sleep_for(std::chrono::milliseconds(ms));
	}
}

// ===================== 按键与鼠标状态查询 =====================
// ANY_KEY（Vox 侧 const int ANY_KEY = 3）是伪键码，下面三个函数统一处理。
static constexpr int VOX_ANY_KEY_CODE = 3;

inline bool vox_any_key_down_once() {
	for (int i = 0; i < 256; ++i) if (g_keysDownOnce[i]) return true;
	return false;
}

inline bool vox_any_key_up_once() {
	for (int i = 0; i < 256; ++i) if (g_keysUpOnce[i]) return true;
	return false;
}

inline bool vox_any_key_held() {
	for (int i = 0; i < 256; ++i) if (g_keysPressed[i]) return true;
	return false;
}

inline bool vox_key_down(int keyCode) {
	if (keyCode == VOX_ANY_KEY_CODE) return vox_any_key_down_once();
	if (keyCode >= 0 && keyCode < 256) {
		return g_keysDownOnce[keyCode];
	}
	return false;
}

inline bool vox_key_up(int keyCode) {
	if (keyCode == VOX_ANY_KEY_CODE) return vox_any_key_up_once();
	if (keyCode >= 0 && keyCode < 256) {
		return g_keysUpOnce[keyCode];
	}
	return false;
}

inline bool vox_key_pressed(int keyCode) {
	if (keyCode == VOX_ANY_KEY_CODE) return vox_any_key_held();
	if (keyCode >= 0 && keyCode < 256) {
		return g_keysPressed[keyCode];
	}
	return false;
}

inline int vox_mouse_x(int64_t handle) {
#ifdef _WIN32
	auto it = g_windows.find(handle);
	if (it != g_windows.end() && it->second) {
		return it->second->mouseX;
	}
	POINT pt;
	GetCursorPos(&pt);
	return pt.x;
#else
	return 0;
#endif
}

inline int vox_mouse_y(int64_t handle) {
#ifdef _WIN32
	auto it = g_windows.find(handle);
	if (it != g_windows.end() && it->second) {
		return it->second->mouseY;
	}
	POINT pt;
	GetCursorPos(&pt);
	return pt.y;
#else
	return 0;
#endif
}

inline void vox_mouse_set_pos(int64_t handle, int x, int y) {
#ifdef _WIN32
	auto it = g_windows.find(handle);
	if (it != g_windows.end() && it->second && it->second->hwnd) {
		POINT pt = { x, y };
		ClientToScreen(it->second->hwnd, &pt);
		SetCursorPos(pt.x, pt.y);
	} else {
		SetCursorPos(x, y);
	}
#endif
}

inline void vox_mouse_show_cursor(bool show) {
#ifdef _WIN32
	ShowCursor(show ? TRUE : FALSE);
#endif
}

// ===================== 窗口操作 =====================
inline int64_t vox_window_create(int width, int height, vox::String title, vox::String iconPath) {
#ifdef _WIN32
	vox_window_system_init();

	RECT rc = { 0, 0, width, height };
	AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);

	HWND hwnd = CreateWindowA(
		"VoxWindowClass",
		title.raw().c_str(),
		WS_OVERLAPPEDWINDOW | WS_VISIBLE,
		CW_USEDEFAULT, CW_USEDEFAULT,
		rc.right - rc.left, rc.bottom - rc.top,
		nullptr, nullptr,
		GetModuleHandle(nullptr), nullptr
	);

	if (!hwnd) return 0;

	HDC hdc = GetDC(hwnd);
	HDC memDC = CreateCompatibleDC(hdc);

	VoxWinInstance* inst = new VoxWinInstance();
	inst->hwnd = hwnd;
	inst->hdc = hdc;
	inst->memDC = memDC;
	inst->resizeBuffer(width, height);

	int64_t id = g_winIdCounter++;
	g_windows[id] = inst;

	ShowWindow(hwnd, SW_SHOW);
	UpdateWindow(hwnd);

	return id;
#else
	return 1;
#endif
}

inline void vox_window_fill(int64_t handle, int r, int g, int b, int a) {
#ifdef _WIN32
	auto it = g_windows.find(handle);
	if (it == g_windows.end() || !it->second) return;

	VoxWinInstance* inst = it->second;
	uint32_t* dst = static_cast<uint32_t*>(inst->bufferPixels);
	if (!dst) return;

	uint32_t color = (static_cast<uint8_t>(a) << 24) |
					 (static_cast<uint8_t>(r) << 16) |
					 (static_cast<uint8_t>(g) << 8)  |
					 (static_cast<uint8_t>(b));

	int total = inst->width * inst->height;
	// 针对单色批量填充优化
	std::fill_n(dst, total, color);
#endif
}

inline void vox_window_update(int64_t handle) {
#ifdef _WIN32
	auto it = g_windows.find(handle);
	if (it == g_windows.end() || !it->second) return;

	VoxWinInstance* inst = it->second;
	BitBlt(inst->hdc, 0, 0, inst->width, inst->height, inst->memDC, 0, 0, SRCCOPY);
#endif
}

inline void vox_window_set_title(int64_t handle, vox::String title) {
#ifdef _WIN32
	auto it = g_windows.find(handle);
	if (it != g_windows.end() && it->second) {
		SetWindowTextA(it->second->hwnd, title.raw().c_str());
	}
#endif
}

inline void vox_window_close(int64_t handle) {
#ifdef _WIN32
	auto it = g_windows.find(handle);
	if (it != g_windows.end()) {
		VoxWinInstance* inst = it->second;
		if (inst) {
			inst->releaseGraphics();
			if (inst->memDC) DeleteDC(inst->memDC);
			if (inst->hBitmap) DeleteObject(inst->hBitmap);
			if (inst->hdc && inst->hwnd) ReleaseDC(inst->hwnd, inst->hdc);
			if (inst->hwnd) DestroyWindow(inst->hwnd);
			delete inst;
		}
		g_windows.erase(it);
	}
#endif
}

// ===================== 字体操作 =====================
inline int64_t vox_font_create(vox::String fontName, int size, bool bold, bool italic) {
#ifdef _WIN32
	HFONT hFont = CreateFontA(
		size, 0, 0, 0,
		bold ? FW_BOLD : FW_NORMAL,
		italic ? TRUE : FALSE,
		FALSE, FALSE,
		DEFAULT_CHARSET,
		OUT_DEFAULT_PRECIS,
		CLIP_DEFAULT_PRECIS,
		CLEARTYPE_QUALITY,
		DEFAULT_PITCH | FF_DONTCARE,
		fontName.raw().c_str()
	);
	if (!hFont) return 0;
	int64_t id = g_fontIdCounter++;
	g_fonts[id] = hFont;
	return id;
#else
	return 1;
#endif
}

inline void vox_font_destroy(int64_t fontHandle) {
#ifdef _WIN32
	auto it = g_fonts.find(fontHandle);
	if (it != g_fonts.end()) {
		if (it->second) DeleteObject(it->second);
		g_fonts.erase(it);
	}
#endif
}

// ===================== 图像 (Image) 操作 =====================
inline int64_t vox_image_load(vox::String path) {
#ifdef _WIN32
	vox_window_system_init();
	if (!g_fnGdipCreateBitmapFromFile) return 0;

	std::string rawPath = path.raw();
	if (rawPath.size() >= 2 && ((rawPath.front() == '"' && rawPath.back() == '"') || (rawPath.front() == '\'' && rawPath.back() == '\''))) {
		rawPath = rawPath.substr(1, rawPath.size() - 2);
	}

	int len = MultiByteToWideChar(CP_UTF8, 0, rawPath.c_str(), -1, nullptr, 0);
	std::vector<wchar_t> wbuf(len > 0 ? len : 1);
	if (len > 0) {
		MultiByteToWideChar(CP_UTF8, 0, rawPath.c_str(), -1, wbuf.data(), len);
	} else {
		len = MultiByteToWideChar(CP_ACP, 0, rawPath.c_str(), -1, nullptr, 0);
		wbuf.resize(len > 0 ? len : 1);
		if (len > 0) {
			MultiByteToWideChar(CP_ACP, 0, rawPath.c_str(), -1, wbuf.data(), len);
		}
	}

	void* bmp = nullptr;
	int status = g_fnGdipCreateBitmapFromFile(wbuf.data(), &bmp);
	if (status != 0 || !bmp) {
		wchar_t fullPath[MAX_PATH] = {0};
		if (GetFullPathNameW(wbuf.data(), MAX_PATH, fullPath, nullptr) > 0) {
			status = g_fnGdipCreateBitmapFromFile(fullPath, &bmp);
		}
	}

    if (status != 0 || !bmp) {
        return 0;   // 由 Vox 侧检查 handle == 0 后 raise
    }

	UINT w = 0, h = 0;
	if (g_fnGdipGetImageWidth) g_fnGdipGetImageWidth(bmp, &w);
	if (g_fnGdipGetImageHeight) g_fnGdipGetImageHeight(bmp, &h);

	VoxImageInstance* inst = new VoxImageInstance();
	inst->bmp = bmp;
	inst->width = (int)w;
	inst->height = (int)h;

	int64_t id = g_imgIdCounter++;
	g_images[id] = inst;
	return id;
#else
	return 0;
#endif
}

inline int vox_image_get_width(int64_t handle) {
#ifdef _WIN32
	auto it = g_images.find(handle);
	if (it != g_images.end() && it->second) {
		return it->second->width;
	}
#endif
	return 0;
}

inline int vox_image_get_height(int64_t handle) {
#ifdef _WIN32
	auto it = g_images.find(handle);
	if (it != g_images.end() && it->second) {
		return it->second->height;
	}
#endif
	return 0;
}

inline void vox_image_destroy(int64_t handle) {
#ifdef _WIN32
	auto it = g_images.find(handle);
	if (it != g_images.end()) {
		if (it->second) {
			if (it->second->bmp && g_fnGdipDisposeImage) {
				g_fnGdipDisposeImage(it->second->bmp);
			}
			delete it->second;
		}
		g_images.erase(it);
	}
#endif
}

// ===================== 音乐与音效 (Music & Sound) =====================
inline int64_t vox_music_load(vox::String path) {
#ifdef _WIN32
	vox_window_system_init();
	if (!g_fnMciSendStringA) return 0;

	int64_t id = g_musicIdCounter++;
	std::string alias = "vox_bgm_" + std::to_string(id);
	std::string cmd = "open \"" + path.raw() + "\" type mpegvideo alias " + alias;
	MCIERROR err = g_fnMciSendStringA(cmd.c_str(), nullptr, 0, nullptr);
    if (err != 0) {
        cmd = "open \"" + path.raw() + "\" alias " + alias;
        err = g_fnMciSendStringA(cmd.c_str(), nullptr, 0, nullptr);
        if (err != 0) {
            throw vox::FileNotFoundException(
                "FileNotFoundException",
                "Cannot load audio: " + path.raw()
            );
        }
    }
	return id;
#else
	return 0;
#endif
}

inline void vox_music_play(int64_t handle, bool loop) {
#ifdef _WIN32
	if (!g_fnMciSendStringA) return;
	std::string alias = "vox_bgm_" + std::to_string(handle);
	std::string cmd = "play " + alias + " from 0" + (loop ? " repeat" : "");
	g_fnMciSendStringA(cmd.c_str(), nullptr, 0, nullptr);
#endif
}

inline void vox_music_pause(int64_t handle) {
#ifdef _WIN32
	if (!g_fnMciSendStringA) return;
	std::string cmd = "pause vox_bgm_" + std::to_string(handle);
	g_fnMciSendStringA(cmd.c_str(), nullptr, 0, nullptr);
#endif
}

inline void vox_music_resume(int64_t handle) {
#ifdef _WIN32
	if (!g_fnMciSendStringA) return;
	std::string cmd = "resume vox_bgm_" + std::to_string(handle);
	g_fnMciSendStringA(cmd.c_str(), nullptr, 0, nullptr);
#endif
}

inline void vox_music_stop(int64_t handle) {
#ifdef _WIN32
	if (!g_fnMciSendStringA) return;
	std::string cmd = "stop vox_bgm_" + std::to_string(handle);
	g_fnMciSendStringA(cmd.c_str(), nullptr, 0, nullptr);
#endif
}

inline void vox_music_set_volume(int64_t handle, int volume) {
#ifdef _WIN32
	if (!g_fnMciSendStringA) return;
	if (volume < 0) volume = 0;
	if (volume > 100) volume = 100;
	int mciVol = volume * 10;
	std::string cmd = "setaudio vox_bgm_" + std::to_string(handle) + " volume to " + std::to_string(mciVol);
	g_fnMciSendStringA(cmd.c_str(), nullptr, 0, nullptr);
#endif
}

inline void vox_music_destroy(int64_t handle) {
#ifdef _WIN32
	if (!g_fnMciSendStringA) return;
	std::string cmd = "close vox_bgm_" + std::to_string(handle);
	g_fnMciSendStringA(cmd.c_str(), nullptr, 0, nullptr);
#endif
}

inline int64_t vox_sound_load(vox::String path) {
#ifdef _WIN32
	vox_window_system_init();
	if (!g_fnMciSendStringA) return 0;

	int64_t id = g_soundIdCounter++;
	std::string alias = "vox_snd_" + std::to_string(id);
	std::string cmd = "open \"" + path.raw() + "\" alias " + alias;
	g_fnMciSendStringA(cmd.c_str(), nullptr, 0, nullptr);
	return id;
#else
	return 0;
#endif
}

inline void vox_sound_play(int64_t handle) {
#ifdef _WIN32
	if (!g_fnMciSendStringA) return;
	std::string alias = "vox_snd_" + std::to_string(handle);
	std::string cmd = "play " + alias + " from 0";
	g_fnMciSendStringA(cmd.c_str(), nullptr, 0, nullptr);
#endif
}

inline void vox_sound_stop(int64_t handle) {
#ifdef _WIN32
	if (!g_fnMciSendStringA) return;
	std::string alias = "vox_snd_" + std::to_string(handle);
	std::string cmd = "stop " + alias;
	g_fnMciSendStringA(cmd.c_str(), nullptr, 0, nullptr);
#endif
}

inline void vox_sound_destroy(int64_t handle) {
#ifdef _WIN32
	if (!g_fnMciSendStringA) return;
	std::string alias = "vox_snd_" + std::to_string(handle);
	std::string cmd = "close " + alias;
	g_fnMciSendStringA(cmd.c_str(), nullptr, 0, nullptr);
#endif
}

// ===================== 绘制操作 (Draw) =====================
inline void vox_draw_rect(int64_t handle, int x, int y, int w, int h, int r, int g, int b, int a, bool fill, int thickness) {
#ifdef _WIN32
	auto it = g_windows.find(handle);
	if (it == g_windows.end() || !it->second) return;
	HDC memDC = it->second->memDC;

	COLORREF cr = VOX_GDI_RGB(r, g, b);
	if (fill) {
		HBRUSH brush = CreateSolidBrush(cr);
		RECT rc = { x, y, x + w, y + h };
		FillRect(memDC, &rc, brush);
		DeleteObject(brush);
	} else {
		HPEN pen = CreatePen(PS_SOLID, thickness, cr);
		HGDIOBJ oldPen = SelectObject(memDC, pen);
		HGDIOBJ oldBrush = SelectObject(memDC, GetStockObject(NULL_BRUSH));

		Rectangle(memDC, x, y, x + w, y + h);

		SelectObject(memDC, oldPen);
		SelectObject(memDC, oldBrush);
		DeleteObject(pen);
	}
#endif
}

inline void vox_draw_circle(int64_t handle, int x, int y, int radius, int r, int g, int b, int a, bool fill, int thickness) {
#ifdef _WIN32
	auto it = g_windows.find(handle);
	if (it == g_windows.end() || !it->second) return;
	HDC memDC = it->second->memDC;

	COLORREF cr = VOX_GDI_RGB(r, g, b);
	HPEN pen = CreatePen(PS_SOLID, fill ? 1 : thickness, cr);
	HBRUSH brush = fill ? CreateSolidBrush(cr) : (HBRUSH)GetStockObject(NULL_BRUSH);

	HGDIOBJ oldPen = SelectObject(memDC, pen);
	HGDIOBJ oldBrush = SelectObject(memDC, brush);

	Ellipse(memDC, x - radius, y - radius, x + radius, y + radius);

	SelectObject(memDC, oldPen);
	SelectObject(memDC, oldBrush);
	DeleteObject(pen);
	if (fill) DeleteObject(brush);
#endif
}

inline void vox_draw_line(int64_t handle, int x1, int y1, int x2, int y2, int r, int g, int b, int a, int thickness) {
#ifdef _WIN32
	auto it = g_windows.find(handle);
	if (it == g_windows.end() || !it->second) return;
	HDC memDC = it->second->memDC;

	HPEN pen = CreatePen(PS_SOLID, thickness, VOX_GDI_RGB(r, g, b));
	HGDIOBJ oldPen = SelectObject(memDC, pen);

	MoveToEx(memDC, x1, y1, nullptr);
	LineTo(memDC, x2, y2);

	SelectObject(memDC, oldPen);
	DeleteObject(pen);
#endif
}

inline void vox_draw_text(int64_t handle, vox::String text, int x, int y, int r, int g, int b, int a, int64_t fontHandle) {
#ifdef _WIN32
	auto it = g_windows.find(handle);
	if (it == g_windows.end() || !it->second) return;
	HDC memDC = it->second->memDC;

	SetBkMode(memDC, TRANSPARENT);
	SetTextColor(memDC, VOX_GDI_RGB(r, g, b));

	HGDIOBJ oldFont = nullptr;
	if (fontHandle != 0) {
		auto fit = g_fonts.find(fontHandle);
		if (fit != g_fonts.end() && fit->second) {
			oldFont = SelectObject(memDC, fit->second);
		}
	}

	TextOutA(memDC, x, y, text.raw().c_str(), (int)text.size());

	if (oldFont) {
		SelectObject(memDC, oldFont);
	}
#endif
}

inline void vox_draw_image(int64_t handle, int64_t imgHandle, int x, int y, int w, int h) {
#ifdef _WIN32
	auto it = g_windows.find(handle);
	if (it == g_windows.end() || !it->second) return;
	auto imgIt = g_images.find(imgHandle);
	if (imgIt == g_images.end() || !imgIt->second || !imgIt->second->bmp) return;
	if (!it->second->graphics || !g_fnGdipDrawImageRectRectI) return;

	VoxImageInstance* img = imgIt->second;
	int drawW = (w > 0) ? w : img->width;
	int drawH = (h > 0) ? h : img->height;

	// 直接复用 Window 常驻 graphics，0 内存分配超高帧率绘制
	g_fnGdipDrawImageRectRectI(it->second->graphics, img->bmp, x, y, drawW, drawH, 0, 0, img->width, img->height, 2, nullptr, nullptr, nullptr);
#endif
}

#endif