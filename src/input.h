// input.h - cerceve bazli girdi durumu (platform olaylarindan uretilir)
#pragma once
#include "platform.h"

struct Input {
    float mx = 0, my = 0;
    bool lmb = false, rmb = false;
    bool lmb_pressed = false, rmb_pressed = false;
    float wheel = 0;
    bool key_down[512] = {false};
    bool key_pressed[512] = {false};

    void begin_frame() {
        lmb_pressed = false;
        rmb_pressed = false;
        wheel = 0;
        for (int i = 0; i < 512; i++) key_pressed[i] = false;
    }
    void apply(const InputEvent& e) {
        switch (e.type) {
            case Ev::MouseMove:
                mx = e.x;
                my = e.y;
                break;
            case Ev::MouseDown:
                if (e.button == 1) { lmb = true; lmb_pressed = true; }
                if (e.button == 2) { rmb = true; rmb_pressed = true; }
                mx = e.x;
                my = e.y;
                break;
            case Ev::MouseUp:
                if (e.button == 1) lmb = false;
                if (e.button == 2) rmb = false;
                mx = e.x;
                my = e.y;
                break;
            case Ev::Wheel:
                wheel += e.wheel;
                break;
            case Ev::KeyDown:
                if (e.key >= 0 && e.key < 512) { key_down[e.key] = true; key_pressed[e.key] = true; }
                break;
            case Ev::KeyUp:
                if (e.key >= 0 && e.key < 512) key_down[e.key] = false;
                break;
            case Ev::FocusOut:
                lmb = rmb = false;
                for (int i = 0; i < 512; i++) key_down[i] = false;
                break;
            default: break;
        }
    }
};
