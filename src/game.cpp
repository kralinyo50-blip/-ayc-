// game.cpp - ana oyun dongusu, HUD, paneller, popup'lar, menu ekranlari
#include "game.h"
#include "fileio.h"
#include "image.h"
#include "platform.h"
#include "audio.h"
#include <map>
#include <algorithm>

using std::to_string;
using std::sort;
using std::pair;

Platform* g_platform = nullptr;

static AudioEngine* g_audioEng = nullptr;
static string g_assets = "assets";
void game_set_audio(AudioEngine* a) { g_audioEng = a; }
void game_set_assets(const string& base) { g_assets = base; }
static void sfx_play(int id, float v = 1.f) { if (g_audioEng) g_audioEng->play(id, v); }
static void audio_music(int amb) { if (g_audioEng) g_audioEng->set_ambience(amb); }
static void audio_refresh(const Game& G) {
    if (g_audioEng)
        g_audioEng->set_volumes(G.g.settings.vol_master, G.g.settings.vol_sfx, G.g.settings.vol_amb);
}
static string asset_path(const string& rel) { return g_assets + "/" + rel; }
static Image* img_get(const string& path) {
    static std::map<string, Image> cache;
    auto it = cache.find(path);
    if (it != cache.end()) return &it->second;
    Image im;
    if (!image_load(path, im)) return nullptr;
    cache[path] = im;
    return &cache[path];
}
static const Image* image_get_cache(const char* path) { return img_get(path); }

// ---------------- renk/yardimcilar ----------------
static const Color C_PANEL(40, 29, 22, 244);
static const Color C_PANEL2(54, 40, 30, 250);
static const Color C_EDGE(212, 168, 84, 255);
static const Color C_EDGE_DIM(140, 110, 60, 255);
static const Color C_TEXT(242, 234, 220, 255);
static const Color C_DIM(176, 162, 144, 255);
static const Color C_BTN(74, 54, 38, 255);
static const Color C_BTN_H(100, 74, 48, 255);
static const Color C_BTN_D(58, 46, 36, 255);
static const Color C_GOLD(226, 182, 90, 255);
static const Color C_GOOD(110, 190, 110, 255);
static const Color C_BAD(214, 96, 84, 255);

static float maxf(float a, float b) { return a > b ? a : b; }
static float minf(float a, float b) { return a < b ? a : b; }
static Input G_cur_input;

static string time_str(float m) {
    int hh = (int)m / 60, mm = ((int)m % 60) / 5 * 5;
    char b[16];
    snprintf(b, sizeof(b), "%02d:%02d", hh, mm);
    return b;
}
static string period_tr(float m) {
    if (m < 12 * 60) return "Sabah";
    if (m < 17 * 60) return "Öğlen";
    if (m < 21 * 60) return "Akşam";
    return "Gece";
}
static string week_tr(int d) {
    static const char* names[7] = {"Pazartesi", "Salı", "Çarşamba", "Perşembe", "Cuma",
                                   "Cumartesi", "Pazar"};
    return names[(d - 1) % 7];
}
static int rep_stars(float rep0100) { return clampi((int)(rep0100 / 20.f + 0.5f), 0, 5); }
static void draw_stars(Painter& p, float cx, float cy, int n, float r = 6.f) {
    float total = 5 * (r * 2 + 3) - 3;
    float x0 = cx - total / 2 + r;
    for (int i = 0; i < 5; i++) {
        float x = x0 + i * (r * 2 + 3);
        if (i < n) {
            p.fill_circle(x, cy, r, C_GOLD);
            p.fill_circle(x - r * 0.25f, cy - r * 0.25f, r * 0.35f, Color(255, 235, 170));
        } else {
            p.stroke_circle(x, cy, r, 1.6f, Color(120, 100, 70));
        }
    }
}

static const char* cus_state_tr(int st) {
    switch (st) {
        case CS_ENTER: return "Girişte";
        case CS_TO_SEAT: return "Masaya gidiyor";
        case CS_TO_QUEUE: return "Sıraya gidiyor";
        case CS_QUEUE: return "Sırada";
        case CS_ORDERING: return "Sipariş veriyor";
        case CS_WAITING: return "Sipariş bekliyor";
        case CS_PARTIAL: return "Kısmen alındı";
        case CS_DRINKING: return "içiyor";
        case CS_TO_LEAVE: return "Ayrılıyor";
        case CS_PAYING: return "Ödeme yapıyor";
        default: return "Gitti";
    }
}
static const char* emp_task_tr(int t) {
    switch (t) {
        case ET_SERVE: return "Servis";
        case ET_COLLECT: return "Toplama";
        default: return "Yıkama";
    }
}

// ---------------- buton / panel ----------------
static bool in_rect(const Input& in, float x, float y, float w, float h) {
    return in.mx >= x && in.mx < x + w && in.my >= y && in.my < y + h;
}
// style: 0 normal, 1 altin, 2 kirmizi, 3 hayalet
static bool btn(Game& G, Painter& p, float x, float y, float w, float h, const string& label,
               int style = 0, bool enabled = true, FontId ff = FONT_MED, int px = 16) {
    const Input& in = G_cur_input;
    if (G.ui_locked) enabled = false;
    bool hov = enabled && !G.consumed && in_rect(in, x, y, w, h);
    Color bg, tx = C_TEXT;
    switch (style) {
        case 1: bg = hov ? Color(238, 198, 110) : C_GOLD; tx = Color(40, 28, 16); break;
        case 2: bg = hov ? Color(226, 112, 98) : Color(196, 84, 72); break;
        case 3: bg = hov ? Color(70, 56, 42, 255) : Color(0, 0, 0, 0); break;
        default: bg = hov ? C_BTN_H : C_BTN; break;
    }
    if (!enabled) { bg = C_BTN_D; tx = Color(130, 122, 110); }
    if (bg.a > 0) p.fill_round_rect(x, y, w, h, 6, bg);
    if (style == 3 || style == 1)
        p.stroke_round_rect(x, y, w, h, 6, 1.5f, style == 1 ? Color(120, 88, 40) : C_EDGE_DIM);
    else
        p.stroke_round_rect(x, y, w, h, 6, 1.5f, Color(30, 22, 16, 255));
    G.fonts.draw(p, ff, px, x + w / 2, y + h / 2 - px * 0.62f, label, tx, 1, w - 10);
    if (hov && in.lmb_pressed) {
        G.consumed = true;
        sfx_play(SFX_CLICK, 0.7f);
        return true;
    }
    return false;
}
static void panel_box(Painter& p, float x, float y, float w, float h) {
    p.fill_round_rect(x, y, w, h, 10, C_PANEL);
    p.stroke_round_rect(x, y, w, h, 10, 2, C_EDGE_DIM);
    p.fill_round_rect(x, y, w, 42, 10, C_PANEL2);
    p.fill_rect(x, y + 34, w, 8, C_PANEL2);
    p.line(x, y + 42, x + w, y + 42, 1.5f, C_EDGE_DIM);
}
static void draw_bar(Painter& p, float x, float y, float w, float h, float frac, Color col,
                     const string& label = "", FontLib* f = nullptr) {
    frac = clampf(frac, 0.f, 1.f);
    p.fill_round_rect(x, y, w, h, h / 2, Color(28, 22, 18));
    if (frac > 0.01f) p.fill_round_rect(x, y, w * frac, h, h / 2, col);
    p.stroke_round_rect(x, y, w, h, h / 2, 1, Color(20, 14, 10, 255));
    if (f && !label.empty())
        f->draw(p, FONT_MED, (int)(h + 2), x + w / 2, y - 3, label, C_TEXT, 1, w - 8);
}

// ---------------- ana menu ----------------
static void draw_menu(Game& G, Painter& p, float dt) {
    const Image* bg = image_get_cache(asset_path("images/menu_bg.jpg").c_str());
    if (bg) p.blit(*bg, 0.f, 0.f, (float)G.frame_w, (float)G.frame_h, 1.f);
    else p.clear(Color(46, 34, 26));
    p.fill_rect(0, 0, (float)G.frame_w, (float)G.frame_h, Color(18, 12, 8, 120));
    p.fill_rect(0, 0, (float)G.frame_w, 96, Color(24, 16, 10, 150));

    float cx = G.frame_w * 0.5f;
    G.fonts.draw(p, FONT_BOLD, 96, cx, 116, "ÇAY OCAĞI", Color(30, 18, 10, 255), 1);
    G.fonts.draw(p, FONT_BOLD, 96, cx - 3, 112, "ÇAY OCAĞI", C_GOLD, 1);
    G.fonts.draw(p, FONT_SEMI, 24, cx, 240, "Türk Çay Ocağı İşletme Simülasyonu",
                 C_TEXT, 1);

    float bw = 400, bh = 62, bx = cx - bw / 2, by = 330;
    int step = 76;
    if (G.has_save) {
        if (btn(G, p, bx, by, bw, bh, "Devam Et", 1, true, FONT_SEMI, 22)) {
            string err;
            if (load_game(G.g, err)) {
                G.c.g = &G.g;
                if (G.g.tables.empty()) sim_init_day(G.c);
                G.screen = SCR_GAME;
                G.need_focus = true;
                G.toast_show(string(G.g.vi().name) + " yüklendi.");
                audio_music(G.g.vi().ambience);
            } else G.toast_show("Kayıt yüklenemedi: " + err);
        }
        by += step;
    }
    if (btn(G, p, bx, by, bw, bh, "Yeni Oyun", G.has_save ? 0 : 1, true, FONT_SEMI, 22)) {
        if (G.has_save && !G.menu_new_confirm) {
            G.menu_new_confirm = true;
            G.toast_show("Dikkat: mevcut kayıt ezilecek • tekrar tıklayın.");
        } else {
            G.menu_new_confirm = false;
            G.screen = SCR_VENUE;
        }
    }
    by += step;
    if (btn(G, p, bx, by, bw, bh, "Ayarlar", 0, true, FONT_SEMI, 22)) {
        G.settings_from = SCR_MENU;
        G.screen = SCR_SETTINGS;
    }
    by += step;
    if (btn(G, p, bx, by, bw, bh, "Çıkış", 2, true, FONT_SEMI, 22)) G.quit_req = true;

    G.fonts.draw(p, FONT_REG, 15, cx, (float)G.frame_h - 46,
                 "Sol tık: seç / etkileşim  •  Sağ tık: geri  •  Tekerlek: zoom  •  "
                 "E: etkileşim  •  TAB: işletme  •  ESC: duraklat",
                 Color(222, 210, 192, 235), 1);
    G.fonts.draw(p, FONT_REG, 14, cx, (float)G.frame_h - 24,
                 "v1.0  •  Yerel oyun  •  Otomatik kayıt  •  Çevrimdışı lig",
                 Color(178, 164, 148, 220), 1);
    (void)dt;
}

// ---------------- mekan secimi ----------------
static int seats_of(const GameState& g, int venue) {
    (void)g;
    int n = 0;
    for (const ObjDef& o : venue_info(venue).objects)
        if (o.type == O_TABLE) n += (o.variant == 1 ? 4 : 2);
    return n;
}

static void draw_venue_select(Game& G, Painter& p) {
    const Image* bg = image_get_cache(asset_path("images/menu_bg.jpg").c_str());
    if (bg) p.blit(*bg, 0.f, 0.f, (float)G.frame_w, (float)G.frame_h, 1.f);
    p.fill_rect(0, 0, (float)G.frame_w, (float)G.frame_h, Color(18, 12, 8, 155));
    G.fonts.draw(p, FONT_BOLD, 40, G.frame_w * 0.5f, 34, "İşletmeni Seç", C_GOLD, 1);

    float lx = 60, ly = 106, lw = 560, rh = 94, gap = 12;
    for (int i = 0; i < V_COUNT; i++) {
        const VenueInfo& v = venue_info(i);
        float y = ly + i * (rh + gap);
        if (y + rh > G.frame_h - 90) break;
        bool sel = (G.venue_cursor == i);
        bool unlocked = G.g.venues[i].unlocked;
        bool hov = in_rect(G_cur_input, lx, y, lw, rh) && !G.consumed;
        Color bgc = sel ? Color(78, 57, 40, 250) : (hov ? Color(62, 48, 36, 240) : Color(36, 27, 20, 232));
        p.fill_round_rect(lx, y, lw, rh, 8, bgc);
        p.stroke_round_rect(lx, y, lw, rh, 8, sel ? 2.5f : 1.5f, sel ? C_EDGE : C_EDGE_DIM);
        if (!unlocked) p.fill_round_rect(lx, y, lw, rh, 8, Color(20, 16, 12, 120));
        G.fonts.draw(p, FONT_SEMI, 21, lx + 18, y + 12, v.name, unlocked ? C_TEXT : Color(152, 144, 132));
        G.fonts.draw(p, FONT_REG, 15, lx + 18, y + 44,
                     "Kira " + money_str((long long)v.rent) + " / gün  •  " +
                         to_string(seats_of(G.g, i)) + " kişilik",
                     C_DIM);
        G.fonts.draw(p, FONT_REG, 14, lx + 18, y + 68, v.desc, Color(200, 186, 166), 0, lw - 130);
        if (!unlocked)
            G.fonts.draw(p, FONT_SEMI, 15, lx + lw - 18, y + 12,
                         "Kilitli (Sv." + to_string(v.unlock_level) + ")", C_BAD, 2);
        if (hov && G_cur_input.lmb_pressed) {
            G.consumed = true;
            G.venue_cursor = i;
            sfx_play(SFX_CLICK, 0.7f);
        }
    }

    float rx = 660, rw = (float)G.frame_w - 660 - 60, ry = 106, rh2 = (float)G.frame_h - 106 - 96;
    p.fill_round_rect(rx, ry, rw, rh2, 10, C_PANEL);
    p.stroke_round_rect(rx, ry, rw, rh2, 10, 2, C_EDGE_DIM);
    const VenueInfo& v = venue_info(G.venue_cursor);
    bool unlocked = G.g.venues[G.venue_cursor].unlocked;
    const Image* img = image_get_cache(asset_path("images/" + string(v.view_image)).c_str());
    float img_h = minf(300.f, rh2 - 240.f);
    if (img) {
        float target_w = rw - 40;
        float scale = maxf(target_w / img->w, img_h / img->h);
        float sw = target_w / scale, sh = img_h / scale;
        float sx = (img->w - sw) / 2, sy = (img->h - sh) / 2;
        p.set_clip((int)(rx + 20), (int)(ry + 20), (int)(rw - 40), (int)img_h);
        p.blit(*img, rx + 20 - sx * scale, ry + 20 - sy * scale, img->w * scale, img->h * scale, 1.f);
        p.reset_clip();
        p.stroke_round_rect(rx + 20, ry + 20, rw - 40, img_h, 6, 2, C_EDGE_DIM);
    } else {
        p.fill_round_rect(rx + 20, ry + 20, rw - 40, img_h, 6, Color(70, 56, 42));
    }
    float ty = ry + 20 + img_h + 14;
    G.fonts.draw(p, FONT_BOLD, 28, rx + 20, ty, v.name, C_GOLD);
    if (v.subtitle && v.subtitle[0])
        G.fonts.draw(p, FONT_MED, 16, rx + rw - 20, ty + 8, v.subtitle, C_DIM, 2);
    ty += 42;
    G.fonts.draw_wrapped(p, FONT_REG, 16, rx + 20, ty, rw - 40, v.desc, C_TEXT);
    ty += 56;
    G.fonts.draw(p, FONT_MED, 16, rx + 20, ty,
                 "Kira: " + money_str((long long)v.rent) + "/gün   •   " +
                     to_string(seats_of(G.g, G.venue_cursor)) + " kişilik   •   " +
                     (v.outdoor ? "Açık hava" : "Kapalı mekan"),
                 C_DIM);
    ty += 26;
    G.fonts.draw(p, FONT_MED, 16, rx + 20, ty,
                 "Başlangıç: " + money_str(CFG::START_MONEY) + "   •   Mükemmel müşteri gürü: " +
                     string(v.ambience_name ? v.ambience_name : "-"),
                 C_DIM);

    float bw = 300;
    float btn_y = ry + rh2 - 74;
    if (!unlocked) {
        string why = "Kilitli: Seviye " + to_string(v.unlock_level) + " + " + money_str(v.unlock_cost);
        if (G.g.level < v.unlock_level) why += " (oyun içinden açılır)";
        G.fonts.draw(p, FONT_SEMI, 17, rx + rw / 2, btn_y - 34, why, C_BAD, 1, rw - 60);
    }
    if (btn(G, p, rx + rw / 2 - bw / 2, btn_y, bw, 56, unlocked ? "BAŞLA" : "Kilitli", 1, unlocked,
            FONT_BOLD, 22)) {
        new_game(G.g, G.venue_cursor);
        G.c.g = &G.g;
        G.c.build_grid();
        sim_init_day(G.c);
        G.c.toasts.clear();
        G.screen = SCR_GAME;
        G.need_focus = true;
        G.day_end_modal = false;
        G.side = SIDE_NONE;
        G.popup = POP_NONE;
        G.paused = false;
        G.has_save = false;
        G.toast_show(string(v.name) + " açıldı • günü açın!");
        audio_music(v.ambience);
        sfx_play(SFX_LEVELUP);
    }
    if (btn(G, p, 60, (float)G.frame_h - 76, 200, 52, "← Geri", 3, true, FONT_SEMI, 18))
        G.screen = SCR_MENU;
}

// ---------------- ayarlar ----------------
static void draw_settings(Game& G, Painter& p, bool in_game) {
    if (in_game) {
        p.fill_rect(0, 0, (float)G.frame_w, (float)G.frame_h, Color(14, 10, 8, 175));
    } else {
        const Image* bg = image_get_cache(asset_path("images/menu_bg.jpg").c_str());
        if (bg) p.blit(*bg, 0.f, 0.f, (float)G.frame_w, (float)G.frame_h, 1.f);
        p.fill_rect(0, 0, (float)G.frame_w, (float)G.frame_h, Color(18, 12, 8, 160));
    }
    float w = 640, h = 560, x = (G.frame_w - w) / 2, y = (G.frame_h - h) / 2;
    panel_box(p, x, y, w, h);
    G.fonts.draw(p, FONT_BOLD, 26, x + w / 2, y + 8, "Ayarlar", C_GOLD, 1);

    Settings& s = G.g.settings;
    float ry = y + 70, rowh = 66, rx = x + 30, rw = w - 60;

    auto row_label = [&](const string& t, const string& val) {
        G.fonts.draw(p, FONT_MED, 18, rx, ry + 8, t, C_TEXT);
        G.fonts.draw(p, FONT_SEMI, 18, rx + rw, ry + 8, val, C_GOLD, 2);
    };
    row_label("Müzik Ses Seviyesi", to_string((int)(s.vol_amb * 100)) + "%");
    if (btn(G, p, rx, ry + 34, 46, 26, "-", 0)) { s.vol_amb = clampf(s.vol_amb - 0.05f, 0.f, 1.f); audio_refresh(G); }
    draw_bar(p, rx + 56, ry + 42, rw - 170, 14, s.vol_amb, C_GOLD);
    if (btn(G, p, rx + rw - 46, ry + 34, 46, 26, "+", 0)) { s.vol_amb = clampf(s.vol_amb + 0.05f, 0.f, 1.f); audio_refresh(G); }
    ry += rowh;
    row_label("Ses Efektleri", to_string((int)(s.vol_sfx * 100)) + "%");
    if (btn(G, p, rx, ry + 34, 46, 26, "-", 0)) { s.vol_sfx = clampf(s.vol_sfx - 0.05f, 0.f, 1.f); audio_refresh(G); }
    draw_bar(p, rx + 56, ry + 42, rw - 170, 14, s.vol_sfx, Color(120, 180, 220));
    if (btn(G, p, rx + rw - 46, ry + 34, 46, 26, "+", 0)) { s.vol_sfx = clampf(s.vol_sfx + 0.05f, 0.f, 1.f); audio_refresh(G); }
    ry += rowh;
    {
        string lbl = s.fps_limit == 0 ? "Sınırsız" : to_string(s.fps_limit) + " FPS";
        row_label("FPS Sınırı", lbl);
        if (btn(G, p, rx, ry + 34, 150, 30, "Çevir"))
            s.fps_limit = s.fps_limit == 0 ? 30 : s.fps_limit == 30 ? 60 : s.fps_limit == 60 ? 144 : 0;
        ry += rowh;
    }
    row_label("Ekran", s.fullscreen ? "Tam Ekran" : "Pencere");
    if (btn(G, p, rx, ry + 34, 150, 30, "Çevir")) {
        s.fullscreen = !s.fullscreen;
        if (g_platform) g_platform->set_fullscreen(s.fullscreen);
    }
    ry += rowh;
    {
        static const char* qn[3] = {"Düşük", "Orta", "Yüksek"};
        row_label("Görüntü Kalitesi", qn[clampi(s.quality, 0, 2)]);
        if (btn(G, p, rx, ry + 34, 150, 30, "Çevir")) s.quality = (s.quality + 1) % 3;
        ry += rowh;
    }

    if (btn(G, p, x + w / 2 - 110, y + h - 66, 220, 44, "Geri", 1, true, FONT_SEMI, 18)) {
        G.screen = G.settings_from;
        audio_refresh(G);
    }
}

// ---------------- HUD ----------------
static void draw_hud(Game& G, Painter& p) {
    float W = (float)G.frame_w, H = (float)G.frame_h;
    GameState& g = G.g;

    p.fill_rect(0, 0, W, 52, Color(32, 23, 17, 246));
    p.fill_rect(0, 50, W, 2, C_EDGE_DIM);

    float x = 18;
    G.fonts.draw(p, FONT_BOLD, 24, x, 12, money_str(g.money), g.money < 500 ? C_BAD : C_GOLD);
    x += 250;
    G.fonts.draw(p, FONT_MED, 17, x, 5, to_string(g.day) + ". Gün  " + week_tr(g.day), C_TEXT);
    G.fonts.draw(p, FONT_REG, 14, x, 28, "Kira " + money_str((long long)g.vi().rent) + "  •  " +
                                             season_name(season_of_day(g.day)),
                 C_DIM);
    x += 310;
    G.fonts.draw(p, FONT_SEMI, 17, x, 5, weather_name(g.weather), C_TEXT);
    G.fonts.draw(p, FONT_REG, 14, x, 28, period_tr(g.clock_min), C_DIM);
    x += 150;
    Color clock_col = g.clock_min < 12 * 60 ? Color(150, 210, 150)
                     : g.clock_min < 17 * 60 ? Color(230, 200, 130)
                     : g.clock_min < 21 * 60 ? Color(235, 160, 110)
                                             : Color(150, 160, 220);
    G.fonts.draw(p, FONT_BOLD, 30, x, 8, time_str(g.clock_min), clock_col);
    draw_bar(p, x + 128, 24, 230, 10, (g.clock_min - CFG::DAY_START) / (CFG::DAY_END - CFG::DAY_START), clock_col);
    G.fonts.draw(p, FONT_REG, 12, x + 126, 4, "08:00", C_DIM);
    G.fonts.draw(p, FONT_REG, 12, x + 358 - 34, 4, "21:00", C_DIM);

    // sag: itibar + seviye
    float rx = W - 18;
    int stars = rep_stars(g.reputation);
    G.fonts.draw(p, FONT_SEMI, 15, rx, 4, "Itibar " + to_string(stars) + "/5", C_GOLD, 2);
    draw_stars(p, rx - 62, 34, stars, 5.5f);
    rx -= 130;
    string lvl_s = "Seviye " + to_string(g.level);
    float lvl_w = G.fonts.measure(FONT_SEMI, 17, lvl_s);
    G.fonts.draw(p, FONT_SEMI, 17, rx, 5, lvl_s, C_TEXT, 2);
    draw_bar(p, rx - 230, 30, 230, 10, g.xp / (float)xp_need(g.level), C_GOOD);
    G.fonts.draw(p, FONT_REG, 12, rx - 120, 25, to_string(g.xp) + "/" + to_string(xp_need(g.level)), C_DIM, 1);

    // alt cubuk
    p.fill_rect(0, H - 46, W, 46, Color(32, 23, 17, 246));
    p.fill_rect(0, H - 47, W, 2, C_EDGE_DIM);

    string hint = "Tıkla: seç • E: istasyon • TAB: işletme • ESC: duraklat";
    if (!g.in_day) hint = "Ocağ kapalı • aşağıdaki düşme ile günü aç";
    else if (g.brew.kettle_heat < 0.99f && g.brew.kettle_water > 0.01f)
        hint = "Kaynarlık ısınıyor • ocağa tıkla • dem " +
               to_string((int)(dem_strength(g.brew) * 100)) + "%";
    else if (g.ready.empty() && g.in_day) hint = "Tezgah boş • Şraftan çay doldur";
    G.fonts.draw(p, FONT_REG, 15, 18, H - 32, hint, C_DIM);

    struct Item { const char* t; int side; };
    static const Item items[] = {{"İşletme", SIDE_ISLETME}, {"Stok", SIDE_STOK},
                                 {"Çırak", SIDE_CALISAN}, {"Görev", SIDE_GOREV},
                                 {"Lig", SIDE_LIG}, {"Yardım", SIDE_YARDIM}};
    float bw = 94, gapx = 6;
    float bx = (W - (6 * bw + 5 * gapx)) / 2 - 40;
    for (int i = 0; i < 6; i++) {
        bool act = G.side == items[i].side;
        if (btn(G, p, bx, H - 40, bw, 34, items[i].t, act ? 1 : 3, true, FONT_MED, 15))
            G.side = act ? SIDE_NONE : items[i].side;
        bx += bw + gapx;
    }

    float sx = W - 18;
    if (btn(G, p, sx - 100, H - 40, 100, 34, "Menü (Esc)", 3, true, FONT_MED, 15)) G.paused = true;
    sx -= 108;
    if (btn(G, p, sx - 92, H - 40, 92, 34, "Kaydet", 3, true, FONT_MED, 15)) {
        if (save_game(g)) G.toast_show("Oyun kaydedildi.");
        else G.toast_show("Kaydetme başarısız!");
    }
    sx -= 100;
    static const char* spd[4] = {"II", "1×", "2×", "4×"};
    for (int i = 3; i >= 0; i--) {
        sx -= 54;
        bool act = (int)g.speed_idx == i;
        if (btn(G, p, sx, H - 40, 48, 34, spd[i], act ? 1 : 3, true, FONT_SEMI, 16)) {
            g.settings.default_speed = i;
            g.speed_idx = i;
        }
    }

    // gunu ac
    if (!g.in_day && !G.day_end_modal && G.screen == SCR_GAME && !G.paused) {
        float bw2 = 360, bx2 = (W - bw2) / 2, by2 = H - 136;
        float pulse = 0.5f + 0.5f * sinf(G.t * 4);
        p.fill_round_rect(bx2 - 5, by2 - 5, bw2 + 10, 66, 12, Color(226, 182, 90, (int)(70 + pulse * 90)));
        string lab = (g.day == 1 && g.day_orders == 0) ? "GÜNÜ AŞLA  •  08:00"
                                                       : "YENİ GÜNÜ BAŞLA  •  " +
                                                             time_str(CFG::DAY_START);
        if (btn(G, p, bx2, by2, bw2, 56, lab, 1, true, FONT_BOLD, 20)) {
            if (act_start_day(G.c)) {
                audio_music(g.vi().ambience);
                sfx_play(SFX_DOOR, 0.9f);
                G.toast_show("Kepenk açıldı • " + string(weather_name(g.weather)) + " hava.");
            } else G.toast_show("Gün başlatılamadı.");
        }
    }

    // toast
    if (G.toast_t > 0) {
        float tw = G.fonts.measure(FONT_SEMI, 18, G.toast) + 44;
        float tx = (W - tw) / 2, ty = 62;
        p.fill_round_rect(tx, ty, tw, 40, 8, Color(30, 24, 18, 232));
        p.stroke_round_rect(tx, ty, tw, 40, 8, 1.5f, C_EDGE_DIM);
        G.fonts.draw(p, FONT_SEMI, 18, W / 2, ty + 9, G.toast, Color(255, 242, 214), 1);
    }
}

// ---------------- popup'lar ----------------
static float order_wait_of_g(const GameState& g, const Customer& cu) {
    for (const Order& o : g.orders)
        if (o.customer == cu.id && o.status == OS_WAITING) return order_wait(o);
    return 0.f;
}
static int find_obj(const GameState& g, int type) {
    for (int i = 0; i < (int)g.vi().objects.size(); i++)
        if (g.vi().objects[i].type == type) return i;
    return -1;
}
static int table_index_of(const GameState& g, const ObjDef& o) {
    for (int i = 0; i < (int)g.tables.size(); i++)
        if ((int)g.tables[i].x == o.gx && (int)g.tables[i].y == o.gy) return i;
    return -1;
}
static bool mats_ok(const GameState& g, const ProductInfo& pd) {
    for (int k = 0; k < 3; k++) {
        if (pd.rec_stock[k] < 0) continue;
        if (g.V().stock[pd.rec_stock[k]] < pd.rec_qty[k] - 0.0001f) return false;
    }
    return true;
}
static string prep_time_str(int prep) {
    switch (prep) {
        case PREP_COFFEE: return "11 dk";
        case PREP_POT: return "12 dk";
        case PREP_TOASTER: return "14 dk";
        case PREP_MIX: return "6 dk";
        case PREP_FRIDGE: return "4 dk";
        default: return "";
    }
}

static void draw_popup(Game& G, Painter& p) {
    if (G.popup == POP_NONE) return;
    const Input& in = G_cur_input;
    float W = (float)G.frame_w, H = (float)G.frame_h;
    GameState& g = G.g;

    // hangi istasyon (obje) - masa disi popup'larda obje gerekmez
    int oi = G.popup_obj;
    if (oi < 0 || oi >= (int)g.vi().objects.size()) {
        if (G.popup == POP_MASA) { /* masa indexi ayri */ }
        else if (G.popup != POP_NONE) { G.popup = POP_NONE; return; }
    }
    ObjDef dummy_o{};
    const ObjDef& o = (oi >= 0 && oi < (int)g.vi().objects.size()) ? g.vi().objects[oi] : dummy_o;

    float w = 580, h = 420;
    bool wide = (G.popup == POP_CASH || G.popup == POP_FRIDGE || G.popup == POP_STOVE);
    if (wide) { w = 640; h = 470; }
    float x = (W - w) / 2, y = H - h - 66;
    G.pop_rect = {x, y, w, h};

    panel_box(p, x, y, w, h);
    G.ui_blocks.push_back({x, y, w, h});
    G.ui_locked = false; // popup kendi butonlari calisir (HUD kilitliyken cizilmez zaten)

    if (btn(G, p, x + w - 44, y + 7, 36, 28, "X", 3, true, FONT_SEMI, 15)) G.popup = POP_NONE;

    float tx = x + 24, ty = y + 54, tw = w - 48;
    float list_y0 = ty, list_y1 = y + h - 16;
    p.set_clip((int)x, (int)(ty - 6), (int)w, (int)(y + h - ty + 6));

    auto mat_line = [&](const ProductInfo& pd) -> string {
        string s;
        for (int k = 0; k < 3; k++) {
            if (pd.rec_stock[k] < 0) continue;
            if (!s.empty()) s += " ";
            s += stock_item_name(pd.rec_stock[k]);
        }
        return s;
    };

    switch (G.popup) {
    case POP_STOVE: {
        G.fonts.draw(p, FONT_BOLD, 22, tx, ty, "Ocak • Kaynarlık • Demlik", C_GOLD);
        ty += 40;
        draw_bar(p, tx, ty, tw, 16, g.brew.kettle_heat,
                 g.brew.kettle_heat >= 0.99f ? C_GOOD : C_BAD,
                 "Kaynarlık: " + to_string((int)(g.brew.kettle_heat * 100)) + "% • " +
                     to_string((int)(g.brew.kettle_water * 1000)) + "/1600 ml",
                 &G.fonts);
        ty += 40;
        float bw = (tw - 10) / 2;
        if (btn(G, p, tx, ty, bw, 40, "Su Doldur (-0,5 bidon)", 0, g.V().stock[ST_SU] >= 0.5f)) {
            act_fill_kettle(G.c);
        }
        if (btn(G, p, tx + bw + 10, ty, bw, 40, "Çay Ekle (demle)", 0,
                g.V().stock[ST_SU] >= 0.75f && g.V().stock[ST_CAY] >= 0.026f)) {
            act_add_tea(G.c);
        }
        ty += 52;
        float str = dem_strength(g.brew);
        Color sc = str >= 0.82f ? Color(210, 120, 60) : str >= 0.34f ? Color(196, 168, 96) : Color(120, 160, 120);
        draw_bar(p, tx, ty, tw, 16, str, sc,
                 "Dem: " + to_string((int)(str * 100)) + "%  •  Kalite: " +
                     to_string((int)(g.brew.dem_quality * 100)) + "%  •  " +
                     to_string((int)g.brew.dem_steep) + " dk",
                 &G.fonts);
        ty += 40;
        float bw2 = (tw - 20) / 3;
        if (btn(G, p, tx, ty, bw2, 38, g.brew.dem_on_stove ? "Ocaktan Al" : "Ocakta Demle", 3,
                g.brew.dem_water > 0.01f))
            act_toggle_stove(G.c);
        if (btn(G, p, tx + bw2 + 10, ty, bw2, 38, "Su Ekle (0,15L)", 0, g.brew.kettle_heat >= 0.99f))
            act_add_dem_water(G.c);
        if (btn(G, p, tx + 2 * (bw2 + 10), ty, bw2, 38, "Demliği Boşalt", 2, g.brew.dem_tea > 0))
            act_clean_demlik(G.c);
        ty += 52;
        G.fonts.draw(p, FONT_SEMI, 16, tx, ty, "Cezve & Tencere", C_TEXT);
        ty += 28;
        int shown = 0;
        for (int pid = 0; pid < P_COUNT && shown < 4; pid++) {
            const ProductInfo& pd = prod(pid);
            if (!product_available(g, pid)) continue;
            if (pd.prep != PREP_COFFEE && pd.prep != PREP_POT) continue;
            float ry = ty + shown * 48;
            p.fill_round_rect(tx, ry, tw, 44, 6, Color(50, 38, 28));
            G.fonts.draw(p, FONT_SEMI, 15, tx + 10, ry + 4, pd.name, C_TEXT);
            G.fonts.draw(p, FONT_REG, 12, tx + 10, ry + 24,
                         "₺" + to_string(pd.price) + "  •  " + prep_time_str(pd.prep) + "  •  " +
                             mat_line(pd),
                         C_DIM, 0, tw - 140);
            bool ok = mats_ok(g, pd) && g.ready.size() < CFG::COUNTER_READY;
            if (btn(G, p, tx + tw - 116, ry + 6, 106, 32, "Hazırla", 1, ok)) {
                if (act_start_prep(G.c, pd.prep, pid)) G.toast_show(string(pd.name) + " başladı.");
            }
            shown++;
        }
        break;
    }
    case POP_SHELF: {
        G.fonts.draw(p, FONT_BOLD, 22, tx, ty, "Çay Şraftı", C_GOLD);
        ty += 40;
        float str = dem_strength(g.brew);
        draw_bar(p, tx, ty, tw, 16, str,
                 str >= 0.82f ? Color(210, 120, 60) : str >= 0.34f ? Color(196, 168, 96) : Color(120, 160, 120),
                 "Dem: " + to_string((int)(str * 100)) + "% • " + to_string((int)(g.brew.dem_quality * 100)) +
                     "% kalite • Temiz bardak: " + to_string(g.V().clean_glasses) + "/" +
                     to_string(glass_cap(g)),
                 &G.fonts);
        ty += 44;
        G.fonts.draw(p, FONT_REG, 14, tx, ty,
                     "Kaynar: " + (g.brew.kettle_heat >= 0.99f ? string("hazır") : string("değil")) +
                         "  •  Tezgah: " + to_string((int)g.ready.size()) + "/" +
                         to_string(CFG::COUNTER_READY) + "  •  Elinde: " +
                         to_string((int)g.player.tray.size()),
                     C_DIM);
        ty += 34;
        const char* names[3] = {"Açık", "Normal", "Demli"};
        float bw = (tw - 20) / 3;
        for (int s = 0; s < 3; s++) {
            float need = s == 0 ? 0.34f : s == 1 ? 0.58f : 0.82f;
            bool ok = str >= need - 0.02f && g.brew.kettle_heat >= 0.99f &&
                      g.V().clean_glasses > 0 && g.ready.size() < CFG::COUNTER_READY;
            if (btn(G, p, tx + s * (bw + 10), ty, bw, 52, string("Çay: ") + names[s], ok ? 1 : 0, ok,
                    FONT_SEMI, 17)) {
                if (act_pour_tea(G.c, s)) G.toast_show(string(names[s]) + " çay dolduruldu • tezgaha.");
                else G.toast_show("Doldurulamadı • dem/kaynar/koşullar.");
            }
        }
        ty += 66;
        // hazir urunler kisa liste
        G.fonts.draw(p, FONT_SEMI, 15, tx, ty, "Tezgah:", C_TEXT);
        ty += 24;
        string ready_s;
        for (const ReadyItem& r : g.ready) ready_s += string(prod(r.prod).name) + "  ";
        if (ready_s.empty()) ready_s = "(boş)";
        G.fonts.draw_wrapped(p, FONT_REG, 14, tx, ty, tw, ready_s, C_DIM, 0, 18);
        break;
    }
    case POP_FRIDGE: {
        G.fonts.draw(p, FONT_BOLD, 22, tx, ty, "Dolap • Oralet & Soşuk", C_GOLD);
        ty += 38;
        int shown = 0;
        for (int pid = 0; pid < P_COUNT; pid++) {
            const ProductInfo& pd = prod(pid);
            if (pd.prep != PREP_FRIDGE && pd.prep != PREP_MIX) continue;
            if (!product_available(g, pid)) continue;
            float ry = ty + shown * 50 - G.popup_scroll;
            if (ry + 46 > list_y0 - 6 && ry < list_y1) {
                p.fill_round_rect(tx, ry, tw, 46, 6, Color(50, 38, 28));
                G.fonts.draw(p, FONT_SEMI, 15, tx + 10, ry + 4, pd.name, C_TEXT);
                bool ok = mats_ok(g, pd) && g.ready.size() < CFG::COUNTER_READY;
                G.fonts.draw(p, FONT_REG, 12, tx + 10, ry + 25,
                             "₺" + to_string(pd.price) + "  •  " + prep_time_str(pd.prep) +
                                 (ok ? "" : (mats_ok(g, pd) ? "  • tezgah dolu" : "  • malzeme yok")),
                             ok ? C_DIM : C_BAD, 0, tw - 140);
                if (btn(G, p, tx + tw - 116, ry + 7, 106, 32, "Hazırla", 1, ok)) {
                    if (act_start_prep(G.c, pd.prep, pid)) G.toast_show(string(pd.name) + " başladı.");
                }
            }
            shown++;
        }
        float content = shown * 50.f;
        float view = list_y1 - list_y0;
        G.popup_scroll = clampf(G.popup_scroll, 0.f, maxf(0.f, content - view));
        if (content > view) G.fonts.draw(p, FONT_REG, 12, x + w - 30, y + h - 24, "v", C_DIM, 1);
        break;
    }
    case POP_TOASTER: {
        G.fonts.draw(p, FONT_BOLD, 22, tx, ty, "Tost Makinesi", C_GOLD);
        ty += 40;
        int shown = 0;
        for (int pid = 0; pid < P_COUNT; pid++) {
            const ProductInfo& pd = prod(pid);
            if (pd.prep != PREP_TOASTER || !product_available(g, pid)) continue;
            float ry = ty + shown * 50;
            p.fill_round_rect(tx, ry, tw, 46, 6, Color(50, 38, 28));
            G.fonts.draw(p, FONT_SEMI, 15, tx + 10, ry + 4, pd.name, C_TEXT);
            bool ok = mats_ok(g, pd) && g.ready.size() < CFG::COUNTER_READY;
            G.fonts.draw(p, FONT_REG, 12, tx + 10, ry + 25,
                         "₺" + to_string(pd.price) + "  •  " + prep_time_str(pd.prep) +
                             (ok ? "" : (mats_ok(g, pd) ? "  • tezgah dolu" : "  • malzeme yok")),
                         ok ? C_DIM : C_BAD, 0, tw - 140);
            if (btn(G, p, tx + tw - 116, ry + 7, 106, 32, "Hazırla", 1, ok)) {
                if (act_start_prep(G.c, pd.prep, pid)) G.toast_show(string(pd.name) + " hazırlanıyor.");
            }
            shown++;
        }
        break;
    }
    case POP_CASH: {
        G.fonts.draw(p, FONT_BOLD, 22, tx, ty, "Kasa • Hızlı Menü", C_GOLD);
        G.fonts.draw(p, FONT_REG, 14, tx + tw, ty + 6, "Kasa: " + money_str(g.money), C_DIM, 2);
        ty += 40;
        int shown = 0;
        for (int pid = 0; pid < P_COUNT; pid++) {
            const ProductInfo& pd = prod(pid);
            if (!product_available(g, pid)) continue;
            float ry = ty + shown * 52 - G.popup_scroll;
            if (ry + 48 > list_y0 - 6 && ry < list_y1) {
                p.fill_round_rect(tx, ry, tw, 48, 6, Color(50, 38, 28));
                G.fonts.draw(p, FONT_SEMI, 15, tx + 10, ry + 5, pd.name, C_TEXT);
                bool ok;
                string sub;
                if (pd.prep == PREP_TEA) {
                    int s = pid - P_CAY_ACIK;
                    float need = s == 0 ? 0.34f : s == 1 ? 0.58f : 0.82f;
                    ok = dem_strength(g.brew) >= need - 0.02f && g.brew.kettle_heat >= 0.99f &&
                         g.V().clean_glasses > 0 && g.ready.size() < CFG::COUNTER_READY;
                    sub = "₺" + to_string(pd.price) + (ok ? "" : "  • dem/kaynar yok");
                } else {
                    ok = mats_ok(g, pd) && g.ready.size() < CFG::COUNTER_READY;
                    sub = "₺" + to_string(pd.price) + "  •  " + prep_time_str(pd.prep) +
                          (ok ? "" : (mats_ok(g, pd) ? "  • tezgah dolu" : "  • malzeme yok"));
                }
                G.fonts.draw(p, FONT_REG, 12, tx + 10, ry + 26, sub, ok ? C_DIM : C_BAD, 0, tw - 150);
                if (btn(G, p, tx + tw - 126, ry + 8, 116, 32,
                        pd.prep == PREP_TEA ? "Doldur" : "Hazırla", 1, ok)) {
                    bool did = pd.prep == PREP_TEA ? act_pour_tea(G.c, pid - P_CAY_ACIK)
                                                   : act_start_prep(G.c, pd.prep, pid);
                    if (did) G.toast_show(string(pd.name) + (pd.prep == PREP_TEA ? " dolduruldu." : " başladı."));
                }
            }
            shown++;
        }
        float content = shown * 52.f;
        float view = list_y1 - list_y0;
        G.popup_scroll = clampf(G.popup_scroll, 0.f, maxf(0.f, content - view));
        break;
    }
    case POP_COUNTER: {
        G.fonts.draw(p, FONT_BOLD, 22, tx, ty, "Tezgah • Hazır Ürünler", C_GOLD);
        ty += 40;
        G.fonts.draw(p, FONT_REG, 14, tx, ty,
                     "Tepsi: " + to_string((int)g.player.tray.size()) + "/" + to_string((int)tray_cap(g)) +
                         "  •  Kirli elde: " + to_string(g.player.dirty_hands),
                     C_DIM);
        ty += 32;
        int shown = 0;
        for (int i = 0; i < (int)g.ready.size(); i++) {
            const ReadyItem& r = g.ready[i];
            float ry = ty + shown * 48;
            if (ry + 44 > list_y1) break;
            p.fill_round_rect(tx, ry, tw, 44, 6, Color(50, 38, 28));
            G.fonts.draw(p, FONT_SEMI, 15, tx + 10, ry + 5, prod(r.prod).name, C_TEXT);
            G.fonts.draw(p, FONT_REG, 12, tx + 10, ry + 24,
                         "Kalite " + to_string((int)(r.quality * 100)) + "%", C_DIM);
            if (btn(G, p, tx + tw - 240, ry + 6, 140, 32, "Tepsiye Al", 1, true, FONT_MED, 14)) {
                if (act_take_ready(G.c, i)) sfx_play(SFX_TRAY, 0.7f);
                break;
            }
            if (btn(G, p, tx + tw - 92, ry + 6, 82, 32, "Çöpe", 3, true, FONT_MED, 14)) {
                act_discard_ready(G.c, i);
                break;
            }
            shown++;
        }
        if (g.ready.empty())
            G.fonts.draw(p, FONT_MED, 16, tx, ty, "Tezgah boş • Şraftan çay doldur veya hazırla.", C_DIM);
        ty += shown * 48 + 10;
        string tray_s = "Tepsideki: ";
        for (const ReadyItem& r : g.player.tray) tray_s += string(prod(r.prod).name) + ", ";
        if (g.player.tray.empty()) tray_s += "(boş)";
        G.fonts.draw_wrapped(p, FONT_REG, 14, tx, ty, tw, tray_s, C_TEXT, 0, 18);
        break;
    }
    case POP_WASH: {
        G.fonts.draw(p, FONT_BOLD, 22, tx, ty, "Bulaşık Evyesi", C_GOLD);
        ty += 42;
        G.fonts.draw(p, FONT_MED, 17, tx, ty,
                     "Kirli (evyede): " + to_string(g.V().sink_dirty) + "   •   Temiz bardak: " +
                         to_string(g.V().clean_glasses) + "/" + to_string(glass_cap(g)),
                     C_TEXT);
        ty += 34;
        float rate = CFG::WASH_RATE * up_level_value(UP_BULASIK, g.V().up[UP_BULASIK]);
        for (const Employee& e : g.V().employees)
            if (e.task == ET_WASH) rate += 4.f * e.level;
        G.fonts.draw(p, FONT_REG, 15, tx, ty,
                     "Yıkama hızı: " + to_string((int)rate) + " bardak/dk • otomatik yıkanır",
                     C_DIM, 0, tw);
        ty += 32;
        draw_bar(p, tx, ty, tw, 14, g.V().sink_dirty / 20.f, Color(120, 170, 220),
                 "", nullptr);
        ty += 34;
        if (btn(G, p, tx, ty, tw, 46, "Eldımdeki kirliyi bırak (-" + to_string(g.player.dirty_hands) + ")", 1,
                g.player.dirty_hands > 0)) {
            if (act_deposit_sink(G.c)) G.toast_show("Kirli bardaklar evyeye bırakıldı.");
        }
        ty += 58;
                G.fonts.draw(p, FONT_REG, 14, tx, ty, "Kirli bardaklar masada birikir • 'Topla' ile eveye taşı, "
                     "eldeki kirliyi burada bırak.",
                     C_DIM, 0, tw, 18);
        break;
    }
    case POP_MASA: {
        int tidx = table_index_of(g, o);
        if (tidx < 0) { G.popup = POP_NONE; break; }
        TableRt& t = g.tables[tidx];
        G.fonts.draw(p, FONT_BOLD, 22, tx, ty,
                     "Masa " + to_string(tidx + 1) + (t.variant == 1 ? " (4 kişilik)" : " (2 kişilik)"),
                     C_GOLD);
        ty += 40;
        // musteriler
        int seated = 0;
        for (const Customer& cu : g.customers) {
            if (cu.table != tidx) continue;
            if (cu.state == CS_TO_LEAVE || cu.state == CS_GONE || cu.state == CS_TO_SEAT ||
                cu.state == CS_TO_QUEUE || cu.state == CS_QUEUE || cu.state == CS_ENTER)
                continue;
            seated++;
            string s = cu.name + " • " + cus_state_tr(cu.state);
            if (cu.state == CS_WAITING) s += "  (" + to_string((int)order_wait_of_g(G.g, cu)) + " dk bekliyor)";
            G.fonts.draw(p, FONT_MED, 15, tx, ty, s, C_TEXT);
            ty += 26;
        }
        if (seated == 0) {
            G.fonts.draw(p, FONT_MED, 16, tx, ty, "Masa boş.", C_DIM);
            ty += 28;
        }
        if (t.dirty > 0) {
            if (btn(G, p, tx, ty, 240, 40, "Kirliyi Topla (" + to_string(t.dirty) + ")", 1, true, FONT_MED, 15)) {
                Vec2 tp = G.cam.w2s(t.x + 0.5f, t.y + 0.5f);
                (void)tp;
                player_go(G.c, ACT_TABLE_COLLECT, tidx, t.x + 0.5f, t.y + 0.5f, false);
            }
            ty += 50;
        }
        ty += 4;
        // bekleyen siparisler
        int shown = 0;
        for (const Order& ord : g.orders) {
            if (ord.table != tidx || ord.status != OS_WAITING) continue;
            float ry = ty + shown * 54;
            if (ry + 50 > list_y1) break;
            p.fill_round_rect(tx, ry, tw, 50, 6, Color(66, 48, 32));
            p.stroke_round_rect(tx, ry, tw, 50, 6, 1, Color(130, 100, 60));
            string lab = prod(ord.prod).name;
            if (ord.prod >= P_CAY_ACIK && ord.prod <= P_CAY_DEMLI)
                lab = string("Çay (") + cay_strength_name(ord.prod - P_CAY_ACIK) + ")";
            G.fonts.draw(p, FONT_SEMI, 16, tx + 12, ry + 6, lab, C_TEXT);
            G.fonts.draw(p, FONT_REG, 12, tx + 12, ry + 28,
                         "Sipariş #" + to_string(ord.id) + "  •  " +
                             to_string((int)order_wait(ord)) + " dk bekliyor",
                         C_DIM);
            bool have = false;
            for (const ReadyItem& r : g.player.tray)
                if (r.prod == ord.prod) have = true;
            if (btn(G, p, tx + tw - 150, ry + 8, 140, 34, have ? "Teslim Et" : "Tepside Yok", 1, have)) {
                player_go(G.c, ACT_TABLE_SERVE, tidx, t.x + 0.5f, t.y + 0.5f, false);
            }
            shown++;
        }
        if (shown == 0) {
            G.fonts.draw(p, FONT_REG, 14, tx, ty,
                         "Bekleyen sipariş yok • müşteri sipariş verince buradan teslim edin",
                         C_DIM, 0, tw, 18);
            ty += 40;
        }
        // tepsi ozeti
        string tray_s = "Tepsi: ";
        for (const ReadyItem& r : g.player.tray) tray_s += string(prod(r.prod).name) + ", ";
        if (g.player.tray.empty()) tray_s += "(boş)";
        G.fonts.draw_wrapped(p, FONT_REG, 13, tx, list_y1 - 40, tw, tray_s, C_DIM, 0, 16);
        break;
    }
    default: break;
    }
    p.reset_clip();

    if (in.lmb_pressed && !in_rect(in, x, y, w, h) && !G.consumed) {
        G.popup = POP_NONE;
        G.pop_rect = {0, 0, 0, 0};
    }
}

// ---------------- yan paneller ----------------
static void draw_side(Game& G, Painter& p) {
    if (G.side == SIDE_NONE) { G.side_rect = {0, 0, 0, 0}; return; }
    float W = (float)G.frame_w, H = (float)G.frame_h;
    GameState& g = G.g;
    float w = 440, x = W - w, y = 54, h = H - 54 - 50;
    G.side_rect = {x, y, w, h};
    panel_box(p, x, y, w, h);
    G.ui_blocks.push_back({x, y, w, h});
    G.ui_locked = false;
    if (btn(G, p, x + w - 44, y + 7, 36, 28, "X", 3, true, FONT_SEMI, 15)) {
        G.side = SIDE_NONE;
        G.side_rect = {0, 0, 0, 0};
        return;
    }
    float tx = x + 22, ty = y + 54, tw = w - 44;
    float vy0 = ty - 4, vy1 = y + h - 12;

    switch (G.side) {
    case SIDE_ISLETME: {
        G.fonts.draw(p, FONT_BOLD, 21, tx, ty, g.vi().name, C_GOLD);
        ty += 36;
        G.fonts.draw(p, FONT_MED, 15, tx, ty,
                     "Kira " + money_str((long long)g.vi().rent) + "/gün  •  Masa " +
                         to_string((int)g.tables.size()) + "  •  Depo " +
                         to_string(stock_total(g.V())) + "/" + to_string(warehouse_cap(g)),
                     C_TEXT);
        ty += 24;
        G.fonts.draw(p, FONT_MED, 15, tx, ty,
                     "Bugün: +" + money_str((long long)g.day_income) + " / -" +
                         money_str((long long)g.day_expense) + "  •  Bahş " +
                         money_str((long long)g.day_tips),
                     C_DIM);
        ty += 30;
        // veresiye
        p.fill_round_rect(tx, ty, tw, 32, 6, Color(58, 44, 32));
        G.fonts.draw(p, FONT_SEMI, 15, tx + 10, ty + 6, "Veresiye Defteri", C_GOLD);
        ty += 38;
        if (g.veresye.empty()) {
            G.fonts.draw(p, FONT_REG, 14, tx, ty, "Açık hesap yok.", C_DIM);
            ty += 24;
        }
        int vs = 0, total_v = 0;
        for (const GameState::VeresyeRec& vr : g.veresye) {
            total_v += vr.amount;
            if (vs >= 3) continue;
            p.fill_round_rect(tx, ty, tw, 32, 5, Color(48, 36, 27));
            G.fonts.draw(p, FONT_MED, 14, tx + 8, ty + 5, vr.name + " • " + to_string(vr.day) + ". gün",
                         C_TEXT);
            G.fonts.draw(p, FONT_SEMI, 14, tx + tw - 8, ty + 5, money_str(vr.amount), C_BAD, 2);
            ty += 36;
            vs++;
        }
        if (g.veresye.size() > 3) {
            G.fonts.draw(p, FONT_REG, 13, tx, ty,
                         "+" + to_string((int)g.veresye.size() - 3) + " kayıt  •  toplam " +
                             money_str(total_v),
                         C_DIM);
            ty += 22;
        }
        ty += 8;
        p.fill_round_rect(tx, ty, tw, 32, 6, Color(58, 44, 32));
        G.fonts.draw(p, FONT_SEMI, 15, tx + 10, ty + 6, "İyileştirmeler", C_GOLD);
        ty += 38;

        // kaydirilabilir iyilestirme listesi
        float scroll = G.side_scroll;
        float content_h = (UP_COUNT) * 70.f;
        G.side_scroll = clampf(scroll, 0.f, maxf(0.f, content_h - (vy1 - ty)));
        scroll = G.side_scroll;
        p.set_clip((int)tx, (int)(ty - 4), (int)tw, (int)(vy1 - ty + 4));
        float ry0 = ty - scroll;
        for (int k = 0; k < UP_COUNT; k++) {
            const UpgradeInfo& ud = up_info(k);
            int lvl = g.V().up[k];
            float ry = ry0 + k * 70;
            if (ry + 64 < vy0 || ry > vy1) continue;
            bool can = lvl < 3;
            long long cost = can ? ud.cost[lvl] : 0;
            bool afford = can && g.money >= cost;
            p.fill_round_rect(tx, ry, tw, 64, 6, Color(48, 37, 28));
            p.stroke_round_rect(tx, ry, tw, 64, 6, 1, Color(78, 60, 44));
            G.fonts.draw(p, FONT_SEMI, 15, tx + 10, ry + 5, ud.name, C_TEXT);
            string d = ud.desc[lvl < 3 ? lvl : 2];
            G.fonts.draw(p, FONT_REG, 12, tx + 10, ry + 26, d, C_DIM, 0, tw - 130, 15);
            G.fonts.draw(p, FONT_MED, 12, tx + 10, ry + 48, "Sv. " + to_string(lvl) + "/3", C_DIM);
            if (can) {
                if (btn(G, p, tx + tw - 110, ry + 15, 100, 34, money_str(cost), afford ? 1 : 0, afford,
                        FONT_SEMI, 14)) {
                    if (buy_upgrade(G.c, k)) {
                        G.toast_show(string(ud.name) + " güncellendi!");
                        sfx_play(SFX_CASH);
                    } else G.toast_show("Para yetmiyor.");
                }
            } else {
                G.fonts.draw(p, FONT_SEMI, 14, tx + tw - 12, ry + 24, "MAX", C_DIM, 2);
            }
        }
        p.reset_clip();

        // mekanlar (en altta sabit bolge - listeyi kisaltmak yerine ayri bolge)
        float my = vy1 - 118;
        p.fill_round_rect(tx - 4, my, tw + 8, 122, 6, Color(36, 28, 21, 250));
        G.fonts.draw(p, FONT_SEMI, 14, tx, my + 4, "Mekanlar", C_GOLD);
        int mslot = 0;
        for (int v2 = 0; v2 < V_COUNT; v2++) {
            if (v2 == g.active_venue) continue;
            const VenueInfo& vi2 = venue_info(v2);
            bool unl = g.venues[v2].unlocked;
            string lab = unl ? string(vi2.name) : (string(vi2.name).substr(0, 11) + " Sv." + to_string(vi2.unlock_level));
            float bw = (tw - 8) / 2;
            float col = (float)(mslot % 2), rowv = (float)(mslot / 2);
            mslot++;
            float bx2 = tx + col * (bw + 8), by2 = my + 26 + rowv * 30;
            if (rowv >= 3) break;
            if (btn(G, p, bx2, by2, bw, 26, lab, unl ? 3 : 0, unl, FONT_MED, 12)) {
                if (unl) {
                    if (g.in_day) G.toast_show("Gün içinde mekan deşiştirilemez.");
                    else if (switch_venue(G.c, v2)) {
                        G.toast_show(string(vi2.name) + "'ne geçildi.");
                        G.need_focus = true;
                        audio_music(vi2.ambience);
                    }
                } else if (unlock_venue(G.c, v2)) {
                    G.toast_show(string(vi2.name) + " aıldı! Geçmek için tekrar tıklayın.");
                    G.need_focus = true;
                }
            }
        }
        break;
    }
    case SIDE_STOK: {
        G.fonts.draw(p, FONT_BOLD, 21, tx, ty, "Toptan Stok", C_GOLD);
        G.fonts.draw(p, FONT_REG, 14, tx + tw, ty + 6,
                     money_str(g.money), g.money > 0 ? C_DIM : C_BAD, 2);
        ty += 36;
        draw_bar(p, tx, ty, tw, 16, stock_total(g.V()) / (float)warehouse_cap(g), Color(150, 150, 90),
                 "Depo: " + to_string(stock_total(g.V())) + "/" + to_string(warehouse_cap(g)), &G.fonts);
        ty += 42;
        float scroll = G.side_scroll;
        int items = 0;
        for (int id = 0; id < ST_COUNT; id++)
            if (stock_item(id).pack_qty > 0) items++;
        float content_h = items * 74.f;
        G.side_scroll = clampf(scroll, 0.f, maxf(0.f, content_h - (vy1 - ty)));
        scroll = G.side_scroll;
        p.set_clip((int)tx, (int)(ty - 4), (int)tw, (int)(vy1 - ty + 4));
        float ry = ty - scroll;
        for (int id = 0; id < ST_COUNT; id++) {
            const StockInfo& sd = stock_item(id);
            if (sd.pack_qty <= 0) continue;
            if (ry + 68 < vy0 || ry > vy1) { ry += 74; continue; }
            p.fill_round_rect(tx, ry, tw, 68, 6, Color(48, 37, 28));
            p.stroke_round_rect(tx, ry, tw, 68, 6, 1, Color(78, 60, 44));
            G.fonts.draw(p, FONT_SEMI, 15, tx + 10, ry + 6, sd.name, C_TEXT);
            G.fonts.draw(p, FONT_REG, 13, tx + 10, ry + 28,
                         "Stok: " + to_string((int)g.V().stock[id]) + " " + sd.unit, C_DIM);
            long long pc = sd.pack_price, bc = sd.big_price;
            bool okp = g.money >= pc, okb = g.money >= bc;
            if (btn(G, p, tx + tw - 224, ry + 16, 106, 36,
                    "+" + to_string((int)sd.pack_qty) + " ₺" + to_string(pc), okp ? 1 : 0, okp,
                    FONT_MED, 13)) {
                if (buy_stock(G.c, id, false)) G.toast_show(string(sd.name) + " alındı.");
            }
            if (sd.big_qty > 0 &&
                btn(G, p, tx + tw - 112, ry + 16, 106, 36,
                    "+" + to_string(sd.big_qty) + " ₺" + to_string(bc), okb ? 3 : 0, okb, FONT_MED, 13)) {
                if (buy_stock(G.c, id, true)) G.toast_show(string(sd.name) + " (büyük) alındı.");
            }
            ry += 74;
        }
        p.reset_clip();
        break;
    }
    case SIDE_CALISAN: {
        G.fonts.draw(p, FONT_BOLD, 21, tx, ty, "Çıraklar", C_GOLD);
        ty += 34;
        int slots = (int)up_level_value(UP_CALISAN, g.V().up[UP_CALISAN]);
        G.fonts.draw(p, FONT_REG, 14, tx, ty,
                     "Slot: " + to_string((int)g.V().employees.size()) + "/" + to_string(slots) +
                         "  •  maaş gün sonunda ödenir",
                     C_DIM, 0, tw, 18);
        ty += 40;
        if (btn(G, p, tx, ty, tw, 44, "Yeni Çırak Al", 1,
                (int)g.V().employees.size() < slots)) {
            if (hire_employee(G.c)) sfx_play(SFX_CASH);
        }
        ty += 54;
        int shown = 0;
        for (int i = 0; i < (int)g.V().employees.size(); i++) {
            const Employee& em = g.V().employees[i];
            float ry = ty + shown * 116;
            if (ry + 110 > vy1) break;
            p.fill_round_rect(tx, ry, tw, 110, 6, Color(48, 37, 28));
            p.stroke_round_rect(tx, ry, tw, 110, 6, 1, Color(78, 60, 44));
            G.fonts.draw(p, FONT_SEMI, 16, tx + 10, ry + 6, em.name, C_TEXT);
            G.fonts.draw(p, FONT_REG, 13, tx + 10, ry + 30,
                         "Sv." + to_string(em.level) + "  •  XP " + to_string(em.xp) + "/" +
                             to_string(em.level * 10) + "  •  Maaş " + money_str(em.wage),
                         C_DIM);
            draw_bar(p, tx + 10, ry + 54, tw - 20, 8, em.xp / (float)(em.level * 10), C_GOOD);
            if (btn(G, p, tx + 10, ry + 68, 170, 34, string("Görev: ") + emp_task_tr(em.task), 3, true,
                    FONT_MED, 14)) {
                set_employee_task(G.c, i, (em.task + 1) % 3);
            }
            if (btn(G, p, tx + tw - 90, ry + 68, 80, 34, "Kov", 2, true, FONT_MED, 14)) {
                fire_employee(G.c, i);
                G.toast_show(em.name + " işten çıkarıldı.");
                break;
            }
            shown++;
        }
        if (g.V().employees.empty())
            G.fonts.draw_wrapped(p, FONT_REG, 15, tx, ty + 10, tw,
                                 "Henüz çırak yok. Çıraklar servis, toplama ve yıkamada yardımcı olur.",
                                 C_DIM, 0, 20);
        break;
    }
    case SIDE_GOREV: {
        G.fonts.draw(p, FONT_BOLD, 21, tx, ty, "Görevler", C_GOLD);
        ty += 34;
        G.fonts.draw(p, FONT_REG, 14, tx, ty,
                     g.in_day ? "Gün sonunda tamamlananlar otomatik ödenir."
                               : "Önce günü aç.",
                     C_DIM, 0, tw, 18);
        ty += 36;
        for (int k = 0; k < (int)g.tasks.size(); k++) {
            const DailyTask& td = g.tasks[k];
            float ry = ty + k * 128;
            if (ry + 120 > vy1) break;
            p.fill_round_rect(tx, ry, tw, 120, 6, Color(48, 37, 28));
            p.stroke_round_rect(tx, ry, tw, 120, 6, 1, Color(78, 60, 44));
            G.fonts.draw(p, FONT_SEMI, 16, tx + 12, ry + 8,
                         td.desc, td.done ? C_GOOD : C_TEXT, 0, tw - 24);
            draw_bar(p, tx + 12, ry + 56, tw - 24, 14,
                     td.target > 0 ? td.progress / (float)td.target : 0, td.done ? C_GOOD : C_GOLD);
            G.fonts.draw(p, FONT_MED, 13, tx + 12, ry + 80,
                         to_string((int)td.progress) + "/" + to_string(td.target) + "   •   ödeme " +
                             money_str(td.reward) + (td.claimed ? "   •   alındı" : ""),
                         C_DIM);
        }
        break;
    }
    case SIDE_LIG: {
        G.fonts.draw(p, FONT_BOLD, 21, tx, ty, "Yerel Lig", C_GOLD);
        ty += 32;
        G.fonts.draw(p, FONT_REG, 13, tx, ty,
                     "Her 7 gün değerlendirme • tamamen –yerel– • çevrimdışı",
                     C_DIM, 0, tw, 17);
        ty += 36;
        long long my_week = 0;
        for (int i = (int)g.history.size() - 1; i >= 0 && i >= (int)g.history.size() - 7; i--)
            my_week += g.history[i].score;
        vector<pair<long long, string>> rows;
        rows.push_back(std::make_pair(my_week, string("SEN • Usta")));
        for (const Rival& r : g.rivals) rows.push_back({r.week_score, r.name});
        sort(rows.begin(), rows.end(),
             [](const pair<long long, string>& a, const pair<long long, string>& b) { return a.first > b.first; });
        int my_rank = 1;
        for (int i = 0; i < (int)rows.size(); i++)
            if (rows[i].second.rfind("SEN", 0) == 0) my_rank = i + 1;
        string rank_s = my_rank <= 2 ? "Yükselme grubu!" : my_rank >= 11 ? "Küme düşme hattı!" : "Orta sıralar";
        G.fonts.draw(p, FONT_SEMI, 17, tx, ty, to_string(my_rank) + ". sıra  •  " + rank_s, C_GOLD, 0, tw);
        ty += 32;
        p.set_clip((int)tx, (int)(ty - 4), (int)tw, (int)(vy1 - ty + 4));
        float ry = ty;
        int shown = 0;
        for (int i = 0; i < (int)rows.size() && shown < 14; i++, shown++) {
            bool me = rows[i].second.rfind("SEN", 0) == 0;
            p.fill_round_rect(tx, ry, tw, 34, 4, me ? Color(76, 57, 34) : Color(44, 34, 26));
            G.fonts.draw(p, me ? FONT_SEMI : FONT_MED, 14, tx + 10, ry + 6,
                         to_string(i + 1) + ". " + rows[i].second, me ? C_GOLD : C_TEXT, 0, tw - 110);
            G.fonts.draw(p, FONT_MED, 14, tx + tw - 10, ry + 6, to_string(rows[i].first), C_DIM, 2);
            ry += 38;
        }
        p.reset_clip();
        break;
    }
    case SIDE_YARDIM: {
        G.fonts.draw(p, FONT_BOLD, 21, tx, ty, "Yardım • Kontroller", C_GOLD);
        ty += 38;
        struct H { const char* k; const char* d; };
        static const H helps[] = {
            {"Sol Tık", "Nesne / masa / müşteri seç, istasyonu aç"},
            {"Sağ Tık", "Açık paneli kapat"},
            {"Tekerlek", "Yakınlaştır / uzaklaştır"},
            {"Sürük", "Boş zeminde kamerayı kaydır"},
            {"E", "En yakın istasyonla etkileşim"},
            {"TAB", "İşletme paneli"},
            {"ESC", "Duraklat menüsü"},
            {"Boşluk", "Duraklat / devam"},
            {"1 2 3 4", "Hız: duraklat / 1× / 2× / 4×"},
            {"S", "Kaydet"},
            {"F1", "Bu yardım paneli"},
        };
        for (const H& hh : helps) {
            G.fonts.draw(p, FONT_SEMI, 15, tx, ty, hh.k, C_GOLD, 0, 130);
            G.fonts.draw(p, FONT_REG, 15, tx + 130, ty, hh.d, C_TEXT, 0, tw - 130, 18);
            ty += G.fonts.height(FONT_REG, 15) + 14;
            if (ty > vy1 - 30) break;
        }
        break;
    }
    default: break;
    }
}

// ---------------- duraklat / gun sonu ----------------
static void draw_pause(Game& G, Painter& p) {
    float W = (float)G.frame_w, H = (float)G.frame_h;
    p.fill_rect(0, 0, W, H, Color(12, 8, 6, 150));
    float w = 430, h = 470, x = (W - w) / 2, y = (H - h) / 2;
    panel_box(p, x, y, w, h);
    G.ui_blocks.push_back({x, y, w, h});
    G.ui_locked = false;
    G.fonts.draw(p, FONT_BOLD, 28, x + w / 2, y + 12, "Duraklatıldı", C_GOLD, 1);
    float bx = x + 60, bw = w - 120, by = y + 84, bh = 54, gap = 16;
    if (btn(G, p, bx, by, bw, bh, "Devam Et", 1, true, FONT_SEMI, 20)) G.paused = false;
    by += bh + gap;
    if (btn(G, p, bx, by, bw, bh, "Kaydet", 0, true, FONT_SEMI, 20)) {
        if (save_game(G.g)) G.toast_show("Oyun kaydedildi.");
        else G.toast_show("Kaydetme hatası!");
    }
    by += bh + gap;
    if (btn(G, p, bx, by, bw, bh, "Ayarlar", 0, true, FONT_SEMI, 20)) {
        G.settings_from = SCR_GAME;
        G.screen = SCR_SETTINGS;
    }
    by += bh + gap;
    if (btn(G, p, bx, by, bw, bh, "Ana Menü", 0, true, FONT_SEMI, 20)) {
        save_game(G.g);
        G.screen = SCR_MENU;
        G.paused = false;
        G.has_save = true;
        audio_music(AMB_ROOM);
    }
    by += bh + gap;
    if (btn(G, p, bx, by, bw, bh, "Çıkış", 2, true, FONT_SEMI, 20)) {
        save_game(G.g);
        G.quit_req = true;
    }
    G.fonts.draw(p, FONT_REG, 14, x + w / 2, y + h - 30, "ESC ile devam et", C_DIM, 1);
}

static void draw_day_end(Game& G, Painter& p) {
    float W = (float)G.frame_w, H = (float)G.frame_h;
    GameState& g = G.g;
    p.fill_rect(0, 0, W, H, Color(12, 8, 6, 165));
    float w = 740, h = 630, x = (W - w) / 2, y = (H - h) / 2;
    panel_box(p, x, y, w, h);
    G.ui_blocks.push_back({x, y, w, h});
    G.ui_locked = false;
    G.fonts.draw(p, FONT_BOLD, 30, x + w / 2, y + 14, to_string(g.day) + ". Günün Özeti", C_GOLD, 1);

    // son kayit
    DayRecord rec;
    bool has = !g.history.empty();
    if (has) rec = g.history.back();
    float tx = x + 50, ty = y + 84, tw = w - 100;
    long long profit = (long long)(g.day_income - g.day_expense);
    struct Row { string k; string v; Color c; };
    vector<Row> rows = {
        {"Ciro (satış + bahş)", money_str((long long)(g.day_income)), C_TEXT},
        {"Gider (kira + maaş + alım)", "-" + money_str((long long)g.day_expense), C_BAD},
        {"Net kâr", money_str(profit), profit >= 0 ? C_GOOD : C_BAD},
        {"Alınan sipariş", to_string(g.day_orders) + " adet", C_TEXT},
        {"Memnun müşteri", to_string(g.day_sat_n) + "  •  başarı " +
                                           to_string((int)((g.day_sat_n + g.day_lost > 0)
                                                               ? (100 * g.day_sat_n /
                                                                  (g.day_sat_n + g.day_lost))
                                                               : 0)) +
                                           "%",
         C_GOOD},
        {"Kızgın müşteri", to_string(g.day_lost), C_BAD},
        {"Bahş", money_str((long long)g.day_tips), C_GOOD},
        {"Yıkanan bardak", to_string(g.day_washed) + "  •  israf " + to_string(g.day_waste), C_DIM},
        {"Gün Puanı", to_string(has ? rec.score : day_score(g)), C_GOLD},
    };
    for (const Row& r : rows) {
        p.fill_round_rect(tx, ty, tw, 34, 5, Color(48, 37, 28));
        G.fonts.draw(p, FONT_MED, 16, tx + 14, ty + 6, r.k, C_TEXT);
        G.fonts.draw(p, FONT_SEMI, 16, tx + tw - 14, ty + 6, r.v, r.c, 2);
        ty += 39;
    }
    ty += 6;
    G.fonts.draw(p, FONT_MED, 16, tx, ty,
                 "Seviye " + to_string(g.level) + "  •  " + to_string(g.xp) + "/" +
                     to_string(xp_need(g.level)) + " XP  •  +XP: " + to_string(has ? rec.xp : 0),
                 C_TEXT);
    ty += 28;
    draw_bar(p, tx, ty, tw, 14, g.xp / (float)xp_need(g.level), C_GOOD);
    ty += 26;
    int st = rep_stars(g.reputation);
    string stars = "Itibar: " + to_string(st) + "/5   •   Yarın: " +
                   string(weather_name(g.weather)) + " • " +
                   string(season_name(season_of_day(g.day + 1)));
    G.fonts.draw(p, FONT_MED, 16, tx, ty, stars, C_GOLD);
    draw_stars(p, tx + 76, ty + 26, st, 5.5f);

    if (btn(G, p, x + w / 2 - 180, y + h - 76, 360, 56, "YENİ GÜNÜ BAŞLA", 1, true,
            FONT_BOLD, 20)) {
        sim_next_day(G.c);
        G.day_end_modal = false;
        G.popup = POP_NONE;
        G.side = SIDE_NONE;
        G.toast_show(to_string(g.day) + ". gün • " + string(weather_name(g.weather)) +
                     " • günü aç!");
        audio_music(g.vi().ambience);
        sfx_play(SFX_LEVELUP);
    }
}

// ---------------- sahne girisi ----------------
static void click_obj(Game& G, int kind, int idx) {
    GameState& g = G.g;
    if (kind == 1) {
        if (idx < 0 || idx >= (int)g.vi().objects.size()) return;
        const ObjDef& o = g.vi().objects[idx];
        int act = -1;
        switch (o.type) {
            case O_STOVE: act = ACT_STOVE; break;
            case O_SHELF: act = ACT_SHELF; break;
            case O_FRIDGE: act = ACT_FRIDGE; break;
            case O_TOASTER: act = ACT_TOASTER; break;
            case O_CASHREG: act = ACT_CASH; break;
            case O_COUNTER: act = ACT_COUNTER; break;
            case O_SINK: act = ACT_SINK; break;
            default: break;
        }
        if (act >= 0) {
            player_go(G.c, act, idx, o.gx + 0.5f, o.gy + 0.5f, false);
            return;
        }
        if (o.type == O_TABLE) {
            G.popup = POP_MASA;
            G.popup_obj = idx;
            G.popup_scroll = 0;
            sfx_play(SFX_CLICK, 0.6f);
            return;
        }
        if (o.type == O_DOOR) {
            G.toast_show(string(g.vi().name) + " • " + string(weather_name(g.weather)) + " • " +
                         season_name(season_of_day(g.day)));
            return;
        }
        if (o.type == O_MENUBOARD) {
            G.toast_show("Menü: günlük fiyatlar • Kasa panelinden hızlı servis");
            return;
        }
        G.toast_show("Dekorasyon • işletmenin havası.");
    } else if (kind == 3) {
        if (idx < 0 || idx >= (int)g.customers.size()) return;
        const Customer& cu = g.customers[idx];
        Vec2 sp = G.cam.w2s(cu.x, cu.y);
        G.cam.pan_x += (G.frame_w * 0.5f - sp.x);
        G.cam.pan_y += (G.frame_h * 0.45f - sp.y);
        G.toast_show(cu.name + " • " + cus_state_tr(cu.state));
    } else if (kind == 4) {
        if (idx < 0 || idx >= (int)g.V().employees.size()) return;
        const Employee& em = g.V().employees[idx];
        Vec2 sp = G.cam.w2s(em.x, em.y);
        G.cam.pan_x += (G.frame_w * 0.5f - sp.x);
        G.cam.pan_y += (G.frame_h * 0.45f - sp.y);
        G.toast_show(em.name + " • " + string(emp_task_tr(em.task)) + " • Sv." + to_string(em.level));
    }
}

static void interact_nearest(Game& G) {
    const vector<ObjDef>& objs = G.g.vi().objects;
    float best = 4.6f * 4.6f;
    int bi = -1;
    for (int i = 0; i < (int)objs.size(); i++) {
        const ObjDef& o = objs[i];
        bool station = o.type == O_STOVE || o.type == O_SINK || o.type == O_SHELF ||
                       o.type == O_FRIDGE || o.type == O_TOASTER || o.type == O_CASHREG ||
                       o.type == O_COUNTER;
        if (!station) continue;
        float dx = G.g.player.x - (o.gx + 0.5f), dy = G.g.player.y - (o.gy + 0.5f);
        float d2 = dx * dx + dy * dy;
        if (d2 < best) { best = d2; bi = i; }
    }
    if (bi >= 0) click_obj(G, 1, bi);
    else G.toast_show("Yakınında istasyon yok.");
}

static bool over_rect(const Input& in, const UIRect& r) {
    return r.w > 0 && in.mx >= r.x && in.mx < r.x + r.w && in.my >= r.y && in.my < r.y + r.h;
}

static void scene_input(Game& G, const Input& in) {
    if (over_rect(in, G.pop_rect)) {
        if (in.wheel != 0) G.popup_scroll = maxf(0.f, G.popup_scroll - in.wheel * 46.f);
        if (in.rmb_pressed) { G.popup = POP_NONE; G.pop_rect = {0, 0, 0, 0}; G.consumed = true; }
        return;
    }
    if (over_rect(in, G.side_rect)) {
        if (in.wheel != 0) G.side_scroll = maxf(0.f, G.side_scroll - in.wheel * 46.f);
        if (in.rmb_pressed) { G.side = SIDE_NONE; G.side_rect = {0, 0, 0, 0}; G.consumed = true; }
        return;
    }
    if (in.wheel != 0) {
        G.cam.zoom = clampf(G.cam.zoom * (in.wheel > 0 ? 1.12f : 0.89f), 0.6f, 2.4f);
        G.cam.focus_world(G.g.vi().gw, G.g.vi().gh);
        return;
    }
    if (in.lmb && G.dragging) {
        float dx = in.mx - G.drag_lx, dy = in.my - G.drag_ly;
        G.cam.pan_x += dx;
        G.cam.pan_y += dy;
        G.drag_lx = in.mx;
        G.drag_ly = in.my;
        G.consumed = true;
        return;
    }
    if (in.lmb_pressed && !G.consumed) {
        int kind = 0, idx = -1;
        scene_pick(G.g, G.cam, (int)in.mx, (int)in.my, kind, idx);
        if (kind == 0) {
            G.dragging = true;
            G.drag_lx = in.mx;
            G.drag_ly = in.my;
        } else {
            G.pending_kind = kind;
            G.pending_idx = idx;
            G.pending_click = true;
        }
        return;
    }
    if (!in.lmb && G.pending_click) {
        G.pending_click = false;
        click_obj(G, G.pending_kind, G.pending_idx);
        G.consumed = true;
        return;
    }
    if (!in.lmb && G.dragging) G.dragging = false;
    if (in.rmb_pressed) {
        if (G.popup != POP_NONE) { G.popup = POP_NONE; G.pop_rect = {0, 0, 0, 0}; }
        else if (G.side != SIDE_NONE) { G.side = SIDE_NONE; G.side_rect = {0, 0, 0, 0}; }
        G.consumed = true;
    }
}

// ---------------- ana frame ----------------
void game_frame(Game& G, Painter& p, const Input& in, float dt, int w, int h) {
    G_cur_input = in;
    G.frame_dt = dt;
    G.consumed = false;
    G.ui_blocks.clear();
    G.t += dt;
    if (G.toast_t > 0) G.toast_t -= dt;
    bool resized = (w != G.frame_w || h != G.frame_h);
    G.frame_w = w;
    G.frame_h = h;
    if (resized) G.need_focus = true;

    // global tuslar
    if (in.key_pressed[KEY_ESC]) {
        if (G.screen == SCR_GAME) {
            if (G.popup != POP_NONE) { G.popup = POP_NONE; G.pop_rect = {0, 0, 0, 0}; }
            else if (G.side != SIDE_NONE) { G.side = SIDE_NONE; G.side_rect = {0, 0, 0, 0}; }
            else if (!G.day_end_modal) G.paused = !G.paused;
        } else if (G.screen == SCR_VENUE) G.screen = SCR_MENU;
        else if (G.screen == SCR_SETTINGS) G.screen = G.settings_from;
    }
    if (in.key_pressed[KEY_TAB] && G.screen == SCR_GAME && !G.paused && !G.day_end_modal)
        G.side = (G.side == SIDE_ISLETME) ? SIDE_NONE : SIDE_ISLETME;
    if (in.key_pressed[KEY_F1] && G.screen == SCR_GAME)
        G.side = (G.side == SIDE_YARDIM) ? SIDE_NONE : SIDE_YARDIM;
    if (in.key_pressed['S'] && G.screen == SCR_GAME && !G.paused) {
        if (save_game(G.g)) G.toast_show("Oyun kaydedildi.");
        else G.toast_show("Kaydetme hatası!");
    }
    if (in.key_pressed[KEY_SPACE] && G.screen == SCR_GAME && !G.day_end_modal) G.paused = !G.paused;
    for (int k = 0; k < 4; k++)
        if (in.key_pressed['1' + k] && G.screen == SCR_GAME && !G.paused) {
            G.g.settings.default_speed = k;
            G.g.speed_idx = k;
        }
    if (in.key_pressed['E'] && G.screen == SCR_GAME && !G.paused && !G.day_end_modal &&
        G.popup == POP_NONE)
        interact_nearest(G);

    // ui_open -> popup
    if (G.screen == SCR_GAME && G.g.player.ui_open != ACT_NONE) {
        int act = G.g.player.ui_open;
        G.g.player.ui_open = ACT_NONE;
        int obj = -1;
        int pop = POP_NONE;
        switch (act) {
            case ACT_STOVE: pop = POP_STOVE; obj = find_obj(G.g, O_STOVE); break;
            case ACT_SHELF: pop = POP_SHELF; obj = find_obj(G.g, O_SHELF); break;
            case ACT_FRIDGE: pop = POP_FRIDGE; obj = find_obj(G.g, O_FRIDGE); break;
            case ACT_TOASTER: pop = POP_TOASTER; obj = find_obj(G.g, O_TOASTER); break;
            case ACT_CASH: pop = POP_CASH; obj = find_obj(G.g, O_CASHREG); break;
            case ACT_COUNTER: pop = POP_COUNTER; obj = find_obj(G.g, O_COUNTER); break;
            case ACT_SINK: pop = POP_WASH; obj = find_obj(G.g, O_SINK); break;
            default: break;
        }
        if (pop != POP_NONE) {
            if (G.popup != pop) G.popup_scroll = 0;
            G.popup = pop;
            G.popup_obj = obj;
            sfx_play(SFX_CLICK, 0.6f);
        }
    }

    // gun sonu
    if (G.screen == SCR_GAME && G.c.day_end_request) {
        G.c.day_end_request = false;
        sim_finish_day(G.c);
        G.day_end_modal = true;
        G.paused = false;
        audio_music(AMB_NIGHT);
        sfx_play(SFX_BELL, 0.9f);
        G.has_save = true;
    }

    // sim
    bool sim_runs = (G.screen == SCR_GAME) && !G.paused && !G.day_end_modal;
    if (sim_runs) {
        if (G.g.speed_idx != G.g.settings.default_speed) G.g.speed_idx = G.g.settings.default_speed;
        sim_update(G.c, dt);
        if (g_audioEng) {
            for (size_t i = 0; i < G.c.sfx_ids.size(); i++) {
                float v = i < G.c.sfx_vols.size() ? G.c.sfx_vols[i] : 1.f;
                sfx_play(G.c.sfx_ids[i], v);
            }
        }
        G.c.sfx_ids.clear();
        G.c.sfx_vols.clear();
        if (!G.c.toasts.empty()) {
            G.toast_show(G.c.toasts.back());
            G.c.toasts.clear();
        }
        if (G.c.level_up) {
            G.c.level_up = false;
            G.toast_show("SEVIYE ATLADIN! Yeni seviye: " + to_string(G.g.level));
            sfx_play(SFX_FANFARE);
        }
        if (G.c.new_unlock) G.c.new_unlock = false;
        if (G.c.ambience_req >= 0) {
            audio_music(G.c.ambience_req);
            G.c.ambience_req = -1;
        }
        // ogle otomatik kayit
        if (G.g.in_day && G.g.clock_min >= 720 && !G.autosaved_noon) {
            G.autosaved_noon = true;
            save_game(G.g);
        }
        if (!G.g.in_day) G.autosaved_noon = false;
    }

    G.ui_locked = (G.screen == SCR_GAME) && (G.paused || G.day_end_modal);

    // cizim
    bool game_ctx = (G.screen == SCR_GAME) || (G.screen == SCR_SETTINGS && G.settings_from == SCR_GAME);
    if (game_ctx) {
        if (G.need_focus) {
            G.cam.focus_world(G.g.vi().gw, G.g.vi().gh);
            G.need_focus = false;
        }
        p.clear(Color(46, 34, 26));
        if (getenv("CAY_TRACE")) { printf("  t: scene\n"); fflush(stdout); }
        scene_draw(p, G.g, G.c, G.cam, G.fx, G.fonts, dt, G.g.settings.quality);
        if (getenv("CAY_TRACE")) { printf("  t: hud\n"); fflush(stdout); }
        draw_hud(G, p);
        if (getenv("CAY_TRACE")) { printf("  t: hud done\n"); fflush(stdout); }
        if (G.screen == SCR_GAME) {
            if (!G.paused && !G.day_end_modal) {
                if (G.side != SIDE_NONE) draw_side(G, p);
                if (G.popup != POP_NONE) draw_popup(G, p);
                else G.pop_rect = {0, 0, 0, 0};
                scene_input(G, in);
            } else if (G.paused && !G.day_end_modal) {
                draw_pause(G, p);
            } else if (G.day_end_modal) {
                if (getenv("CAY_TRACE")) { printf("  t: dayend modal\n"); fflush(stdout); }
                draw_day_end(G, p);
                if (getenv("CAY_TRACE")) { printf("  t: dayend done\n"); fflush(stdout); }
            }
        }
    } else if (G.screen == SCR_MENU) {
        draw_menu(G, p, dt);
    } else if (G.screen == SCR_VENUE) {
        draw_venue_select(G, p);
    } else if (G.screen == SCR_SETTINGS) {
        draw_settings(G, p, G.settings_from == SCR_GAME);
    }
}

void game_boot(Game& G) {
    data_init();
    string err;
    if (load_game(G.g, err)) {
        G.has_save = true;
        G.c.g = &G.g;
        G.venue_cursor = G.g.active_venue;
        if (G.g.tables.empty()) sim_init_day(G.c);
    } else {
        new_game(G.g, V_ISTIKLAL);
        G.c.g = &G.g;
        G.has_save = false;
        sim_init_day(G.c);
    }
    G.settings_from = SCR_MENU;
    G.c.build_grid();
    scene_init(G.fx);
}

bool game_wants_quit(const Game& G) { return G.quit_req; }
