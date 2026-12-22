// audio.cpp
#include "audio.h"
#include "fileio.h"
#include <mutex>
#include <cstdint>

static const int MIX_RATE = 44100;

// --- WAV okuma (PCM16 / PCM8 / float32, mono->mono, ornekleyici) ---
static bool load_wav_file(const string& path, vector<float>& out, int& rate) {
    string bytes;
    if (!read_text_file(path, bytes)) return false;
    if (bytes.size() < 44) return false;
    const u8* d = (const u8*)bytes.data();
    if (memcmp(d, "RIFF", 4) != 0 || memcmp(d + 8, "WAVE", 4) != 0) return false;
    size_t i = 12;
    int channels = 0, bits = 0, format = 0;
    const u8* data = nullptr;
    size_t data_len = 0;
    rate = 0;
    while (i + 8 <= bytes.size()) {
        char id[5] = {0};
        memcpy(id, d + i, 4);
        u32 sz = (u32)d[i + 4] | ((u32)d[i + 5] << 8) | ((u32)d[i + 6] << 16) | ((u32)d[i + 7] << 24);
        i += 8;
        if (i + sz > bytes.size()) sz = (u32)(bytes.size() - i);
        if (memcmp(id, "fmt ", 4) == 0 && sz >= 16) {
            format = d[i] | (d[i + 1] << 8);
            channels = d[i + 2] | (d[i + 3] << 8);
            rate = d[i + 4] | (d[i + 5] << 8) | (d[i + 6] << 16) | (d[i + 7] << 24);
            bits = d[i + 14] | (d[i + 15] << 8);
        } else if (memcmp(id, "data", 4) == 0) {
            data = d + i;
            data_len = sz;
        }
        i += sz + (sz & 1);
    }
    if (!data || !rate || !channels) return false;
    // ornekleri oku -> mono float (ham rate)
    vector<float> raw;
    if (format == 1 && bits == 16) {
        size_t n = data_len / 2;
        raw.resize(n);
        for (size_t k = 0; k < n; k++) {
            int16_t v = (int16_t)(data[k * 2] | (data[k * 2 + 1] << 8));
            raw[k] = v / 32768.f;
        }
    } else if (format == 1 && bits == 8) {
        raw.resize(data_len);
        for (size_t k = 0; k < data_len; k++) raw[k] = (data[k] - 128) / 128.f;
    } else if (format == 3 && bits == 32) {
        size_t n = data_len / 4;
        raw.resize(n);
        memcpy(raw.data(), data, n * 4);
    } else {
        return false;
    }
    // kanallari birlestir
    if (channels > 1) {
        size_t frames = raw.size() / channels;
        vector<float> m(frames);
        for (size_t f = 0; f < frames; f++) {
            float s = 0;
            for (int c = 0; c < channels; c++) s += raw[f * channels + c];
            m[f] = s / channels;
        }
        raw.swap(m);
    }
    // 44100'e ornekle
    if (rate != MIX_RATE) {
        double ratio = (double)rate / MIX_RATE;
        size_t nout = (size_t)((raw.size() / ratio)) + 1;
        vector<float> res(nout);
        for (size_t k = 0; k < nout; k++) {
            double src = k * ratio;
            size_t i0 = (size_t)src;
            size_t i1 = minv(i0 + 1, raw.size() - 1);
            float t = (float)(src - i0);
            res[k] = raw[i0] * (1 - t) + raw[i1] * t;
        }
        raw.swap(res);
    }
    out.swap(raw);
    return true;
}

bool AudioEngine::load(const string& dir) {
    sounds.resize(SFX_COUNT + AMB_COUNT);
    char buf[256];
    for (int i = 0; i < SFX_COUNT; i++) {
        snprintf(buf, sizeof buf, "%s/sfx_%d.wav", dir.c_str(), i);
        int r = 0;
        if (load_wav_file(buf, sounds[i].s, r)) sounds[i].ok = true;
    }
    for (int i = 0; i < AMB_COUNT; i++) {
        snprintf(buf, sizeof buf, "%s/amb_%d.wav", dir.c_str(), i);
        int r = 0;
        if (load_wav_file(buf, sounds[i + SFX_COUNT].s, r)) sounds[i + SFX_COUNT].ok = true;
    }
    if (!mtx) mtx = new std::mutex();
    return true;
}

void AudioEngine::set_volumes(float m, float s, float a) {
    std::lock_guard<std::mutex> g(*mtx);
    master = m; sfx_vol = s; amb_vol = a;
}

void AudioEngine::play(int sfx, float vol, float pitch) {
    if (!mtx || sfx < 0 || sfx >= SFX_COUNT) return;
    std::lock_guard<std::mutex> g(*mtx);
    if (!sounds[sfx].ok) return;
    // ayni sfx'ten en fazla 4 es zamanli
    int cnt = 0;
    for (auto& v : voices)
        if (!v.ambience && v.snd == &sounds[sfx] && !v.dead) cnt++;
    if (cnt >= 4) return;
    Voice v;
    v.snd = &sounds[sfx];
    v.pos = 0;
    v.step = clampf(pitch, 0.25f, 4.f);
    v.vol = vol;
    v.target = vol;
    v.one_shot = true;
    voices.push_back(v);
}

void AudioEngine::set_ambience(int amb, float vol) {
    if (!mtx) return;
    std::lock_guard<std::mutex> g(*mtx);
    if (amb < 0) {
        for (auto& v : voices)
            if (v.ambience) v.target = 0;
        return;
    }
    if (amb >= AMB_COUNT || !sounds[amb + SFX_COUNT].ok) return;
    // mevcut ayni ambience'i bul
    for (auto& v : voices) {
        if (v.ambience && v.amb_id == amb) {
            v.target = vol;
            return;
        }
    }
    Voice v;
    v.snd = &sounds[amb + SFX_COUNT];
    v.pos = 0;
    v.step = 1;
    v.vol = 0.001f;
    v.target = vol;
    v.loop = true;
    v.ambience = true;
    v.amb_id = amb;
    voices.push_back(v);
}

void AudioEngine::mix(float* out, int frames, int channels) {
    for (int i = 0; i < frames * channels; i++) out[i] = 0.f;
    if (!mtx) return;
    std::lock_guard<std::mutex> g(*mtx);
    for (auto& v : voices) {
        if (v.dead || !v.snd || v.snd->s.empty()) continue;
        const vector<float>& s = v.snd->s;
        float target_eff = (v.ambience ? amb_vol : sfx_vol) * v.target * master;
        // fade
        float frate = v.ambience ? 0.008f : 1.f;
        if (v.vol < target_eff) v.vol = minv(target_eff, v.vol + frate);
        else if (v.vol > target_eff) v.vol = maxv(0.f, v.vol - frate);
        if (!v.ambience && v.one_shot) v.vol = v.target * sfx_vol * master;
        if (v.vol <= 0.0001f && v.target <= 0.f) { v.dead = true; continue; }
        float gl0 = v.pan > 0 ? (1.f - v.pan) : 1.f;
        float gr0 = v.pan < 0 ? (1.f + v.pan) : 1.f;
        for (int f = 0; f < frames; f++) {
            size_t idx = (size_t)v.pos;
            if (idx >= s.size()) {
                if (v.loop) {
                    v.pos -= (double)s.size();
                    idx = (size_t)v.pos;
                    if (idx >= s.size()) { v.pos = 0; idx = 0; }
                } else {
                    v.dead = true;
                    break;
                }
            }
            float sm = s[idx] * v.vol;
            if (channels == 1) out[f] += sm;
            else {
                out[f * 2] += sm * gl0;
                out[f * 2 + 1] += sm * gr0;
            }
            v.pos += v.step;
        }
    }
    // kis
    for (int i = 0; i < frames * channels; i++) out[i] = clampf(out[i], -1.f, 1.f);
    // olumu temizle (cagiran thread disindan dokunulmaz - sadece kilitleyerek)
    voices.erase(std::remove_if(voices.begin(), voices.end(), [](const Voice& v) { return v.dead; }), voices.end());
}

void AudioEngine::stop_all() {
    if (!mtx) return;
    std::lock_guard<std::mutex> g(*mtx);
    voices.clear();
}
