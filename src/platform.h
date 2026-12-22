// platform.h - giris/cikis, pencere, zaman, ses cikisi arayuzu
#pragma once
#include "util.h"
#include "render.h"

enum Key {
    KEY_NONE = 0,
    KEY_ESC = 0x100, KEY_TAB, KEY_ENTER, KEY_SPACE, KEY_BACKSPACE, KEY_DELETE,
    KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT,
    KEY_SHIFT, KEY_CTRL, KEY_ALT, KEY_HOME, KEY_END, KEY_PGUP, KEY_PGDN,
    KEY_F1, KEY_F2, KEY_F3, KEY_F4, KEY_F5, KEY_F6, KEY_F7, KEY_F8, KEY_F9, KEY_F10, KEY_F11, KEY_F12,
};

enum class Ev {
    None, KeyDown, KeyUp, MouseDown, MouseUp, MouseMove, Wheel, Text, Resize, Quit, FocusOut
};

struct InputEvent {
    Ev type = Ev::None;
    int key = 0;        // Key veya 'A'..'Z'/'0'-'9'
    int button = 0;     // 1 sol, 2 sag, 3 orta
    float x = 0, y = 0; // fare konumu (olay sirasinda)
    float wheel = 0;    // tekerlek (yukari +)
    uint32_t ch = 0;    // Text: unicode karakter
    int w = 0, h = 0;   // Resize
};

class Platform {
public:
    virtual ~Platform() {}
    virtual bool init(int w, int h, const string& title, bool fullscreen) = 0;
    virtual void shutdown() {}
    virtual void pump(vector<InputEvent>& ev) = 0;
    virtual void present(const Image& frame) = 0;
    virtual double now() = 0; // saniye
    virtual void sleep_ms(int ms) = 0;
    virtual string save_dir() = 0;
    virtual string asset_dir() = 0;
    virtual void set_fullscreen(bool fs) = 0;
    virtual bool get_fullscreen() = 0;
    virtual void set_window_size(int w, int h) {}
    // ses: callback her buffer doldurulurken cagrilir (interleaved float, -1..1)
    typedef void (*AudioCB)(void* ud, float* out, int frames, int channels);
    virtual bool audio_start(int sample_rate, int channels, AudioCB cb, void* ud) = 0;
    virtual void audio_stop() {}
    // test platformu icin: siradaki present'te PNG kaydet
    virtual void capture_request(const string& path) { (void)path; }
    // scriptli test enjeksiyonu (varsayilan anlamsiz)
    virtual void t_click(float, float, int = 1) {}
    virtual void t_key(int) {}
    virtual void t_wheel(float) {}
};

Platform* create_platform(); // derleme hedefine gore: win32 veya test

// test debug: mevcut UI durumu (platform_test present basar)
extern string g_dbg_state;
