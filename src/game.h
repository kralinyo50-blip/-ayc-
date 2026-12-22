// game.h - ana oyun dongusu ve UI durumu
#pragma once
#include "state.h"
#include "sim.h"
#include "scene.h"
#include "font.h"
#include "input.h"
#include "platform.h"

class AudioEngine;
extern Platform* g_platform;

struct UIRect { float x, y, w, h; };

enum PopupKind {
    POP_NONE = 0, POP_STOVE, POP_SHELF, POP_FRIDGE, POP_TOASTER, POP_CASH, POP_COUNTER,
    POP_MASA, POP_WASH
};
enum SidePanel { SIDE_NONE = 0, SIDE_ISLETME, SIDE_STOK, SIDE_CALISAN, SIDE_GOREV, SIDE_LIG, SIDE_YARDIM };
enum MenuScreen { SCR_MENU = 0, SCR_VENUE, SCR_SETTINGS, SCR_GAME };

struct Game {
    GameState g;
    SimCtx c;
    Camera cam;
    SceneFx fx;
    FontLib fonts;

    MenuScreen screen = SCR_MENU;
    bool has_save = false;
    bool quit_req = false;

    // menu durumu
    int venue_cursor = 0;          // mekan secimi
    MenuScreen settings_from = SCR_MENU; // ayarlardan nereye donulecek
    bool menu_new_confirm = false;

    // oyun ici UI
    int popup = POP_NONE;
    int popup_obj = -1;            // obje indexi
    int side = SIDE_NONE;
    bool paused = false;           // ESC menusu
    bool day_end_modal = false;
    bool need_focus = true;

    float t = 0;                   // UI animasyon saati
    float frame_dt = 0;            // bu karenin dt suresi
    float popup_t = 0;
    bool consumed = false;         // bu karede tik harcandi mi
    string toast;
    float toast_t = 0;
    float day_open_hint_t = 0;

    int frame_w = 1600, frame_h = 900;
    vector<UIRect> ui_blocks;   // bu karede tiklanamayacak UI alanlari (sahne girisi icin)
    UIRect pop_rect{0, 0, 0, 0}, side_rect{0, 0, 0, 0};
    float popup_scroll = 0, side_scroll = 0;
    bool ui_locked = false;   // modal acikken alt UI kapali

    // surukleme (sahne)
    bool dragging = false;
    float drag_lx = 0, drag_ly = 0;
    bool pending_click = false;
    int pending_kind = 0, pending_idx = -1;
    bool autosaved_noon = false;

    // menu arka plan kaydirma
    float menu_t = 0;

    void toast_show(const string& s) { toast = s; toast_t = 3.0f; }
};

// bir kare ciz + girisle; dt saniye, w/h cerceve
void game_frame(Game& G, Painter& p, const Input& in, float dt, int w, int h);
// ilk kurulum (fontlar haric): kayit var mi bak, varsayilanlar
void game_boot(Game& G);
// cikis istegi gerceklesti mi
bool game_wants_quit(const Game& G);
// dis baglantilar
void game_set_audio(AudioEngine* a);
void game_set_assets(const string& base); // assets/ kok dizini
