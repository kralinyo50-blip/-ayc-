// font.cpp
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb/stb_truetype.h"
#include "font.h"
#include <unordered_map>

static bool read_file_bytes(const string& path, vector<u8>& out) {
    FILE* fp = fopen(path.c_str(), "rb");
    if (!fp) return false;
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    out.resize((size_t)sz);
    size_t rd = fread(out.data(), 1, (size_t)sz, fp);
    fclose(fp);
    return rd == (size_t)sz;
}

float FontLib::FontData::scale_for(int px) const {
    // stbtt_ScaleForPixelHeight: cap+descendant height = px
    stbtt_fontinfo* fi = (stbtt_fontinfo*)stb;
    return stbtt_ScaleForPixelHeight(fi, (float)px);
}

bool FontLib::load(const string& a, const string& b, const string& c, const string& d) {
    const string paths[FONT_COUNT] = {a, b, c, d};
    fonts.resize(FONT_COUNT);
    for (int i = 0; i < FONT_COUNT; i++) {
        if (!read_file_bytes(paths[i], fonts[i].bytes)) {
            fprintf(stderr, "font okunamadi: %s\n", paths[i].c_str());
            return false;
        }
        stbtt_fontinfo* fi = new stbtt_fontinfo();
        if (!stbtt_InitFont(fi, fonts[i].bytes.data(), stbtt_GetFontOffsetForIndex(fonts[i].bytes.data(), 0))) {
            fprintf(stderr, "font hatali: %s\n", paths[i].c_str());
            delete fi;
            return false;
        }
        fonts[i].stb = fi;
    }
    return true;
}

struct GlyphKey {
    int f, px;
    uint32_t cp;
    bool operator==(const GlyphKey& o) const { return f == o.f && px == o.px && cp == o.cp; }
};
struct GlyphKeyHash {
    size_t operator()(const GlyphKey& k) const {
        return ((size_t)k.f * 73856093u) ^ ((size_t)k.px * 19349663u) ^ ((size_t)k.cp * 83492791u);
    }
};
static std::unordered_map<GlyphKey, Glyph, GlyphKeyHash> g_glyphs;

Glyph& FontLib::get_glyph(FontId f, int px, uint32_t cp) const {
    GlyphKey key{(int)f, px, cp};
    auto it = g_glyphs.find(key);
    if (it != g_glyphs.end()) return it->second;
    stbtt_fontinfo* fi = (stbtt_fontinfo*)fonts[f].stb;
    float scale = stbtt_ScaleForPixelHeight(fi, (float)px);
    Glyph g;
    int adv = 0, lsb = 0;
    stbtt_GetCodepointHMetrics(fi, (int)cp, &adv, &lsb);
    g.advance = adv * scale;
    unsigned char* bitmap = nullptr;
    int w = 0, h = 0, xoff = 0, yoff = 0;
    bitmap = stbtt_GetCodepointBitmap(fi, scale, scale, (int)cp, &w, &h, &xoff, &yoff);
    g.w = w; g.h = h; g.bx = xoff; g.by = yoff;
    if (w > 0 && h > 0) {
        g.bmp.init(w, h);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                u8 a = bitmap[y * w + x];
                g.bmp.at(x, y) = ((u32)a << 24) | 0xFFFFFF;
            }
    }
    if (bitmap) stbtt_FreeBitmap(bitmap, nullptr);
    auto res = g_glyphs.emplace(key, std::move(g));
    return res.first->second;
}

float FontLib::height(FontId f, int px) const {
    stbtt_fontinfo* fi = (stbtt_fontinfo*)fonts[f].stb;
    int a, d;
    stbtt_GetFontVMetrics(fi, &a, &d, 0);
    float scale = stbtt_ScaleForPixelHeight(fi, (float)px);
    return (a - d) * scale;
}

static int next_cp(const string& s, int& i) {
    uint32_t cp = 0;
    int len = (int)s.size();
    if (i >= len) return -1;
    utf8_next(s.data(), len, i, cp);
    return (int)cp;
}

float FontLib::measure(FontId f, int px, const string& text) const {
    stbtt_fontinfo* fi = (stbtt_fontinfo*)fonts[f].stb;
    float scale = stbtt_ScaleForPixelHeight(fi, (float)px);
    float w = 0;
    int i = 0;
    int cp;
    while ((cp = next_cp(text, i)) >= 0) {
        if (cp == '\n') continue;
        int adv, lsb;
        stbtt_GetCodepointHMetrics(fi, cp, &adv, &lsb);
        w += adv * scale;
    }
    return w;
}

float FontLib::measure_wrap(FontId f, int px, const string& text, float maxw, int& out_lines) const {
    out_lines = 0;
    float max_line = 0;
    string line;
    float line_w = 0;
    int i = 0, cp;
    string cur_word;
    float cur_w = 0;
    auto flush_word = [&]() {
        if (cur_word.empty()) return;
        if (line_w + (line.empty() ? 0.f : measure(f, px, " ")) + cur_w > maxw && !line.empty()) {
            max_line = maxv(max_line, line_w);
            out_lines++;
            line.clear(); line_w = 0;
        }
        if (!line.empty()) { line += " "; line_w += measure(f, px, " "); }
        line += cur_word; line_w += cur_w;
        cur_word.clear(); cur_w = 0;
    };
    while ((cp = next_cp(text, i)) >= 0) {
        if (cp == '\n') {
            flush_word();
            max_line = maxv(max_line, line_w);
            out_lines++;
            line.clear(); line_w = 0;
            continue;
        }
        if (cp == ' ') { flush_word(); continue; }
        string s;
        // tek karakteri stringe cevir
        char buf[8];
        int n = 0;
        if (cp < 0x80) { buf[n++] = (char)cp; }
        else if (cp < 0x800) { buf[n++] = (char)(0xC0 | (cp >> 6)); buf[n++] = (char)(0x80 | (cp & 0x3F)); }
        else { buf[n++] = (char)(0xE0 | (cp >> 12)); buf[n++] = (char)(0x80 | ((cp >> 6) & 0x3F)); buf[n++] = (char)(0x80 | (cp & 0x3F)); }
        s.assign(buf, n);
        cur_word += s;
        cur_w += measure(f, px, s);
    }
    flush_word();
    max_line = maxv(max_line, line_w);
    out_lines++;
    return max_line;
}

void FontLib::draw(Painter& p, FontId f, int px, float x, float y, const string& text, Color c,
                   int align, float maxw, int line_gap) const {
    stbtt_fontinfo* fi = (stbtt_fontinfo*)fonts[f].stb;
    float scale = stbtt_ScaleForPixelHeight(fi, (float)px);
    int a, d;
    stbtt_GetFontVMetrics(fi, &a, &d, 0);
    float baseline = a * scale;
    float lh = height(f, px) + line_gap;

    // satirlara bol
    vector<string> lines;
    {
        string cur;
        for (char ch : text) {
            if (ch == '\n') { lines.push_back(cur); cur.clear(); }
            else cur += ch;
        }
        lines.push_back(cur);
    }
    float yy = y;
    for (const string& ln : lines) {
        float w = measure(f, px, ln);
        float xx = x;
        if (align == 1) xx = x - w * 0.5f;
        else if (align == 2) xx = x - w;
        (void)maxw;
        int i = 0, cp;
        float pen = xx;
        while ((cp = next_cp(ln, i)) >= 0) {
            if (cp == ' ') {
                int adv, lsb;
                stbtt_GetCodepointHMetrics(fi, cp, &adv, &lsb);
                pen += adv * scale;
                continue;
            }
            Glyph& g = get_glyph(f, px, (uint32_t)cp);
            if (g.w > 0) {
                float gx = pen + g.bx;
                float gy = yy + baseline + g.by;
                // alfa maskesini renkle birlestir
                int x0 = (int)floorf(gx), y0 = (int)floorf(gy);
                for (int gyi = 0; gyi < g.h; gyi++) {
                    for (int gxi = 0; gxi < g.w; gxi++) {
                        u32 m = g.bmp.at(gxi, gyi);
                        u8 ma = (u8)(m >> 24);
                        if (!ma) continue;
                        p.put(x0 + gxi, y0 + gyi, c, ma / 255.f);
                    }
                }
            }
            pen += g.advance;
        }
        yy += lh;
    }
}

float FontLib::draw_wrapped(Painter& p, FontId f, int px, float x, float y, float maxw, const string& text, Color c,
                            int align, int line_gap) const {
    stbtt_fontinfo* fi = (stbtt_fontinfo*)fonts[f].stb;
    float scale = stbtt_ScaleForPixelHeight(fi, (float)px);
    int a, d;
    stbtt_GetFontVMetrics(fi, &a, &d, 0);
    float baseline = a * scale;
    float lh = height(f, px) + line_gap;

    float yy = y;
    string line;
    float line_w = 0;
    string word;
    float word_w = 0;
    int i = 0, cp;
    auto flush_line = [&]() {
        float w = measure(f, px, line);
        float xx = x;
        if (align == 1) xx = x - w * 0.5f;
        else if (align == 2) xx = x - w;
        draw(p, f, px, xx, yy, line, c, 0, 0, line_gap);
        yy += lh;
        line.clear(); line_w = 0;
    };
    auto flush_word = [&]() {
        if (word.empty()) return;
        float add = word_w + (line.empty() ? 0.f : measure(f, px, " "));
        if (line_w + add > maxw && !line.empty()) flush_line();
        if (!line.empty()) { line += " "; line_w += measure(f, px, " "); }
        line += word; line_w += word_w;
        word.clear(); word_w = 0;
    };
    while ((cp = next_cp(text, i)) >= 0) {
        if (cp == '\n') { flush_word(); flush_line(); continue; }
        if (cp == ' ') { flush_word(); continue; }
        char buf[8];
        int n = 0;
        if (cp < 0x80) buf[n++] = (char)cp;
        else if (cp < 0x800) { buf[n++] = (char)(0xC0 | (cp >> 6)); buf[n++] = (char)(0x80 | (cp & 0x3F)); }
        else { buf[n++] = (char)(0xE0 | (cp >> 12)); buf[n++] = (char)(0x80 | ((cp >> 6) & 0x3F)); buf[n++] = (char)(0x80 | (cp & 0x3F)); }
        string s(buf, n);
        word += s;
        word_w += measure(f, px, s);
    }
    flush_word();
    if (!line.empty()) flush_line();
    return yy - y;
}
