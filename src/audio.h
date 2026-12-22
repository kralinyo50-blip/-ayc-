// audio.h - yazilim ses mikseri + WAV yukleme
#pragma once
#include "data.h"
#include <mutex>

class AudioEngine {
public:
    bool load(const string& dir); // dir: assets/audio (id adlari: sfx_0.wav, amb_0.wav vb.)
    void set_volumes(float master, float sfx_vol, float amb_vol);
    void play(int sfx, float vol = 1.f, float pitch = 1.f); // pitch: 0.5..2 (ornekleme orani)
    void set_ambience(int amb, float vol = 1.f);            // capraz gecisli, -1 = hepsini kes
    void mix(float* out, int frames, int channels);         // ses thread'inden
    void stop_all();
    int ok_count() const { int n = 0; for (const auto& s : sounds) if (s.ok) n++; return n; }

private:
    struct Sound {
        vector<float> s; // mono, 44100
        bool ok = false;
    };
    struct Voice {
        const Sound* snd = nullptr;
        double pos = 0;
        double step = 1;
        float vol = 1, target = 1;
        float pan = 0; // -1..1
        bool loop = false;
        bool one_shot = false;
        bool ambience = false;
        int amb_id = -1;
        bool dead = false;
    };
    vector<Sound> sounds;
    vector<Voice> voices;
    float master = 1, sfx_vol = 1, amb_vol = 1;
    std::mutex* mtx = nullptr;
    bool started = false;
};
