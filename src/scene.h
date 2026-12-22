// scene.h - izometrik sahne hazirligi ve cizimi
#pragma once
#include "state.h"
#include "sim.h"
#include "render.h"
#include "font.h"

struct Camera {
    float zoom = 1.4f;
    float pan_x = 0.f, pan_y = 0.f;
    float base_offx = 0.f, base_offy = 0.f;
    int view_w = 1600, view_h = 900;

    void focus_world(int gw, int gh) {
        // dunya merkezini ekranin biraz ustune ortala
        float cx = (gw - gh) * 16.f * zoom;   // w2s(gw/2, gh/2) x
        float cy = (gw + gh) * 8.f * zoom;    // w2s(gw/2, gh/2) y
        base_offx = view_w * 0.5f - cx;
        base_offy = view_h * 0.52f - cy;
        pan_x = 0;
        pan_y = 0;
    }
    Vec2 w2s(float wx, float wy) const {
        float sx = (wx - wy) * 32.f * zoom;
        float sy = (wx + wy) * 16.f * zoom;
        return Vec2(sx + base_offx + pan_x, sy + base_offy + pan_y);
    }
    // ekran -> dunya (kaba): ters izometrik
    Vec2 s2w(float sx, float sy) const {
        float x = sx - base_offx - pan_x;
        float y = sy - base_offy - pan_y;
        x /= (32.f * zoom);
        y /= (16.f * zoom);
        return Vec2((x + y) * 0.5f, (y - x) * 0.5f);
    }
};

struct SceneFx {
    struct Puff { float x, y, z, t, life, size; };
    vector<Puff> steam;
    vector<Vec2> rain;
    vector<Vec2> snow;
    float amb_t = 0;
};

void scene_init(SceneFx& fx);
void scene_init_images(const string& asset_dir);
// dunya cizimi (zaten duzenlenmis bir Painter hedefine)
void scene_draw(Painter& p, const GameState& g, const SimCtx& c, Camera& cam, SceneFx& fx,
                const FontLib& fonts, float real_dt, int quality);

// tiklama tespiti: ekran koordinatindan nesne/musteri bul
int scene_pick_object(const GameState& g, const Camera& cam, float mx, float my, int& out_kind);
// kind: 0 yok, 1 obje, 2 masa, 3 musteri, 4 calisan
int scene_pick(const GameState& g, const Camera& cam, float mx, float my, int& kind, int& index);
