// platform_test.cpp - Linux/bas test platformu (headless)
#include "platform.h"
#include "image.h"
#include <chrono>

static double now_secs() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

class TestPlatform : public Platform {
public:
    int W = 1600, H = 900;
    bool fs = false;
    vector<InputEvent> injected;
    string capturePath;
    double startT = 0;
    AudioCB acb = nullptr;
    void* aud = nullptr;
    int sr = 44100, ch = 2;
    bool running = false;

    bool init(int w, int h, const string&, bool fullscreen) override {
        W = w; H = h; fs = fullscreen;
        startT = now_secs();
        return true;
    }
    void pump(vector<InputEvent>& ev) override {
        for (auto& e : injected) {
            if (e.type == Ev::Resize) { W = e.w; H = e.h; }
            ev.push_back(e);
        }
        injected.clear();
    }
    void present(const Image& frame) override {
        if (!capturePath.empty()) {
            fprintf(stderr, "[shot] %s (%s)\n", capturePath.c_str(), g_dbg_state.c_str());

            image_save_png(capturePath, frame);
            capturePath.clear();
        }
        (void)frame;
    }
    double now() override { return now_secs(); }
    void sleep_ms(int ms) override {
        if (ms > 0) {
            struct timespec ts{ms / 1000, (long)(ms % 1000) * 1000000L};
            nanosleep(&ts, nullptr);
        }
    }
    string save_dir() override { return "test_saves"; }
    string asset_dir() override { return "."; }
    void set_fullscreen(bool f) override { fs = f; }
    bool get_fullscreen() override { return fs; }
    bool audio_start(int sample_rate, int channels, AudioCB cb, void* ud) override {
        sr = sample_rate; ch = channels; acb = cb; aud = ud; running = true;
        return true;
    }
    void audio_stop() override { running = false; }
    void capture_request(const string& path) override { capturePath = path; }
    void t_click(float x, float y, int b = 1) override { inject_click(x, y, b); }
    void t_key(int k) override { inject_key(k); }
    void t_wheel(float w) override { inject_wheel(w); }

    // test yardimcilari
    void inject(const InputEvent& e) { injected.push_back(e); }
    void inject_click(float x, float y, int button = 1) {
        InputEvent e; e.type = Ev::MouseMove; e.x = x; e.y = y; inject(e);
        e.type = Ev::MouseDown; e.button = button; inject(e);
        e.type = Ev::MouseUp; e.button = button; inject(e);
    }
    void inject_key(int key) {
        InputEvent e; e.type = Ev::KeyDown; e.key = key; inject(e);
        e.type = Ev::KeyUp; e.key = key; inject(e);
    }
    void inject_text(uint32_t ch) {
        InputEvent e; e.type = Ev::Text; e.ch = ch; inject(e);
    }
    void inject_wheel(float w) {
        InputEvent e; e.type = Ev::Wheel; e.wheel = w; inject(e);
    }
};

Platform* create_platform() { return new TestPlatform(); }

// testlerin erisimi icin
TestPlatform* test_platform(Platform* p) { return dynamic_cast<TestPlatform*>(p); }

int app_main();
int main() { return app_main(); }
