// render.h - yazilim rasterizer (portable, platform bagimsiz)
#pragma once
#include "util.h"

struct Color {
    u8 r = 0, g = 0, b = 0, a = 255;
    Color() {}
    Color(int R, int G, int B, int A = 255) : r((u8)R), g((u8)G), b((u8)B), a((u8)A) {}
    static Color rgb(int R, int G, int B) { return Color(R, G, B, 255); }
    static Color rgba(int R, int G, int B, int A) { return Color(R, G, B, A); }
    static Color hex(u32 h) { return Color((int)((h >> 16) & 255), (int)((h >> 8) & 255), (int)(h & 255), 255); }
    static Color hexa(u32 h, int A) { Color c = hex(h); c.a = (u8)A; return c; }
    u32 pack() const { return ((u32)a << 24) | ((u32)r << 16) | ((u32)g << 8) | b; }
    Color with_alpha(int A) const { return Color(r, g, b, A); }
    Color mix(Color o, float t) const {
        return Color((int)lerpf(r, o.r, t), (int)lerpf(g, o.g, t), (int)lerpf(b, o.b, t), (int)lerpf(a, o.a, t));
    }
    Color scaled(float k) const {
        return Color((int)clampf(r * k, 0, 255), (int)clampf(g * k, 0, 255), (int)clampf(b * k, 0, 255), a);
    }
};

struct Vec2 {
    float x = 0, y = 0;
    Vec2() {}
    Vec2(float X, float Y) : x(X), y(Y) {}
};

struct Image {
    int w = 0, h = 0;
    vector<u32> px; // 0xAARRGGBB (dogru alfa)
    Image() {}
    Image(int W, int H) { init(W, H); }
    void init(int W, int H) {
        w = W; h = H;
        px.assign((size_t)W * H, 0);
    }
    void resize_keep(int W, int H) {
        vector<u32> np((size_t)W * H, 0);
        int cw = minv(w, W), ch = minv(h, H);
        for (int y = 0; y < ch; y++)
            memcpy(&np[(size_t)y * W], &px[(size_t)y * w], (size_t)cw * 4);
        w = W; h = H; px = std::move(np);
    }
    u32& at(int x, int y) { return px[(size_t)y * w + x]; }
    u32 at(int x, int y) const { return px[(size_t)y * w + x]; }
    void clear_to(u32 c) { for (u32& p : px) p = c; }
    void fill(Color c) { clear_to(c.pack()); }
};

// kaynak-ustu birlesme
inline u32 blend_px(u32 dst, u32 src) {
    u32 sa = (src >> 24) & 0xFF;
    if (sa == 255) return src;
    if (sa == 0) return dst;
    u32 ia = 255 - sa;
    u32 sr = (src >> 16) & 0xFF, sg = (src >> 8) & 0xFF, sb = src & 0xFF;
    u32 dr = (dst >> 16) & 0xFF, dg = (dst >> 8) & 0xFF, db = dst & 0xFF;
    u32 r = (sr * sa + dr * ia + 127) / 255;
    u32 g = (sg * sa + dg * ia + 127) / 255;
    u32 b = (sb * sa + db * ia + 127) / 255;
    u32 a = sa + ((dst >> 24) & 0xFF) * ia / 255;
    return (a << 24) | (r << 16) | (g << 8) | b;
}

// alpha'li renk ile birlestir (coverage 0..1)
inline u32 blend_cov(u32 dst, Color c, float cov) {
    if (cov <= 0.f) return dst;
    float aa = cov * (c.a / 255.f);
    if (aa >= 0.999f) return c.pack();
    int ia = (int)((1.f - aa) * 255.f + 0.5f);
    int sa = (int)(aa * 255.f + 0.5f);
    u32 dr = (dst >> 16) & 0xFF, dg = (dst >> 8) & 0xFF, db = dst & 0xFF;
    u32 r = ((u32)c.r * sa + dr * (u32)ia + 127) / 255;
    u32 g = ((u32)c.g * sa + dg * (u32)ia + 127) / 255;
    u32 b = ((u32)c.b * sa + db * (u32)ia + 127) / 255;
    u32 na = sa + ((dst >> 24) & 0xFF) * ia / 255;
    return (na << 24) | (r << 16) | (g << 8) | b;
}

struct Painter {
    Image* img = nullptr;
    int clipX = 0, clipY = 0, clipW = 0, clipH = 0;
    float ox = 0, oy = 0; // dunya offset (ekrana cevirme) - scene icin

    void begin(Image& t) {
        img = &t;
        clipX = 0; clipY = 0; clipW = t.w; clipH = t.h;
    }
    void set_clip(int x, int y, int w, int h) {
        if (!img) return;
        int x0 = clampi(x, 0, img->w), y0 = clampi(y, 0, img->h);
        int x1 = clampi(x + w, 0, img->w), y1 = clampi(y + h, 0, img->h);
        clipX = x0; clipY = y0; clipW = x1 - x0; clipH = y1 - y0;
    }
    void reset_clip() {
        if (!img) return;
        clipX = 0; clipY = 0; clipW = img->w; clipH = img->h;
    }
    bool in_clip(int x, int y) const {
        return x >= clipX && y >= clipY && x < clipX + clipW && y < clipY + clipH;
    }
    void put(int x, int y, Color c, float cov = 1.f) {
        if (!in_clip(x, y)) return;
        u32& d = img->at(x, y);
        if (c.a == 255 && cov >= 0.999f) { d = c.pack(); return; }
        d = blend_cov(d, c, cov);
    }
    void clear(Color c) {
        if (!img) return;
        u32 p = c.pack();
        for (int y = 0; y < img->h; y++)
            for (int x = 0; x < img->w; x++) img->at(x, y) = p;
    }

    // ---- SDF tabanli sekiller (AA'li) ----
    static float sd_round_rect(float px, float py, float x, float y, float w, float h, float r) {
        r = clampf(r, 0.f, minv(w, h) * 0.5f);
        float cx = x + w * 0.5f, cy = y + h * 0.5f;
        float hw = w * 0.5f - r, hh = h * 0.5f - r;
        float qx = fabsf(px - cx) - hw;
        float qy = fabsf(py - cy) - hh;
        float mx = maxf(0.f, qx), my = maxf(0.f, qy);
        return sqrtf(mx * mx + my * my) + minf(maxf(qx, qy), 0.f) - r;
    }
    static float maxf(float a, float b) { return a > b ? a : b; }
    static float minf(float a, float b) { return a < b ? a : b; }

    void fill_round_rect(float x, float y, float w, float h, float r, Color c) {
        if (!img || w <= 0 || h <= 0) return;
        int x0 = (int)floorf(x) - 2, x1 = (int)ceilf(x + w) + 2;
        int y0 = (int)floorf(y) - 2, y1 = (int)ceilf(y + h) + 2;
        x0 = maxv(x0, clipX); y0 = maxv(y0, clipY);
        x1 = minv(x1, clipX + clipW); y1 = minv(y1, clipY + clipH);
        for (int py = y0; py < y1; py++) {
            for (int px = x0; px < x1; px++) {
                float d = sd_round_rect(px + 0.5f, py + 0.5f, x, y, w, h, r);
                float cov = clampf(0.5f - d, 0.f, 1.f);
                if (cov > 0.f) put(px, py, c, cov);
            }
        }
    }
    void stroke_round_rect(float x, float y, float w, float h, float r, float thick, Color c) {
        if (!img) return;
        int x0 = (int)floorf(x - thick) - 2, x1 = (int)ceilf(x + w + thick) + 2;
        int y0 = (int)floorf(y - thick) - 2, y1 = (int)ceilf(y + h + thick) + 2;
        x0 = maxv(x0, clipX); y0 = maxv(y0, clipY);
        x1 = minv(x1, clipX + clipW); y1 = minv(y1, clipY + clipH);
        float inner = thick * 0.5f;
        for (int py = y0; py < y1; py++) {
            for (int px = x0; px < x1; px++) {
                float d = sd_round_rect(px + 0.5f, py + 0.5f, x, y, w, h, r);
                float cov = clampf(inner - fabsf(d), 0.f, 1.f);
                if (cov > 0.f) put(px, py, c, cov);
            }
        }
    }
    // dikey degrade icinde yuvarlatilmis dikdortgen
    void grad_round_rect(float x, float y, float w, float h, float r, Color top, Color bot) {
        if (!img || w <= 0 || h <= 0) return;
        int x0 = (int)floorf(x) - 2, x1 = (int)ceilf(x + w) + 2;
        int y0 = (int)floorf(y) - 2, y1 = (int)ceilf(y + h) + 2;
        x0 = maxv(x0, clipX); y0 = maxv(y0, clipY);
        x1 = minv(x1, clipX + clipW); y1 = minv(y1, clipY + clipH);
        for (int py = y0; py < y1; py++) {
            float t = clampf((py + 0.5f - y) / maxf(h, 1.f), 0.f, 1.f);
            Color col = top.mix(bot, t);
            for (int px = x0; px < x1; px++) {
                float d = sd_round_rect(px + 0.5f, py + 0.5f, x, y, w, h, r);
                float cov = clampf(0.5f - d, 0.f, 1.f);
                if (cov > 0.f) put(px, py, col, cov);
            }
        }
    }
    void fill_rect(float x, float y, float w, float h, Color c) {
        fill_round_rect(x, y, w, h, 0.f, c);
    }
    void stroke_rect(float x, float y, float w, float h, float thick, Color c) {
        stroke_round_rect(x, y, w, h, 0.f, thick, c);
    }
    void fill_ellipse(float cx, float cy, float rx, float ry, Color c) {
        if (!img || rx <= 0 || ry <= 0) return;
        int x0 = (int)floorf(cx - rx) - 2, x1 = (int)ceilf(cx + rx) + 2;
        int y0 = (int)floorf(cy - ry) - 2, y1 = (int)ceilf(cy + ry) + 2;
        x0 = maxv(x0, clipX); y0 = maxv(y0, clipY);
        x1 = minv(x1, clipX + clipW); y1 = minv(y1, clipY + clipH);
        float minr = minf(rx, ry);
        for (int py = y0; py < y1; py++) {
            for (int px = x0; px < x1; px++) {
                float nx = (px + 0.5f - cx) / rx, ny = (py + 0.5f - cy) / ry;
                float dd = sqrtf(nx * nx + ny * ny) - 1.f;
                float d = dd * minr;
                float cov = clampf(0.5f - d, 0.f, 1.f);
                if (cov > 0.f) put(px, py, c, cov);
            }
        }
    }
    void stroke_ellipse(float cx, float cy, float rx, float ry, float thick, Color c) {
        if (!img) return;
        int x0 = (int)floorf(cx - rx - thick) - 2, x1 = (int)ceilf(cx + rx + thick) + 2;
        int y0 = (int)floorf(cy - ry - thick) - 2, y1 = (int)ceilf(cy + ry + thick) + 2;
        x0 = maxv(x0, clipX); y0 = maxv(y0, clipY);
        x1 = minv(x1, clipX + clipW); y1 = minv(y1, clipY + clipH);
        float minr = minf(rx, ry);
        float inner = thick * 0.5f;
        for (int py = y0; py < y1; py++) {
            for (int px = x0; px < x1; px++) {
                float nx = (px + 0.5f - cx) / rx, ny = (py + 0.5f - cy) / ry;
                float d = (sqrtf(nx * nx + ny * ny) - 1.f) * minr;
                float cov = clampf(inner - fabsf(d), 0.f, 1.f);
                if (cov > 0.f) put(px, py, c, cov);
            }
        }
    }
    void fill_circle(float cx, float cy, float r, Color c) { fill_ellipse(cx, cy, r, r, c); }
    void stroke_circle(float cx, float cy, float r, float thick, Color c) { stroke_ellipse(cx, cy, r, r, thick, c); }

    void line(float x1, float y1, float x2, float y2, float thick, Color c) {
        if (!img) return;
        float minx = minf(x1, x2) - thick, maxx = maxf(x1, x2) + thick;
        float miny = minf(y1, y2) - thick, maxy = maxf(y1, y2) + thick;
        int ix0 = (int)floorf(minx), ix1 = (int)ceilf(maxx);
        int iy0 = (int)floorf(miny), iy1 = (int)ceilf(maxy);
        ix0 = maxv(ix0, clipX); iy0 = maxv(iy0, clipY);
        ix1 = minv(ix1, clipX + clipW); iy1 = minv(iy1, clipY + clipH);
        float dx = x2 - x1, dy = y2 - y1;
        float len2 = dx * dx + dy * dy;
        float inner = thick * 0.5f;
        for (int py = iy0; py < iy1; py++) {
            for (int px = ix0; px < ix1; px++) {
                float qx = px + 0.5f - x1, qy = py + 0.5f - y1;
                float t = len2 > 0 ? clampf((qx * dx + qy * dy) / len2, 0.f, 1.f) : 0.f;
                float ex = qx - dx * t, ey = qy - dy * t;
                float d = sqrtf(ex * ex + ey * ey);
                float cov = clampf(inner - (d - 0.5f), 0.f, 1.f);
                if (cov > 0.f) put(px, py, c, cov);
            }
        }
    }
    void fill_poly(const vector<Vec2>& pts, Color c) {
        if (!img || pts.size() < 3) return;
        float minx = 1e9f, maxx = -1e9f, miny = 1e9f, maxy = -1e9f;
        for (auto& p : pts) { minx = minf(minx, p.x); maxx = maxf(maxx, p.x); miny = minf(miny, p.y); maxy = maxf(maxy, p.y); }
        int x0 = maxv((int)floorf(minx), clipX), x1 = minv((int)ceilf(maxx), clipX + clipW);
        int y0 = maxv((int)floorf(miny), clipY), y1 = minv((int)ceilf(maxy), clipY + clipH);
        const float SS = 2.f; // 2x2 supersample
        for (int py = y0; py < y1; py++) {
            for (int px = x0; px < x1; px++) {
                int hits = 0;
                for (int sy = 0; sy < 2; sy++) {
                    for (int sx = 0; sx < 2; sx++) {
                        float fx = px + 0.25f + sx * 0.5f, fy = py + 0.25f + sy * 0.5f;
                        bool inside = false;
                        for (size_t i = 0, j = pts.size() - 1; i < pts.size(); j = i++) {
                            const Vec2& a = pts[i], &b = pts[j];
                            if (((a.y > fy) != (b.y > fy)) &&
                                (fx < (b.x - a.x) * (fy - a.y) / (b.y - a.y) + a.x))
                                inside = !inside;
                        }
                        if (inside) hits++;
                    }
                }
                if (hits) put(px, py, c, hits / 4.f);
            }
        }
    }
    void stroke_poly(const vector<Vec2>& pts, float thick, Color c, bool closed = true) {
        if (pts.size() < 2) return;
        for (size_t i = 0; i + 1 < pts.size(); i++)
            line(pts[i].x, pts[i].y, pts[i + 1].x, pts[i + 1].y, thick, c);
        if (closed && pts.size() > 2)
            line(pts.back().x, pts.back().y, pts.front().x, pts.front().y, thick, c);
    }

    // ---- gorsel yerlestirme ----
    void blit(const Image& src, float dx, float dy, float dw, float dh, float alpha = 1.f, bool flip_x = false) {
        if (!img || src.w <= 0 || src.h <= 0 || dw <= 0 || dh <= 0 || alpha <= 0.f) return;
        int x0 = (int)floorf(dx), x1 = (int)ceilf(dx + dw);
        int y0 = (int)floorf(dy), y1 = (int)ceilf(dy + dh);
        x0 = maxv(x0, clipX); y0 = maxv(y0, clipY);
        x1 = minv(x1, clipX + clipW); y1 = minv(y1, clipY + clipH);
        float sx = src.w / dw, sy = src.h / dh;
        bool plain = alpha >= 0.999f;
        for (int py = y0; py < y1; py++) {
            float v = (py + 0.5f - dy) * sy;
            int syi = clampi((int)v, 0, src.h - 1);
            const u32* srow = &src.px[(size_t)syi * src.w];
            for (int px = x0; px < x1; px++) {
                float u = (px + 0.5f - dx) * sx;
                int sxi = clampi((int)u, 0, src.w - 1);
                if (flip_x) sxi = src.w - 1 - sxi;
                u32 s = srow[sxi];
                u32& d = img->at(px, py);
                if (plain) d = blend_px(d, s);
                else {
                    u32 sa = (((s >> 24) & 0xFF) * (u32)(alpha * 255.f)) / 255;
                    d = blend_px(d, (sa << 24) | (s & 0xFFFFFF));
                }
            }
        }
    }
    void blit(const Image& src, float dx, float dy, float alpha = 1.f, bool flip_x = false) {
        blit(src, dx, dy, (float)src.w, (float)src.h, alpha, flip_x);
    }
    // kaynak dikdortgenini hedefe
    void blit_sub(const Image& src, int sx, int sy, int sw, int sh, float dx, float dy, float dw, float dh, float alpha = 1.f) {
        if (!img || sw <= 0 || sh <= 0) return;
        int x0 = (int)floorf(dx), x1 = (int)ceilf(dx + dw);
        int y0 = (int)floorf(dy), y1 = (int)ceilf(dy + dh);
        x0 = maxv(x0, clipX); y0 = maxv(y0, clipY);
        x1 = minv(x1, clipX + clipW); y1 = minv(y1, clipY + clipH);
        float rsx = sw / dw, rsy = sh / dh;
        for (int py = y0; py < y1; py++) {
            int syi = clampi(sy + (int)((py + 0.5f - dy) * rsy), 0, src.h - 1);
            for (int px = x0; px < x1; px++) {
                int sxi = clampi(sx + (int)((px + 0.5f - dx) * rsx), 0, src.w - 1);
                u32 s = src.at(sxi, syi);
                u32& d = img->at(px, py);
                if (alpha >= 0.999f) d = blend_px(d, s);
                else {
                    u32 sa = (((s >> 24) & 0xFF) * (u32)(alpha * 255.f)) / 255;
                    d = blend_px(d, (sa << 24) | (s & 0xFFFFFF));
                }
            }
        }
    }
};
