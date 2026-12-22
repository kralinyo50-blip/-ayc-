// util.h - yardimci siniflar
#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdio>

typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int32_t  i32;
typedef uint64_t u64;

using std::string;
using std::vector;

template <class T> inline T clampv(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline int   clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float smoothstepf(float e0, float e1, float x) {
    float t = clampf((x - e0) / (e1 - e0), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}
inline int   absi(int v) { return v < 0 ? -v : v; }
inline float len2f(float x, float y) { return std::sqrt(x * x + y * y); }

// Hizli deterministik RNG (xorshift128+)
struct RNG {
    u64 s0, s1;
    RNG(u64 seed = 0x9E3779B97F4A7C15ull) { seed_rng(seed); }
    void seed_rng(u64 seed) {
        s0 = seed ? seed : 1;
        s1 = 0x9E3779B97F4A7C15ull ^ (s0 << 13);
        for (int i = 0; i < 8; i++) next();
    }
    u64 next() {
        u64 x = s0, y = s1;
        s0 = y;
        x ^= x << 23;
        s1 = x ^ y ^ (x >> 17) ^ (y >> 26);
        return s1 + y;
    }
    int range(int lo, int hi) { // [lo, hi]
        if (hi <= lo) return lo;
        return lo + (int)(next() % (u64)(hi - lo + 1));
    }
    float f01() { return (float)(next() >> 40) / (float)(1 << 24); }
    float rangef(float lo, float hi) { return lo + f01() * (hi - lo); }
    bool chance(float p) { return f01() < p; }
    template <class T> T pick(const vector<T>& v) { return v[(size_t)(next() % v.size())]; }
    int weighted(const vector<float>& w) {
        float sum = 0; for (float x : w) sum += x;
        float r = f01() * sum;
        for (size_t i = 0; i < w.size(); i++) { r -= w[i]; if (r <= 0) return (int)i; }
        return (int)w.size() - 1;
    }
};

// UTF-8: bir sonraki kod noktasini oku
inline int utf8_next(const char* s, int len, int& i, uint32_t& cp) {
    if (i >= len) return 0;
    u8 c = (u8)s[i];
    if (c < 0x80) { cp = c; i++; return 1; }
    int extra = 0;
    if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; extra = 1; }
    else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; extra = 2; }
    else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; extra = 3; }
    else { i++; cp = '?'; return 1; }
    i++;
    for (int k = 0; k < extra && i < len; k++) {
        u8 cc = (u8)s[i];
        if ((cc & 0xC0) != 0x80) break;
        cp = (cp << 6) | (cc & 0x3F);
        i++;
    }
    return 1;
}
inline int utf8_len(const string& s) {
    int i = 0, n = 0; uint32_t cp;
    while (utf8_next(s.data(), (int)s.size(), i, cp)) n++;
    return n;
}
// Kelime atlamak icin: kelimenin byte uzunlugunu dondur (kelime icindeki bosluksuz kisim)
inline size_t word_len(const string& s, size_t pos) {
    size_t e = pos;
    while (e < s.size() && s[e] != ' ' && s[e] != '\n') e++;
    return e - pos;
}

// Para: 12345 -> "12.345 ₺"
inline string money_str(long long v) {
    bool neg = v < 0;
    unsigned long long a = (unsigned long long)(neg ? -v : v);
    string digits = std::to_string(a);
    string out;
    int cnt = 0;
    for (int i = (int)digits.size() - 1; i >= 0; i--) {
        out.push_back(digits[i]);
        cnt++;
        if (cnt % 3 == 0 && i > 0) out.push_back('.');
    }
    std::reverse(out.begin(), out.end());
    if (neg) out = "-" + out;
    return out + " \xE2\x82\xBA"; // ₺
}
inline string int_str(long long v) {
    char buf[32]; snprintf(buf, sizeof buf, "%lld", v); return string(buf);
}
inline string fixed_str(double v, int decimals) {
    char buf[64];
    snprintf(buf, sizeof buf, "%.*f", decimals, v);
    return string(buf);
}
inline string lower_tr(const string& s) {
    string r = s;
    for (char& c : r) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    // Turkce buyuk harfler
    const char* up = "\xC4\xB0\xC4\xB1\xC5\x9E\xC3\x9C\xC4\x9E\xC3\x87"; // İ ı Ş Ü Ğ Ç (UTF-8 ciftleri)
    (void)up;
    return r;
}

template <class T> inline T minv(T a, T b) { return a < b ? a : b; }
template <class T> inline T maxv(T a, T b) { return a > b ? a : b; }
