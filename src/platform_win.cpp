// platform_win.cpp - Windows (Win32) platform katmani
#ifdef _WIN32
#include "platform.h"
#include <windows.h>
#include <mmsystem.h>
#include <vector>
#include <cstdlib>
#include <string>
using std::wstring;

static int key_from_vk(int vk) {
    switch (vk) {
        case VK_ESCAPE: return KEY_ESC;
        case VK_TAB: return KEY_TAB;
        case VK_RETURN: return KEY_ENTER;
        case VK_SPACE: return KEY_SPACE;
        case VK_BACK: return KEY_BACKSPACE;
        case VK_DELETE: return KEY_DELETE;
        case VK_UP: return KEY_UP;
        case VK_DOWN: return KEY_DOWN;
        case VK_LEFT: return KEY_LEFT;
        case VK_RIGHT: return KEY_RIGHT;
        case VK_SHIFT: return KEY_SHIFT;
        case VK_CONTROL: return KEY_CTRL;
        case VK_MENU: return KEY_ALT;
        case VK_HOME: return KEY_HOME;
        case VK_END: return KEY_END;
        case VK_PRIOR: return KEY_PGUP;
        case VK_NEXT: return KEY_PGDN;
        case VK_F1: return KEY_F1; case VK_F2: return KEY_F2; case VK_F3: return KEY_F3;
        case VK_F4: return KEY_F4; case VK_F5: return KEY_F5; case VK_F6: return KEY_F6;
        case VK_F7: return KEY_F7; case VK_F8: return KEY_F8; case VK_F9: return KEY_F9;
        case VK_F10: return KEY_F10; case VK_F11: return KEY_F11; case VK_F12: return KEY_F12;
        default:
            if (vk >= 'A' && vk <= 'Z') return vk;
            if (vk >= '0' && vk <= '9') return vk;
            return KEY_NONE;
    }
}

class WinPlatform : public Platform {
public:
    HWND hwnd = nullptr;
    HDC hdc = nullptr;
    int W = 1600, H = 900;
    int outW = 1600, outH = 900; // present boyutu (pencere olcusu)
    bool quitFlag = false;
    bool fs = false;
    RECT prevRect;
    DWORD prevStyle = 0, prevExStyle = 0;
    bool styleSaved = false;
    HBITMAP dib = nullptr;
    void* dibBits = nullptr;
    int dibW = 0, dibH = 0;
    std::vector<InputEvent> queue;
    double qpcFreq = 0;
    LARGE_INTEGER qpcStart;
    float wheelAcc = 0;
    POINT lastMouse{0, 0};
    bool hasMouse = false;

    // --- ses ---
    HWAVEOUT hwo = nullptr;
    HANDLE audioThread = nullptr;
    DWORD audioThreadId = 0;
    AudioCB acb = nullptr;
    void* aud = nullptr;
    int sr = 44100, channels = 2;
    static const int NBUF = 4;
    static const int FRAMES = 1024;
    std::vector<short> pcm[NBUF];
    WAVEHDR hdr[NBUF];
    std::vector<float> mixbuf;
    volatile bool audioRunning = false;

    bool init(int w, int h, const string& title, bool fullscreen) override {
        SetProcessDPIAware();
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        qpcFreq = (double)f.QuadPart;
        QueryPerformanceCounter(&qpcStart);

        WNDCLASSW wc = {};
        wc.style = CS_OWNDC | CS_DBLCLKS;
        wc.lpfnWndProc = wnd_proc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.lpszClassName = L"CayOcagiWnd";
        RegisterClassW(&wc);

        DWORD style = WS_OVERLAPPEDWINDOW;
        RECT rc{0, 0, w, h};
        AdjustWindowRect(&rc, style, FALSE);
        wstring wtitle;
        {
            int wn = MultiByteToWideChar(CP_UTF8, 0, title.c_str(), (int)title.size(), nullptr, 0);
            if (wn > 0) {
                wtitle.resize(wn);
                MultiByteToWideChar(CP_UTF8, 0, title.c_str(), (int)title.size(), &wtitle[0], wn);
            }
        }
        hwnd = CreateWindowExW(0, L"CayOcagiWnd", wtitle.c_str(), style,
                               CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top,
                               nullptr, nullptr, GetModuleHandleW(nullptr), this);
        if (!hwnd) return false;
        hdc = GetDC(hwnd);
        W = w; H = h;
        // ekranin merkezine koy
        int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
        RECT wrc;
        GetWindowRect(hwnd, &wrc);
        SetWindowPos(hwnd, nullptr, (sw - (wrc.right - wrc.left)) / 2, (sh - (wrc.bottom - wrc.top)) / 2,
                     0, 0, SWP_NOSIZE | SWP_NOZORDER);
        ShowWindow(hwnd, SW_SHOW);
        UpdateWindow(hwnd);
        if (fullscreen) set_fullscreen(true);
        return true;
    }
    void shutdown() override {
        audio_stop();
        if (dib) { DeleteObject(dib); dib = nullptr; }
        if (hdc && hwnd) { ReleaseDC(hwnd, hdc); hdc = nullptr; }
        if (hwnd) { DestroyWindow(hwnd); hwnd = nullptr; }
    }

    void ensure_dib(int w, int h) {
        if (dib && dibW == w && dibH == h) return;
        if (dib) {
            if (dibDC_ && dibOld_) { SelectObject(dibDC_, dibOld_); dibOld_ = nullptr; }
            DeleteObject(dib);
            dib = nullptr;
        }
        BITMAPINFO bmi = {};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = w;
        bmi.bmiHeader.biHeight = -h; // top-down
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;
        dib = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, &dibBits, nullptr, 0);
        dibW = w; dibH = h;
    }

    void pump(vector<InputEvent>& ev) override {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                InputEvent e; e.type = Ev::Quit; queue.push_back(e);
            } else {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        if (hasMouse) {
            InputEvent e;
            e.type = Ev::MouseMove;
            e.x = (float)lastMouse.x;
            e.y = (float)lastMouse.y;
            queue.push_back(e);
        }
        ev.insert(ev.end(), queue.begin(), queue.end());
        queue.clear();
        if (wheelAcc != 0) {
            InputEvent e;
            e.type = Ev::Wheel;
            e.wheel = wheelAcc;
            e.x = (float)lastMouse.x;
            e.y = (float)lastMouse.y;
            queue.push_back(e);
            ev.push_back(e);
            queue.clear();
            wheelAcc = 0;
        }
    }

    void present(const Image& frame) override {
        if (!hwnd || !hdc) return;
        int cw = W, chh = H;
        RECT rc;
        GetClientRect(hwnd, &rc);
        cw = rc.right; chh = rc.bottom;
        if (cw <= 0 || chh <= 0) return;
        if (frame.w == cw && frame.h == chh) {
            ensure_dib(cw, chh);
            if (dibBits) {
                memcpy(dibBits, frame.px.data(), (size_t)cw * chh * 4);
                BitBlt(hdc, 0, 0, cw, chh, dibDC(), 0, 0, SRCCOPY);
                return;
            }
        }
        // olcekli cizim (pencere boyutu tam eslesmiyorsa)
        ensure_dib(frame.w, frame.h);
        if (dibBits) memcpy(dibBits, frame.px.data(), (size_t)frame.w * frame.h * 4);
        SetStretchBltMode(hdc, HALFTONE);
        SetBrushOrgEx(hdc, 0, 0, nullptr);
        StretchDIBits(hdc, 0, 0, cw, chh, 0, 0, frame.w, frame.h, dibBits, (BITMAPINFO*)&dibinfo(),
                      DIB_RGB_COLORS, SRCCOPY);
    }
    HDC dibDC_ = nullptr;
    HBITMAP dibOld_ = nullptr;
    HDC dibDC() {
        if (!dibDC_) {
            dibDC_ = CreateCompatibleDC(hdc);
        }
        HGDIOBJ old = SelectObject(dibDC_, dib);
        if (old && old != dib) dibOld_ = (HBITMAP)old;
        (void)old;
        return dibDC_;
    }
    BITMAPINFO& dibinfo() {
        static BITMAPINFO bmi = {};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = dibW;
        bmi.bmiHeader.biHeight = -dibH;
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;
        return bmi;
    }

    double now() override {
        LARGE_INTEGER c;
        QueryPerformanceCounter(&c);
        return (double)(c.QuadPart - qpcStart.QuadPart) / qpcFreq;
    }
    void sleep_ms(int ms) override {
        if (ms > 0) Sleep((DWORD)ms);
    }
    string save_dir() override {
        const char* appdata = getenv("APPDATA");
        string base = appdata ? string(appdata) : string(".");
        return base + "\\CayOcagi";
    }
    string asset_dir() override {
        wchar_t buf[MAX_PATH * 4];
        DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH * 4);
        if (!n) return ".";
        wstring w(buf, n);
        size_t p = w.find_last_of(L"\\/");
        if (p == wstring::npos) return ".";
        w = w.substr(0, p);
        int ln = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
        string s(ln, 0);
        WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), ln, nullptr, nullptr);
        return s;
    }
    void set_fullscreen(bool on) override {
        if (on == fs || !hwnd) return;
        if (on) {
            prevStyle = GetWindowLongW(hwnd, GWL_STYLE);
            prevExStyle = GetWindowLongW(hwnd, GWL_EXSTYLE);
            GetWindowRect(hwnd, &prevRect);
            styleSaved = true;
            SetWindowLongW(hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
            SetWindowLongW(hwnd, GWL_EXSTYLE, prevExStyle & ~(WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE));
            HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
            MONITORINFO mi{sizeof(mi)};
            GetMonitorInfoW(mon, &mi);
            SetWindowPos(hwnd, HWND_TOPMOST, mi.rcMonitor.left, mi.rcMonitor.top,
                         mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
                         SWP_FRAMECHANGED | SWP_NOACTIVATE);
            fs = true;
        } else {
            if (styleSaved) {
                SetWindowLongW(hwnd, GWL_STYLE, prevStyle);
                SetWindowLongW(hwnd, GWL_EXSTYLE, prevExStyle);
                SetWindowPos(hwnd, HWND_NOTOPMOST, prevRect.left, prevRect.top,
                             prevRect.right - prevRect.left, prevRect.bottom - prevRect.top,
                             SWP_FRAMECHANGED | SWP_NOACTIVATE);
            }
            fs = false;
        }
    }
    bool get_fullscreen() override { return fs; }
    void set_window_size(int w, int h) override {
        RECT rc{0, 0, w, h};
        DWORD style = GetWindowLongW(hwnd, GWL_STYLE);
        AdjustWindowRect(&rc, style, FALSE);
        SetWindowPos(hwnd, nullptr, 0, 0, rc.right - rc.left, rc.bottom - rc.top,
                     SWP_NOMOVE | SWP_NOZORDER);
    }

    void emit(const InputEvent& e) { queue.push_back(e); }

    static LRESULT CALLBACK wnd_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
        WinPlatform* self = nullptr;
        if (msg == WM_NCCREATE) {
            auto* cs = (CREATESTRUCTW*)lp;
            self = (WinPlatform*)cs->lpCreateParams;
            SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)self);
        } else {
            self = (WinPlatform*)GetWindowLongPtrW(h, GWLP_USERDATA);
        }
        if (!self) return DefWindowProcW(h, msg, wp, lp);
        InputEvent e;
        switch (msg) {
            case WM_CLOSE:
                PostQuitMessage(0);
                return 0;
            case WM_DESTROY:
                return 0;
            case WM_SIZE: {
                e.type = Ev::Resize;
                e.w = LOWORD(lp);
                e.h = HIWORD(lp);
                if (e.w > 0 && e.h > 0) {
                    self->W = e.w;
                    self->H = e.h;
                    self->emit(e);
                }
                return 0;
            }
            case WM_KILLFOCUS:
                e.type = Ev::FocusOut;
                self->emit(e);
                return 0;
            case WM_MOUSEMOVE:
                self->lastMouse.x = (short)LOWORD(lp);
                self->lastMouse.y = (short)HIWORD(lp);
                self->hasMouse = true;
                return 0;
            case WM_LBUTTONDOWN:
            case WM_RBUTTONDOWN:
            case WM_MBUTTONDOWN: {
                SetCapture(h);
                e.type = Ev::MouseDown;
                e.button = msg == WM_LBUTTONDOWN ? 1 : (msg == WM_RBUTTONDOWN ? 2 : 3);
                e.x = (float)(short)LOWORD(lp);
                e.y = (float)(short)HIWORD(lp);
                self->lastMouse.x = (int)e.x; self->lastMouse.y = (int)e.y;
                self->emit(e);
                return 0;
            }
            case WM_LBUTTONUP:
            case WM_RBUTTONUP:
            case WM_MBUTTONUP: {
                ReleaseCapture();
                e.type = Ev::MouseUp;
                e.button = msg == WM_LBUTTONUP ? 1 : (msg == WM_RBUTTONUP ? 2 : 3);
                e.x = (float)(short)LOWORD(lp);
                e.y = (float)(short)HIWORD(lp);
                self->emit(e);
                return 0;
            }
            case WM_MOUSEWHEEL:
                self->wheelAcc += (float)GET_WHEEL_DELTA_WPARAM(wp) / 120.f;
                return 0;
            case WM_KEYDOWN:
            case WM_SYSKEYDOWN: {
                int k = key_from_vk((int)wp);
                if (k != KEY_NONE) {
                    bool rep = (lp & 0x40000000) != 0;
                    if (!rep) {
                        e.type = Ev::KeyDown;
                        e.key = k;
                        e.x = (float)self->lastMouse.x;
                        e.y = (float)self->lastMouse.y;
                        self->emit(e);
                    }
                }
                return 0;
            }
            case WM_KEYUP:
            case WM_SYSKEYUP: {
                int k = key_from_vk((int)wp);
                if (k != KEY_NONE) {
                    e.type = Ev::KeyUp;
                    e.key = k;
                    self->emit(e);
                }
                return 0;
            }
            case WM_CHAR: {
                if (wp >= 32) {
                    e.type = Ev::Text;
                    e.ch = (uint32_t)wp;
                    self->emit(e);
                }
                return 0;
            }
            case WM_ERASEBKGND:
                return 1;
            default:
                return DefWindowProcW(h, msg, wp, lp);
        }
    }

    // --- ses ---
    bool audio_start(int sample_rate, int channels_, AudioCB cb, void* ud) override {
        if (hwo) return true;
        acb = cb; aud = ud;
        sr = sample_rate; channels = channels_;
        audioThread = CreateThread(nullptr, 0, audio_thread_entry, this, 0, &audioThreadId);
        return audioThread != nullptr;
    }
    void audio_stop() override {
        if (hwo) {
            audioRunning = false;
            waveOutReset(hwo);
            // bekleyen header'lari hazirligini al
            for (int i = 0; i < NBUF; i++)
                if (hdr[i].lpData) waveOutUnprepareHeader(hwo, &hdr[i], sizeof(WAVEHDR));
            waveOutClose(hwo);
            hwo = nullptr;
        }
        if (audioThread) {
            WaitForSingleObject(audioThread, 2000);
            CloseHandle(audioThread);
            audioThread = nullptr;
        }
    }
    static DWORD WINAPI audio_thread_entry(LPVOID p) {
        return ((WinPlatform*)p)->audio_thread();
    }
    DWORD audio_thread() {
        audioThreadId = GetCurrentThreadId();
        WAVEFORMATEX fmt = {};
        fmt.wFormatTag = WAVE_FORMAT_PCM;
        fmt.nChannels = (WORD)channels;
        fmt.nSamplesPerSec = (DWORD)sr;
        fmt.wBitsPerSample = 16;
        fmt.nBlockAlign = (WORD)(channels * 2);
        fmt.nAvgBytesPerSec = fmt.nSamplesPerSec * fmt.nBlockAlign;
        if (waveOutOpen(&hwo, WAVE_MAPPER, &fmt, (DWORD_PTR)audioThreadId, 0, CALLBACK_THREAD) != MMSYSERR_NOERROR) {
            audioRunning = false;
            return 1;
        }
        audioRunning = true;
        mixbuf.resize((size_t)FRAMES * channels);
        for (int i = 0; i < NBUF; i++) {
            pcm[i].assign((size_t)FRAMES * channels, 0);
            ZeroMemory(&hdr[i], sizeof(WAVEHDR));
            hdr[i].lpData = (LPSTR)pcm[i].data();
            hdr[i].dwBufferLength = (DWORD)(pcm[i].size() * sizeof(short));
            waveOutPrepareHeader(hwo, &hdr[i], sizeof(WAVEHDR));
        }
        // ilk doldurma + yazma
        for (int i = 0; i < NBUF; i++) {
            fill_buffer(i);
            waveOutWrite(hwo, &hdr[i], sizeof(WAVEHDR));
        }
        MSG msg;
        while (audioRunning) {
            BOOL r = GetMessage(&msg, nullptr, 0, 0);
            if (r <= 0) break;
            if (msg.message == WOM_DONE) {
                WAVEHDR* h = (WAVEHDR*)msg.lParam;
                int idx = -1;
                for (int i = 0; i < NBUF; i++)
                    if (&hdr[i] == h) idx = i;
                if (idx >= 0 && audioRunning) {
                    fill_buffer(idx);
                    waveOutWrite(hwo, &hdr[idx], sizeof(WAVEHDR));
                }
            }
            DispatchMessage(&msg);
        }
        return 0;
    }
    void fill_buffer(int idx) {
        if (acb) {
            acb(aud, mixbuf.data(), FRAMES, channels);
        } else {
            std::fill(mixbuf.begin(), mixbuf.end(), 0.f);
        }
        short* out = pcm[idx].data();
        size_t n = (size_t)FRAMES * channels;
        for (size_t i = 0; i < n; i++) {
            float v = clampf(mixbuf[i], -1.f, 1.f);
            out[i] = (short)(v * 32000.f);
        }
    }
};

// uygulama girisi (main.cpp tarafindan)
int app_main();

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    return app_main();
}

Platform* create_platform() { return new WinPlatform(); }

#else
#include "platform.h"
// Linux test girisi
int app_main();
int main() { return app_main(); }
Platform* create_platform();
#endif
