// font.h - TTF font yukleme, olcum ve cizim (stb_truetype)
#pragma once
#include "util.h"
#include "render.h"

enum FontId { FONT_REG = 0, FONT_MED = 1, FONT_SEMI = 2, FONT_BOLD = 3, FONT_COUNT };

struct Glyph {
    int w = 0, h = 0;
    int bx = 0, by = 0;       // bitmap ofseti (sol ust, asagi artan)
    float advance = 0;
    Image bmp;                 // alfa maskesi (a = kaplama)
};

class FontLib {
public:
    bool load(const string& regPath, const string& medPath, const string& semiPath, const string& boldPath);
    // px: yukseklik (font piksel yuksekligi)
    float measure(FontId f, int px, const string& text) const;
    float measure_wrap(FontId f, int px, const string& text, float maxw, int& out_lines) const; // kelime kirma ile
    void draw(Painter& p, FontId f, int px, float x, float y, const string& text, Color c,
              int align = 0, float maxw = 0, int line_gap = 0) const; // align: 0 sol, 1 orta, 2 sag
    // maxw>0 ise kelime kirar, donen deger toplam yukseklik
    float draw_wrapped(Painter& p, FontId f, int px, float x, float y, float maxw, const string& text, Color c,
                       int align = 0, int line_gap = 0) const;
    float height(FontId f, int px) const; // satir yuksekligi

private:
    struct FontData {
        vector<u8> bytes;
        void* stb = nullptr;
        float scale_for(int px) const;
    };
    vector<FontData> fonts;
    mutable vector<Glyph> glyphs; // cache (stb degil)
    mutable vector<int> g_font, g_px;
    mutable vector<uint32_t> g_cp;
    Glyph& get_glyph(FontId f, int px, uint32_t cp) const;
};
