// scene.cpp - izometrik sahne cizimi
#include "scene.h"
#include "image.h"
#include <map>

// ---------- yardimcilar ----------
static float minf(float a, float b) { return a < b ? a : b; }
static float maxf(float a, float b) { return a > b ? a : b; }
static Color shade(Color c, float k) {
    return Color((int)clampf(c.r * k, 0, 255), (int)clampf(c.g * k, 0, 255), (int)clampf(c.b * k, 0, 255), c.a);
}
static Color mixc(Color a, Color b, float t) { return a.mix(b, t); }

// dörtgen icine gorsel yerlestirme (affine tarama) - src: ornek alinacak dikdortgen
static void blit_quad(Painter& p, const Image& img, float sx0, float sy0, float sx1, float sy1,
                      float ax, float ay, float bx, float by,
                      float cx, float cy, float dx, float dy) {
    // a=sol-ust, b=sag-ust, c=sag-alt, d=sol-alt
    int y0 = (int)floorf(minf(minf(ay, by), minf(cy, dy)));
    int y1 = (int)ceilf(maxf(maxf(ay, by), maxf(cy, dy)));
    float h = maxf(cy - ay, 0.001f);
    for (int y = y0; y < y1; y++) {
        float t = clampf((y + 0.5f - ay) / h, 0.f, 1.f);
        float xl = ax + (dx - ax) * t;
        float xr = bx + (cx - bx) * t;
        float yt = ay + (dy - ay) * t; // (ay icin ayni - paralelkenar)
        (void)yt;
        if (xr - xl < 0.5f) continue;
        int x0 = (int)floorf(xl), x1 = (int)ceilf(xr);
        for (int x = x0; x < x1; x++) {
            float u = clampf((x + 0.5f - xl) / (xr - xl), 0.f, 1.f);
            int sx = clampi((int)(sx0 + u * (sx1 - sx0)), 0, img.w - 1);
            int sy = clampi((int)(sy0 + t * (sy1 - sy0)), 0, img.h - 1);
            u32 s = img.at(sx, sy);
            p.put(x, y, Color((int)((s >> 16) & 255), (int)((s >> 8) & 255), (int)(s & 255), 255));
        }
    }
}

// elips taban (golge)
static void shadow(Painter& p, float cx, float cy, float rx, float ry, float zoom, float alpha) {
    p.fill_ellipse(cx, cy, rx * zoom, ry * zoom, Color(20, 14, 10, (int)(alpha * 255)));
}

// ---------- gorseller ----------
struct SceneImages {
    std::map<string, Image> cache;
    string dir;
    const Image* get(const string& name) {
        auto it = cache.find(name);
        if (it != cache.end()) return &it->second;
        Image img;
        if (!image_load(dir + "/" + name, img)) return nullptr;
        auto res = cache.emplace(name, std::move(img));
        return &res.first->second;
    }
};
static SceneImages g_images;

void scene_init_images(const string& images_dir) {
    g_images.dir = images_dir;
}

void scene_init(SceneFx& fx) {
    fx.steam.clear();
    fx.rain.clear();
    fx.snow.clear();
    for (int i = 0; i < 160; i++)
        fx.rain.push_back(Vec2((float)(i * 37 % 2000), (float)(i * 91 % 1200)));
    for (int i = 0; i < 120; i++)
        fx.snow.push_back(Vec2((float)(i * 53 % 2000), (float)(i * 71 % 1200)));
}

// ---------- zemin ----------
static void draw_floor(Painter& p, const GameState& g, Camera& cam) {
    const VenueInfo& vi = g.vi();
    Color a = Color::hex(vi.floor_a);
    Color b = Color::hex(vi.floor_b);
    for (int y = 0; y < vi.gh; y++) {
        for (int x = 0; x < vi.gw; x++) {
            Vec2 c = cam.w2s(x + 0.5f, y + 0.5f);
            float hw = 32.f * cam.zoom, hh = 16.f * cam.zoom;
            vector<Vec2> q = {
                Vec2(c.x, c.y - hh), Vec2(c.x + hw, c.y), Vec2(c.x, c.y + hh), Vec2(c.x - hw, c.y)};
            Color col = ((x + y) & 1) ? a : b;
            // kenarlara dogru hafif karartma
            p.fill_poly(q, col);
            // derz
            p.stroke_poly(q, std::max(1.f, cam.zoom), shade(col, 0.86f), true);
        }
    }
}

static void draw_rug(Painter& p, const GameState& g, Camera& cam, int gx, int gy, int variant) {
    (void)g;
    Vec2 c = cam.w2s(gx + 0.5f, gy + 0.5f);
    float hw = 31.f * cam.zoom, hh = 15.5f * cam.zoom;
    Color base = variant == 0 ? Color(150, 47, 47) : Color(52, 84, 96);
    Color inner = variant == 0 ? Color(184, 78, 60) : Color(74, 116, 128);
    vector<Vec2> q = {Vec2(c.x, c.y - hh), Vec2(c.x + hw, c.y), Vec2(c.x, c.y + hh), Vec2(c.x - hw, c.y)};
    p.fill_poly(q, base);
    vector<Vec2> q2 = {Vec2(c.x, c.y - hh * 0.6f), Vec2(c.x + hw * 0.6f, c.y),
                       Vec2(c.x, c.y + hh * 0.6f), Vec2(c.x - hw * 0.6f, c.y)};
    p.fill_poly(q2, inner);
    p.fill_ellipse(c.x, c.y, 6 * cam.zoom, 3 * cam.zoom, shade(inner, 1.2f));
}

// ---------- duvarlar ----------
static void draw_walls(Painter& p, const GameState& g, Camera& cam, const FontLib& fonts, float clock) {
    const VenueInfo& vi = g.vi();
    float z = cam.zoom;
    Color wall = Color::hex(vi.wall);
    Color wall_d = Color::hex(vi.wall_dark);
    float H = 118.f * z;

    if (vi.outdoor) {
        // acik hava: arka planda deniz & gokyuzu seridi
        Vec2 a = cam.w2s(0, 0.5f), b = cam.w2s(vi.gw, 0.5f);
        int y0 = (int)minf(a.y, b.y) - 260 * (int)z;
        p.fill_rect(0, 0, (float)cam.view_w, (float)(y0 + 60), Color(126, 186, 220));
        p.grad_round_rect(0, (float)y0, (float)cam.view_w, 240 * z, 0, Color(126, 186, 220), Color(196, 226, 240));
        // deniz seridi
        p.fill_rect(0, (float)(y0 + 200 * z), (float)cam.view_w, 120 * z, Color(58, 128, 160));
        for (int i = 0; i < 14; i++) {
            float wx = (float)((i * 173) % (int)cam.view_w);
            float wy = (float)(y0 + 215 * z + (i * 37 % (int)(80 * z)));
            p.fill_ellipse(wx, wy, 26 * z, 3 * z, Color(120, 176, 200, 140));
        }
        // arka duvar seridi (alçak)
        Vec2 l0 = cam.w2s(0, 0.5f), l1 = cam.w2s(vi.gw, 0.5f);
        vector<Vec2> band = {Vec2(l0.x - 40 * z, l0.y - 40 * z), Vec2(l1.x + 40 * z, l1.y - 40 * z),
                             Vec2(l1.x + 40 * z, l1.y + 6 * z), Vec2(l0.x - 40 * z, l0.y + 6 * z)};
        p.fill_poly(band, shade(wall, 1.05f));
        return;
    }

    // kuzey duvari (y=0) - tarali taban cizgisi
    auto P = [&](float t) {
        Vec2 c = cam.w2s(t, 0.5f);
        return Vec2(c.x, c.y - 16.f * z);
    };
    {
        Vec2 p0 = P(-0.6f), p1 = P((float)vi.gw - 0.4f);
        vector<Vec2> face = {Vec2(p0.x, p0.y - H), Vec2(p1.x, p1.y - H), p1, p0};
        p.fill_poly(face, wall);
        // ust kosede isik
        p.fill_poly({Vec2(p0.x, p0.y - H), Vec2(p1.x, p1.y - H), Vec2(p1.x, p1.y - H + 10 * z),
                     Vec2(p0.x, p0.y - H + 10 * z)},
                    shade(wall, 1.18f));
        // tabelalar (duvar karolari)
        float len = p1.x - p0.x;
        for (int i = 0; i < 22; i++) {
            float t0 = (float)i / 22.f, t1 = (float)(i + 1) / 22.f;
            float y0 = p0.y - H + (p1.y - p0.y) * 0 + (p1.x - p0.x) * 0; // duvar egimli
            (void)y0;
            // duvar seridi egimli: alt kenar p0->p1
            Vec2 q0(p0.x + len * t0, p0.y + (p1.y - p0.y) * t0 - H);
            Vec2 q1(p0.x + len * t1, p0.y + (p1.y - p0.y) * t1 - H);
            Vec2 q2(p0.x + len * t1, p0.y + (p1.y - p0.y) * t1 - H + 14 * z);
            Vec2 q3(p0.x + len * t0, p0.y + (p1.y - p0.y) * t0 - H + 14 * z);
            p.fill_poly({q0, q1, q2, q3}, shade(wall, i % 2 ? 1.04f : 0.97f));
        }
    }

    // pencereler (goruntulu)
    for (const ObjDef& o : vi.objects) {
        if (o.type == O_WINDOW) {
            // bitisik pencereleri birlestir (genis vitrin)
            if (o.gx > 0) {
                bool prev_is_win = false;
                for (const ObjDef& q : vi.objects)
                    if (q.type == O_WINDOW && q.gy == o.gy && q.gx == o.gx - 1) prev_is_win = true;
                if (prev_is_win) continue; // kumede ilk degil
            }
            int run_end = o.gx;
            bool more = true;
            while (more) {
                more = false;
                for (const ObjDef& q : vi.objects)
                    if (q.type == O_WINDOW && q.gy == o.gy && q.gx == run_end + 1) { run_end++; more = true; }
            }
            float xa = (float)o.gx - 0.46f, xb = (float)run_end + 0.46f;
            Vec2 a = P(xa), b = P(xb);
            float y0 = -H + 14 * z, y1 = -H + 88 * z;
            Vec2 A(a.x, a.y + y0), B(b.x, b.y + y0), C(b.x, b.y + y1), D(a.x, a.y + y1);
            p.fill_poly({A, B, C, D}, Color(56, 40, 30));
            const Image* img = g_images.get(vi.view_image);
            float inset = 5 * z;
            if (img) {
                float cw = (float)img->w, ch = (float)img->h;
                float rx0 = cw * 0.20f, rx1 = cw * 0.80f;
                float ry0 = ch * 0.16f, ry1 = ch * 0.74f;
                blit_quad(p, *img, rx0, ry0, rx1, ry1,
                          A.x + inset, A.y + inset,
                          B.x - inset, B.y + inset,
                          C.x - inset, C.y - inset,
                          D.x + inset, D.y + inset);
            } else {
                p.fill_poly({Vec2(A.x + inset, A.y + inset), Vec2(B.x - inset, B.y + inset),
                             Vec2(C.x - inset, C.y - inset), Vec2(D.x + inset, D.y - inset)},
                            Color(150, 200, 230));
            }
            // cerceve + dikey direkler
            float inset2 = 3 * z;
            p.line(A.x, A.y, B.x, B.y, 5 * z, Color(64, 46, 34));
            p.line(D.x, D.y, C.x, C.y, 5 * z, Color(64, 46, 34));
            p.line(A.x, A.y, D.x, D.y, 5 * z, Color(64, 46, 34));
            p.line(B.x, B.y, C.x, C.y, 5 * z, Color(64, 46, 34));
            float span = B.x - A.x;
            int panels = maxv(1, (int)(span / (58 * z)));
            for (int k = 1; k < panels; k++) {
                float t = (float)k / panels;
                float mx = A.x + span * t;
                float my0 = A.y + (B.y - A.y) * t;
                float my1 = D.y + (C.y - D.y) * t;
                p.line(mx, my0, mx, my1, 3.5 * z, Color(64, 46, 34));
                // ince kiris
                float yh = my0 + (my1 - my0) * 0.45f;
                p.line(mx - span / panels * 0.5f, yh, mx + span / panels * 0.5f, yh, 2.5 * z, Color(64, 46, 34));
            }
            (void)inset2;
            // kirmizi perde seridi (ust)
            {
                float vh = 14 * z;
                Vec2 vA(A.x + inset, A.y + inset), vB(B.x - inset, B.y + inset);
                p.fill_poly({vA, vB, Vec2(vB.x, vB.y + vh), Vec2(vA.x, vA.y + vh)}, Color(178, 74, 66, 240));
                int scallops = maxv(2, (int)(span / (26 * z)));
                for (int k = 0; k < scallops; k++) {
                    float t0 = (float)k / scallops, t1 = (float)(k + 1) / scallops;
                    float x0 = vA.x + (vB.x - vA.x) * t0, x1 = vA.x + (vB.x - vA.x) * t1;
                    float y0s = vA.y + (vB.y - vA.y) * t0 + vh;
                    float y1s = vA.y + (vB.y - vA.y) * t1 + vh;
                    p.fill_poly({Vec2(x0, y0s - 4 * z), Vec2(x1, y1s - 4 * z),
                                 Vec2((x0 + x1) * 0.5f, (y0s + y1s) * 0.5f + 7 * z)},
                                Color(178, 74, 66, 240));
                }
                p.line(vA.x, vA.y + 1 * z, vB.x, vB.y + 1 * z, 3 * z, Color(212, 168, 84, 255));
            }
        }
        if (o.type == O_DOOR) {
            float xa = (float)o.gx - 0.45f, xb = (float)o.gx + 0.45f;
            Vec2 a = P(xa), b = P(xb);
            float y1 = 6 * z; // zemine kadar
            Vec2 A(a.x, a.y - 96 * z), B(b.x, b.y - 96 * z), C(b.x, b.y + y1), D(a.x, a.y + y1);
            p.fill_poly({A, B, C, D}, Color(48, 34, 26));
            // perde (yarim acik)
            p.fill_poly({Vec2(A.x, A.y), Vec2(A.x + (B.x - A.x) * 0.62f, B.y),
                         Vec2(D.x + (C.x - D.x) * 0.62f, C.y), D},
                        Color(122, 92, 60));
            for (int i = 1; i < 5; i++) {
                float t = i / 5.f;
                float x0 = A.x + (B.x - A.x) * 0.62f * t, x1 = D.x + (C.x - D.x) * 0.62f * t;
                p.line(x0, A.y, x1, D.y, 2 * z, Color(96, 70, 46, 160));
            }
            // esik
            p.fill_poly({Vec2(D.x - 4 * z, D.y), Vec2(C.x + 4 * z, C.y), Vec2(C.x + 4 * z, C.y + 6 * z),
                         Vec2(D.x - 4 * z, D.y + 6 * z)},
                        Color(70, 52, 38));
        }
        if (o.type == O_CLOCK) {
            Vec2 a = P((float)o.gx + 0.5f);
            float cx = a.x, cy = a.y - 84 * z;
            p.fill_circle(cx, cy, 15 * z, Color(245, 240, 228));
            p.stroke_circle(cx, cy, 15 * z, 3 * z, Color(70, 52, 38));
            float hr = (clock / 60.f), mn = fmodf(clock, 60.f);
            p.line(cx, cy, cx + sinf(hr / 12.f * 6.2832f) * 8 * z, cy - cosf(hr / 12.f * 6.2832f) * 8 * z,
                   3 * z, Color(40, 30, 24));
            p.line(cx, cy, cx + sinf(mn / 60.f * 6.2832f) * 11 * z, cy - cosf(mn / 60.f * 6.2832f) * 11 * z,
                   2 * z, Color(40, 30, 24));
            p.fill_circle(cx, cy, 2 * z, Color(40, 30, 24));
        }
        if (o.type == O_MENUBOARD) {
            Vec2 a = P((float)o.gx + 0.5f);
            float x = a.x - 30 * z, y = a.y - 100 * z;
            p.fill_round_rect(x, y, 60 * z, 52 * z, 4 * z, Color(52, 44, 38));
            p.stroke_round_rect(x, y, 60 * z, 52 * z, 4 * z, 3 * z, Color(110, 86, 60));
            for (int i = 0; i < 4; i++)
                p.fill_round_rect(x + 7 * z, y + (10 + i * 10) * z, (i % 2 ? 34 : 44) * z, 3 * z, 1.5 * z,
                                  Color(226, 214, 190, 220));
            fonts.draw(p, FONT_SEMI, (int)(9 * z), x + 30 * z, y + 42 * z, "ÇAY  20₺", Color(240, 230, 200),
                       1);
        }
        if (o.type == O_NEWS) {
            Vec2 a = P((float)o.gx + 0.5f);
            for (int i = 0; i < 3; i++)
                p.fill_round_rect(a.x - 22 * z + i * 2 * z, a.y - 40 * z - i * 3 * z, 44 * z, 7 * z, 2 * z,
                                  Color(224, 216, 198));
        }
    }

    // bati duvari (x=0)
    {
        auto L = [&](float t) {
            Vec2 c = cam.w2s(0.5f, t);
            return Vec2(c.x - 32.f * z, c.y);
        };
        Vec2 p0 = L(-0.4f), p1 = L((float)vi.gh - 0.5f);
        vector<Vec2> face = {p0, p1, Vec2(p1.x, p1.y - H), Vec2(p0.x, p0.y - H)};
        p.fill_poly(face, wall_d);
        p.fill_poly({Vec2(p0.x, p0.y - H), Vec2(p1.x, p1.y - H), Vec2(p1.x, p1.y - H + 8 * z),
                     Vec2(p0.x, p0.y - H + 8 * z)},
                    shade(wall_d, 1.15f));
    }
    (void)wall;
}

// ---------- nesneler ----------
static void draw_table(Painter& p, const Camera& cam, const TableRt& t, const GameState& g) {
    float z = cam.zoom;
    Vec2 c = cam.w2s(t.x + 0.5f, t.y + 0.5f);
    float hw = (t.variant ? 30.f : 26.f) * z;
    float hh = (t.variant ? 15.f : 13.f) * z;
    Color top = Color(156, 112, 70);
    Color side = Color(116, 82, 50);
    // golge
    p.fill_ellipse(c.x, c.y + 10 * z, hw * 1.05f, hh * 0.8f, Color(30, 20, 12, 70));
    // bacaklar
    p.fill_rect(c.x - hw * 0.7f, c.y - 2 * z, 4 * z, 16 * z, side);
    p.fill_rect(c.x + hw * 0.7f - 4 * z, c.y - 2 * z, 4 * z, 16 * z, side);
    // ust yuzey
    vector<Vec2> q = {Vec2(c.x, c.y - hh), Vec2(c.x + hw, c.y), Vec2(c.x, c.y + hh), Vec2(c.x - hw, c.y)};
    p.fill_poly(q, top);
    p.stroke_poly(q, 1.4f * z, shade(top, 0.8f), true);
    // on kenar
    p.fill_poly({Vec2(c.x - hw, c.y), Vec2(c.x, c.y + hh), Vec2(c.x, c.y + hh + 5 * z),
                 Vec2(c.x - hw, c.y + 5 * z)},
                side);
    p.fill_poly({Vec2(c.x + hw, c.y), Vec2(c.x, c.y + hh), Vec2(c.x, c.y + hh + 5 * z),
                 Vec2(c.x + hw, c.y + 5 * z)},
                shade(side, 0.85f));
    // koltuklar
    int seats = t.variant ? 4 : 2;
    float chair_col[2] = {-1.f, 1.f};
    for (int i = 0; i < seats; i++) {
        float ox = 0, oy = 0;
        if (i < 2) { ox = chair_col[i]; oy = 0.1f; }
        else { ox = 0; oy = (i == 2 ? -0.95f : 1.05f); }
        Vec2 cc = cam.w2s(t.x + 0.5f + ox * 0.95f, t.y + 0.5f + oy * 0.95f);
        Color seat(168, 124, 78), back(140, 100, 62);
        if (i >= 2) {
            p.fill_ellipse(cc.x, cc.y + 5 * z, 10 * z, 5.5f * z, seat);
            if (i == 2) // arka koltuk: sirtlik
                p.fill_round_rect(cc.x - 8 * z, cc.y - 10 * z, 16 * z, 12 * z, 3 * z, back);
        } else {
            // bacaklar
            p.fill_rect(cc.x - 6 * z, cc.y + 6 * z, 2.5f * z, 7 * z, Color(96, 70, 46));
            p.fill_rect(cc.x + 3.5f * z, cc.y + 6 * z, 2.5f * z, 7 * z, Color(96, 70, 46));
            p.fill_ellipse(cc.x, cc.y + 4 * z, 10 * z, 5.5f * z, seat);
            float bx = cc.x + (ox < 0 ? -8.f : 8.f) * z;
            p.fill_round_rect(bx - 3.5f * z, cc.y - 13 * z, 7 * z, 16 * z, 3 * z, back);
        }
    }
    // kirli bardaklar
    if (t.dirty > 0) {
        int n = minv(t.dirty, 3);
        for (int i = 0; i < n; i++) {
            float gx = c.x + (i - 1) * 8 * z;
            float gy = c.y - 2 * z;
            // ince belli bardak
            p.fill_ellipse(gx, gy - 6 * z, 3.4f * z, 4.6f * z, Color(120, 74, 34, 235));
            p.fill_ellipse(gx, gy - 9.5f * z, 4.4f * z, 2.4f * z, Color(90, 56, 28));
        }
    }
    (void)g;
}

static void draw_counter(Painter& p, const GameState& g, const Camera& cam, const ObjDef& o) {
    float z = cam.zoom;
    Vec2 c = cam.w2s(o.gx + 0.5f, o.gy + 0.5f);
    Color front = Color(122, 86, 54);
    Color top = Color(178, 132, 84);
    float hw = 32.f * z, hh = 16.f * z;
    // govde
    p.fill_poly({Vec2(c.x - hw, c.y), Vec2(c.x, c.y + hh), Vec2(c.x, c.y + hh + 26 * z),
                 Vec2(c.x - hw, c.y + 26 * z)},
                front);
    p.fill_poly({Vec2(c.x + hw, c.y), Vec2(c.x, c.y + hh), Vec2(c.x, c.y + hh + 26 * z),
                 Vec2(c.x + hw, c.y + 26 * z)},
                shade(front, 0.82f));
    // ust kapak
    vector<Vec2> q = {Vec2(c.x, c.y - hh), Vec2(c.x + hw, c.y), Vec2(c.x, c.y + hh), Vec2(c.x - hw, c.y)};
    p.fill_poly(q, top);
    p.stroke_poly(q, 1.2f * z, shade(top, 0.8f), true);
    (void)g;
}

static void draw_stove(Painter& p, const GameState& g, const Camera& cam, const ObjDef& o, float t) {
    float z = cam.zoom;
    Vec2 c = cam.w2s(o.gx + 0.5f, o.gy + 0.5f);
    Color body = Color(78, 80, 86);
    Color top = Color(58, 60, 66);
    float hw = 30.f * z, hh = 15.f * z;
    p.fill_poly({Vec2(c.x - hw, c.y), Vec2(c.x, c.y + hh), Vec2(c.x, c.y + hh + 24 * z),
                 Vec2(c.x - hw, c.y + 24 * z)},
                body);
    p.fill_poly({Vec2(c.x + hw, c.y), Vec2(c.x, c.y + hh), Vec2(c.x, c.y + hh + 24 * z),
                 Vec2(c.x + hw, c.y + 24 * z)},
                shade(body, 0.8f));
    vector<Vec2> q = {Vec2(c.x, c.y - hh), Vec2(c.x + hw, c.y), Vec2(c.x, c.y + hh), Vec2(c.x - hw, c.y)};
    p.fill_poly(q, top);
    // alev isigi
    if (g.brew.dem_on_stove || g.brew.kettle_heat < 1.f) {
        float pulse = 0.75f + 0.25f * sinf(t * 6.f);
        p.fill_ellipse(c.x, c.y, 16 * z * pulse, 8 * z * pulse, Color(255, 120, 40, 70));
    }
    // ocak gozleri
    p.fill_ellipse(c.x - 12 * z, c.y - 2 * z, 6 * z, 3 * z, Color(30, 30, 34));
    p.fill_ellipse(c.x + 12 * z, c.y + 2 * z, 6 * z, 3 * z, Color(30, 30, 34));

    // uzerindeki ekipmanlar
    // kaynarlik (sol)
    {
        float kx = c.x - 14 * z, ky = c.y - 14 * z;
        Color kc = Color(188, 190, 196);
        p.fill_round_rect(kx - 8 * z, ky - 14 * z, 16 * z, 16 * z, 3 * z, kc);
        p.fill_ellipse(kx, ky - 14 * z, 8 * z, 3.4f * z, shade(kc, 1.1f));
        // kulplar
        p.line(kx + 8 * z, ky - 10 * z, kx + 14 * z, ky - 13 * z, 2.4f * z, shade(kc, 0.8f));
        if (g.brew.kettle_heat > 0.01f) {
            int glow = (int)(60 + 120 * g.brew.kettle_heat);
            p.fill_ellipse(kx, ky - 4 * z, 6 * z, 5 * z, Color(255, 90 + glow / 3, 40, 60));
        }
        if (g.brew.kettle_heat >= 0.99f && g.brew.kettle_water > 0.01f) {
            p.fill_ellipse(kx, ky - 17 * z, 3 * z, 3 * z, Color(240, 244, 250, 150));
        }
    }
    // demlik (orta)
    {
        float dx = c.x + 6 * z, dy = c.y - 16 * z;
        Color dc(176, 108, 60);
        if (g.brew.dem_tea > 0.1f) {
            float s = clampf(g.brew.dem_steep / 90.f, 0.f, 1.f);
            dc = mixc(Color(214, 158, 96), Color(120, 58, 26), s);
        }
        // govde: ince belli
        vector<Vec2> pot = {
            Vec2(dx - 7 * z, dy - 16 * z), Vec2(dx + 7 * z, dy - 16 * z),
            Vec2(dx + 9 * z, dy - 4 * z), Vec2(dx + 7 * z, dy + 4 * z),
            Vec2(dx - 7 * z, dy + 4 * z), Vec2(dx - 9 * z, dy - 4 * z)};
        p.fill_poly(pot, dc);
        p.fill_ellipse(dx, dy - 16 * z, 8 * z, 3.4f * z, shade(dc, 1.15f));
        p.fill_ellipse(dx, dy + 4 * z, 7 * z, 3 * z, shade(dc, 0.75f));
        // kulplu kapak
        p.fill_ellipse(dx, dy - 18 * z, 8.5f * z, 3.2f * z, shade(dc, 0.9f));
        p.fill_circle(dx, dy - 21 * z, 2.4f * z, Color(90, 56, 30));
        // agiz
        p.line(dx + 7 * z, dy - 13 * z, dx + 13 * z, dy - 15 * z, 2.6f * z, shade(dc, 0.9f));
    }
    // cezveler (sag)
    int slots = (int)up_level_value(UP_CEZVE, g.V().up[UP_CEZVE]);
    for (int i = 0; i < slots; i++) {
        float x = c.x + 16 * z + (i % 2) * 9 * z;
        float y = c.y - 6 * z - (i / 2) * 8 * z;
        Color cc(96, 76, 56);
        if (i < slots) {
            p.fill_round_rect(x - 4 * z, y - 8 * z, 8 * z, 9 * z, 2 * z, cc);
            p.fill_ellipse(x, y - 8 * z, 4.2f * z, 1.8f * z, shade(cc, 1.2f));
            p.line(x + 4 * z, y - 5 * z, x + 9 * z, y - 7 * z, 1.8f * z, Color(60, 46, 34));
            if (i < 3 && g.brew.cezve[i].active) {
                p.fill_ellipse(x, y - 10 * z, 3 * z, 2.4f * z, Color(255, 220, 160, 170));
            }
        }
    }
    // tencere (kis icecekleri)
    if (g.brew.pot.active || (g.active_venue == V_PIERRE)) {
        float x = c.x - 4 * z, y = c.y - 30 * z;
        Color pc(120, 130, 140);
        p.fill_round_rect(x - 7 * z, y - 7 * z, 14 * z, 8 * z, 2.5f * z, pc);
        p.fill_ellipse(x, y - 7 * z, 7 * z, 2.6f * z, shade(pc, 1.15f));
        if (g.brew.pot.active) {
            p.fill_ellipse(x, y - 9 * z, 3 * z, 2.6f * z, Color(245, 240, 230, 160));
        }
    }
}

static void draw_sink(Painter& p, const GameState& g, const Camera& cam, const ObjDef& o) {
    float z = cam.zoom;
    Vec2 c = cam.w2s(o.gx + 0.5f, o.gy + 0.5f);
    Color body = Color(150, 152, 158);
    float hw = 30.f * z, hh = 15.f * z;
    p.fill_poly({Vec2(c.x - hw, c.y), Vec2(c.x, c.y + hh), Vec2(c.x, c.y + hh + 22 * z),
                 Vec2(c.x - hw, c.y + 22 * z)},
                body);
    p.fill_poly({Vec2(c.x + hw, c.y), Vec2(c.x, c.y + hh), Vec2(c.x, c.y + hh + 22 * z),
                 Vec2(c.x + hw, c.y + 22 * z)},
                shade(body, 0.82f));
    vector<Vec2> q = {Vec2(c.x, c.y - hh), Vec2(c.x + hw, c.y), Vec2(c.x, c.y + hh), Vec2(c.x - hw, c.y)};
    p.fill_poly(q, shade(body, 1.1f));
    // havuz
    vector<Vec2> basin = {Vec2(c.x, c.y - hh * 0.5f), Vec2(c.x + hw * 0.6f, c.y),
                          Vec2(c.x, c.y + hh * 0.5f), Vec2(c.x - hw * 0.6f, c.y)};
    p.fill_poly(basin, Color(96, 100, 108));
    // musluk
    p.line(c.x, c.y - 6 * z, c.x, c.y - 20 * z, 3 * z, Color(120, 124, 132));
    p.line(c.x, c.y - 20 * z, c.x + 7 * z, c.y - 20 * z, 3 * z, Color(120, 124, 132));
    p.line(c.x + 7 * z, c.y - 20 * z, c.x + 7 * z, c.y - 15 * z, 2.4f * z, Color(120, 124, 132));
    // kirli yigin
    if (g.V().sink_dirty > 0) {
        int n = minv(g.V().sink_dirty, 6);
        for (int i = 0; i < n; i++) {
            float x = c.x - 10 * z + (i % 3) * 8 * z;
            float y = c.y - 4 * z - (i / 3) * 6 * z;
            p.fill_ellipse(x, y, 3.6f * z, 4.4f * z, Color(126, 78, 36, 240));
            p.fill_ellipse(x, y - 3.6f * z, 4.6f * z, 2.2f * z, Color(96, 58, 28));
        }
    }
    // temiz yigin (rahta gorulur) - sink yaninda tabak dizisi
    if (g.V().clean_glasses > 0) {
        int n = minv(g.V().clean_glasses, 5);
        for (int i = 0; i < n; i++) {
            float x = c.x + 14 * z + (i % 2) * 6 * z;
            float y = c.y - 2 * z - (i / 2) * 5 * z;
            p.fill_ellipse(x, y, 3.2f * z, 4.2f * z, Color(214, 226, 232, 240));
            p.fill_ellipse(x, y - 3.8f * z, 4.2f * z, 2 * z, Color(230, 240, 246, 240));
        }
    }
}

static void draw_shelf(Painter& p, const GameState& g, const Camera& cam, const ObjDef& o) {
    float z = cam.zoom;
    Vec2 c = cam.w2s(o.gx + 0.5f, o.gy + 0.5f);
    Color wood = Color(140, 104, 66);
    p.fill_round_rect(c.x - 26 * z, c.y - 34 * z, 52 * z, 40 * z, 3 * z, shade(wood, 0.9f));
    p.fill_round_rect(c.x - 23 * z, c.y - 31 * z, 46 * z, 15 * z, 2 * z, shade(wood, 0.7f));
    p.fill_round_rect(c.x - 23 * z, c.y - 14 * z, 46 * z, 15 * z, 2 * z, shade(wood, 0.7f));
    // ust rafta temiz bardaklar
    int glasses = g.V().clean_glasses;
    for (int i = 0; i < 8; i++) {
        float x = c.x - 20 * z + i * 5.6f * z;
        bool has = i < (glasses > 8 ? 8 : glasses);
        if (has)
            p.fill_ellipse(x, c.y - 24 * z, 3 * z, 4.4f * z, Color(226, 236, 242, 235));
    }
    // alt raf: bosalik
    for (int i = 0; i < 7; i++) {
        float x = c.x - 18 * z + i * 5.6f * z;
        p.fill_ellipse(x, c.y - 6 * z, 3 * z, 4.4f * z, Color(226, 236, 242, 210));
    }
    p.fill_round_rect(c.x - 26 * z, c.y + 4 * z, 52 * z, 4 * z, 1.5f * z, shade(wood, 1.1f));
}

static void draw_fridge(Painter& p, const GameState& g, const Camera& cam, const ObjDef& o, float t) {
    float z = cam.zoom;
    Vec2 c = cam.w2s(o.gx + 0.5f, o.gy + 0.5f);
    Color body = Color(196, 206, 214);
    p.fill_round_rect(c.x - 22 * z, c.y - 54 * z, 44 * z, 66 * z, 5 * z, body);
    p.stroke_round_rect(c.x - 22 * z, c.y - 54 * z, 44 * z, 66 * z, 5 * z, 2 * z, Color(150, 160, 170));
    p.line(c.x - 22 * z, c.y - 22 * z, c.x + 22 * z, c.y - 22 * z, 2.5 * z, Color(150, 160, 170));
    // cam kapi + icecekler
    p.fill_round_rect(c.x - 18 * z, c.y - 50 * z, 36 * z, 26 * z, 3 * z, Color(140, 186, 210, 180));
    for (int i = 0; i < 4; i++) {
        Color bc = i % 2 ? Color(226, 132, 60) : Color(96, 176, 96);
        p.fill_round_rect(c.x + (-14 + i * 8) * z, c.y - 44 * z, 5 * z, 15 * z, 1.5f * z, bc);
    }
    // kar tanecikleri efekti
    float pulse = 0.6f + 0.4f * sinf(t * 2.f);
    p.fill_ellipse(c.x + 16 * z, c.y - 40 * z, 3 * z, 3 * z, Color(255, 255, 255, (int)(120 * pulse)));
    // kulplar
    p.fill_round_rect(c.x + 15 * z, c.y - 46 * z, 3 * z, 20 * z, 1.5f * z, Color(120, 126, 134));
    p.fill_round_rect(c.x + 15 * z, c.y - 16 * z, 3 * z, 14 * z, 1.5f * z, Color(120, 126, 134));
    (void)g;
}

static void draw_toaster(Painter& p, const GameState& g, const Camera& cam, const ObjDef& o, float t) {
    float z = cam.zoom;
    Vec2 c = cam.w2s(o.gx + 0.5f, o.gy + 0.5f);
    Color body = Color(184, 188, 194);
    p.fill_round_rect(c.x - 16 * z, c.y - 16 * z, 32 * z, 22 * z, 4 * z, body);
    p.stroke_round_rect(c.x - 16 * z, c.y - 16 * z, 32 * z, 22 * z, 4 * z, 2 * z, Color(140, 144, 150));
    p.fill_round_rect(c.x - 12 * z, c.y - 19 * z, 24 * z, 5 * z, 2 * z, Color(90, 92, 98));
    if (g.brew.toster.active) {
        float prog = clampf(g.brew.toster.t / maxf(g.brew.toster.total, 0.01f), 0.f, 1.f);
        Color toast = mixc(Color(236, 208, 150), Color(150, 96, 44), prog);
        p.fill_round_rect(c.x - 9 * z, c.y - 24 * z, 8 * z, 10 * z, 1.5f * z, toast);
        p.fill_round_rect(c.x + 2 * z, c.y - 24 * z, 8 * z, 10 * z, 1.5f * z, toast);
        p.fill_ellipse(c.x + 12 * z, c.y - 6 * z, 2.4f * z, 2.4f * z,
                       Color(255, 80, 40, (int)(140 + 100 * sinf(t * 8))));
    } else {
        p.fill_round_rect(c.x - 9 * z, c.y - 22 * z, 7 * z, 7 * z, 1.5f * z, Color(230, 200, 140));
    }
    p.fill_round_rect(c.x - 3 * z, c.y + 2 * z, 14 * z, 3 * z, 1.5f * z, Color(120, 124, 130));
    (void)g;
}

static void draw_cabinet(Painter& p, const GameState& g, const Camera& cam, const ObjDef& o, float t) {
    float z = cam.zoom;
    Vec2 c = cam.w2s(o.gx + 0.5f, o.gy + 0.5f);
    Color wood = Color(128, 94, 60);
    p.fill_round_rect(c.x - 26 * z, c.y - 46 * z, 52 * z, 52 * z, 3 * z, wood);
    p.stroke_round_rect(c.x - 26 * z, c.y - 46 * z, 52 * z, 52 * z, 3 * z, 2 * z, shade(wood, 0.75f));
    p.fill_round_rect(c.x - 23 * z, c.y - 43 * z, 46 * z, 20 * z, 2 * z, shade(wood, 0.68f));
    p.fill_round_rect(c.x - 23 * z, c.y - 21 * z, 46 * z, 20 * z, 2 * z, shade(wood, 0.68f));
    // oralet kavanozlari
    Color jars[4] = {Color(120, 200, 90), Color(230, 150, 70), Color(240, 220, 90), Color(200, 90, 70)};
    for (int i = 0; i < 4; i++) {
        float x = c.x - 18 * z + i * 11 * z;
        p.fill_round_rect(x, c.y - 40 * z, 8 * z, 15 * z, 2 * z, jars[i]);
        p.fill_round_rect(x + 1.5f * z, c.y - 42 * z, 5 * z, 3 * z, 1 * z, Color(230, 230, 220));
        p.fill_round_rect(x, c.y - 18 * z, 8 * z, 15 * z, 2 * z, jars[(i + 2) % 4]);
        p.fill_round_rect(x + 1.5f * z, c.y - 20 * z, 5 * z, 3 * z, 1 * z, Color(230, 230, 220));
    }
    float pulse = 0.5f + 0.5f * sinf(t * 3.f);
    (void)pulse;
    (void)g;
}

static void draw_cashreg(Painter& p, const Camera& cam, const ObjDef& o) {
    float z = cam.zoom;
    Vec2 c = cam.w2s(o.gx + 0.5f, o.gy + 0.5f);
    Color body = Color(90, 96, 104);
    p.fill_round_rect(c.x - 15 * z, c.y - 22 * z, 30 * z, 28 * z, 3 * z, body);
    p.fill_round_rect(c.x - 11 * z, c.y - 30 * z, 22 * z, 10 * z, 2 * z, Color(150, 220, 160));
    p.fill_round_rect(c.x - 9 * z, c.y - 27 * z, 14 * z, 3 * z, 1 * z, Color(40, 90, 60));
    p.fill_round_rect(c.x - 12 * z, c.y + 2 * z, 24 * z, 5 * z, 1.5f * z, Color(60, 64, 70));
    p.fill_round_rect(c.x - 6 * z, c.y - 42 * z, 12 * z, 20 * z, 2 * z, Color(120, 90, 60));
}

static void draw_plant(Painter& p, const Camera& cam, const ObjDef& o, float t) {
    float z = cam.zoom;
    Vec2 c = cam.w2s(o.gx + 0.5f, o.gy + 0.5f);
    // saksı
    p.fill_poly({Vec2(c.x - 10 * z, c.y - 4 * z), Vec2(c.x + 10 * z, c.y - 4 * z),
                 Vec2(c.x + 7 * z, c.y + 14 * z), Vec2(c.x - 7 * z, c.y + 14 * z)},
                Color(176, 104, 70));
    // yapraklar
    float sway = sinf(t * 1.4f + o.gx) * 1.5f * z;
    Color leaf(58, 128, 62), leaf2(78, 152, 76);
    for (int i = 0; i < 6; i++) {
        float ang = -1.9f + i * 0.62f;
        float len = (16 + (i % 3) * 5) * z;
        float ex = c.x + cosf(ang) * len + sway, ey = c.y - 6 * z + sinf(ang) * len * 0.8f;
        p.line(c.x + sway * 0.3f, c.y - 4 * z, ex, ey, 4.5f * z, i % 2 ? leaf : leaf2);
        p.fill_ellipse(ex, ey, 4 * z, 3 * z, i % 2 ? leaf : leaf2);
    }
}

static void draw_palm(Painter& p, const Camera& cam, const ObjDef& o, float t) {
    float z = cam.zoom;
    Vec2 c = cam.w2s(o.gx + 0.5f, o.gy + 0.5f);
    Color trunk(134, 100, 66);
    float sway = sinf(t * 0.9f + o.gy) * 3 * z;
    for (int i = 0; i < 6; i++) {
        float yy = c.y - i * 14 * z;
        float xx = c.x + sway * (i / 6.f);
        p.fill_round_rect(xx - 5 * z, yy - 14 * z, 10 * z, 15 * z, 3 * z, shade(trunk, 0.9f + 0.03f * i));
    }
    float topy = c.y - 6 * 14 * z;
    float topx = c.x + sway;
    for (int i = 0; i < 7; i++) {
        float ang = -2.6f + i * 0.65f;
        float len = 30 * z;
        float ex = topx + cosf(ang) * len, ey = topy + sinf(ang) * len * 0.55f;
        p.line(topx, topy, ex, ey, 5 * z, Color(48, 122, 58));
        p.fill_ellipse(ex, ey, 6 * z, 3.4f * z, Color(58, 138, 66));
    }
}

static void draw_umbrella(Painter& p, const Camera& cam, const ObjDef& o, float t) {
    float z = cam.zoom;
    Vec2 c = cam.w2s(o.gx + 0.5f, o.gy + 0.5f);
    float sway = sinf(t * 1.1f + o.gx) * 1.6f * z;
    // direk
    p.line(c.x + sway, c.y + 6 * z, c.x + sway, c.y - 64 * z, 4 * z, Color(230, 230, 224));
    // suphelik
    Color c1(214, 84, 70), c2(240, 236, 226);
    float ty = c.y - 64 * z;
    for (int i = 0; i < 6; i++) {
        float x0 = c.x + sway - 44 * z + i * 14.7f * z;
        float x1 = x0 + 14.7f * z;
        float y0 = ty + fabsf(i - 2.5f) * 3.4f * z;
        float y1 = ty + fabsf(i - 1.5f) * 3.4f * z;
        p.fill_poly({Vec2(c.x + sway, ty - 10 * z), Vec2(x0, y0), Vec2(x1, y1)},
                    i % 2 ? c1 : c2);
    }
}

static void draw_fireplace(Painter& p, const Camera& cam, const ObjDef& o, float t) {
    float z = cam.zoom;
    Vec2 c = cam.w2s(o.gx + 0.5f, o.gy + 0.5f);
    Color stone(122, 110, 100);
    p.fill_round_rect(c.x - 28 * z, c.y - 50 * z, 56 * z, 62 * z, 4 * z, stone);
    p.fill_round_rect(c.x - 20 * z, c.y - 24 * z, 40 * z, 32 * z, 3 * z, Color(40, 32, 28));
    // alev
    for (int i = 0; i < 3; i++) {
        float fx = c.x + (i - 1) * 9 * z;
        float fh = (14 + 8 * sinf(t * 7 + i * 2.f)) * z;
        p.fill_ellipse(fx, c.y + 2 * z - fh * 0.5f, 5 * z, fh, Color(255, 140 + i * 30, 40, 220));
        p.fill_ellipse(fx, c.y + 4 * z - fh * 0.4f, 3 * z, fh * 0.6f, Color(255, 230, 120, 230));
    }
    p.fill_round_rect(c.x - 28 * z, c.y - 54 * z, 56 * z, 7 * z, 2 * z, shade(stone, 1.2f));
}

static void draw_radiator(Painter& p, const Camera& cam, const ObjDef& o) {
    float z = cam.zoom;
    Vec2 c = cam.w2s(o.gx + 0.5f, o.gy + 0.5f);
    Color col(224, 226, 228);
    for (int i = 0; i < 6; i++)
        p.fill_round_rect(c.x - 24 * z + i * 8.5f * z, c.y - 30 * z, 6 * z, 34 * z, 2 * z, col);
    p.fill_round_rect(c.x - 26 * z, c.y - 32 * z, 52 * z, 5 * z, 2 * z, shade(col, 0.9f));
    p.fill_round_rect(c.x - 26 * z, c.y + 2 * z, 52 * z, 5 * z, 2 * z, shade(col, 0.9f));
}

static void draw_okey(Painter& p, const GameState& g, const Camera& cam, const TableRt& t, float time) {
    draw_table(p, cam, t, g);
    float z = cam.zoom;
    Vec2 c = cam.w2s(t.x + 0.5f, t.y + 0.5f);
    // okey tahtasi
    p.fill_ellipse(c.x, c.y - 2 * z, 14 * z, 7 * z, Color(46, 92, 62));
    // tas dizileri
    for (int i = 0; i < 8; i++) {
        float x = c.x - 12 * z + i * 3.6f * z;
        p.fill_round_rect(x, c.y - 7 * z - (i % 2) * z, 3 * z, 5 * z, 0.8f * z,
                          i % 3 ? Color(238, 236, 228) : Color(220, 90, 70));
    }
    (void)time;
}

// ---------- kisiler ----------
struct PersonStyle {
    Color skin, cloth, cloth2, hair;
    bool apron = false;
    bool female = false;
    int glasses = 0;
    int mustache = 0;
};

static void draw_person(Painter& p, float x, float y, float z, int dir, float phase, bool walking,
                        bool sitting, const PersonStyle& st, int carrying, int carry_dirty,
                        float time) {
    // golge
    p.fill_ellipse(x, y + 2 * z, 11 * z, 5 * z, Color(24, 16, 10, 70));
    float bob = walking ? fabsf(sinf(phase * 2.f)) * 1.6f * z : 0;
    float bodyY = y - (sitting ? 14 : 24) * z - bob;
    if (!sitting) {
        // bacaklar
        float leg = walking ? sinf(phase * 2.f) * 5.f * z : 0;
        p.line(x - 3.5f * z, y - 12 * z, x - 3.5f * z + leg, y, 4 * z, Color(52, 54, 66));
        p.line(x + 3.5f * z, y - 12 * z, x + 3.5f * z - leg, y, 4 * z, Color(62, 64, 76));
        // ayakkabi
        p.fill_ellipse(x - 3.5f * z + leg, y, 3.4f * z, 2 * z, Color(40, 34, 30));
        p.fill_ellipse(x + 3.5f * z - leg, y, 3.4f * z, 2 * z, Color(40, 34, 30));
    }
    // govde
    float bw = 9 * z, bh = (sitting ? 15 : 20) * z;
    p.fill_round_rect(x - bw, bodyY, bw * 2, bh, 5 * z, st.cloth);
    // omuzlari hafif
    p.fill_ellipse(x, bodyY + 3 * z, bw, 5 * z, st.cloth);
    // on tur rengi / onluk
    if (st.apron) {
        p.fill_round_rect(x - bw * 0.62f, bodyY + 5 * z, bw * 1.24f, bh * 0.8f, 3 * z,
                          Color(240, 238, 232));
        p.fill_round_rect(x - bw * 0.62f, bodyY + 5 * z, bw * 1.24f, 4 * z, 2 * z, Color(226, 222, 214));
    } else if (st.cloth2.a > 0) {
        p.fill_round_rect(x - bw * 0.6f, bodyY + bh * 0.45f, bw * 1.2f, bh * 0.5f, 3 * z, st.cloth2);
    }
    // kollar
    float armY = bodyY + 6 * z;
    if (carrying > 0 || carry_dirty > 0) {
        // onde tasima
        p.line(x - bw, armY, x - 2 * z, armY + 7 * z, 3.4f * z, st.cloth);
        p.line(x + bw, armY, x + 2 * z, armY + 7 * z, 3.4f * z, st.cloth);
        p.fill_circle(x - 2 * z, armY + 7 * z, 2.2f * z, st.skin);
        p.fill_circle(x + 2 * z, armY + 7 * z, 2.2f * z, st.skin);
    } else {
        float swing = walking ? sinf(phase * 2.f) * 3.f * z : 0;
        p.line(x - bw, armY, x - bw - 1.5f * z, armY + 12 * z + swing, 3.4f * z, st.cloth);
        p.line(x + bw, armY, x + bw + 1.5f * z, armY + 12 * z - swing, 3.4f * z, st.cloth);
        p.fill_circle(x - bw - 1.5f * z, armY + 12 * z + swing, 2.2f * z, st.skin);
        p.fill_circle(x + bw + 1.5f * z, armY + 12 * z - swing, 2.2f * z, st.skin);
    }
    // bas
    float headR = 7.4f * z;
    float headY = bodyY - headR * 0.85f;
    p.fill_circle(x, headY, headR, st.skin);
    // sac
    Color hc = st.hair;
    p.fill_ellipse(x, headY - headR * 0.45f, headR * 1.02f, headR * 0.72f, hc);
    if (st.female) {
        p.fill_ellipse(x - headR * 0.85f, headY + headR * 0.2f, headR * 0.45f, headR * 0.85f, hc);
        p.fill_ellipse(x + headR * 0.85f, headY + headR * 0.2f, headR * 0.45f, headR * 0.85f, hc);
    }
    // yuz
    float eyeX = 2.6f * z * dir;
    p.fill_circle(x + eyeX - 2.4f * z, headY + 0.5f * z, 1.1f * z, Color(46, 36, 30));
    p.fill_circle(x + eyeX + 2.4f * z, headY + 0.5f * z, 1.1f * z, Color(46, 36, 30));
    if (st.mustache)
        p.fill_ellipse(x + eyeX, headY + 3.4f * z, 4 * z, 1.6f * z, Color(58, 44, 34));
    if (st.glasses) {
        p.stroke_circle(x + eyeX - 2.4f * z, headY + 0.5f * z, 2.2f * z, 1.1f * z, Color(60, 60, 66));
        p.stroke_circle(x + eyeX + 2.4f * z, headY + 0.5f * z, 2.2f * z, 1.1f * z, Color(60, 60, 66));
        p.line(x + eyeX - 0.2f * z, headY + 0.5f * z, x + eyeX + 0.2f * z, headY + 0.5f * z, 1.1f * z,
               Color(60, 60, 66));
    }
    // tepsi / kirli bardak
    if (carrying > 0) {
        float tx = x, ty = armY + 9 * z;
        p.fill_ellipse(tx, ty, 13 * z, 5 * z, Color(198, 176, 140));
        p.stroke_ellipse(tx, ty, 13 * z, 5 * z, 1.4f * z, Color(150, 128, 96));
        int n = minv(carrying, 4);
        for (int i = 0; i < n; i++) {
            float gx = tx + (i - (n - 1) * 0.5f) * 6 * z;
            p.fill_ellipse(gx, ty - 5 * z, 2.6f * z, 3.6f * z, Color(204, 132, 60));
            p.fill_ellipse(gx, ty - 7.8f * z, 3.4f * z, 1.7f * z, Color(226, 158, 84));
        }
    }
    if (carry_dirty > 0) {
        int n = minv(carry_dirty, 4);
        for (int i = 0; i < n; i++) {
            float gx = x + (i - (n - 1) * 0.5f) * 5 * z;
            float gy = armY + 8 * z - (i % 2) * 4 * z;
            p.fill_ellipse(gx, gy, 2.6f * z, 3.6f * z, Color(126, 78, 36));
            p.fill_ellipse(gx, gy - 2.8f * z, 3.4f * z, 1.7f * z, Color(96, 58, 28));
        }
    }
    (void)time;
}

// ---------- buhar ----------
static void update_steam(SceneFx& fx, const GameState& g, Camera& cam, float dt, int quality) {
    (void)0;
    if (quality <= 0) return;
    // demlik & kaynarlik
    const VenueInfo& vi = g.vi();
    for (const ObjDef& o : vi.objects) {
        if (o.type != O_STOVE) continue;
        Vec2 c = cam.w2s(o.gx + 0.5f, o.gy + 0.5f);
        float rate = quality >= 2 ? 7.f : 3.5f;
        static float acc1 = 0, acc2 = 0;
        acc1 += dt * rate;
        acc2 += dt * rate * 1.4f;
        if (g.brew.kettle_heat >= 0.99f && g.brew.kettle_water > 0) {
            while (acc1 >= 1.f) {
                acc1 -= 1.f;
                SceneFx::Puff pf;
                pf.x = c.x - 14 * cam.zoom + sinf(fx.amb_t * 9) * 3 * cam.zoom;
                pf.y = c.y - 30 * cam.zoom;
                pf.t = 0;
                pf.life = 1.6f;
                pf.size = 5;
                fx.steam.push_back(pf);
            }
        } else acc1 = 0;
        if (g.brew.dem_on_stove && g.brew.dem_tea > 0.1f) {
            while (acc2 >= 1.f) {
                acc2 -= 1.f;
                SceneFx::Puff pf;
                pf.x = c.x + 6 * cam.zoom + sinf(fx.amb_t * 7 + 2) * 3 * cam.zoom;
                pf.y = c.y - 40 * cam.zoom;
                pf.t = 0;
                pf.life = 1.9f;
                pf.size = 4;
                fx.steam.push_back(pf);
            }
        } else acc2 = 0;
    }
    // guncelle & sil
    for (auto& pf : fx.steam) {
        pf.t += dt;
        pf.y -= dt * 16;
        pf.x += sinf(pf.t * 3 + pf.size) * dt * 8;
    }
    while (!fx.steam.empty() && (fx.steam.front().t >= fx.steam.front().life || fx.steam.size() > 90))
        fx.steam.erase(fx.steam.begin());
    (void)quality;
}
static void draw_steam(Painter& p, SceneFx& fx, float z) {
    for (auto& pf : fx.steam) {
        float k = pf.t / pf.life;
        int a = (int)(90 * (1.f - k) * (k < 0.2f ? k / 0.2f : 1.f));
        float s = (pf.size + k * 9) * z;
        p.fill_ellipse(pf.x, pf.y, s, s * 0.8f, Color(245, 246, 250, a));
    }
}

// ---------- hazir urunler tezgah uzeri ----------
static void draw_ready_items(Painter& p, const GameState& g, const Camera& cam) {
    float z = cam.zoom;
    // ilk tezgah karesi
    for (const ObjDef& o : g.vi().objects) {
        if (o.type != O_COUNTER) continue;
        Vec2 c = cam.w2s(o.gx + 0.5f, o.gy + 0.5f);
        for (size_t i = 0; i < g.ready.size(); i++) {
            float x = c.x + ((int)i % 4 - 1.5f) * 7 * z;
            float y = c.y - 4 * z - ((int)i / 4) * 6 * z;
            int prod_id = g.ready[i].prod;
            if (prod_id <= P_CAY_DEMLI) {
                float s = clampf(g.ready[i].quality, 0.3f, 1.f);
                Color tea = mixc(Color(232, 176, 96), Color(150, 78, 30), s);
                p.fill_ellipse(x, y - 4 * z, 3 * z, 4.2f * z, tea);
                p.fill_ellipse(x, y - 7.4f * z, 4 * z, 1.9f * z, Color(236, 196, 130));
            } else if (prod_id >= P_KAHVE_SADE && prod_id <= P_KAHVE_SEKERLI) {
                p.fill_round_rect(x - 3.4f * z, y - 6 * z, 6.8f * z, 6 * z, 1.6f * z, Color(240, 238, 232));
                p.fill_ellipse(x, y - 6 * z, 3.4f * z, 1.7f * z, Color(96, 58, 30));
            } else if (prod_id >= P_TOST_KASARLI && prod_id <= P_TOST_TON) {
                p.fill_round_rect(x - 5 * z, y - 5 * z, 10 * z, 5 * z, 1.5f * z, Color(224, 186, 122));
                p.fill_round_rect(x - 4 * z, y - 6 * z, 8 * z, 2.4f * z, 1 * z, Color(238, 210, 140));
            } else if (prod_id == P_GAZOZ || prod_id == P_SODA) {
                Color bc = prod_id == P_GAZOZ ? Color(96, 170, 96) : Color(140, 200, 230);
                p.fill_round_rect(x - 2.4f * z, y - 9 * z, 4.8f * z, 9 * z, 1.6f * z, bc);
                p.fill_round_rect(x - 1.4f * z, y - 12 * z, 2.8f * z, 3.4f * z, 1 * z, shade(bc, 0.8f));
            } else {
                // digerleri (oralet / sicak)
                Color bc = prod_id >= P_SALEP ? Color(238, 232, 220) : Color(240, 200, 90);
                p.fill_ellipse(x, y - 4 * z, 3.2f * z, 4.4f * z, bc);
                p.fill_ellipse(x, y - 7.6f * z, 4.2f * z, 1.9f * z, shade(bc, 1.1f));
            }
        }
        break;
    }
}

// ---------- ana cizim ----------
void scene_draw(Painter& p, const GameState& g, const SimCtx& c, Camera& cam, SceneFx& fx,
                const FontLib& fonts, float real_dt, int quality) {
    const VenueInfo& vi = g.vi();
    cam.view_w = p.clipW;
    cam.view_h = p.clipH;
    fx.amb_t += real_dt;

    // arka plan
    if (vi.outdoor) {
        p.grad_round_rect(0, 0, (float)cam.view_w, (float)cam.view_h, 0, Color(146, 206, 234),
                          Color(206, 232, 244));
    } else {
        p.grad_round_rect(0, 0, (float)cam.view_w, (float)cam.view_h, 0, Color(58, 46, 38),
                          Color(44, 34, 28));
    }

    draw_walls(p, g, cam, fonts, g.clock_min);
    draw_floor(p, g, cam);

    // halilar
    for (const ObjDef& o : vi.objects)
        if (o.type == O_RUG) draw_rug(p, g, cam, o.gx, o.gy, o.variant);

    // derinlik listesi
    struct Ent {
        float depth;
        int kind; // 0 obje, 1 masa, 2 musteri, 3 calisan, 4 oyuncu, 5 masa-u (okey)
        int idx;
        const ObjDef* obj;
    };
    vector<Ent> ents;
    for (int i = 0; i < (int)vi.objects.size(); i++) {
        const ObjDef& o = vi.objects[i];
        if (o.type == O_WINDOW || o.type == O_DOOR || o.type == O_CLOCK || o.type == O_MENUBOARD ||
            o.type == O_NEWS || o.type == O_RUG)
            continue;
        ents.push_back({o.gx + o.gy + 0.1f, 0, i, &o});
    }
    for (int i = 0; i < (int)g.tables.size(); i++) {
        if (!g.tables[i].active) continue;
        ents.push_back({g.tables[i].x + g.tables[i].y + 0.05f, 1, i, nullptr});
    }
    for (int i = 0; i < (int)g.customers.size(); i++) {
        const Customer& cu = g.customers[i];
        if (cu.state == CS_GONE) continue;
        ents.push_back({cu.x + cu.y + 0.35f, 2, i, nullptr});
    }
    for (int i = 0; i < (int)g.V().employees.size(); i++)
        ents.push_back({g.V().employees[i].x + g.V().employees[i].y + 0.35f, 3, i, nullptr});
    ents.push_back({g.player.x + g.player.y + 0.35f, 4, 0, nullptr});

    std::sort(ents.begin(), ents.end(), [](const Ent& a, const Ent& b) { return a.depth < b.depth; });

    float z = cam.zoom;
    for (const Ent& e : ents) {
        if (e.kind == 0) {
            const ObjDef& o = *e.obj;
            switch (o.type) {
                case O_COUNTER: draw_counter(p, g, cam, o); break;
                case O_STOVE: draw_stove(p, g, cam, o, fx.amb_t); break;
                case O_SINK: draw_sink(p, g, cam, o); break;
                case O_SHELF: draw_shelf(p, g, cam, o); break;
                case O_FRIDGE: draw_fridge(p, g, cam, o, fx.amb_t); break;
                case O_TOASTER: draw_toaster(p, g, cam, o, fx.amb_t); break;
                case O_CABINET: draw_cabinet(p, g, cam, o, fx.amb_t); break;
                case O_CASHREG: draw_cashreg(p, cam, o); break;
                case O_PLANT: draw_plant(p, cam, o, fx.amb_t); break;
                case O_PALM: draw_palm(p, cam, o, fx.amb_t); break;
                case O_UMBRELLA: draw_umbrella(p, cam, o, fx.amb_t); break;
                case O_FIREPLACE: draw_fireplace(p, cam, o, fx.amb_t); break;
                case O_RADIATOR: draw_radiator(p, cam, o); break;
                case O_OKEY: break; // masalar listesinden ciziliyor
                default: break;
            }
        } else if (e.kind == 1) {
            const TableRt& t = g.tables[e.idx];
            if (vi.objects.size() && true) {
                // okey masasi mi?
                bool is_okey = false;
                for (const ObjDef& o : vi.objects)
                    if (o.type == O_OKEY && o.gx == (int)t.x && o.gy == (int)t.y) is_okey = true;
                if (is_okey) draw_okey(p, g, cam, t, fx.amb_t);
                else draw_table(p, cam, t, g);
            }
        } else if (e.kind == 2) {
            const Customer& cu = g.customers[e.idx];
            Vec2 sp = cam.w2s(cu.x, cu.y);
            PersonStyle st;
            RNG rr((u64)cu.id * 7919u + 13);
            st.skin = Color(232, 194, 158);
            int skin_r = rr.range(0, 3);
            if (skin_r == 1) st.skin = Color(218, 176, 138);
            if (skin_r == 2) st.skin = Color(198, 152, 112);
            st.cloth = Color::hex((u32)(0x40 + rr.range(0, 190) * 0x010101));
            {
                int h = rr.range(0, 359);
                int sat = rr.range(40, 120), val = rr.range(110, 220);
                // hsv -> rgb basit
                float hh = h / 60.f, ss = sat / 255.f, vv = val / 255.f;
                int i = (int)hh;
                float f = hh - i;
                float pp = vv * (1 - ss), qq = vv * (1 - ss * f), tt = vv * (1 - ss * (1 - f));
                float r = vv, gg = vv, b = vv;
                switch (i) {
                    case 0: r = vv; gg = tt; b = pp; break;
                    case 1: r = qq; gg = vv; b = pp; break;
                    case 2: r = pp; gg = vv; b = tt; break;
                    case 3: r = pp; gg = qq; b = vv; break;
                    case 4: r = tt; gg = pp; b = vv; break;
                    default: r = vv; gg = pp; b = qq; break;
                }
                st.cloth = Color((int)(r * 255), (int)(gg * 255), (int)(b * 255));
            }
            if (rr.chance(0.4f)) st.cloth2 = Color::hex((u32)(0x40 + rr.range(0, 190) * 0x010101));
            else st.cloth2 = Color(0, 0, 0, 0);
            static const Color HAIRS[5] = {Color(38, 30, 26), Color(74, 50, 34), Color(120, 92, 54),
                                           Color(160, 156, 150), Color(52, 38, 30)};
            st.hair = HAIRS[cu.hair % 5];
            st.female = (cu.type == CT_KADIN) || (cu.face == 1 && cu.type == CT_AILE);
            st.mustache = (cu.type == CT_ESNAF || cu.type == CT_YASLI) && cu.face % 2 == 0;
            st.glasses = (cu.face == 3);
            bool walking = cu.state == CS_TO_SEAT || cu.state == CS_TO_QUEUE || cu.state == CS_TO_LEAVE ||
                           cu.state == CS_ENTER;
            bool sitting = !walking;
            float pz = z * 1.15f;
            draw_person(p, sp.x, sp.y, pz, cu.dir, cu.walk_phase, walking, sitting, st, 0, 0, fx.amb_t);

            // konusma balonu
            if (cu.bubble_t > 0 && !cu.bubble.empty()) {
                float bx = sp.x, by = sp.y - 64 * z;
                float tw = fonts.measure(FONT_MED, (int)(12 * z), cu.bubble);
                float w = minv(tw + 16 * z, 240 * z);
                float hgt = 24 * z;
                // siparis ikonlari varsa ustte oncelikli
                p.fill_round_rect(bx - w * 0.5f, by - hgt, w, hgt, 8 * z, Color(252, 250, 244, 242));
                p.fill_poly({Vec2(bx - 5 * z, by), Vec2(bx + 5 * z, by), Vec2(bx, by + 8 * z)},
                            Color(252, 250, 244, 242));
                string txt = cu.bubble;
                // kirp
                while (fonts.measure(FONT_MED, (int)(12 * z), txt) > w - 12 * z && txt.size() > 4) {
                    txt.pop_back();
                    // utf8 koprugu temizle
                    while (!txt.empty() && ((unsigned char)txt.back() & 0xC0) == 0x80) txt.pop_back();
                    if (!txt.empty() && ((unsigned char)txt.back() & 0x80)) txt.pop_back();
                }
                fonts.draw(p, FONT_MED, (int)(12 * z), bx, by - hgt + 6 * z, txt, Color(52, 44, 38), 1);
            }
            // siparis balonu (bekleyen)
            int waiting = 0;
            for (int oid : cu.orders) {
                for (auto& o : g.orders)
                    if (o.id == oid && o.status == OS_WAITING) waiting++;
            }
            if (waiting > 0 && cu.state == CS_WAITING) {
                float bx = sp.x, by = sp.y - 98 * z;
                int icons = minv(waiting, 4);
                float w = icons * 16 * z + 10 * z;
                p.fill_round_rect(bx - w * 0.5f, by - 20 * z, w, 22 * z, 7 * z, Color(255, 246, 220, 245));
                p.fill_poly({Vec2(bx - 4 * z, by + 1 * z), Vec2(bx + 4 * z, by + 1 * z),
                             Vec2(bx, by + 8 * z)},
                            Color(255, 246, 220, 245));
                int shown = 0;
                for (int oid : cu.orders) {
                    if (shown >= icons) break;
                    for (auto& o : g.orders) {
                        if (o.id != oid || o.status != OS_WAITING) continue;
                        float gx = bx - w * 0.5f + (shown + 0.5f) * 16 * z;
                        int pr = o.prod;
                        if (pr <= P_CAY_DEMLI)
                            p.fill_ellipse(gx, by - 8 * z, 3.4f * z, 5 * z,
                                           pr == P_CAY_DEMLI ? Color(150, 74, 28)
                                                             : (pr == P_CAY_ACIK ? Color(226, 174, 96)
                                                                                 : Color(192, 118, 48)));
                        else if (pr >= P_KAHVE_SADE && pr <= P_KAHVE_SEKERLI)
                            p.fill_round_rect(gx - 4 * z, by - 12 * z, 8 * z, 7 * z, 1.6f * z,
                                              Color(244, 242, 236));
                        else if (pr >= P_TOST_KASARLI && pr <= P_TOST_TON)
                            p.fill_round_rect(gx - 5 * z, by - 11 * z, 10 * z, 6 * z, 1.5f * z,
                                              Color(226, 188, 124));
                        else if (pr == P_GAZOZ || pr == P_SODA)
                            p.fill_round_rect(gx - 3 * z, by - 13 * z, 6 * z, 9 * z, 1.6f * z,
                                              pr == P_GAZOZ ? Color(96, 170, 96) : Color(140, 200, 230));
                        else
                            p.fill_ellipse(gx, by - 8 * z, 4 * z, 5.4f * z, Color(240, 204, 110));
                        shown++;
                        break;
                    }
                }
            }
        } else if (e.kind == 3) {
            const Employee& em = g.V().employees[e.idx];
            Vec2 sp = cam.w2s(em.x, em.y);
            PersonStyle st;
            st.skin = Color(230, 192, 156);
            st.cloth = Color(78, 96, 130);
            st.cloth2 = Color(0, 0, 0, 0);
            st.hair = Color(44, 34, 28);
            st.apron = true;
            bool walking = em.state == ES_WALK;
            float pz = z * 1.15f;
            draw_person(p, sp.x, sp.y, pz, em.dir, em.walk_phase, walking, false, st,
                        (int)em.tray.size(), em.dirty_carry, fx.amb_t);
            // isim etiketi
            fonts.draw(p, FONT_SEMI, (int)(10 * z), sp.x, sp.y - 64 * z, em.name, Color(250, 246, 236), 1);
        } else if (e.kind == 4) {
            Vec2 sp = cam.w2s(g.player.x, g.player.y);
            PersonStyle st;
            st.skin = Color(236, 198, 160);
            st.cloth = Color(150, 60, 54);
            st.cloth2 = Color(0, 0, 0, 0);
            st.hair = Color(40, 32, 28);
            st.apron = true;
            bool walking = g.player.path_i < (int)g.player.path.size();
            float pz = z * 1.15f;
            draw_person(p, sp.x, sp.y, pz, g.player.dir, g.player.walk_phase, walking, false, st,
                        (int)g.player.tray.size(), g.player.dirty_hands, fx.amb_t);
        }
    }

    // hazir urunler
    draw_ready_items(p, g, cam);

    // buhar
    update_steam(fx, g, cam, real_dt, quality);
    draw_steam(p, fx, z);

    // isiklandirma (saat)
    {
        float h = g.clock_min / 60.f;
        Color tint(0, 0, 0, 0);
        if (h < 10) tint = Color(255, 214, 150, 26);
        else if (h < 15) tint = Color(255, 250, 235, 8);
        else if (h < 18) tint = Color(255, 196, 120, 30);
        else if (h < 20) tint = Color(90, 70, 130, 52);
        else tint = Color(40, 44, 96, 74);
        if (g.weather == W_RAIN) tint = tint.mix(Color(60, 70, 90, 60), 0.5f);
        if (g.weather == W_SNOW) tint = tint.mix(Color(200, 214, 232, 46), 0.5f);
        if (!g.in_day && h <= 9) tint = Color(255, 220, 160, 20);
        if (tint.a > 0) p.fill_rect(0, 0, (float)cam.view_w, (float)cam.view_h, tint);
        if (quality >= 2) {
            // vinyet
            for (int i = 0; i < 3; i++) {
                float a = 26 - i * 8;
                if (a <= 0) continue;
                p.stroke_round_rect((float)i * 14, (float)i * 14, cam.view_w - (float)i * 28,
                                    cam.view_h - (float)i * 28, 40, 26, Color(10, 6, 4, a));
            }
        }
    }

    // hava olaylari
    if (quality >= 1 && (g.weather == W_RAIN || g.weather == W_SNOW)) {
        bool outdoors = vi.outdoor || quality >= 2;
        if (outdoors) {
            int n = g.weather == W_RAIN ? (quality >= 2 ? 70 : 40) : (quality >= 2 ? 60 : 34);
            for (int i = 0; i < n; i++) {
                if (fx.rain.empty() || fx.snow.empty()) break;
                Vec2& s = g.weather == W_RAIN ? fx.rain[(size_t)i % fx.rain.size()]
                                              : fx.snow[(size_t)i % fx.snow.size()];
                float speed = g.weather == W_RAIN ? 700.f : 90.f;
                s.y += speed * real_dt;
                s.x += (g.weather == W_RAIN ? -60.f : sinf(fx.amb_t * 2 + i) * 30.f) * real_dt;
                if (s.y > cam.view_h) { s.y = -20; s.x = (float)((i * 137) % maxv(cam.view_w, 1)); }
                if (s.x < -20) s.x += cam.view_w + 40;
                if (s.x > cam.view_w + 20) s.x -= cam.view_w + 40;
                if (g.weather == W_RAIN)
                    p.line(s.x, s.y, s.x - 3, s.y + 13, 1.6f, Color(190, 214, 236, 120));
                else
                    p.fill_circle(s.x, s.y, 2.2f, Color(255, 255, 255, 200));
            }
        }
    }
}

// ---------- secim ----------
int scene_pick(const GameState& g, const Camera& cam, float mx, float my, int& kind, int& index) {
    kind = 0;
    index = -1;
    // kisiler oncelikli
    float best = 26 * cam.zoom;
    for (int i = 0; i < (int)g.customers.size(); i++) {
        Vec2 sp = cam.w2s(g.customers[i].x, g.customers[i].y);
        float d = len2f(mx - sp.x, my - (sp.y - 20 * cam.zoom));
        if (d < best) { best = d; kind = 3; index = i; }
    }
    for (int i = 0; i < (int)g.V().employees.size(); i++) {
        Vec2 sp = cam.w2s(g.V().employees[i].x, g.V().employees[i].y);
        float d = len2f(mx - sp.x, my - (sp.y - 20 * cam.zoom));
        if (d < best) { best = d; kind = 4; index = i; }
    }
    if (kind) return kind;
    // masa
    for (int i = 0; i < (int)g.tables.size(); i++) {
        if (!g.tables[i].active) continue;
        Vec2 sp = cam.w2s(g.tables[i].x + 0.5f, g.tables[i].y + 0.5f);
        if (fabsf(mx - sp.x) < 30 * cam.zoom && fabsf(my - sp.y) < 17 * cam.zoom) {
            kind = 2;
            index = i;
            return kind;
        }
    }
    // nesneler
    Vec2 w = cam.s2w(mx, my);
    int tx = (int)floorf(w.x), ty = (int)floorf(w.y);
    for (const ObjDef& o : g.vi().objects) {
        if (absi(o.gx - tx) <= 0 && absi(o.gy - ty) <= 0) {
            Vec2 sp = cam.w2s(o.gx + 0.5f, o.gy + 0.5f);
            if (len2f(mx - sp.x, my - (sp.y - 12 * cam.zoom)) < 34 * cam.zoom) {
                kind = 1;
                index = (int)(&o - g.vi().objects.data());
                return kind;
            }
        }
    }
    return 0;
}
