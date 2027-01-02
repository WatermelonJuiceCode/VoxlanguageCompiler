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
#include <freetype/ftsynth.h>

#include "vox_runtime.h"

//  SDL3  OpenGL
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <SDL3/SDL_system.h>

#if defined(__APPLE__)
#include <dlfcn.h>
#endif

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shobjidl.h>
#include <commdlg.h>
#include <shlobj.h>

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

//  #include 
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
// =========================  =================================
// =========================================================================

struct VoxClipRect {
	bool enabled = false;
	int x = 0, y = 0, w = 0, h = 0;
};

struct VoxImageInstance {
	int width = 0;
	int height = 0;
	std::vector<uint32_t> pixels; // : RGBA (0xAABBGGRR)

	//  mipmap  + 
	std::vector<std::vector<uint32_t>> mips;
	std::vector<int> mipW;
	std::vector<int> mipH;
};

static inline uint32_t vox_img_blend4(uint32_t c0, uint32_t c1, uint32_t c2, uint32_t c3) {
	int a0 = (int)(c0 >> 24), a1 = (int)(c1 >> 24), a2 = (int)(c2 >> 24), a3 = (int)(c3 >> 24);
	int sa = a0 + a1 + a2 + a3;
	if (sa <= 0) return 0;
	int r = (int)(((c0 & 0xFF) * a0 + (c1 & 0xFF) * a1 + (c2 & 0xFF) * a2 + (c3 & 0xFF) * a3) / sa);
	int g = (int)((((c0 >> 8) & 0xFF) * a0 + ((c1 >> 8) & 0xFF) * a1 + ((c2 >> 8) & 0xFF) * a2 + ((c3 >> 8) & 0xFF) * a3) / sa);
	int b = (int)((((c0 >> 16) & 0xFF) * a0 + ((c1 >> 16) & 0xFF) * a1 + ((c2 >> 16) & 0xFF) * a2 + ((c3 >> 16) & 0xFF) * a3) / sa);
	int a = sa / 4;
	return ((uint32_t)a << 24) | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
}

static inline void vox_image_build_mips(VoxImageInstance* img) {
	if (!img) return;
	img->mips.clear();
	img->mipW.clear();
	img->mipH.clear();
	int w = img->width, h = img->height;
	const std::vector<uint32_t>* src = &img->pixels;
	while (w > 1 || h > 1) {
		int nw = (w > 1) ? (w / 2) : 1;
		int nh = (h > 1) ? (h / 2) : 1;
		std::vector<uint32_t> dst((size_t)nw * nh);
		for (int y = 0; y < nh; ++y) {
			int sy0 = std::min(y * 2, h - 1);
			int sy1 = std::min(y * 2 + 1, h - 1);
			for (int x = 0; x < nw; ++x) {
				int sx0 = std::min(x * 2, w - 1);
				int sx1 = std::min(x * 2 + 1, w - 1);
				uint32_t c0 = (*src)[(size_t)sy0 * w + sx0];
				uint32_t c1 = (*src)[(size_t)sy0 * w + sx1];
				uint32_t c2 = (*src)[(size_t)sy1 * w + sx0];
				uint32_t c3 = (*src)[(size_t)sy1 * w + sx1];
				dst[(size_t)y * nw + x] = vox_img_blend4(c0, c1, c2, c3);
			}
		}
		img->mips.push_back(std::move(dst));
		img->mipW.push_back(nw);
		img->mipH.push_back(nh);
		src = &img->mips.back();
		w = nw;
		h = nh;
	}
}

static inline uint32_t vox_img_texel(const VoxImageInstance* img, int level, int x, int y) {
	int w = img->width, h = img->height;
	const std::vector<uint32_t>* data = &img->pixels;
	if (level > 0 && level <= (int)img->mips.size()) {
		w = img->mipW[level - 1];
		h = img->mipH[level - 1];
		data = &img->mips[level - 1];
	}
	if (x < 0) x = 0;
	if (y < 0) y = 0;
	if (x >= w) x = w - 1;
	if (y >= h) y = h - 1;
	return (*data)[(size_t)y * w + x];
}

static inline int vox_img_pick_level(const VoxImageInstance* img, int drawW, int drawH) {
	if (!img || drawW <= 0 || drawH <= 0) return 0;
	double sx = (double)img->width / (double)drawW;
	double sy = (double)img->height / (double)drawH;
	double s = sx > sy ? sx : sy;
	if (s < 1.0) s = 1.0;
	int level = (int)std::floor(std::log2(s));
	if (level < 0) level = 0;
	if (level > (int)img->mips.size()) level = (int)img->mips.size();
	return level;
}

static inline uint32_t vox_img_sample(const VoxImageInstance* img, int level, double u, double v) {
	int w = img->width, h = img->height;
	if (level > 0 && level <= (int)img->mips.size()) {
		w = img->mipW[level - 1];
		h = img->mipH[level - 1];
	}
	double fx = u * (double)w - 0.5;
	double fy = v * (double)h - 0.5;
	int x0 = (int)std::floor(fx);
	int y0 = (int)std::floor(fy);
	double tx = fx - (double)x0;
	double ty = fy - (double)y0;

	uint32_t c00 = vox_img_texel(img, level, x0, y0);
	uint32_t c10 = vox_img_texel(img, level, x0 + 1, y0);
	uint32_t c01 = vox_img_texel(img, level, x0, y0 + 1);
	uint32_t c11 = vox_img_texel(img, level, x0 + 1, y0 + 1);

	double w00 = (1.0 - tx) * (1.0 - ty);
	double w10 = tx * (1.0 - ty);
	double w01 = (1.0 - tx) * ty;
	double w11 = tx * ty;

	double a00 = (c00 >> 24) / 255.0;
	double a10 = (c10 >> 24) / 255.0;
	double a01 = (c01 >> 24) / 255.0;
	double a11 = (c11 >> 24) / 255.0;
	double wa = w00 * a00 + w10 * a10 + w01 * a01 + w11 * a11;
	if (wa <= 1e-9) return 0;

	double r = ((c00 & 0xFF) * a00 * w00 + (c10 & 0xFF) * a10 * w10 +
	            (c01 & 0xFF) * a01 * w01 + (c11 & 0xFF) * a11 * w11) / wa;
	double g = (((c00 >> 8) & 0xFF) * a00 * w00 + ((c10 >> 8) & 0xFF) * a10 * w10 +
	            ((c01 >> 8) & 0xFF) * a01 * w01 + ((c11 >> 8) & 0xFF) * a11 * w11) / wa;
	double b = (((c00 >> 16) & 0xFF) * a00 * w00 + ((c10 >> 16) & 0xFF) * a10 * w10 +
	            ((c01 >> 16) & 0xFF) * a01 * w01 + ((c11 >> 16) & 0xFF) * a11 * w11) / wa;
	double a = wa * 255.0;

	uint32_t ri = (uint32_t)(r < 0 ? 0 : (r > 255 ? 255 : r));
	uint32_t gi = (uint32_t)(g < 0 ? 0 : (g > 255 ? 255 : g));
	uint32_t bi = (uint32_t)(b < 0 ? 0 : (b > 255 ? 255 : b));
	uint32_t ai = (uint32_t)(a < 0 ? 0 : (a > 255 ? 255 : a));
	return (ai << 24) | (bi << 16) | (gi << 8) | ri;
}

struct VoxSvgElement {
	enum Type { RECT, CIRCLE, ELLIPSE, LINE, POLYGON, PATH } type;
	float x = 0, y = 0, w = 0, h = 0, rx = 0, ry = 0;
	float cx = 0, cy = 0, r = 0;
	float x1 = 0, y1 = 0, x2 = 0, y2 = 0;
	struct Point { float x, y; };
	std::vector<Point> points;
	std::string pathData;
	// 
	mutable float tessScale = -1.0f;
	mutable std::vector<std::vector<Point>> tessContours;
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

	// 
	std::vector<unsigned char> ttfBuffer; 

    FT_Face face = nullptr;
    bool isLoaded = false;
    int ascent = 0;  // 1/64 
    int descent = 0; // 1/64 
    int lineGap = 0; // 1/64 
};

// =========================================================================
// =========================  Gamepad / Joystick =====================
// =========================================================================

struct VoxGamepadInstance {
	SDL_Gamepad* gamepad = nullptr;
	int deviceIndex = 0;
};

// =========================================================================
// =========================  Video  =========================
// =========================================================================

inline void vox_free_input_smart(AVFormatContext** fmtCtx, AVIOContext** avio, void** opaque, bool isMem);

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

    // 
    std::vector<char> memVideoData;

    // FFmpeg 
    AVFormatContext* fmtCtx = nullptr;
    AVCodecContext*  codecCtx = nullptr;
    int              videoStreamIndex = -1;

	// ----------  ----------
	// ----------  ----------
	std::atomic<int64_t> audioBytesPushed{0};   //  SDL 
	double audioStartPts  = -1.0;                //  PTS
	double videoStartPts  = -1.0;                //  PTS
	double audioTimeBaseSec = 1.0 / 1000.0;      // 
	double videoTimeBaseSec = 1.0 / 1000.0;      // 
	double wallStartSec   = -1.0;                // 
	double maxVideoLag    = 0.10;                //  >100ms 
	// ----------  ----------
	std::atomic<double> currentPtsSec{0.0};      //  PTS
	std::atomic<bool>   seekRequested{false};     //  true
	std::atomic<double> seekTargetSec{0.0};       // seek 
	// ----------  ----------
	std::atomic<float> volume{1.0f};   // 0.0 ~ N1.0 
	std::atomic<float> speed{1.0f};    // 0.1 ~ 8.01.0 

    AVCodecContext*  audioCodecCtx = nullptr;
    int              audioStreamIndex = -1;
    SwrContext*      swrCtx = nullptr;
    SDL_AudioStream* audioStream = nullptr;
    int              audioSampleRate = 48000;   // 
    int              audioChannels   = 2;        // 

    //  IO 
    AVIOContext*     customAvio = nullptr;
    void*            customOpaque = nullptr;  // VoxIOHandle*  VoxMemIOHandle*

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
// =========================  Audio playback ================================
// A decoded stereo float32 clip.  Music and Sound share the same playback
// object; the only difference is that Music keeps its position when stopped
// by pause and Sound restarts from zero on every play().
// =========================================================================
struct VoxAudioInstance {
    std::vector<float> pcm;              // interleaved stereo float32
    int sampleRate = 44100;
    SDL_AudioStream* stream = nullptr;
    std::thread feedThread;
    std::atomic<bool> quit{false};
    std::atomic<bool> playing{false};
    std::atomic<bool> paused{false};
    std::atomic<bool> loop{false};
    std::atomic<float> gain{1.0f};
    std::atomic<size_t> cursor{0};        // byte offset into pcm
    std::mutex streamMutex;
    ~VoxAudioInstance() = default;
};

// =========================================================================
// =========================  Timer ================================
// =========================================================================
struct VoxClockInstance {
    double last_time = -1.0; // 
};

// =========================================================================
// ======================== SDL3  ==========================
// =========================================================================

struct VoxWinInstance {
	SDL_Window* window = nullptr;
	SDL_GLContext glContext = nullptr;
	int width = 0;
	int height = 0;
	std::vector<uint32_t> bufferPixels;
	GLuint textureId = 0; // 

	bool shouldQuit = false;
	int mouseX = 0;
	int mouseY = 0;
	int appliedCursor = -1;
	bool isFullscreen = false;
	VoxClipRect clip;

	// Windows / modal loop
	//  setNonBlockingFrame(false) 
	bool manualFrame = true;
	int manualMode = 0; // 1=move, 2..9=resize
	int minW = 160;     //  resizing setMinSize 
	int minH = 100;
	int maxW = 0;       // 0 = 
	int maxH = 0;
	int manualMouseStartX = 0;
	int manualMouseStartY = 0;
	int manualWinX = 0;
	int manualWinY = 0;
	int manualWinW = 0;
	int manualWinH = 0;
#ifdef _WIN32
	WNDPROC origWndProc = nullptr;
#else
	// Non-Windows native window managers perform the drag themselves. Poll
	// their resulting window position while the left button is held, so the
	// portable path can still report dragging and apply post-release snapping.
	bool manualPollButtonDown = false;
	bool manualPollMoved = false;
	int manualPollLastX = 0;
	int manualPollLastY = 0;
	int manualPollLastW = 0;
	int manualPollLastH = 0;
	float manualPollPressX = 0.0f;
	float manualPollPressY = 0.0f;
	bool manualPollResizing = false;
#endif

	//   ( glBegin/glEnd)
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
		if (newW == width && newH == height) return;
		int oldW = width, oldH = height;
		std::vector<uint32_t> old = std::move(bufferPixels);
		width = newW;
		height = newH;

		// 
		bufferPixels.assign((size_t)width * height, 0xFF000000);
		int copyW = std::min(oldW, width);
		int copyH = std::min(oldH, height);
		for (int y = 0; y < copyH; ++y) {
			if (y >= (int)old.size() / (oldW > 0 ? oldW : 1)) break;
			for (int x = 0; x < copyW; ++x) {
				bufferPixels[(size_t)y * width + x] = old[(size_t)y * oldW + x];
			}
		}

		//  buffer 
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
// ====================  =================
// =========================================================================

inline std::map<int64_t, VoxWinInstance*>&  vox_a_windows()  { static std::map<int64_t, VoxWinInstance*>  m; return m; }
inline std::map<int64_t, VoxFontInstance*>& vox_a_fonts()    { static std::map<int64_t, VoxFontInstance*> m; return m; }
inline std::map<int64_t, VoxImageInstance*>& vox_a_images()  { static std::map<int64_t, VoxImageInstance*> m; return m; }
inline std::map<int64_t, VoxSvgInstance*>&  vox_a_svgs()     { static std::map<int64_t, VoxSvgInstance*>  m; return m; }
// Keep the registry alive through static destruction: a top-level Vox Video
// object is destroyed after main() returns, which can be after a function-local
// static map would already have run its destructor. The tiny map intentionally
// lives for the process lifetime.
inline std::map<int64_t, VoxVideoInstance*>& vox_a_videos()  { static auto* m = new std::map<int64_t, VoxVideoInstance*>(); return *m; }
inline std::map<int64_t, VoxAudioInstance*>& vox_a_music()   { static std::map<int64_t, VoxAudioInstance*> m; return m; }
inline std::map<int64_t, VoxAudioInstance*>& vox_a_sounds()  { static std::map<int64_t, VoxAudioInstance*> m; return m; }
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

// --------  --------
#define g_mouseWheelX vox_a_mouseWheelX()
#define g_mouseWheelY vox_a_mouseWheelY()
#define g_windows          vox_a_windows()

inline void vox_window_reset_quit_state() {
    vox_a_lastQuitSignal() = false;
    for (auto& p : vox_a_windows()) {
        if (p.second) p.second->shouldQuit = false;
    }
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_EVENT_QUIT) continue;
    }
}
#define g_fonts            vox_a_fonts()
#define g_images           vox_a_images()
#define g_svgs             vox_a_svgs()
#define g_videos           vox_a_videos()
#define g_musics           vox_a_music()
#define g_sounds           vox_a_sounds()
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
// ==============================  =============================
// =========================================================================

#ifdef _WIN32
inline VoxWinInstance* vox_window_by_hwnd(HWND hwnd) {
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

// / DefWindowProc  modal move/size loop
inline LRESULT CALLBACK vox_window_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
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
inline bool vox_window_apply_snap(HWND hwnd) {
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

	const int minW = inst->minW > 0 ? inst->minW : 1;
	const int minH = inst->minH > 0 ? inst->minH : 1;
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
	if (inst->maxW > 0 && w > inst->maxW) {
		if (inst->manualMode == 2 || inst->manualMode == 5 || inst->manualMode == 8) {
			x = inst->manualWinX + (inst->manualWinW - inst->maxW);
		}
		w = inst->maxW;
	}
	if (inst->maxH > 0 && h > inst->maxH) {
		if (inst->manualMode == 4 || inst->manualMode == 5 || inst->manualMode == 6) {
			y = inst->manualWinY + (inst->manualWinH - inst->maxH);
		}
		h = inst->maxH;
	}
	SetWindowPos(hwnd, NULL, x, y, w, h,
		SWP_NOZORDER | SWP_NOACTIVATE);
	vox_window_sync_size(inst);
#endif
}
#endif

#if defined(__linux__)
namespace vox_x11_ext { bool get_window_root_position(SDL_Window* win, int& x, int& y); }
namespace vox_x11_ext { bool get_window_geometry(SDL_Window* win, int& x, int& y, int& w, int& h); }
#endif
#if defined(__APPLE__)
static bool vox_macos_window_frame_size(SDL_Window* window, int* w, int* h);
#endif

#ifndef _WIN32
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
    if (!inst || !inst->window || !inst->manualFrame || inst->isFullscreen) return;

    float gx = 0.0f, gy = 0.0f;
    SDL_MouseButtonFlags buttons = SDL_GetGlobalMouseState(&gx, &gy);
    bool down = (buttons & SDL_BUTTON_LMASK) != 0;
    int wx = 0, wy = 0, ww = 0, wh = 0;
    SDL_GetWindowPosition(inst->window, &wx, &wy);
    SDL_GetWindowSize(inst->window, &ww, &wh);
#if defined(__APPLE__)
    // SDL's cached content size can stay unchanged until a native resize grab
    // ends. Read the live NSWindow frame so isResizing() becomes true while
    // the title-bar border is actually being dragged.
    int liveFrameW = 0, liveFrameH = 0;
    if (vox_macos_window_frame_size(inst->window, &liveFrameW, &liveFrameH)) {
        ww = liveFrameW;
        wh = liveFrameH;
    }
#endif
#if defined(__linux__)
    // SDL3 on X11 can keep its cached window position unchanged until the
    // WM drag grab ends. Query the live X11 root coordinates so isDragging()
    // and post-release snapping work during an Openbox/Mutter native drag.
    int liveX = wx, liveY = wy, liveW = ww, liveH = wh;
    if (vox_x11_ext::get_window_geometry(inst->window, liveX, liveY, liveW, liveH)) {
        wx = liveX;
        wy = liveY;
        ww = liveW;
        wh = liveH;
    }
#endif

    if (!down) {
        bool didRelease = false;
        if (inst->manualPollButtonDown) {
            inst->manualPollButtonDown = false;
            didRelease = true;
            // Some window managers keep SDL's cached window position unchanged
            // during a native title-bar drag and only commit the new position
            // when the grab ends. Compare the release-time position too.
            bool moved = !inst->manualPollResizing && (inst->manualPollMoved ||
                         wx != inst->manualPollLastX || wy != inst->manualPollLastY);
            if (moved) inst->manualMode = 1;
            if (moved && inst->manualMode == 1) {
                // Basic edge snapping after a native WM drag. The WM has
                // already finished moving the window; this mirrors the
                // Windows implementation's top-maximize, left/right half and
                // four corner-quarter behavior.
                SDL_DisplayID display = SDL_GetDisplayForWindow(inst->window);
                SDL_Rect wa{};
                if (display && SDL_GetDisplayUsableBounds(display, &wa)) {
                    const int edge = 8;
                    bool top = gy <= wa.y + edge;
                    bool bottom = gy >= wa.y + wa.h - edge;
                    bool left = gx <= wa.x + edge;
                    bool right = gx >= wa.x + wa.w - edge;
                    int x = wa.x, y = wa.y, w = wa.w, h = wa.h;
                    bool snap = true;
                    if (top && left) { w /= 2; h /= 2; }
                    else if (top && right) { x += wa.w / 2; w /= 2; h /= 2; }
                    else if (bottom && left) { y += wa.h / 2; w /= 2; h /= 2; }
                    else if (bottom && right) { x += wa.w / 2; y += wa.h / 2; w /= 2; h /= 2; }
                    else if (left) { w /= 2; }
                    else if (right) { x += wa.w / 2; w /= 2; }
                    else if (top) { SDL_MaximizeWindow(inst->window); snap = false; }
                    else snap = false;
                    if (snap) {
                        SDL_RestoreWindow(inst->window);
                        SDL_SetWindowSize(inst->window, w, h);
                        SDL_SetWindowPosition(inst->window, x, y);
                        vox_window_sync_size(inst);
                    }
                }
            }
            inst->manualPollMoved = false;
            inst->manualPollResizing = false;
            inst->manualMode = 0;
        }
#if defined(__APPLE__)
        if (!didRelease) {
            // macOS performs native edge resizing in AppKit's own tracking
            // loop. The Vox main loop typically gets control back only after
            // the mouse is released, so the button-down state machine above
            // never sees a resize. Compare the NSWindow frame size with the
            // last geometry we observed and keep isResizing() true for one
            // poll after the native resize event.
            bool haveLast = inst->manualPollLastW != 0 || inst->manualPollLastH != 0;
            bool sizeChanged = haveLast && (ww != inst->manualPollLastW || wh != inst->manualPollLastH);
            if (sizeChanged) {
                inst->manualMode = 3;
                inst->manualPollResizing = true;
            } else if (inst->manualMode >= 2 && inst->manualMode <= 9) {
                inst->manualMode = 0;
                inst->manualPollResizing = false;
            }
        } else {
            // Re-read after any post-drag snap so the snap's new size/position
            // is not misclassified as a user resize on the next idle poll.
            int fw = 0, fh = 0;
            if (vox_macos_window_frame_size(inst->window, &fw, &fh)) {
                ww = fw;
                wh = fh;
            }
            SDL_GetWindowPosition(inst->window, &wx, &wy);
        }
#endif
        inst->manualPollLastX = wx;
        inst->manualPollLastY = wy;
        inst->manualPollLastW = ww;
        inst->manualPollLastH = wh;
        return;
    }

    if (!inst->manualPollButtonDown) {
        inst->manualPollButtonDown = true;
        inst->manualPollMoved = false;
        inst->manualPollResizing = false;
        inst->manualMode = 0;
        inst->manualWinX = wx;
        inst->manualWinY = wy;
        inst->manualWinW = ww;
        inst->manualWinH = wh;
        inst->manualPollPressX = gx;
        inst->manualPollPressY = gy;
    } else {
        bool sizeChanged = ww != inst->manualPollLastW || wh != inst->manualPollLastH;
        bool posChanged = wx != inst->manualPollLastX || wy != inst->manualPollLastY;
        if (sizeChanged && !inst->manualPollMoved) {
            inst->manualPollResizing = true;
            bool left = inst->manualPollPressX <= inst->manualWinX + 16.0f;
            bool right = inst->manualPollPressX >= inst->manualWinX + inst->manualWinW - 16.0f;
            bool top = inst->manualPollPressY <= inst->manualWinY + 16.0f;
            bool bottom = inst->manualPollPressY >= inst->manualWinY + inst->manualWinH - 16.0f;
            int mode = 0;
            if (top && left) mode = 5;
            else if (top && right) mode = 6;
            else if (bottom && left) mode = 8;
            else if (bottom && right) mode = 9;
            else if (left) mode = 2;
            else if (right) mode = 3;
            else if (top) mode = 4;
            else if (bottom) mode = 7;
            if (!mode) {
                if (ww != inst->manualPollLastW) mode = (wx != inst->manualPollLastX) ? 2 : 3;
                else mode = (wy != inst->manualPollLastY) ? 4 : 7;
            }
            inst->manualMode = mode;
        } else if (posChanged && !inst->manualPollResizing) {
            inst->manualPollMoved = true;
            inst->manualMode = 1;
        }
    }
    inst->manualPollLastX = wx;
    inst->manualPollLastY = wy;
    inst->manualPollLastW = ww;
    inst->manualPollLastH = wh;
}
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
        //  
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
						//  (Alt+F4)
						g_lastQuitSignal = true;
						for (auto& pair : g_windows) {
							if (pair.second) pair.second->shouldQuit = true;
						}
						break;
					}
					case SDL_EVENT_WINDOW_CLOSE_REQUESTED: {
						for (auto& pair : g_windows) {
							if (pair.second && pair.second->window && SDL_GetWindowID(pair.second->window) == event.window.windowID) {
								// 
								pair.second->shouldQuit = true;
							}
						}
						break;
					}
					case SDL_EVENT_WINDOW_FOCUS_LOST: {
						//  
						for (int i = 0; i < 512; i++) {
							g_keysPressed[i] = false;
						}
						break;
					}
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
						// SDL3 y > 0 y < 0 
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
						
						//  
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

						//  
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
			// 
			auto it = g_windows.find(winHandle);
			if (it != g_windows.end() && it->second) {
				if (it->second->shouldQuit) {
					it->second->shouldQuit = false;
					return true;
				}
			}
			return false;
		} else {
			// 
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
// MessageBox / ColorPicker 
//
// g_eventsPolledThisFrame  vox_clock_tick() 
//  clock.tick()window.message 
// SDL_PollEvent mouseX/mouseY/keysPressed 
// Windows ""
// =========================================================================
inline bool vox_pump_os_messages() {
    g_eventsPolledThisFrame = false;      //  
    return vox_window_poll_message(1, 0); //   + ""
}

inline vox::String vox_get_drop_path() {
	return vox::String(g_lastDropPath);
}

inline int vox_get_any_key() {
	return g_lastAnyKeyDown;
}

// =========================================================================
// =============================  =================================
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
// ======================= Gamepad / Joystick  =======================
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

// ----  ----
inline int64_t vox_clock_create() {
    VoxClockInstance* clk = new VoxClockInstance();
    int64_t id = g_clockIdCounter++;
    g_clocks[id] = clk;
    return id;
}

inline void vox_clock_destroy(int64_t handle) {
    //   Video Vox  Clock 
    //  clock.handle  0
    //  vox_window_system_quit 
    (void)handle;
}

inline void vox_clock_reset(int64_t handle) {
    auto it = g_clocks.find(handle);
    if (it != g_clocks.end() && it->second) {
        it->second->last_time = -1.0;
    }
}

//  dt target_fps > 0
inline double vox_clock_tick(int64_t handle, double target_fps) {
	g_eventsPolledThisFrame = false;
    auto it = g_clocks.find(handle);
    if (it == g_clocks.end() || !it->second) return 0.0;
    VoxClockInstance* clk = it->second;

    using namespace std::chrono;
    auto now = steady_clock::now();
    double now_sec = duration<double>(now.time_since_epoch()).count();

    //  0
    if (clk->last_time < 0.0) {
        clk->last_time = now_sec;
        return 0.0;
    }

    double dt = now_sec - clk->last_time;

    if (target_fps > 0.0) {
        double target_dt = 1.0 / target_fps;
        
        // 
        if (dt < target_dt) {
            auto target_time = now + duration_cast<steady_clock::duration>(duration<double>(target_dt - dt));
            std::this_thread::sleep_until(target_time);
            
            // 
            now = steady_clock::now();
            now_sec = duration<double>(now.time_since_epoch()).count();
            dt = now_sec - clk->last_time;
        }

        //  
        //  last_time = now_sec
        clk->last_time += target_dt;

        // ""
        if (now_sec - clk->last_time > target_dt * 2.0) {
            clk->last_time = now_sec;
        }
    } else {
        // target_fps <= 0
        clk->last_time = now_sec;
    }

	//   dt
    // 0.1  10 / 100ms 1 
    if (dt > 0.1) {
        dt = 1.0 / 60.0; //  60FPS 
        // 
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

// ----  ----
inline vox::String vox_system_messagebox(int64_t winHandle, int type, vox::String title, vox::String message, vox::List<vox::String> buttons) {
    SDL_MessageBoxData data = {};
    data.flags = (SDL_MessageBoxFlags)type;
    data.title = title.raw().c_str();
    data.message = message.raw().c_str();
    data.numbuttons = buttons.size();
    
    // 
    SDL_MessageBoxButtonData* btnData = new SDL_MessageBoxButtonData[buttons.size()];
    for (int i = 0; i < buttons.size(); i++) {
        btnData[i].buttonID = i;
        btnData[i].text = buttons[i].raw().c_str();
        btnData[i].flags = 0; // 
    }
    data.buttons = btnData;
    
    // 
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


#ifdef _WIN32
static inline std::wstring vox_utf8_to_wide(const std::string& s);
static inline std::string vox_dialog_wide_to_utf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}
#endif

#if defined(__APPLE__)
static bool vox_macos_cancel_active_file_panel();
static bool vox_macos_pick_active_file_panel(const std::string& target, bool folder, int stage);
#endif

inline vox::String vox_open_file_dialog(bool folder, vox::List<vox::String> extensions, vox::String title) {
#ifdef _WIN32
    std::wstring wtitle = vox_utf8_to_wide(title.raw());
    if (folder) {
        BROWSEINFOW bi = {};
        bi.hwndOwner = GetActiveWindow();
        bi.lpszTitle = wtitle.empty() ? L"Select folder" : wtitle.c_str();
        bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
        LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
        if (!pidl) return vox::String("");
        wchar_t path[MAX_PATH] = {};
        std::string result;
        if (SHGetPathFromIDListW(pidl, path)) result = vox_dialog_wide_to_utf8(std::wstring(path));
        CoTaskMemFree(pidl);
        return vox::String(result);
    }

    std::wstring filter;
    std::wstring patterns;
    for (int i = 0; i < extensions.size(); ++i) {
        std::string e = extensions[i].raw();
        if (e.empty()) continue;
        if (!patterns.empty()) patterns += L";";
        patterns += vox_utf8_to_wide(e);
    }
    if (patterns.empty()) patterns = L"*.*";
    filter = L"Files (" + patterns + L")\0" + patterns + L"\0All files (*.*)\0*.*\0\0";

    wchar_t file[32768] = {};
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = GetActiveWindow();
    ofn.lpstrFilter = filter.c_str();
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = file;
    ofn.nMaxFile = (DWORD)(sizeof(file) / sizeof(file[0]));
    ofn.lpstrTitle = wtitle.empty() ? L"Open" : wtitle.c_str();
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
    if (!GetOpenFileNameW(&ofn)) return vox::String("");
    return vox::String(vox_dialog_wide_to_utf8(std::wstring(file)));
#else
    // SDL3 native picker (XDG portal on Linux, native panel on macOS).
    // SDL's dialog API is asynchronous and its callback may run on another
    // thread, so bridge it back to the blocking FileDialog.open() contract.
    struct VoxSdlDialogState {
        std::mutex mutex;
        bool done = false;
        std::string path;
    };
    VoxSdlDialogState state;
    SDL_DialogFileCallback callback = [](void* userdata, const char* const* filelist, int) {
        VoxSdlDialogState* st = static_cast<VoxSdlDialogState*>(userdata);
        std::string chosen;
        if (filelist && filelist[0] && filelist[0][0]) chosen = filelist[0];
        {
            std::lock_guard<std::mutex> lock(st->mutex);
            st->path = std::move(chosen);
            st->done = true;
        }
    };

    // Vox uses shell-style patterns such as "*.v"/"*.vox"; SDL expects a
    // semicolon-separated extension list such as "v;vox".
    std::vector<std::string> patternParts;
    for (int i = 0; i < extensions.size(); ++i) {
        std::string p = extensions[i].raw();
        while (!p.empty() && (p.front() == ' ' || p.front() == '\t')) p.erase(p.begin());
        while (!p.empty() && (p.back() == ' ' || p.back() == '\t')) p.pop_back();
        if (p.empty()) continue;
        if (p == "*" || p == "*.*") {
            patternParts.clear();
            patternParts.push_back("*");
            break;
        }
        if (p.rfind("*.", 0) == 0) p = p.substr(2);
        else if (p.front() == '.') p = p.substr(1);
        if (!p.empty()) patternParts.push_back(p);
    }
    std::string pattern;
    for (size_t i = 0; i < patternParts.size(); ++i) {
        if (i) pattern += ";";
        pattern += patternParts[i];
    }
    std::string filterName = pattern.empty() ? std::string() : ("Files (" + pattern + ")");
    SDL_DialogFileFilter filter{};
    filter.name = filterName.c_str();
    filter.pattern = pattern.c_str();
    SDL_Window* dialogWindow = nullptr;
    for (auto& kv : g_windows) {
        if (kv.second && kv.second->window) {
            dialogWindow = kv.second->window;
            if (SDL_GetWindowFlags(dialogWindow) & SDL_WINDOW_INPUT_FOCUS) break;
        }
    }
    if (folder) {
        SDL_ShowOpenFolderDialog(callback, &state, dialogWindow, nullptr, false);
    } else {
        SDL_ShowOpenFileDialog(callback, &state, dialogWindow,
                               pattern.empty() ? nullptr : &filter,
                               pattern.empty() ? 0 : 1, nullptr, false);
    }
#if defined(__APPLE__)
    auto dialogStart = std::chrono::steady_clock::now();
    bool autoCancelRequested = false;
    int autoCancelMs = 0;
    if (const char* p = std::getenv("VOX_FILEDIALOG_TEST_CANCEL_MS")) autoCancelMs = std::atoi(p);
    const char* autoPickPath = std::getenv("VOX_FILEDIALOG_TEST_PICK");
    bool autoPickRequested = false;
    bool autoPickOkRequested = false;
#endif
    for (;;) {
        {
            std::lock_guard<std::mutex> lock(state.mutex);
            if (state.done) return vox::String(state.path);
        }
#if defined(__APPLE__)
        if (autoCancelMs > 0 && !autoCancelRequested &&
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - dialogStart).count() >= autoCancelMs) {
            if (vox_macos_cancel_active_file_panel()) autoCancelRequested = true;
        }
        if (autoPickPath && *autoPickPath && !autoPickRequested &&
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - dialogStart).count() >= 500) {
            if (vox_macos_pick_active_file_panel(autoPickPath, folder, 1)) autoPickRequested = true;
        }
        if (autoPickRequested && !autoPickOkRequested &&
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - dialogStart).count() >= 1200) {
            if (vox_macos_pick_active_file_panel(autoPickPath, folder, 2)) autoPickOkRequested = true;
        }
#endif
        SDL_PumpEvents();       // required by the Linux XDG portal backend
        SDL_Delay(10);
    }
#endif
}

// =========================================================================
// =========================  ==========================
// =========================================================================

struct VoxSnapshotItem {
	std::string text;
	int cursor = 0;
};

struct VoxInputHistoryManager {
	std::vector<VoxSnapshotItem> undoStack;
	std::vector<VoxSnapshotItem> redoStack;
};

//   VoxInputHistoryManager 
//   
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
// =========================  UTF-8  =======================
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
// ==============================  ==============================
// =========================================================================

// ANY_KEY  Vox const int ANY_KEY = 3
// message(ANY_KEY)  VK
//  g_keysXxx[3]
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
// =============================  ==============================
// =========================================================================

#ifdef _WIN32
static inline std::wstring vox_utf8_to_wide(const std::string& s) {
	if (s.empty()) return L"";
	int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
	std::wstring w(n, L'\0');
	MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), w.data(), n);
	return w;
}
#endif

static inline bool vox_ends_with_ci(const std::string& s, const std::string& suffix) {
	if (s.size() < suffix.size()) return false;
	for (std::size_t i = 0; i < suffix.size(); ++i) {
		char a = (char)std::tolower((unsigned char)s[s.size() - suffix.size() + i]);
		char b = (char)std::tolower((unsigned char)suffix[i]);
		if (a != b) return false;
	}
	return true;
}

// .ico  Win32png/jpg/... stb + SDL
static inline void vox_apply_window_icon(SDL_Window* win, const std::string& iconPath) {
	if (!win || iconPath.empty()) return;
	std::string path = vox_resolve_path(iconPath);
	if (path.empty()) return;

	if (vox_ends_with_ci(path, ".ico")) {
		//  Win32 LoadImageW app DLL 
		// ICO  PNG  stb + SDL_SetWindowIcon
		std::ifstream in(path, std::ios::binary);
		if (!in) return;
		std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)),
		                                 std::istreambuf_iterator<char>());
		if (bytes.size() < 22) return;
		unsigned count = (unsigned)bytes[4] | ((unsigned)bytes[5] << 8);
		long bestOff = -1, bestSize = -1;
		for (unsigned i = 0; i < count; ++i) {
			std::size_t e = 6 + (std::size_t)i * 16;
			if (e + 16 > bytes.size()) break;
			long sz = (long)bytes[e + 8] | ((long)bytes[e + 9] << 8) |
			          ((long)bytes[e + 10] << 16) | ((long)bytes[e + 11] << 24);
			long off = (long)bytes[e + 12] | ((long)bytes[e + 13] << 8) |
			           ((long)bytes[e + 14] << 16) | ((long)bytes[e + 15] << 24);
			if (off > 0 && sz > 0 && (std::size_t)off + (std::size_t)sz <= bytes.size() && sz > bestSize) {
				bestSize = sz; bestOff = off;
			}
		}
		if (bestOff < 0) return;
		const unsigned char* p = bytes.data() + bestOff;
		if (p[0] == 0x89 && p[1] == 'P' && p[2] == 'N' && p[3] == 'G') {
			int iw = 0, ih = 0, ic = 0;
			unsigned char* data = stbi_load_from_memory(p, (int)bestSize, &iw, &ih, &ic, 4);
			if (!data) return;
			SDL_Surface* surface = SDL_CreateSurfaceFrom(iw, ih, SDL_PIXELFORMAT_RGBA32, data, iw * 4);
			if (surface) {
				SDL_SetWindowIcon(win, surface);
				SDL_DestroySurface(surface);
			}
			stbi_image_free(data);
			return;
		}

		// Classic ICO entries store an uncompressed DIB (BITMAPINFOHEADER),
		// not PNG.  Decode BITMAPINFOHEADER + palette + XOR/AND masks here.
		if (bestSize < 40) return;
		auto rd16 = [&](std::size_t o) -> unsigned int {
			return (unsigned int)p[o] | ((unsigned int)p[o + 1] << 8);
		};
		auto rd32 = [&](std::size_t o) -> unsigned int {
			return (unsigned int)p[o] | ((unsigned int)p[o + 1] << 8) |
			       ((unsigned int)p[o + 2] << 16) | ((unsigned int)p[o + 3] << 24);
		};
		unsigned int biSize = rd32(0);
		int iw = (int)rd32(4);
		int rawHeight = (int)rd32(8);
		unsigned int bpp = rd16(14);
		unsigned int compression = rd32(16);
		unsigned int clrUsed = rd32(32);
		if (biSize < 40 || biSize > bestSize || iw <= 0 || rawHeight <= 0) return;
		if (compression != 0) return;
		int ih = rawHeight / 2;
		if (ih <= 0) return;
		if (!(bpp == 32 || bpp == 24 || bpp == 8 || bpp == 4 || bpp == 1)) return;
		unsigned int paletteCount = (bpp <= 8) ? (clrUsed ? clrUsed : (1u << bpp)) : 0;
		std::size_t pixelOff = (std::size_t)biSize + (std::size_t)paletteCount * 4;
		std::size_t rowStride = (((std::size_t)iw * bpp + 31) / 32) * 4;
		std::size_t maskStride = (((std::size_t)iw + 31) / 32) * 4;
		std::size_t xorSize = rowStride * (std::size_t)ih;
		if (pixelOff > bestSize || xorSize > bestSize - pixelOff) return;

		std::vector<unsigned char> rgba((std::size_t)iw * (std::size_t)ih * 4, 0);
		bool anyAlpha = false;
		for (int dy = 0; dy < ih; ++dy) {
			const unsigned char* row = p + pixelOff + rowStride * (std::size_t)(ih - 1 - dy);
			unsigned char* dst = rgba.data() + (std::size_t)dy * (std::size_t)iw * 4;
			for (int dx = 0; dx < iw; ++dx) {
				unsigned char cr = 0, cg = 0, cb = 0, ca = 255;
				if (bpp == 32) {
					const unsigned char* q = row + dx * 4;
					cb = q[0]; cg = q[1]; cr = q[2]; ca = q[3];
					if (ca != 0) anyAlpha = true;
				} else if (bpp == 24) {
					const unsigned char* q = row + dx * 3;
					cb = q[0]; cg = q[1]; cr = q[2];
				} else {
					unsigned int idx = 0;
					if (bpp == 8) idx = row[dx];
					else if (bpp == 4) idx = (row[dx / 2] >> ((dx % 2) ? 0 : 4)) & 0x0F;
					else idx = (row[dx / 8] >> (7 - (dx % 8))) & 0x01;
					if ((std::size_t)idx < paletteCount) {
						const unsigned char* q = p + biSize + (std::size_t)idx * 4;
						cb = q[0]; cg = q[1]; cr = q[2];
					}
				}
				dst[dx * 4 + 0] = cr;
				dst[dx * 4 + 1] = cg;
				dst[dx * 4 + 2] = cb;
				dst[dx * 4 + 3] = ca;
			}
		}
		if (bpp == 32 && !anyAlpha) {
			for (std::size_t i = 3; i < rgba.size(); i += 4) rgba[i] = 255;
		}
		std::size_t maskOff = pixelOff + xorSize;
		if (maskStride * (std::size_t)ih <= bestSize - maskOff) {
			for (int dy = 0; dy < ih; ++dy) {
				const unsigned char* row = p + maskOff + maskStride * (std::size_t)(ih - 1 - dy);
				unsigned char* dst = rgba.data() + (std::size_t)dy * (std::size_t)iw * 4;
				for (int dx = 0; dx < iw; ++dx) {
					if (row[dx / 8] & (0x80u >> (dx % 8))) dst[dx * 4 + 3] = 0;
				}
			}
		}
		SDL_Surface* surface = SDL_CreateSurfaceFrom(iw, ih, SDL_PIXELFORMAT_RGBA32, rgba.data(), iw * 4);
		if (surface) {
			SDL_SetWindowIcon(win, surface);
			SDL_DestroySurface(surface);
		}
		return;
	}

	int w = 0, h = 0, channels = 0;
	unsigned char* data = stbi_load(path.c_str(), &w, &h, &channels, 4);
	if (!data) return;
	SDL_Surface* surface = SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_RGBA32, data, w * 4);
	if (surface) {
		SDL_SetWindowIcon(win, surface);
		SDL_DestroySurface(surface);
	}
	stbi_image_free(data);
}

inline int64_t vox_window_create(int width, int height, vox::String title, vox::String iconPath, bool resizable = true) {
	vox_window_system_init();

	//  Flags DPI
	SDL_WindowFlags windowFlags = (SDL_WindowFlags)(SDL_WINDOW_HIGH_PIXEL_DENSITY);
	
	//   resizable  true Flag
	if (resizable) {
		windowFlags = (SDL_WindowFlags)(windowFlags | SDL_WINDOW_RESIZABLE);
	}

	SDL_Window* win = SDL_CreateWindow(title.raw().c_str(), width, height, windowFlags);
	if (!win) {
		std::fprintf(stderr, "[Window] SDL_CreateWindow failed (%dx%d): %s\n", width, height, SDL_GetError());
		//  Windows /
		SDL_PumpEvents();
		win = SDL_CreateWindow(title.raw().c_str(), width, height, windowFlags);
		if (!win) {
			std::fprintf(stderr, "[Window] SDL_CreateWindow retry failed (%dx%d): %s\n", width, height, SDL_GetError());
			return 0;
		}
	}

	//   Renderer ( GLES/Metal/Vulkan)
	SDL_Renderer* rend = SDL_CreateRenderer(win, "software");
	if (!rend) {
		std::fprintf(stderr, "[Window] SDL_CreateRenderer failed: %s\n", SDL_GetError());
		SDL_DestroyWindow(win);
		return 0;
	}

	//  VSync
    SDL_SetRenderVSync(rend, 1); 

	SDL_StartTextInput(win);

	VoxWinInstance* inst = new VoxWinInstance();
	inst->window = win;
	inst->renderer = rend;
	inst->glContext = nullptr; //  GL Context
	inst->resizeBuffer(width, height);
	inst->initTexture();

	int64_t id = g_winIdCounter++;
	//  id 
	{
		SDL_DisplayID disp = SDL_GetPrimaryDisplay();
		SDL_Rect usable{0, 0, 0, 0};
		if (!SDL_GetDisplayUsableBounds(disp, &usable) || usable.w <= 0 || usable.h <= 0) {
			usable = SDL_Rect{0, 0, 1280, 720};
		}
		for (auto& kv : g_windows) {
			if (kv.second && kv.second->window &&
			    (SDL_GetWindowFlags(kv.second->window) & SDL_WINDOW_FULLSCREEN)) {
				SDL_SetWindowFullscreen(kv.second->window, false);
			}
		}
		const int margin = 60;
		int x = usable.x + margin;
		int y = usable.y + margin;
		struct Occ { int x, y, w, h; };
		std::vector<Occ> occ;
		for (auto& kv : g_windows) {
			if (!kv.second || !kv.second->window) continue;
			SDL_WindowFlags f = SDL_GetWindowFlags(kv.second->window);
			if (f & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_FULLSCREEN)) continue;
			int wx = 0, wy = 0, ww = 0, wh = 0;
			SDL_GetWindowPosition(kv.second->window, &wx, &wy);
			SDL_GetWindowSize(kv.second->window, &ww, &wh);
			occ.push_back({wx, wy, ww, wh + 32});
		}
		bool found = false;
		for (int yy = usable.y + margin; yy + height <= usable.y + usable.h && !found; yy += 16) {
			for (int xx = usable.x + margin; xx + width <= usable.x + usable.w; xx += 16) {
				bool hit = false;
				for (const auto& r : occ) {
					if (!(xx + width <= r.x || xx >= r.x + r.w ||
					      yy + height + 32 <= r.y || yy >= r.y + r.h)) { hit = true; break; }
				}
				if (!hit) { x = xx; y = yy; found = true; break; }
			}
		}
		if (!found) {
			int k = (int)(id % 6) * 40;
			x = usable.x + margin + k;
			y = usable.y + margin + k;
		}
		if (x + width > usable.x + usable.w) x = usable.x + usable.w - width;
		if (y + height > usable.y + usable.h) y = usable.y + usable.h - height;
		if (x < usable.x) x = usable.x;
		if (y < usable.y) y = usable.y;
		SDL_SetWindowPosition(win, x, y);
		SDL_ShowWindow(win);
		SDL_RaiseWindow(win);
	}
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
	if (!iconPath.raw().empty()) {
		vox_apply_window_icon(win, iconPath.raw());
	}

	return id;
}

// =============================  ==============================

inline void vox_window_set_icon(int64_t handle, vox::String path) {
	auto it = g_windows.find(handle);
	if (it != g_windows.end() && it->second && it->second->window) {
		vox_apply_window_icon(it->second->window, path.raw());
	}
}

inline void vox_window_hide(int64_t handle) {
    auto it = g_windows.find(handle);
    if (it != g_windows.end() && it->second && it->second->window) {
        SDL_HideWindow(it->second->window);
        for (int i = 0; i < 512; i++) {
            g_keysPressed[i] = false;
            g_keysDownOnce[i] = false;
            g_keysUpOnce[i] = false;
        }
        g_currentFrameCursor = 0;
        //  hover 
        vox_apply_frame_cursor(it->second);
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
        SDL_RaiseWindow(it->second->window); // 
        // 
        float gx = 0.0f, gy = 0.0f;
        SDL_GetGlobalMouseState(&gx, &gy);
        int wx = 0, wy = 0;
        SDL_GetWindowPosition(it->second->window, &wx, &wy);
        it->second->mouseX = (int)gx - wx;
        it->second->mouseY = (int)gy - wy;

        //   Windows 
#if defined(_WIN32)
        //  Win32 
        HWND hwnd = (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(it->second->window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
        if (hwnd) {
            SetForegroundWindow(hwnd); // 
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

inline void vox_window_set_min_size(int64_t handle, int w, int h) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second || !it->second->window) return;
    if (w < 0) w = 0;
    if (h < 0) h = 0;
    it->second->minW = w;
    it->second->minH = h;
    SDL_SetWindowMinimumSize(it->second->window, w, h);
}

inline void vox_window_set_max_size(int64_t handle, int w, int h) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second || !it->second->window) return;
    if (w < 0) w = 0;
    if (h < 0) h = 0;
    it->second->maxW = w;
    it->second->maxH = h;
    SDL_SetWindowMaximumSize(it->second->window, w, h);
}

inline int vox_window_get_min_width(int64_t handle) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second || !it->second->window) return 0;
    int w = 0, h = 0;
    SDL_GetWindowMinimumSize(it->second->window, &w, &h);
    return w;
}

inline int vox_window_get_min_height(int64_t handle) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second || !it->second->window) return 0;
    int w = 0, h = 0;
    SDL_GetWindowMinimumSize(it->second->window, &w, &h);
    return h;
}

inline int vox_window_get_max_width(int64_t handle) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second || !it->second->window) return 0;
    int w = 0, h = 0;
    SDL_GetWindowMaximumSize(it->second->window, &w, &h);
    return w;
}

inline int vox_window_get_max_height(int64_t handle) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second || !it->second->window) return 0;
    int w = 0, h = 0;
    SDL_GetWindowMaximumSize(it->second->window, &w, &h);
    return h;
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

// The SDL3 macOS backend exposes its NSWindow through a window property. Use
// the Objective-C runtime only through dlsym so ordinary C++ translation units
// do not need Objective-C++ compilation or additional link flags.
#if defined(__APPLE__)
static void* vox_macos_objc_window(SDL_Window* window) {
    if (!window) return nullptr;
    SDL_PropertiesID props = SDL_GetWindowProperties(window);
    if (!props) return nullptr;
    return SDL_GetPointerProperty(props, SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
}

template <typename R, typename... Args>
static R vox_macos_objc_send(void* obj, const char* selectorName, Args... args) {
    using SelFn = void* (*)(const char*);
    using MsgFn = R (*)(void*, void*, Args...);
    static SelFn selFn = (SelFn)dlsym(RTLD_DEFAULT, "sel_registerName");
    static MsgFn msgFn = (MsgFn)dlsym(RTLD_DEFAULT, "objc_msgSend");
    if constexpr (std::is_void_v<R>) {
        if (!obj || !selFn || !msgFn) return;
        msgFn(obj, selFn(selectorName), args...);
    } else {
        if (!obj || !selFn || !msgFn) return R{};
        return msgFn(obj, selFn(selectorName), args...);
    }
}

static void* vox_macos_objc_class(const char* className) {
    using ClassFn = void* (*)(const char*);
    static ClassFn fn = (ClassFn)dlsym(RTLD_DEFAULT, "objc_getClass");
    return fn ? fn(className) : nullptr;
}

static bool vox_macos_window_frame_size(SDL_Window* window, int* w, int* h) {
    void* nsw = vox_macos_objc_window(window);
    if (!nsw) return false;
    struct VoxMacNSRect { double x; double y; double width; double height; };
    VoxMacNSRect frame{};
#if defined(__aarch64__)
    frame = vox_macos_objc_send<VoxMacNSRect>(nsw, "frame");
#else
    using SelFn = void* (*)(const char*);
    static SelFn selFn = (SelFn)dlsym(RTLD_DEFAULT, "sel_registerName");
    // On x86_64 a 32-byte NSRect is returned through the hidden struct-return
    // pointer by objc_msgSend_stret; calling plain objc_msgSend would crash.
    using StretFn = void (*)(VoxMacNSRect*, void*, void*);
    static StretFn stretFn = (StretFn)dlsym(RTLD_DEFAULT, "objc_msgSend_stret");
    if (!selFn || !stretFn) return false;
    stretFn(&frame, nsw, selFn("frame"));
#endif
    if (frame.width <= 0.0 || frame.height <= 0.0) return false;
    *w = (int)std::lround(frame.width);
    *h = (int)std::lround(frame.height);
    return true;
}

inline int64_t vox_window_macos_frame_w(int64_t handle) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second) return 0;
    int w = 0, h = 0;
    return vox_macos_window_frame_size(it->second->window, &w, &h) ? w : 0;
}

inline int64_t vox_window_macos_frame_h(int64_t handle) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second) return 0;
    int w = 0, h = 0;
    return vox_macos_window_frame_size(it->second->window, &w, &h) ? h : 0;
}

static bool vox_macos_window_ignores_mouse(SDL_Window* window) {
    void* nsw = vox_macos_objc_window(window);
    if (!nsw) return false;
    return vox_macos_objc_send<unsigned char>(nsw, "ignoresMouseEvents") != 0;
}

inline int64_t vox_window_macos_collection_behavior(int64_t handle) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second) return 0;
    void* nsw = vox_macos_objc_window(it->second->window);
    return nsw ? (int64_t)vox_macos_objc_send<unsigned long>(nsw, "collectionBehavior") : 0;
}

inline int vox_window_macos_ignores_mouse(int64_t handle) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second) return 0;
    return vox_macos_window_ignores_mouse(it->second->window) ? 1 : 0;
}

inline int vox_macos_activation_policy() {
    void* nsapp = vox_macos_objc_send<void*>(vox_macos_objc_class("NSApplication"), "sharedApplication");
    return nsapp ? (int)vox_macos_objc_send<long>(nsapp, "activationPolicy") : -1;
}

static bool vox_macos_cancel_active_file_panel() {
    void* nsapp = vox_macos_objc_send<void*>(vox_macos_objc_class("NSApplication"), "sharedApplication");
    void* windows = vox_macos_objc_send<void*>(nsapp, "windows");
    void* panelClass = vox_macos_objc_class("NSOpenPanel");
    void* savePanelClass = vox_macos_objc_class("NSSavePanel");
    if (!windows) return false;
    unsigned long count = vox_macos_objc_send<unsigned long>(windows, "count");
    for (unsigned long i = 0; i < count; ++i) {
        void* win = vox_macos_objc_send<void*>(windows, "objectAtIndex:", i);
        if (!win) continue;
        bool isPanelClass = false;
        if (panelClass) isPanelClass = vox_macos_objc_send<unsigned char>(win, "isKindOfClass:", panelClass) != 0;
        if (!isPanelClass && savePanelClass) isPanelClass = vox_macos_objc_send<unsigned char>(win, "isKindOfClass:", savePanelClass) != 0;
        if (isPanelClass) {
            vox_macos_objc_send<void>(win, "cancel:", (void*)nullptr);
            return true;
        }
    }
    return false;
}

static bool vox_macos_pick_active_file_panel(const std::string& target, bool folder, int stage) {
    void* nsapp = vox_macos_objc_send<void*>(vox_macos_objc_class("NSApplication"), "sharedApplication");
    void* windows = vox_macos_objc_send<void*>(nsapp, "windows");
    void* panelClass = vox_macos_objc_class("NSOpenPanel");
    if (!windows || !panelClass) return false;
    fs::path targetPath(target);
    fs::path dirPath = folder ? targetPath : targetPath.parent_path();
    std::string dirUtf8 = dirPath.string();
    std::string nameUtf8 = targetPath.filename().string();
    unsigned long count = vox_macos_objc_send<unsigned long>(windows, "count");
    for (unsigned long i = 0; i < count; ++i) {
        void* win = vox_macos_objc_send<void*>(windows, "objectAtIndex:", i);
        if (!win) continue;
        if (!vox_macos_objc_send<unsigned char>(win, "isKindOfClass:", panelClass)) continue;
        if (stage == 2) {
            vox_macos_objc_send<void>(win, "ok:", (void*)nullptr);
            return true;
        }
        void* nsstrDir = vox_macos_objc_send<void*>(vox_macos_objc_class("NSString"), "stringWithUTF8String:", dirUtf8.c_str());
        void* nsurlDir = vox_macos_objc_send<void*>(vox_macos_objc_class("NSURL"), "fileURLWithPath:", nsstrDir);
        if (!nsurlDir) return false;
        vox_macos_objc_send<void>(win, "setDirectoryURL:", nsurlDir);
        if (!folder) {
            void* nsstrName = vox_macos_objc_send<void*>(vox_macos_objc_class("NSString"), "stringWithUTF8String:", nameUtf8.c_str());
            vox_macos_objc_send<void>(win, "setNameFieldStringValue:", nsstrName);
        }
        return true;
    }
    return false;
}
#endif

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

#if defined(__linux__)
#include <dlfcn.h>
namespace vox_x11_ext {
    // Minimal Xlib ABI declarations. We load libX11/libXext with dlsym so the
    // compiler does not need X11 development headers or extra link libraries.
    struct ClientMessage {
        int type;
        unsigned long serial;
        int send_event;
        void* display;
        unsigned long window;
        unsigned long message_type;
        int format;
        union { char b[20]; short s[10]; long l[5]; } data;
    };
    union Event {
        int type;
        ClientMessage xclient;
        long pad[24];
    };
    typedef unsigned long (*InternAtomFn)(void*, const char*, int);
    typedef int (*SendEventFn)(void*, unsigned long, int, long, Event*);
    typedef int (*FlushFn)(void*);
    typedef unsigned long (*DefaultRootWindowFn)(void*);
    typedef int (*ShapeQueryFn)(void*, int*, int*);
    typedef void (*ShapeRectanglesFn)(void*, unsigned long, int, int, int, void*, int, int, int);
    typedef void (*ShapeMaskFn)(void*, unsigned long, int, int, int, unsigned long, int);
    typedef int (*QueryTreeFn)(void*, unsigned long, unsigned long*, unsigned long*, unsigned long**, unsigned int*);
    typedef int (*FreeFn)(void*);
    typedef int (*TranslateCoordinatesFn)(void*, unsigned long, unsigned long, int, int, int*, int*, unsigned long*);
    typedef int (*GetGeometryFn)(void*, unsigned long, unsigned long*, int*, int*, unsigned*, unsigned*, unsigned*, unsigned*);

    struct X11Libs {
        void* libX11 = nullptr;
        void* libXext = nullptr;
        InternAtomFn internAtom = nullptr;
        SendEventFn sendEvent = nullptr;
        FlushFn flush = nullptr;
        DefaultRootWindowFn rootWindow = nullptr;
        ShapeQueryFn shapeQuery = nullptr;
        ShapeRectanglesFn shapeRectangles = nullptr;
        ShapeMaskFn shapeMask = nullptr;
        QueryTreeFn queryTree = nullptr;
        FreeFn freeFn = nullptr;
        TranslateCoordinatesFn translateCoordinates = nullptr;
        GetGeometryFn getGeometry = nullptr;
        bool loaded = false;
        X11Libs() {
            libX11 = dlopen("libX11.so.6", RTLD_LAZY | RTLD_LOCAL);
            libXext = dlopen("libXext.so.6", RTLD_LAZY | RTLD_LOCAL);
            if (libX11) {
                internAtom = reinterpret_cast<InternAtomFn>(dlsym(libX11, "XInternAtom"));
                sendEvent = reinterpret_cast<SendEventFn>(dlsym(libX11, "XSendEvent"));
                flush = reinterpret_cast<FlushFn>(dlsym(libX11, "XFlush"));
                rootWindow = reinterpret_cast<DefaultRootWindowFn>(dlsym(libX11, "XDefaultRootWindow"));
                queryTree = reinterpret_cast<QueryTreeFn>(dlsym(libX11, "XQueryTree"));
                freeFn = reinterpret_cast<FreeFn>(dlsym(libX11, "XFree"));
                translateCoordinates = reinterpret_cast<TranslateCoordinatesFn>(dlsym(libX11, "XTranslateCoordinates"));
                getGeometry = reinterpret_cast<GetGeometryFn>(dlsym(libX11, "XGetGeometry"));
            }
            if (libXext) {
                shapeQuery = reinterpret_cast<ShapeQueryFn>(dlsym(libXext, "XShapeQueryExtension"));
                shapeRectangles = reinterpret_cast<ShapeRectanglesFn>(dlsym(libXext, "XShapeCombineRectangles"));
                shapeMask = reinterpret_cast<ShapeMaskFn>(dlsym(libXext, "XShapeCombineMask"));
                int ev = 0, err = 0;
                if (!shapeQuery || !shapeRectangles || !shapeMask || !libX11 || !shapeQuery) {
                    shapeQuery = nullptr; shapeRectangles = nullptr; shapeMask = nullptr;
                }
            }
            loaded = libX11 && internAtom && sendEvent && flush && rootWindow;
        }
    };
    inline X11Libs& libs() { static X11Libs l; return l; }
    inline bool get_target(SDL_Window* win, void*& display, unsigned long& xwindow) {
        display = nullptr; xwindow = 0;
        if (!win) return false;
        SDL_PropertiesID props = SDL_GetWindowProperties(win);
        display = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr);
        xwindow = (unsigned long)SDL_GetNumberProperty(props, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
        return display && xwindow;
    }
    inline bool get_window_root_position(SDL_Window* win, int& x, int& y) {
        X11Libs& l = libs();
        if (!l.translateCoordinates || !l.rootWindow) return false;
        void* dpy = nullptr; unsigned long xwin = 0;
        if (!get_target(win, dpy, xwin)) return false;
        int rx = x, ry = y;
        unsigned long child = 0;
        if (!l.translateCoordinates(dpy, xwin, l.rootWindow(dpy), 0, 0, &rx, &ry, &child)) return false;
        x = rx;
        y = ry;
        return true;
    }
    inline bool get_window_geometry(SDL_Window* win, int& x, int& y, int& w, int& h) {
        X11Libs& l = libs();
        if (!l.getGeometry) return false;
        void* dpy = nullptr; unsigned long xwin = 0;
        if (!get_target(win, dpy, xwin)) return false;
        unsigned long root = 0;
        int gx = 0, gy = 0;
        unsigned int gw = 0, gh = 0, border = 0, depth = 0;
        if (!l.getGeometry(dpy, xwin, &root, &gx, &gy, &gw, &gh, &border, &depth)) return false;
        if (!get_window_root_position(win, x, y)) return false;
        w = (int)gw;
        h = (int)gh;
        return true;
    }
    inline void set_net_wm_state(SDL_Window* win, bool on) {
        X11Libs& l = libs();
        if (!l.loaded) return;
        void* dpy = nullptr; unsigned long xwin = 0;
        if (!get_target(win, dpy, xwin)) return;
        unsigned long wmState = l.internAtom(dpy, "_NET_WM_STATE", 0);
        unsigned long skipTask = l.internAtom(dpy, "_NET_WM_STATE_SKIP_TASKBAR", 0);
        unsigned long skipPager = l.internAtom(dpy, "_NET_WM_STATE_SKIP_PAGER", 0);
        if (!wmState || !skipTask) return;
        Event ev{};
        ev.xclient.type = 33; // ClientMessage
        ev.xclient.window = xwin;
        ev.xclient.message_type = wmState;
        ev.xclient.format = 32;
        ev.xclient.data.l[0] = on ? 1 : 0; // _NET_WM_STATE_ADD / REMOVE
        ev.xclient.data.l[1] = skipTask;
        ev.xclient.data.l[2] = skipPager;
        ev.xclient.data.l[3] = 1;          // source indication: application
        l.sendEvent(dpy, l.rootWindow(dpy), 0, 0x180000L, &ev);
        l.flush(dpy);
    }
    inline bool shape_available(SDL_Window* win) {
        X11Libs& l = libs();
        if (!l.shapeQuery || !l.shapeRectangles || !l.shapeMask) return false;
        void* dpy = nullptr; unsigned long xwin = 0;
        if (!get_target(win, dpy, xwin)) return false;
        int ev = 0, err = 0;
        return l.shapeQuery(dpy, &ev, &err) != 0;
    }
    inline void set_click_through(SDL_Window* win, bool through) {
        X11Libs& l = libs();
        if (!shape_available(win)) return;
        void* dpy = nullptr; unsigned long xwin = 0;
        get_target(win, dpy, xwin);
        // On reparenting window managers the SDL client window sits inside a
        // WM frame. Apply the input shape to that frame too so the title bar
        // does not keep swallowing clicks meant for windows underneath.
        unsigned long ancestors[16] = {};
        int nancestors = 0;
        unsigned long child = xwin;
        for (int depth = 0; depth < 16 && l.queryTree && l.freeFn; ++depth) {
            unsigned long root = 0, parent = 0;
            unsigned long* children = nullptr;
            unsigned int nchildren = 0;
            if (!l.queryTree(dpy, child, &root, &parent, &children, &nchildren)) break;
            if (children) l.freeFn(children);
            if (!parent || parent == root) break;
            ancestors[nancestors++] = parent;
            child = parent;
        }
        if (through) {
            // An empty input shape lets pointer events pass to whatever is below.
            l.shapeRectangles(dpy, xwin, 2 /*ShapeInput*/, 0, 0, nullptr, 0,
                              0 /*ShapeSet*/, 0 /*Unsorted*/);
            for (int i = 0; i < nancestors; ++i)
                l.shapeRectangles(dpy, ancestors[i], 2, 0, 0, nullptr, 0, 0, 0);
        } else {
            // Pixmap None removes the custom shape and restores the default
            // full-window input region.
            l.shapeMask(dpy, xwin, 2 /*ShapeInput*/, 0, 0, 0 /*None*/, 0 /*ShapeSet*/);
            for (int i = 0; i < nancestors; ++i)
                l.shapeMask(dpy, ancestors[i], 2, 0, 0, 0, 0);
        }
        l.flush(dpy);
    }
}
#endif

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
    //  tool window /
    ShowWindow(hwnd, SW_HIDE);
    ShowWindow(hwnd, SW_SHOW);
#elif defined(__linux__)
    vox_x11_ext::set_net_wm_state(it->second->window, skip);
#elif defined(__APPLE__)
    void* nsw = vox_macos_objc_window(it->second->window);
    if (nsw) {
        unsigned long behavior = vox_macos_objc_send<unsigned long>(nsw, "collectionBehavior");
        const unsigned long skipBits = (1UL << 3) | (1UL << 6); // Transient | IgnoresCycle
        behavior = skip ? (behavior | skipBits) : (behavior & ~skipBits);
        vox_macos_objc_send<void>(nsw, "setCollectionBehavior:", behavior);
    }
    void* nsapp = vox_macos_objc_send<void*>(vox_macos_objc_class("NSApplication"), "sharedApplication");
    if (nsapp) {
        // Accessory removes the Dock icon/menu while the window itself remains
        // visible; Regular restores the normal application policy.
        vox_macos_objc_send<void>(nsapp, "setActivationPolicy:", skip ? 1L : 0L);
    }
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
#elif defined(__linux__)
    vox_x11_ext::set_click_through(it->second->window, through);
#elif defined(__APPLE__)
    void* nsw = vox_macos_objc_window(it->second->window);
    if (nsw) {
        vox_macos_objc_send<void>(nsw, "setIgnoresMouseEvents:", (unsigned char)(through ? 1 : 0));
    }
#else
    (void)through;
#endif
}

// 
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
    //   Alpha  255 Vox  RGB 
    uint32_t color = (255u << 24) | 
                     ((uint32_t)(uint8_t)b << 16) |
                     ((uint32_t)(uint8_t)g << 8)  |
                     ((uint32_t)(uint8_t)r);

    std::fill(inst->bufferPixels.begin(), inst->bufferPixels.end(), color);
}

// Raw pixel access for the CPU frame buffer. Pixel layout is 0xAABBGGRR
// (red in the low byte), matching the internal RGBA32 buffer.
inline uint32_t vox_window_get_pixel(int64_t handle, int x, int y) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second) return 0;
    const VoxWinInstance* inst = it->second;
    if (x < 0 || y < 0 || x >= inst->width || y >= inst->height) return 0;
    return inst->bufferPixels[(size_t)y * (size_t)inst->width + (size_t)x];
}

inline void vox_window_set_pixel(int64_t handle, int x, int y, int r, int g, int b, int a) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second) return;
    VoxWinInstance* inst = it->second;
    if (x < 0 || y < 0 || x >= inst->width || y >= inst->height) return;
    inst->bufferPixels[(size_t)y * (size_t)inst->width + (size_t)x] =
        ((uint32_t)(uint8_t)a << 24) | ((uint32_t)(uint8_t)b << 16) |
        ((uint32_t)(uint8_t)g << 8) | (uint32_t)(uint8_t)r;
}

inline vox::List<uint32_t> vox_window_get_pixels(int64_t handle) {
    vox::List<uint32_t> out;
    auto it = g_windows.find(handle);
    if (it != g_windows.end() && it->second) out._data = it->second->bufferPixels;
    return out;
}

inline bool vox_window_set_pixels(int64_t handle, vox::List<uint32_t> pixels) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second) return false;
    VoxWinInstance* inst = it->second;
    if (pixels._data.size() != (size_t)inst->width * (size_t)inst->height) return false;
    inst->bufferPixels = pixels._data;
    return true;
}

// Native OS window handle: HWND on Windows, NSWindow* on macOS, 0 on other platforms.
inline int64_t vox_window_get_native_handle(int64_t handle) {
    auto it = g_windows.find(handle);
    if (it == g_windows.end() || !it->second || !it->second->window) return 0;
#if defined(_WIN32)
    return (int64_t)(intptr_t)SDL_GetPointerProperty(
        SDL_GetWindowProperties(it->second->window),
        SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
#elif defined(__APPLE__)
    return (int64_t)(intptr_t)SDL_GetPointerProperty(
        SDL_GetWindowProperties(it->second->window),
        SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, NULL);
#else
    return 0;
#endif
}

inline void vox_window_update(int64_t handle) {
	auto it = g_windows.find(handle);
	if (it == g_windows.end() || !it->second || !it->second->window) return;

	VoxWinInstance* inst = it->second;
	vox_apply_frame_cursor(inst);

	// 
	int fbW = inst->width, fbH = inst->height;
	SDL_GetWindowSizeInPixels(inst->window, &fbW, &fbH);

	if (fbW != inst->width || fbH != inst->height) {
		inst->resizeBuffer(fbW, fbH);
	}

	//   CPU  GPU 
	if (inst->pixelTexture) {
		SDL_UpdateTexture(inst->pixelTexture, NULL, inst->bufferPixels.data(), inst->width * sizeof(uint32_t));
	}

	SDL_SetRenderDrawColor(inst->renderer, 0, 0, 0, 255);
	SDL_RenderClear(inst->renderer);
	
	if (inst->pixelTexture) {
		SDL_RenderTexture(inst->renderer, inst->pixelTexture, NULL, NULL);
	}
	
	SDL_RenderPresent(inst->renderer);

	//    
	//    update() /
	//    vox_pump_os_messages()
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
// ============================  =============================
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

// 
static inline void vox_put_pixel_aa(VoxWinInstance* inst, int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a, float cover) {
    if (!inst || cover <= 0.0f) return;
    if (cover > 1.0f) cover = 1.0f;
    
    //  Alpha 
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

            // xy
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

	//  1 
	for (int dy = -radius - 1; dy <= radius + 1; ++dy) {
		for (int dx = -radius - 1; dx <= radius + 1; ++dx) {
			float distSq = (float)(dx * dx + dy * dy);
			
			if (fill) {
				// 
				float cover = 1.0f;
				if (distSq > rSq) {
					//  1 
					float dist = std::sqrt(distSq);
					if (dist > radius + 1.0f) continue;
					cover = radius + 1.0f - dist;
				}
				vox_put_pixel_aa(win, x + dx, y + dy, (uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)a, cover);
			} else {
				// 
				if (distSq <= rSq + radius && distSq >= innerRSq - radius) {
					float dist = std::sqrt(distSq);
					float cover = 0.0f;
					
					// 
					float outerCover = radius + 1.0f - dist;
					// 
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

// Ellipse centered at (x, y) with radii rx and ry.
inline void vox_draw_ellipse(int64_t handle, int x, int y, int rx, int ry, int r, int g, int b, int a, bool fill, int thickness) {
	auto it = g_windows.find(handle);
	if (it == g_windows.end() || !it->second || rx <= 0 || ry <= 0) return;
	VoxWinInstance* win = it->second;

	auto coverage = [](int dx, int dy, int erx, int ery) -> float {
		if (erx <= 0 || ery <= 0) return 0.0f;
		float nx = (float)dx / (float)erx;
		float ny = (float)dy / (float)ery;
		float nd = std::sqrt(nx * nx + ny * ny);
		if (nd <= 1.0f) return 1.0f;
		if (nd <= 0.0f) return 1.0f;
		float gx = (float)dx / ((float)erx * (float)erx);
		float gy = (float)dy / ((float)ery * (float)ery);
		float grad = std::sqrt(gx * gx + gy * gy) / nd;
		if (grad <= 0.0f) return nd <= 1.0f ? 1.0f : 0.0f;
		float dist = (nd - 1.0f) / grad;
		if (dist >= 1.0f) return 0.0f;
		return 1.0f - dist;
	};

	if (thickness < 1) thickness = 1;
	int irx = rx - thickness;
	int iry = ry - thickness;

	for (int dy = -ry - 1; dy <= ry + 1; ++dy) {
		for (int dx = -rx - 1; dx <= rx + 1; ++dx) {
			float outer = coverage(dx, dy, rx, ry);
			if (outer <= 0.0f) continue;
			float cover = outer;
			if (!fill) {
				float inner = (irx > 0 && iry > 0) ? coverage(dx, dy, irx, iry) : 0.0f;
				cover = outer - inner;
				if (cover <= 0.0f) continue;
			}
			if (cover > 1.0f) cover = 1.0f;
			vox_put_pixel_aa(win, x + dx, y + dy, (uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)a, cover);
		}
	}
}

inline void vox_draw_line(int64_t handle, int x1, int y1, int x2, int y2, int r, int g, int b, int a, int thickness) {
	auto it = g_windows.find(handle);
	if (it == g_windows.end() || !it->second) return;
	VoxWinInstance* win = it->second;

    // 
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

    // 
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

    // 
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

    // 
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
        // 1. 
        int minX = std::min({x1, x2, x3});
        int maxX = std::max({x1, x2, x3});
        int minY = std::min({y1, y2, y3});
        int maxY = std::max({y1, y2, y3});

        //  ()
        auto edge = [](int ax, int ay, int bx, int by, int px, int py) {
            return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
        };

        int area = edge(x1, y1, x2, y2, x3, y3);
        // 
        if (area != 0) {
            bool isCCW = area > 0;

            for (int y = minY; y <= maxY; ++y) {
                for (int x = minX; x <= maxX; ++x) {
                    int w0 = edge(x1, y1, x2, y2, x, y);
                    int w1 = edge(x2, y2, x3, y3, x, y);
                    int w2 = edge(x3, y3, x1, y1, x, y);

                    // 
                    bool inside = isCCW ? (w0 >= 0 && w1 >= 0 && w2 >= 0) 
                                        : (w0 <= 0 && w1 <= 0 && w2 <= 0);
                    
                    if (inside) {
                        vox_put_pixel_blend(win, x, y, (uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)a);
                    }
                }
            }
        }
    } else {
        // 2. 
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

//  HSV 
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
            
            //   m V=1m = 1 - c
            float m = 1.0f - c;
            uint8_t R = (uint8_t)((r + m) * 255), G = (uint8_t)((g + m) * 255), B = (uint8_t)((b + m) * 255);
            
            img->pixels[y * w + x] = 0xFF000000 | (B << 16) | (G << 8) | R;
        }
    }
    int64_t id = g_imgIdCounter++;
    g_images[id] = img;
    return id;
}

//  RGB 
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

// 
inline void vox_image_destroy_handle(int64_t handle) {
    auto it = g_images.find(handle);
    if (it != g_images.end()) {
        if (it->second) delete it->second;
        g_images.erase(it);
    }
}

// =========================================================================
// =============================  (Image) ==============================
// =========================================================================

inline int64_t vox_image_load(vox::String path) {
	std::string p = path.raw();
	if (p.size() >= 2 && ((p.front() == '"' && p.back() == '"') || (p.front() == '\'' && p.back() == '\''))) {
		p = p.substr(1, p.size() - 2);
	}

	int w = 0, h = 0, channels = 0;
	unsigned char* data = nullptr;
	std::vector<char> memData;
	std::string resolved = vox_resolve_path(p);

	// 1. 
	if (vox_get_bundled_resource(p, memData)) {
		data = stbi_load_from_memory((unsigned char*)memData.data(), (int)memData.size(), &w, &h, &channels, 4);
	} else {
		// 2. 
		data = stbi_load(resolved.c_str(), &w, &h, &channels, 4);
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
	vox_image_build_mips(img);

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

// Raw pixel access for CPU images. Each uint32 is 0xAABBGGRR.
inline uint32_t vox_image_get_pixel(int64_t handle, int x, int y) {
    auto it = g_images.find(handle);
    if (it == g_images.end() || !it->second) return 0;
    const VoxImageInstance* img = it->second;
    if (x < 0 || y < 0 || x >= img->width || y >= img->height) return 0;
    return img->pixels[(size_t)y * (size_t)img->width + (size_t)x];
}

inline void vox_image_set_pixel(int64_t handle, int x, int y, int r, int g, int b, int a) {
    auto it = g_images.find(handle);
    if (it == g_images.end() || !it->second) return;
    VoxImageInstance* img = it->second;
    if (x < 0 || y < 0 || x >= img->width || y >= img->height) return;
    img->pixels[(size_t)y * (size_t)img->width + (size_t)x] =
        ((uint32_t)(uint8_t)a << 24) | ((uint32_t)(uint8_t)b << 16) |
        ((uint32_t)(uint8_t)g << 8) | (uint32_t)(uint8_t)r;
    vox_image_build_mips(img);
}

inline vox::List<uint32_t> vox_image_get_pixels(int64_t handle) {
    vox::List<uint32_t> out;
    auto it = g_images.find(handle);
    if (it != g_images.end() && it->second) out._data = it->second->pixels;
    return out;
}

inline bool vox_image_set_pixels(int64_t handle, vox::List<uint32_t> pixels) {
    auto it = g_images.find(handle);
    if (it == g_images.end() || !it->second) return false;
    VoxImageInstance* img = it->second;
    if (pixels._data.size() != (size_t)img->width * (size_t)img->height) return false;
    img->pixels = pixels._data;
    vox_image_build_mips(img);
    return true;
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

	// 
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
	vox_image_build_mips(cropped);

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

	int level = vox_img_pick_level(img, drawW, drawH);
	for (int dy = 0; dy < drawH; ++dy) {
		double v = ((double)dy + 0.5) / (double)drawH;
		for (int dx = 0; dx < drawW; ++dx) {
			double u = ((double)dx + 0.5) / (double)drawW;
			uint32_t c = vox_img_sample(img, level, u, v);
			uint8_t r = c & 0xFF;
			uint8_t g = (c >> 8) & 0xFF;
			uint8_t b = (c >> 16) & 0xFF;
			uint8_t a = (c >> 24) & 0xFF;
			vox_put_pixel_blend(win, x + dx, y + dy, r, g, b, a);
		}
	}
}

//   + 
//   flipX/flipY angle 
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

	// 
	if (std::fabs(angleDeg) < 1e-9) {
		int level = vox_img_pick_level(img, drawW, drawH);
		for (int dy = 0; dy < drawH; ++dy) {
			double v = ((double)dy + 0.5) / (double)drawH;
			if (flipY) v = 1.0 - v;
			for (int dx = 0; dx < drawW; ++dx) {
				double u = ((double)dx + 0.5) / (double)drawW;
				if (flipX) u = 1.0 - u;
				uint32_t c = vox_img_sample(img, level, u, v);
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

	// 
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

			// 
			double u =  ca * dxp + sa * dyp;
			double v = -sa * dxp + ca * dyp;

			double nx = u / drawW + 0.5;
			double ny = v / drawH + 0.5;
			if (nx < 0.0 || nx >= 1.0 || ny < 0.0 || ny >= 1.0) continue;

			if (flipX) nx = 1.0 - nx;
			if (flipY) ny = 1.0 - ny;

			int level = vox_img_pick_level(img, drawW, drawH);
			uint32_t c = vox_img_sample(img, level, nx, ny);
			uint8_t r = c & 0xFF;
			uint8_t g = (c >> 8) & 0xFF;
			uint8_t b = (c >> 16) & 0xFF;
			uint8_t a = (c >> 24) & 0xFF;
			vox_put_pixel_blend(win, px, py, r, g, b, a);
		}
	}
}

// =========================================================================
// =============================== SVG  ================================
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

static inline void vox_eval_cubic_bezier(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, std::vector<VoxSvgElement::Point>& outPts, int segments = 0, float curveScale = 1.0f) {
	//  
	if (segments <= 0) {
		float len = std::fabs(x1 - x0) + std::fabs(y1 - y0) +
		            std::fabs(x2 - x1) + std::fabs(y2 - y1) +
		            std::fabs(x3 - x2) + std::fabs(y3 - y2);
		// curveScale =  / SVG 
		segments = (int)(len * curveScale * 1.5f);
		if (segments < 16) segments = 16;
		if (segments > 512) segments = 512;
	}
	for (int i = 1; i <= segments; ++i) {
		float t = (float)i / (float)segments;
		float it = 1.0f - t;
		float px = it * it * it * x0 + 3.0f * it * it * t * x1 + 3.0f * it * t * t * x2 + t * t * t * x3;
		float py = it * it * it * y0 + 3.0f * it * it * t * y1 + 3.0f * it * t * t * y2 + t * t * t * y3;
		outPts.push_back({ px, py });
	}
}

static inline std::vector<std::vector<VoxSvgElement::Point>> vox_parse_svg_path_contours(const std::string& d, float curveScale = 1.0f) {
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
			vox_eval_cubic_bezier(curX, curY, x1, y1, x2, y2, x3, y3, curContour, 0, curveScale);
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

// 
static inline void vox_draw_thick_line_aa(VoxWinInstance* win, float x1, float y1, float x2, float y2,
                                          uint8_t r, uint8_t g, uint8_t b, uint8_t a, float halfWidth) {
	if (!win || halfWidth <= 0.0f) return;
	float minXf = std::min(x1, x2) - halfWidth - 1.0f;
	float maxXf = std::max(x1, x2) + halfWidth + 1.0f;
	float minYf = std::min(y1, y2) - halfWidth - 1.0f;
	float maxYf = std::max(y1, y2) + halfWidth + 1.0f;
	int minX = (int)std::floor(minXf);
	int maxX = (int)std::ceil(maxXf);
	int minY = (int)std::floor(minYf);
	int maxY = (int)std::ceil(maxYf);
	if (minX < 0) minX = 0;
	if (minY < 0) minY = 0;
	if (maxX >= win->width) maxX = win->width - 1;
	if (maxY >= win->height) maxY = win->height - 1;

	float dx = x2 - x1, dy = y2 - y1;
	float len2 = dx * dx + dy * dy;
	for (int y = minY; y <= maxY; ++y) {
		for (int x = minX; x <= maxX; ++x) {
			float px = (float)x + 0.5f, py = (float)y + 0.5f;
			float t = 0.0f;
			if (len2 > 1e-6f) {
				t = ((px - x1) * dx + (py - y1) * dy) / len2;
				if (t < 0.0f) t = 0.0f;
				if (t > 1.0f) t = 1.0f;
			}
			float cx = x1 + t * dx, cy = y1 + t * dy;
			float dist = std::sqrt((px - cx) * (px - cx) + (py - cy) * (py - cy));
			float cover = halfWidth + 0.5f - dist;
			if (cover <= 0.0f) continue;
			if (cover > 1.0f) cover = 1.0f;
			vox_put_pixel_aa(win, x, y, r, g, b, a, cover);
		}
	}
}

static inline void vox_fill_polygon(VoxWinInstance* win, const std::vector<VoxSvgElement::Point>& pts, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
	if (pts.size() < 3 || !win) return;

	float minYf = 1e9f, maxYf = -1e9f;
	for (const auto& p : pts) {
		if (p.y < minYf) minYf = p.y;
		if (p.y > maxYf) maxYf = p.y;
	}
	int minY = (int)std::floor(minYf);
	int maxY = (int)std::ceil(maxYf);
	if (minY < 0) minY = 0;
	if (maxY >= win->height) maxY = win->height - 1;

	// 4x  + 
	const int SS = 4;
	std::vector<float> coverage(win->width);
	for (int y = minY; y <= maxY; ++y) {
		std::fill(coverage.begin(), coverage.end(), 0.0f);
		for (int sy = 0; sy < SS; ++sy) {
			float sampleY = (float)y + ((float)sy + 0.5f) / (float)SS;
			std::vector<float> xs;
			xs.reserve(pts.size());
			std::size_t j = pts.size() - 1;
			for (std::size_t i = 0; i < pts.size(); ++i) {
				const auto& pi = pts[i];
				const auto& pj = pts[j];
				if ((pi.y < sampleY && pj.y >= sampleY) || (pj.y < sampleY && pi.y >= sampleY)) {
					float t = (sampleY - pi.y) / (pj.y - pi.y);
					xs.push_back(pi.x + t * (pj.x - pi.x));
				}
				j = i;
			}
			if (xs.size() < 2) continue;
			std::sort(xs.begin(), xs.end());
			for (std::size_t i = 0; i + 1 < xs.size(); i += 2) {
				float xa = xs[i], xb = xs[i + 1];
				if (xb <= 0.0f || xa >= (float)win->width) continue;
				if (xa < 0.0f) xa = 0.0f;
				if (xb > (float)win->width) xb = (float)win->width;
				int ixa = (int)std::floor(xa);
				int ixb = (int)std::ceil(xb);
				for (int px = ixa; px < ixb; ++px) {
					float l = std::max(xa, (float)px);
					float rr = std::min(xb, (float)px + 1.0f);
					if (rr > l) coverage[px] += (rr - l) / (float)SS;
				}
			}
		}
		for (int x = 0; x < win->width; ++x) {
			if (coverage[x] > 0.0f) {
				vox_put_pixel_aa(win, x, y, r, g, b, a, coverage[x] > 1.0f ? 1.0f : coverage[x]);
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
		std::ifstream file(vox_resolve_path(p));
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
	std::vector<std::string> fillStack, strokeStack;
	std::string inheritedFill, inheritedStroke;
	while ((pos = xml.find("<", pos)) != std::string::npos) {
		size_t endPos = xml.find(">", pos);
		if (endPos == std::string::npos) break;
		std::string tag = xml.substr(pos, endPos - pos + 1);
		pos = endPos + 1;

		//   <g fill="..."> / <g stroke="..."> fill  path 
		if (tag.rfind("<g", 0) == 0 && (tag.size() < 3 || !std::isalnum((unsigned char)tag[2]))) {
			fillStack.push_back(inheritedFill);
			strokeStack.push_back(inheritedStroke);
			std::string gf = vox_get_svg_attr(tag, "fill");
			std::string gs = vox_get_svg_attr(tag, "stroke");
			if (!gf.empty()) inheritedFill = gf;
			if (!gs.empty()) inheritedStroke = gs;
		} else if (tag.rfind("</g", 0) == 0) {
			if (!fillStack.empty()) { inheritedFill = fillStack.back(); fillStack.pop_back(); }
			if (!strokeStack.empty()) { inheritedStroke = strokeStack.back(); strokeStack.pop_back(); }
		}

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
			if (fill.empty()) fill = inheritedFill;
			if (stroke.empty()) stroke = inheritedStroke;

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
			if (fill.empty()) fill = inheritedFill;
			if (stroke.empty()) stroke = inheritedStroke;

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
				if (fill.empty()) fill = inheritedFill;
				if (stroke.empty()) stroke = inheritedStroke;
				std::string sw = vox_get_svg_attr(tag, "stroke-width");

				auto bboxContours = vox_parse_svg_path_contours(d, 4.0f);
				VoxSvgElement el;
				el.type = VoxSvgElement::PATH;
				el.pathData = d;   //  
				for (const auto& contour : bboxContours) {
					el.points.insert(el.points.end(), contour.begin(), contour.end());
				}
				el.hasFill = (fill != "none");
				el.fillColor = fill.empty() ? 0xFF000000 : vox_parse_svg_color(fill);
				el.hasStroke = (!stroke.empty() && stroke != "none");
				el.strokeColor = stroke.empty() ? 0 : vox_parse_svg_color(stroke);
				el.strokeWidth = sw.empty() ? 1.0f : std::stof(sw);
				svg->elements.push_back(el);
			}
		}
	}


	//  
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

inline vox::String vox_svg_get_raw_xml(int64_t handle) {
    auto it = g_svgs.find(handle);
    return (it != g_svgs.end() && it->second) ? vox::String(it->second->rawXml) : vox::String();
}

inline int vox_svg_get_element_count(int64_t handle) {
    auto it = g_svgs.find(handle);
    return (it != g_svgs.end() && it->second) ? (int)it->second->elements.size() : 0;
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
			auto drawContour = [&](const std::vector<VoxSvgElement::Point>& contourPts) {
				if (contourPts.size() < 2) return;
				std::vector<VoxSvgElement::Point> transformedPts;
				transformedPts.reserve(contourPts.size());
				for (const auto& pt : contourPts) {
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
						vox_draw_thick_line_aa(win, transformedPts[i].x, transformedPts[i].y,
							transformedPts[i + 1].x, transformedPts[i + 1].y,
							r, g, b, a, (float)thick * 0.5f);
					}
				}
			};

			if (!el.pathData.empty()) {
				//  
				float pixelScale = (scaleX + scaleY) * 0.5f;
				if (el.tessScale < 0.0f || std::fabs(el.tessScale - pixelScale) > 0.01f) {
					el.tessContours = vox_parse_svg_path_contours(el.pathData, pixelScale);
					el.tessScale = pixelScale;
				}
				for (const auto& c : el.tessContours) drawContour(c);
			} else {
				drawContour(el.points);
			}
		}
	}
}

//   +  SVG 
//   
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

			// 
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
// ============================  =============================
// =========================================================================

// Decode a complete audio stream (OGG Vorbis, MP3, WAV, FLAC, ... whatever
// FFmpeg supports) to interleaved stereo float32.  Decoding eagerly keeps the
// playback thread simple and makes loop/pause/resume deterministic.
inline int vox_open_input_smart(AVFormatContext** outFmt, const std::string& path,
                                std::vector<char>& memData, AVIOContext** outAvio,
                                void** outOpaque, bool& isMem);
inline void vox_free_input_smart(AVFormatContext** fmtCtx, AVIOContext** avio,
                                 void** opaque, bool isMem);

inline bool vox_audio_decode_file(const std::string& path, VoxAudioInstance* a) {
    static std::once_flag avOnce;
    std::call_once(avOnce, []{ av_log_set_level(AV_LOG_ERROR); });

    std::vector<char> memData;
    AVFormatContext* fmt = nullptr;
    AVIOContext* avio = nullptr;
    void* opaque = nullptr;
    bool isMem = false;
    AVCodecContext* cctx = nullptr;
    SwrContext* swr = nullptr;
    AVPacket* pkt = nullptr;
    AVFrame* frame = nullptr;
    bool ok = false;

    do {
        int ret = vox_open_input_smart(&fmt, path, memData, &avio, &opaque, isMem);
        if (ret < 0) {
            char eb[128] = {0};
            av_strerror(ret, eb, sizeof(eb));
            std::cerr << "[Audio] cannot open input: " << path << " (" << eb << ")\n";
            break;
        }
        if (avformat_find_stream_info(fmt, nullptr) < 0) {
            std::cerr << "[Audio] cannot find stream info: " << path << "\n";
            break;
        }
        int stream = av_find_best_stream(fmt, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
        if (stream < 0) {
            std::cerr << "[Audio] no audio stream in: " << path << "\n";
            break;
        }
        const AVCodec* dec = avcodec_find_decoder(fmt->streams[stream]->codecpar->codec_id);
        if (!dec) {
            std::cerr << "[Audio] no decoder for: " << path << "\n";
            break;
        }
        cctx = avcodec_alloc_context3(dec);
        if (!cctx) break;
        avcodec_parameters_to_context(cctx, fmt->streams[stream]->codecpar);
        if (avcodec_open2(cctx, dec, nullptr) < 0) {
            std::cerr << "[Audio] cannot open decoder: " << path << "\n";
            break;
        }
        a->sampleRate = cctx->sample_rate > 0 ? cctx->sample_rate : 44100;

        AVChannelLayout outLayout = AV_CHANNEL_LAYOUT_STEREO;
        ret = swr_alloc_set_opts2(&swr, &outLayout, AV_SAMPLE_FMT_FLT, a->sampleRate,
                                  &cctx->ch_layout, cctx->sample_fmt, cctx->sample_rate,
                                  0, nullptr);
        if (ret < 0 || !swr || swr_init(swr) < 0) {
            std::cerr << "[Audio] cannot initialize resampler: " << path << "\n";
            break;
        }

        pkt = av_packet_alloc();
        frame = av_frame_alloc();
        if (!pkt || !frame) break;

        auto drainFrame = [&](AVFrame* fr) -> bool {
            int maxOut = swr_get_out_samples(swr, fr->nb_samples);
            if (maxOut <= 0) return true;
            std::vector<float> tmp((size_t)maxOut * 2);
            uint8_t* outData[1] = { reinterpret_cast<uint8_t*>(tmp.data()) };
            int got = swr_convert(swr, outData, maxOut,
                                  (const uint8_t**)fr->extended_data, fr->nb_samples);
            if (got < 0) return false;
            if (got > 0) a->pcm.insert(a->pcm.end(), tmp.begin(), tmp.begin() + (size_t)got * 2);
            return true;
        };
        auto drainAll = [&]() {
            for (;;) {
                int maxOut = swr_get_out_samples(swr, 0);
                if (maxOut <= 0) break;
                std::vector<float> tmp((size_t)maxOut * 2);
                uint8_t* outData[1] = { reinterpret_cast<uint8_t*>(tmp.data()) };
                int got = swr_convert(swr, outData, maxOut, nullptr, 0);
                if (got <= 0) break;
                a->pcm.insert(a->pcm.end(), tmp.begin(), tmp.begin() + (size_t)got * 2);
            }
        };

        bool failed = false;
        while (av_read_frame(fmt, pkt) >= 0) {
            if (pkt->stream_index == stream) {
                int sendRet = avcodec_send_packet(cctx, pkt);
                if (sendRet < 0 && sendRet != AVERROR(EAGAIN)) {
                    failed = true;
                    av_packet_unref(pkt);
                    break;
                }
                while (avcodec_receive_frame(cctx, frame) == 0) {
                    if (!drainFrame(frame)) { failed = true; break; }
                    av_frame_unref(frame);
                }
            }
            av_packet_unref(pkt);
            if (failed) break;
        }
        if (failed) {
            std::cerr << "[Audio] decode failed: " << path << "\n";
            break;
        }
        avcodec_send_packet(cctx, nullptr);
        while (avcodec_receive_frame(cctx, frame) == 0) {
            if (!drainFrame(frame)) { failed = true; break; }
            av_frame_unref(frame);
        }
        if (failed) {
            std::cerr << "[Audio] decode failed: " << path << "\n";
            break;
        }
        drainAll();
        ok = !a->pcm.empty();
        if (!ok) std::cerr << "[Audio] decoded no samples: " << path << "\n";
    } while (false);

    if (frame) av_frame_free(&frame);
    if (pkt) av_packet_free(&pkt);
    if (swr) swr_free(&swr);
    if (cctx) avcodec_free_context(&cctx);
    vox_free_input_smart(&fmt, &avio, &opaque, isMem);
    return ok;
}

inline void vox_audio_feed_loop(VoxAudioInstance* a) {
    const size_t total = a->pcm.size() * sizeof(float);
    const size_t chunk = (size_t)a->sampleRate * 2 * sizeof(float) / 50; // 20 ms
    const int highWater = (int)((size_t)a->sampleRate * 2 * sizeof(float) / 4); // 250 ms
    while (!a->quit.load(std::memory_order_acquire)) {
        if (!a->playing.load(std::memory_order_acquire) ||
            a->paused.load(std::memory_order_acquire) || !a->stream) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            continue;
        }
        {
            std::lock_guard<std::mutex> lk(a->streamMutex);
            int queued = SDL_GetAudioStreamQueued(a->stream);
            if (queued < highWater) {
                size_t pos = a->cursor.load(std::memory_order_relaxed);
                if (pos >= total) {
                    if (a->loop.load(std::memory_order_relaxed)) pos = 0;
                    else { a->playing.store(false, std::memory_order_release); continue; }
                }
                size_t n = std::min(chunk, total - pos);
                const bool firstChunk = (pos == 0);
                SDL_SetAudioStreamGain(a->stream, a->gain.load(std::memory_order_relaxed));
                if (SDL_PutAudioStreamData(a->stream, (const char*)a->pcm.data() + pos, (int)n)) {
                    if (firstChunk && std::getenv("VOX_AUDIO_DEBUG"))
                        std::cerr << "[Audio] pushed " << n << " bytes, queued="
                                  << SDL_GetAudioStreamQueued(a->stream) << "\n";
                    pos += n;
                    if (pos >= total) {
                        if (a->loop.load(std::memory_order_relaxed)) pos = 0;
                        else { a->cursor.store(pos, std::memory_order_relaxed); a->playing.store(false, std::memory_order_release); continue; }
                    }
                    a->cursor.store(pos, std::memory_order_relaxed);
                }
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}

inline int64_t vox_audio_load_impl(vox::String path, bool isSound) {
    std::string p = path.raw();
    if (p.size() >= 2 && ((p.front() == '"' && p.back() == '"') ||
                          (p.front() == '\'' && p.back() == '\'')))
        p = p.substr(1, p.size() - 2);

    VoxAudioInstance* a = new VoxAudioInstance();
    if (!vox_audio_decode_file(p, a)) {
        delete a;
        return 0;
    }
    if (SDL_WasInit(SDL_INIT_AUDIO) == 0) SDL_InitSubSystem(SDL_INIT_AUDIO);
    SDL_AudioSpec spec{};
    spec.format = SDL_AUDIO_F32;
    spec.channels = 2;
    spec.freq = a->sampleRate;
    a->stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    if (!a->stream) {
        std::cerr << "[Audio] cannot open playback device: " << SDL_GetError() << "\n";
        delete a;
        return 0;
    }
    SDL_PauseAudioStreamDevice(a->stream);
    if (std::getenv("VOX_AUDIO_DEBUG"))
        std::cerr << "[Audio] " << (isSound ? "Sound" : "Music") << ": "
                  << (a->pcm.size() / 2) << " frames @ " << a->sampleRate << " Hz\n";
    a->feedThread = std::thread(vox_audio_feed_loop, a);

    if (isSound) {
        int64_t id = g_soundIdCounter++;
        g_sounds[id] = a;
        return id;
    }
    int64_t id = g_musicIdCounter++;
    g_musics[id] = a;
    return id;
}

inline void vox_audio_play_impl(VoxAudioInstance* a, bool loop, bool restart) {
    if (!a || !a->stream) return;
    std::lock_guard<std::mutex> lk(a->streamMutex);
    const size_t total = a->pcm.size() * sizeof(float);
    if (restart || (!a->playing.load() && a->cursor.load() >= total)) {
        a->cursor.store(0);
        SDL_ClearAudioStream(a->stream);
    }
    a->loop.store(loop);
    a->paused.store(false);
    SDL_ResumeAudioStreamDevice(a->stream);
    a->playing.store(true);
}

inline void vox_audio_pause_impl(VoxAudioInstance* a) {
    if (!a || !a->stream) return;
    std::lock_guard<std::mutex> lk(a->streamMutex);
    if (a->playing.load() && !a->paused.exchange(true)) SDL_PauseAudioStreamDevice(a->stream);
}

inline void vox_audio_resume_impl(VoxAudioInstance* a) {
    if (!a || !a->stream) return;
    std::lock_guard<std::mutex> lk(a->streamMutex);
    if (a->playing.load() && a->paused.exchange(false)) SDL_ResumeAudioStreamDevice(a->stream);
}

inline void vox_audio_stop_impl(VoxAudioInstance* a) {
    if (!a || !a->stream) return;
    std::lock_guard<std::mutex> lk(a->streamMutex);
    a->playing.store(false);
    a->paused.store(false);
    a->cursor.store(0);
    SDL_ClearAudioStream(a->stream);
    SDL_PauseAudioStreamDevice(a->stream);
}

inline void vox_audio_set_volume_impl(VoxAudioInstance* a, int volume) {
    if (!a) return;
    int v = std::max(0, std::min(100, volume));
    a->gain.store((float)v / 100.0f);
    std::lock_guard<std::mutex> lk(a->streamMutex);
    if (a->stream) SDL_SetAudioStreamGain(a->stream, a->gain.load());
}

inline void vox_audio_destroy_impl(std::map<int64_t, VoxAudioInstance*>& m, int64_t handle) {
    auto it = m.find(handle);
    if (it == m.end() || !it->second) return;
    VoxAudioInstance* a = it->second;
    m.erase(it);
    a->quit.store(true);
    if (a->feedThread.joinable()) a->feedThread.join();
    if (a->stream) SDL_DestroyAudioStream(a->stream);
    delete a;
}

inline int64_t vox_music_load(vox::String path) { return vox_audio_load_impl(path, false); }
inline void vox_music_play(int64_t handle, bool loop) {
    auto it = g_musics.find(handle);
    if (it != g_musics.end()) vox_audio_play_impl(it->second, loop, false);
}
inline void vox_music_pause(int64_t handle) {
    auto it = g_musics.find(handle);
    if (it != g_musics.end()) vox_audio_pause_impl(it->second);
}
inline void vox_music_resume(int64_t handle) {
    auto it = g_musics.find(handle);
    if (it != g_musics.end()) vox_audio_resume_impl(it->second);
}
inline void vox_music_stop(int64_t handle) {
    auto it = g_musics.find(handle);
    if (it != g_musics.end()) vox_audio_stop_impl(it->second);
}
inline void vox_music_set_volume(int64_t handle, int volume) {
    auto it = g_musics.find(handle);
    if (it != g_musics.end()) vox_audio_set_volume_impl(it->second, volume);
}
inline void vox_music_destroy(int64_t handle) { vox_audio_destroy_impl(g_musics, handle); }

inline int64_t vox_sound_load(vox::String path) { return vox_audio_load_impl(path, true); }
inline void vox_sound_play(int64_t handle) {
    auto it = g_sounds.find(handle);
    if (it != g_sounds.end()) vox_audio_play_impl(it->second, false, true);
}
inline void vox_sound_stop(int64_t handle) {
    auto it = g_sounds.find(handle);
    if (it != g_sounds.end()) vox_audio_stop_impl(it->second);
}
inline void vox_sound_destroy(int64_t handle) { vox_audio_destroy_impl(g_sounds, handle); }

inline double vox_audio_duration_impl(VoxAudioInstance* a) {
    if (!a || a->sampleRate <= 0) return 0.0;
    return (double)(a->pcm.size() / 2) / (double)a->sampleRate;
}
inline int64_t vox_audio_frame_count_impl(VoxAudioInstance* a) {
    return a ? (int64_t)(a->pcm.size() / 2) : 0;
}
inline int vox_audio_get_sample_rate(VoxAudioInstance* a) {
    return a ? a->sampleRate : 0;
}
inline int vox_audio_get_channels(VoxAudioInstance* a) {
    return a ? 2 : 0;
}
inline vox::List<float> vox_audio_get_samples_impl(VoxAudioInstance* a) {
    vox::List<float> out;
    if (a) out._data = a->pcm;
    return out;
}
inline int vox_audio_get_volume_impl(VoxAudioInstance* a) {
    if (!a) return 0;
    return (int)std::lround(a->gain.load() * 100.0f);
}
inline bool vox_audio_is_playing_impl(VoxAudioInstance* a) {
    return a && a->playing.load() && !a->paused.load();
}
inline bool vox_audio_is_paused_impl(VoxAudioInstance* a) {
    return a && a->playing.load() && a->paused.load();
}

inline double vox_music_get_duration(int64_t h) { auto it=g_musics.find(h); return it==g_musics.end()?0.0:vox_audio_duration_impl(it->second); }
inline int64_t vox_music_get_frame_count(int64_t h) { auto it=g_musics.find(h); return it==g_musics.end()?0:vox_audio_frame_count_impl(it->second); }
inline int vox_music_get_sample_rate(int64_t h) { auto it=g_musics.find(h); return it==g_musics.end()?0:vox_audio_get_sample_rate(it->second); }
inline int vox_music_get_channels(int64_t h) { auto it=g_musics.find(h); return it==g_musics.end()?0:vox_audio_get_channels(it->second); }
inline int vox_music_get_volume(int64_t h) { auto it=g_musics.find(h); return it==g_musics.end()?0:vox_audio_get_volume_impl(it->second); }
inline bool vox_music_is_playing(int64_t h) { auto it=g_musics.find(h); return it!=g_musics.end() && vox_audio_is_playing_impl(it->second); }
inline bool vox_music_is_paused(int64_t h) { auto it=g_musics.find(h); return it!=g_musics.end() && vox_audio_is_paused_impl(it->second); }
inline vox::List<float> vox_music_get_samples(int64_t h) { auto it=g_musics.find(h); return it==g_musics.end()?vox::List<float>():vox_audio_get_samples_impl(it->second); }

inline double vox_sound_get_duration(int64_t h) { auto it=g_sounds.find(h); return it==g_sounds.end()?0.0:vox_audio_duration_impl(it->second); }
inline int64_t vox_sound_get_frame_count(int64_t h) { auto it=g_sounds.find(h); return it==g_sounds.end()?0:vox_audio_frame_count_impl(it->second); }
inline int vox_sound_get_sample_rate(int64_t h) { auto it=g_sounds.find(h); return it==g_sounds.end()?0:vox_audio_get_sample_rate(it->second); }
inline int vox_sound_get_channels(int64_t h) { auto it=g_sounds.find(h); return it==g_sounds.end()?0:vox_audio_get_channels(it->second); }
inline int vox_sound_get_volume(int64_t h) { auto it=g_sounds.find(h); return it==g_sounds.end()?0:vox_audio_get_volume_impl(it->second); }
inline bool vox_sound_is_playing(int64_t h) { auto it=g_sounds.find(h); return it!=g_sounds.end() && vox_audio_is_playing_impl(it->second); }
inline vox::List<float> vox_sound_get_samples(int64_t h) { auto it=g_sounds.find(h); return it==g_sounds.end()?vox::List<float>():vox_audio_get_samples_impl(it->second); }
inline void vox_sound_set_volume(int64_t h, int volume) { auto it=g_sounds.find(h); if(it!=g_sounds.end()) vox_audio_set_volume_impl(it->second, volume); }

// =========================================================================
// =================  (FreeType ) =================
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
		return "C:\\Windows\\Fonts\\msyh.ttc"; // 
	}
#elif defined(__APPLE__)
	// macOS / iOS
	if (requestedName.find("PingFang") != std::string::npos || requestedName.find("System") != std::string::npos) {
		return "/System/Library/Fonts/PingFang.ttc";
	}
	if (requestedName.find("Arial") != std::string::npos) {
		return "/System/Library/Fonts/Helvetica.ttc";
	}
	// `Font()` starts with the empty/System name; macOS still needs a concrete
	// font file. PingFang is present on supported macOS versions and covers
	// both CJK and Latin text.
	return "/System/Library/Fonts/PingFang.ttc";
#elif defined(__ANDROID__)
	return "/system/fonts/NotoSansCJK-Regular.ttc"; // Android 
#elif defined(__linux__)
	// Linux / Ubuntu / 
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
        // 
        loaded = vox_try_load_font_file(font, vox_resolve_path(p));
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

    // Italic is synthesized with a small horizontal shear.  This works for
    // fonts without a real italic face as well (including Microsoft YaHei).
    if (loaded && font->italic && font->face) {
        FT_Matrix italicMatrix;
        italicMatrix.xx = 0x10000L;
        italicMatrix.xy = (FT_Fixed)(0.22 * 65536.0);
        italicMatrix.yx = 0;
        italicMatrix.yy = 0x10000L;
        FT_Set_Transform(font->face, &italicMatrix, nullptr);
    }

    int64_t id = g_fontIdCounter++;
    g_fonts[id] = font;
    return id;
}

inline void vox_font_destroy(int64_t fontHandle) {
    //   vox_window_system_quit 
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
            if (font->bold) FT_GlyphSlot_Embolden(font->face->glyph);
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

    //  Windows  Emoji 
    static FT_Face fallbackEmojiFace = nullptr;
    static int fallbackSize = -1;
    if (!fallbackEmojiFace) {
        static FT_Library ftLib = nullptr;
        if (!ftLib) FT_Init_FreeType(&ftLib);
        FT_New_Face(ftLib, "C:/Windows/Fonts/seguiemj.ttf", 0, &fallbackEmojiFace);
    }
    
    //  Emoji 
    if (fallbackEmojiFace && fallbackSize != font->size) {
        FT_Set_Pixel_Sizes(fallbackEmojiFace, 0, font->size);
        fallbackSize = font->size;
    }

    float baselineY = (float)y + (font->ascent >> 6);
    float curX = (float)x;

    size_t i = 0;
    while (i < s.size()) {
        uint32_t cp = vox_utf8_decode_codepoint(s, i);

        // 
        FT_Int32 loadFlags = FT_LOAD_DEFAULT | FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT;
		if (colorEmoji) {
			loadFlags |= FT_LOAD_COLOR;
		}
        if (colorEmoji) {
            loadFlags |= FT_LOAD_COLOR;
        }

        // 1.  0 
        bool charExistsInMainFont = (FT_Get_Char_Index(face, cp) != 0);

        // 2. 
        FT_Load_Char(face, cp, loadFlags);
        FT_Face activeFace = face;

        // 3.  Emoji Emoji 
        if (!charExistsInMainFont && fallbackEmojiFace && (cp >= 0x1F000 || (cp >= 0x2600 && cp <= 0x27BF))) {
            FT_Load_Char(fallbackEmojiFace, cp, loadFlags | FT_LOAD_COLOR);
            activeFace = fallbackEmojiFace;
        }

        FT_GlyphSlot slot = activeFace->glyph;

        // Bold is synthesized by FreeType; color emoji keep their own look.
        if (font->bold && activeFace == face) {
            FT_GlyphSlot_Embolden(slot);
        }

        FT_Bitmap& bitmap = slot->bitmap;

        int drawX = (int)curX + slot->bitmap_left;
        int drawY = (int)baselineY - slot->bitmap_top;

        // 3. 
        if (bitmap.rows > 0 && bitmap.width > 0 && bitmap.buffer != nullptr) {
            if (bitmap.pixel_mode == FT_PIXEL_MODE_BGRA) {
                //  Emoji  RGB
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
                // 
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
// =============================  (Video) ==============================
// =========================================================================

#ifdef _WIN32
// ---------- /UTF-8  ----------
struct VoxIOHandle {
    FILE* fp = nullptr;
};

inline std::wstring vox_u8_to_w(const std::string& s) {
    if (s.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (len <= 0) return L"";
    std::wstring w(len - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], len);
    return w;
}

inline int vox_io_read(void* opaque, uint8_t* buf, int buf_size) {
    VoxIOHandle* h = (VoxIOHandle*)opaque;
    size_t n = fread(buf, 1, (size_t)buf_size, h->fp);
    if (n == 0) {
        if (feof(h->fp))   return AVERROR_EOF;
        if (ferror(h->fp)) return AVERROR(EIO);
    }
    return (int)n;
}

inline int64_t vox_io_seek(void* opaque, int64_t offset, int whence) {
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

//  +  AVIO outFmt  0 
inline int vox_open_input_utf8(AVFormatContext** outFmt,
                               const std::string& u8Path,
                               AVIOContext** outAvio,
                               void** outOpaque) {
    std::wstring wp = vox_u8_to_w(u8Path);
    FILE* fp = _wfopen(wp.c_str(), L"rb");
    if (!fp) {
        std::cerr << "[Media] _wfopen 失败: " << u8Path << "\n";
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
        std::cerr << "[Media] avformat_open_input 失败: " << eb << "\n";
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

//      RGBA   backBuffer
// ============  ============

//  -1
inline double vox_audio_elapsed_sec(VoxVideoInstance* vid) {
    if (!vid->audioStream || vid->audioStartPts < 0.0) return -1.0;
    int64_t pushed = vid->audioBytesPushed.load(std::memory_order_relaxed);
    int     queued = SDL_GetAudioStreamQueued(vid->audioStream);
    int64_t played = pushed - (int64_t)queued;
    if (played < 0) played = 0;
    double bytesPerSec = (double)vid->audioSampleRate * 2.0 * 4.0; // 2   float32

    //   bytesPerSec  speed
    double speed = (double)vid->speed.load();
    if (speed < 0.01) speed = 1.0;
    return (double)played / (bytesPerSec * speed);
}

//    SDL
inline void vox_process_audio_frame(VoxVideoInstance* vid, AVFrame* aframe) {
    if (!vid->swrCtx || !vid->audioStream) return;

    //  PTS 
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

    //  ~0.5 
    //  audioElapsed ""
    const int maxQueued = (int)((double)vid->audioSampleRate * 2.0 * 4.0 * 0.5);
    int guard = 0;
    while (vid->threadRunning && SDL_GetAudioStreamQueued(vid->audioStream) > maxQueued) {
        std::this_thread::sleep_for(std::chrono::milliseconds(3));
        if (++guard > 200) break; //  0.6 
    }

    SDL_PutAudioStreamData(vid->audioStream, buf.data(), byteCount);
    vid->audioBytesPushed.fetch_add(byteCount, std::memory_order_relaxed);
}

//  AVFrame / backBuffer
inline void vox_render_video_frame(VoxVideoInstance* vid, AVFrame* frame,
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

//  IO 
struct VoxMemIOHandle {
    const char* data;
    int64_t size;
    int64_t pos;
};

inline int vox_mem_read(void* opaque, uint8_t* buf, int buf_size) {
    VoxMemIOHandle* h = (VoxMemIOHandle*)opaque;
    int64_t remaining = h->size - h->pos;
    if (remaining <= 0) return AVERROR_EOF;
    int readSize = (int)(remaining < buf_size ? remaining : buf_size);
    memcpy(buf, h->data + h->pos, readSize);
    h->pos += readSize;
    return readSize;
}

inline int64_t vox_mem_seek(void* opaque, int64_t offset, int whence) {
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

// 
inline int vox_open_input_smart(AVFormatContext** outFmt, const std::string& path, 
                                std::vector<char>& memData, AVIOContext** outAvio, void** outOpaque, bool& isMem) {
    isMem = false;
    
    // 1. 
    if (vox_get_bundled_resource(path, memData)) {
        isMem = true;
        AVFormatContext* fmt = avformat_alloc_context();
        if (!fmt) return AVERROR(ENOMEM);

        const int kBuf = 64 * 1024;
        uint8_t* iobuf = (uint8_t*)av_malloc(kBuf);
        VoxMemIOHandle* h = new VoxMemIOHandle();
        h->data = memData.data(); //  vid  memVideoData 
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

    // 2. Regular file: use the same read-asset resolution as Image/File:
    // CWD first, then the directory containing the main .v source file.
    std::string resolvedPath = vox_resolve_path(path);
    if (std::getenv("VOX_AUDIO_DEBUG"))
        std::cerr << "[Media] resolve '" << path << "' -> '" << resolvedPath
                  << "' sourceDir='" << vox_source_dir().raw() << "'\n";
#ifdef _WIN32
    return vox_open_input_utf8(outFmt, resolvedPath, outAvio, outOpaque);
#else
    return avformat_open_input(outFmt, resolvedPath.c_str(), nullptr, nullptr);
#endif
}

//  VoxVideoInstance::close()  load 
inline void vox_free_input_smart(AVFormatContext** fmtCtx, AVIOContext** avio, void** opaque, bool isMem) {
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

// ============  ============
inline void vox_video_decode_loop(VoxVideoInstance* vid) {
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

    //  PTS 
    std::deque<AVFrame*> videoQueue;
    const size_t maxQueueSize = 12;   //  0.2-0.4 

    // 
    auto wallNow = []() -> double {
        return std::chrono::duration<double>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
    };

    //  / 
    vid->audioStartPts  = -1.0;
    vid->videoStartPts  = -1.0;
    vid->wallStartSec   = -1.0;

    int frameCount = 0;
    bool eofReached = false;

	// ----------  seek  ----------
	if (vid->seekRequested.exchange(false)) {
		double targetSec = vid->seekTargetSec.load();
		int64_t targetTs = (int64_t)(targetSec * AV_TIME_BASE);

		int seekRet = av_seek_frame(fmt, -1, targetTs, AVSEEK_FLAG_BACKWARD);
		if (seekRet >= 0) {
			avcodec_flush_buffers(cctx);
			if (vid->audioCodecCtx) avcodec_flush_buffers(vid->audioCodecCtx);

			// 
			for (auto* f : videoQueue) av_frame_free(&f);
			videoQueue.clear();

			//   /
			// 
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
        // ----------  ----------
        if (!vid->isPlaying || vid->isPaused) {
            for (auto* f : videoQueue) av_frame_free(&f);
            videoQueue.clear();
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        // ----------  +  ----------
        bool didWork = false;

        if (!eofReached && videoQueue.size() < maxQueueSize) {
            int readRet = av_read_frame(fmt, pkt);
            if (readRet < 0) {
                // EOF
                if (vid->isLoop) {
                    av_seek_frame(fmt, vindex, 0, AVSEEK_FLAG_BACKWARD);
                    avcodec_flush_buffers(cctx);
                    if (vid->audioCodecCtx) avcodec_flush_buffers(vid->audioCodecCtx);
                    // 
                    vid->audioStartPts   = -1.0;
                    vid->videoStartPts   = -1.0;
                    vid->wallStartSec    = -1.0;
                    //  queued pushed 
					int queuedBefore = vid->audioStream ? SDL_GetAudioStreamQueued(vid->audioStream) : 0;
					if (vid->audioStream) SDL_ClearAudioStream(vid->audioStream);
					vid->audioBytesPushed.fetch_sub(queuedBefore);
                    // SDL 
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

        // ----------  ----------
        double audioElapsed = vox_audio_elapsed_sec(vid);

        //    fallback
        if (audioElapsed < 0.0) {
            if (vid->wallStartSec < 0.0) vid->wallStartSec = wallNow();
            audioElapsed = wallNow() - vid->wallStartSec;
        }

        // ----------  ----------
        bool rendered = false;
        while (!videoQueue.empty() && !rendered) {
            AVFrame* f = videoQueue.front();

            double pts = (f->pts != AV_NOPTS_VALUE)
                       ? (double)f->pts * vid->videoTimeBaseSec
                       : 0.0;

            if (vid->videoStartPts < 0.0) vid->videoStartPts = pts;
            double speed = (double)vid->speed.load();
            if (speed < 0.01) speed = 1.0;
            double videoElapsed = (pts - vid->videoStartPts) / speed;  //  
            double diff = videoElapsed - audioElapsed;

            if (diff > 0.005) {
                // 
                break;
            }
            if (diff < -vid->maxVideoLag) {
                // 
                av_frame_free(&f);
                videoQueue.pop_front();
                continue;
            }

            // 
            vox_render_video_frame(vid, f, sws, rgba);
            vid->currentPtsSec.store(pts);   //  
            av_frame_free(&f);
            videoQueue.pop_front();
            rendered = true;

            frameCount++;
        }

        // ----------  + EOF   ----------
        if (eofReached && videoQueue.empty()) {
            vid->isPlaying = false;
            break;
        }

        // ----------  ----------
        if (!rendered && !didWork) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    }

    // 
    for (auto* f : videoQueue) av_frame_free(&f);
    videoQueue.clear();
    sws_freeContext(sws);
    av_frame_free(&rgba);
    av_frame_free(&frame);
    av_frame_free(&aframe);
    av_packet_free(&pkt);
}

// ---- load ----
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

	// ----------  ----------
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

                //   F32  / 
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

	//  PTS 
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

// ---- play ----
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
    // `_del_`  shared_ptr 
    //  VoxVideoInstance
    auto it = g_videos.find(handle);
    if (it != g_videos.end()) {
        if (it->second) delete it->second;
        g_videos.erase(it);
    }
}
// w, h: <= 0 
// quality: 1 - 100100 = 
//          50  =  2x2  ~4 
//          25  =  4x4  ~16 
//          quality  100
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

    //  1-100
    if (quality <   1) quality =   1;
    if (quality > 100) quality = 100;
    int step = 100 / quality;      // 1001, 502, 254, 1100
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

            //  step*step 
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
// ----  PTS  fps----
inline int64_t vox_video_get_frame(int64_t handle) {
    auto it = g_videos.find(handle);
    if (it == g_videos.end() || !it->second) return 0;
    VoxVideoInstance* vid = it->second;
    double sec = vid->currentPtsSec.load();
    double fps = vid->fps > 0 ? vid->fps : 30.0;
    return (int64_t)(sec * fps);
}

// ---- double----
inline double vox_video_get_second(int64_t handle) {
    auto it = g_videos.find(handle);
    if (it == g_videos.end() || !it->second) return 0.0;
    return it->second->currentPtsSec.load();
}

// ----  ----
// pos: 
// type: "frame" "second"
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
        // 
        targetSec = (vid->fps > 0) ? (double)pos / vid->fps : 0.0;
    }
    if (targetSec < 0.0) targetSec = 0.0;
    if (vid->duration > 0.0 && targetSec > vid->duration)
        targetSec = vid->duration;

    vid->seekTargetSec = targetSec;
    vid->seekRequested = true;
}
// ----  ----
// v: 0.0 = 1.0 =  1.0 4.0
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

// ----  ----
// s: 0.1 ~ 8.01.0 = 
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

inline double vox_video_get_duration(int64_t handle) {
    auto it = g_videos.find(handle);
    return (it != g_videos.end() && it->second) ? it->second->duration : 0.0;
}

inline double vox_video_get_fps(int64_t handle) {
    auto it = g_videos.find(handle);
    return (it != g_videos.end() && it->second) ? it->second->fps : 0.0;
}

inline bool vox_video_get_loop(int64_t handle) {
    auto it = g_videos.find(handle);
    return (it != g_videos.end() && it->second) ? it->second->isLoop.load() : false;
}

inline void vox_video_set_loop(int64_t handle, bool loop) {
    auto it = g_videos.find(handle);
    if (it != g_videos.end() && it->second) it->second->isLoop.store(loop);
}

// Copy the current front frame into a new Image handle. Returns 0 before the
// first frame is ready.
inline int64_t vox_video_get_frame_image(int64_t handle) {
    auto it = g_videos.find(handle);
    if (it == g_videos.end() || !it->second) return 0;
    VoxVideoInstance* vid = it->second;
    if (vid->width <= 0 || vid->height <= 0) return 0;
    std::vector<uint32_t> frame;
    {
        std::lock_guard<std::mutex> lock(vid->bufferMutex);
        frame = vid->frontBuffer;
    }
    const size_t expected = (size_t)vid->width * (size_t)vid->height;
    if (frame.size() != expected) return 0;
    VoxImageInstance* img = new VoxImageInstance();
    img->width = vid->width;
    img->height = vid->height;
    img->pixels = std::move(frame);
    vox_image_build_mips(img);
    int64_t id = g_imgIdCounter++;
    g_images[id] = img;
    return id;
}
#endif // VOX_WINDOW_FOR_H
