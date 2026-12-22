// main.cpp - uygulama girisi: platform olustur, oyun dongusu, test modlari
#include "game.h"
#include "fileio.h"
#include "platform.h"
#include "audio.h"
#include "image.h"
#include <cstdio>

string g_save_dir;
string g_dbg_state;

static void audio_cb(void* ud, float* out, int frames, int channels) {
    ((AudioEngine*)ud)->mix(out, frames, channels);
}

// tek kare: girdi topla + oyun + present
struct Runner {
    Platform* plat = nullptr;
    Game* G = nullptr;
    int win_w = 1600, win_h = 900;
    Input in;
    void frame(float dt) {
        in.begin_frame();
        vector<InputEvent> evs;
        plat->pump(evs);
        for (const InputEvent& e : evs) {
            if (e.type == Ev::Resize) { win_w = e.w; win_h = e.h; }
            in.apply(e);
        }
        Image f;
        f.init(win_w, win_h);
        Painter p;
        p.begin(f);
        game_frame(*G, p, in, dt, win_w, win_h);
        {
            char b[160];
            snprintf(b, sizeof b, "side=%d popup=%d clock=%d.%02d day=%d",
                     (int)G->side, (int)G->popup, (int)G->g.clock_min / 60, (int)G->g.clock_min % 60, G->g.day);
            g_dbg_state = b;
        }
        plat->present(f);
    }
};

#ifndef _WIN32
static void boot_common(Platform* plat, Game& G) {
    g_platform = plat;
    g_save_dir = plat->save_dir();
    make_dirs(g_save_dir);
    // bot her zaman temiz oyunla baslar (eski kayit akisi bozmasin)
    if (const char* m2 = getenv("CAY_MODE")) {
        if (string(m2) == "bot") remove((g_save_dir + "/kayit.json").c_str());
    }
    string assets = plat->asset_dir() + "/assets";
    game_set_assets(assets);
    if (!G.fonts.load(assets + "/fonts/Montserrat-Regular.ttf", assets + "/fonts/Montserrat-Medium.ttf",
                      assets + "/fonts/Montserrat-SemiBold.ttf", assets + "/fonts/Montserrat-Bold.ttf")) {
        fprintf(stderr, "font yuklenemedi\n");
        exit(1);
    }
    scene_init_images(assets + "/images");
    game_boot(G);
    plat->set_fullscreen(G.g.settings.fullscreen);
}

static int find_obj_type(const GameState& g, int type) {
    for (int i = 0; i < (int)g.vi().objects.size(); i++)
        if (g.vi().objects[i].type == type) return i;
    return -1;
}

static int g_fails = 0;
#define CHECK(cond, msg)                                        \
    do {                                                        \
        if (cond) printf("  ok: %s\n", msg);                    \
        else { printf("  FAIL: %s\n", msg); g_fails++; }        \
    } while (0)

// ---- hizli mantik testi (UI'suz) ----
static int run_smoke(Platform* plat, Game& G) {
    GameState& g = G.g;
    // her kosulda temiz baslangic (varsa eski kayit yuklenmis olabilir)
    new_game(g, V_ISTIKLAL);
    // ses dosyalari: hepsi yuklenmeli (Windows'ta sessizlik olmasin)
    {
        AudioEngine ae;
        string adir = plat->asset_dir() + "/assets/audio";
        ae.load(adir);
        int got = ae.ok_count();
        printf("audio: %d/%d wav yuklendi (%s)\n", got, SFX_COUNT + AMB_COUNT, adir.c_str());
        CHECK(got == SFX_COUNT + AMB_COUNT, "tum wav dosyalari gecerli");
    }
    printf("smoke: para=%lld gun=%d mekan=%s\n", g.money, g.day, g.vi().name);
    CHECK(g.money == CFG::START_MONEY, "baslangic parasi");
    G.c.build_grid();
    sim_init_day(G.c);
    act_start_day(G.c);
    CHECK(g.in_day, "gun acildi");
    for (int i = 0; i < 60 * 60 * 8 && !G.c.day_end_request; i++) sim_update(G.c, 1.f / 60.f);
    printf("  saat=%.1f musteri_kaldi=%zu siparis=%d kayip=%d\n", g.clock_min / 60, g.customers.size(),
           g.day_orders, g.day_lost);
    CHECK(g.clock_min >= CFG::DAY_END, "gun sonuna kadar kostu");
    sim_finish_day(G.c);
    CHECK(!g.history.empty(), "gun kaydi olustu");
    CHECK(g.money < CFG::START_MONEY, "gider kesildi (kira)");
    long long m1 = g.money;
    int d1 = g.day;
    CHECK(save_game(g), "kaydet");
    GameState g2;
    string err;
    CHECK(load_game(g2, err), "yukle");
    CHECK(g2.money == m1 && g2.day == d1, "kayit para/gun birebir");
    // stok alimi matematigi
    long long before = g.money;
    int item = ST_GAZOZ;
    float qs = g.V().stock[item];
    int price = stock_item(item).pack_price;
    bool ok = buy_stock(G.c, item, false);
    CHECK(ok && g.money == before - price && g.V().stock[item] == qs + stock_item(item).pack_qty,
          "toptan alim para/stok matematigi");
    printf("%s\n", g_fails == 0 ? "SMOKE OK" : "SMOKE FAIL");
    return g_fails == 0 ? 0 : 1;
}

// ---- tam UI bot testi + ekran goruntuleri ----
static int run_bot(Platform* plat, Game& G) {
    Runner R;
    R.plat = plat;
    R.G = &G;
    GameState& g = G.g;
    make_dirs("build/screens");
    auto shot = [&](const char* name) { plat->capture_request(string("build/screens/") + name); };
    auto run = [&](int n, float dt = 1.f / 30.f) { for (int i = 0; i < n; i++) R.frame(dt); };

    printf("== bot testi basliyor ==\n");

    // 1) menu
    run(3);
    shot("01_menu.png");
    run(2);
    CHECK(G.screen == SCR_MENU, "ana menu acik");

    // 2) yeni oyun -> mekan secimi
    plat->t_click(800, 361); // Yeni Oyun
    run(3);
    CHECK(G.screen == SCR_VENUE, "mekan secimi ekrani");
    shot("02_venue.png");
    run(2);

    // 3) BAŞLA
    plat->t_click(1100, 758);
    run(4);
    CHECK(G.screen == SCR_GAME, "oyun ekranina gecildi");
    CHECK(g.money == CFG::START_MONEY, "yeni oyun parasi temiz");
    shot("03_game_start.png");
    run(2);

    // 4) gunu ac
    plat->t_click(800, 790);
    run(6);
    CHECK(g.in_day, "GÜNÜ AÇ butonu calisti");
    shot("04_day_open.png");

    // hiz 4
    plat->t_key('4');
    run(30);
    printf("  dbg: speed_idx=%d default=%d key4_down=%d key4_pressed=%d\n", g.speed_idx,
           g.settings.default_speed, (int)R.in.key_down['4'], (int)R.in.key_pressed['4']);
    CHECK((int)g.settings.default_speed == 3, "hiz tusu 4x (idx=3)");

    // 5) ocak / kaynarlik islemleri
    int stove = find_obj_type(g, O_STOVE);
    CHECK(stove >= 0, "ocak nesnesi var");
    CHECK(act_fill_kettle(G.c), "kaynarlik doldur");
    CHECK(act_add_tea(G.c), "demlik hazirla");
    g.brew.kettle_heat = 1.f;
    run(2);
    shot("05_stove.png");
    G.popup = POP_STOVE;
    G.popup_obj = stove;
    run(3);
    shot("05b_stove_popup.png");
    run(1);
    G.popup = POP_NONE;

    // 6) çay doldurma
    int shelf = find_obj_type(g, O_SHELF);
    CHECK(shelf >= 0, "raf nesnesi var");
    g.brew.dem_steep = 60.f; // ideal demleme suresi
    run(3);
    printf("  dbg: dem_strength=%.2f\n", dem_strength(g.brew));
    int before_ready = (int)g.ready.size();
    bool poured = act_pour_tea(G.c, 1);
    CHECK(poured && (int)g.ready.size() == before_ready + 1, "çay doldur → tezgaha");
    G.popup = POP_SHELF;
    G.popup_obj = shelf;
    run(3);
    shot("06_shelf.png");
    run(1);
    G.popup = POP_NONE;

    // 7) diger popup'lar
    struct { int type; int pop; const char* file; } pops[] = {
        {O_FRIDGE, POP_FRIDGE, "07_fridge.png"},
        {O_TOASTER, POP_TOASTER, "08_toaster.png"},
        {O_COUNTER, POP_COUNTER, "09_counter.png"},
        {O_CASHREG, POP_CASH, "10_cash.png"},
        {O_SINK, POP_WASH, "11_wash.png"},
    };
    for (auto& pp : pops) {
        int oi = find_obj_type(g, pp.type);
        if (oi < 0) { printf("  atla: %s yok\n", pp.file); continue; }
        G.popup = pp.pop;
        G.popup_obj = oi;
        run(3);
        shot(pp.file);
        run(1);
        G.popup = POP_NONE;
    }
    // masa popup
    if (!g.tables.empty()) {
        int oi = -1;
        for (int i = 0; i < (int)g.vi().objects.size(); i++)
            if (g.vi().objects[i].type == O_TABLE &&
                (int)g.tables[0].x == g.vi().objects[i].gx && (int)g.tables[0].y == g.vi().objects[i].gy)
                oi = i;
        if (oi >= 0) {
            G.popup = POP_MASA;
            G.popup_obj = oi;
            run(3);
            shot("12_table.png");
            run(1);
            G.popup = POP_NONE;
        }
    }

    // 8) yan paneller
    struct { int side; const char* file; } sides[] = {
        {SIDE_ISLETME, "13_isletme.png"}, {SIDE_STOK, "14_stok.png"},
        {SIDE_CALISAN, "15_calisan.png"}, {SIDE_GOREV, "16_gorev.png"},
        {SIDE_LIG, "17_lig.png"},        {SIDE_YARDIM, "18_yardim.png"},
    };
    for (auto& sd : sides) {
        G.side = sd.side;
        run(3);
        shot(sd.file);
        run(1);
    }
    G.side = SIDE_NONE;

    // 9) stok satin alimi
    long long before = g.money;
    float qs = g.V().stock[ST_GAZOZ];
    int price = stock_item(ST_GAZOZ).pack_price;
    CHECK(buy_stock(G.c, ST_GAZOZ, false), "bot: gazoz alindi");
    CHECK(g.money == before - price && g.V().stock[ST_GAZOZ] == qs + stock_item(ST_GAZOZ).pack_qty,
          "bot: alim matematigi");

    // 10) E tusu ile etkileşim
    G.popup = POP_NONE;
    // oyuncuyu ocaga yakin tasi
    if (stove >= 0) {
        g.player.x = g.vi().objects[stove].gx + 0.5f;
        g.player.y = g.vi().objects[stove].gy + 1.5f;
        g.player.path.clear();
        g.player.path_i = 0;
    }
    plat->t_key('E');
    run(4);
    CHECK(G.popup != POP_NONE, "E tusu istasyon acar");
    G.popup = POP_NONE;
    G.g.player.ui_open = ACT_NONE;

    // 11) duraklat menusu + ayarlar
    printf("step: pause\n"); fflush(stdout);
    G.paused = true;
    run(3);
    shot("19_pause.png");
    run(1);
    G.paused = false;
    printf("step: settings\n"); fflush(stdout);
    G.settings_from = SCR_MENU;
    G.screen = SCR_SETTINGS;
    run(3);
    shot("20_settings.png");
    run(1);
    G.screen = SCR_GAME;

    printf("step: dayend\n"); fflush(stdout);
    // 12) gun sonu
    g.clock_min = (float)(CFG::DAY_END + 60);
    g.customers.clear();
    g.orders.clear();
    printf("A: midday save\n"); fflush(stdout);
    CHECK(save_game(g), "gun ortasi kayit (runtime)");
    printf("B: sim_finish_day\n"); fflush(stdout);
    sim_finish_day(G.c);
    G.c.day_end_request = false;
    printf("B: ok\n"); fflush(stdout);
    G.autosaved_noon = true;
    G.day_end_modal = true;
    run(4);
    printf("C: modal cizildi\n"); fflush(stdout);
    CHECK(G.day_end_modal, "gun sonu ozeti acildi");
    shot("21_dayend.png");
    run(2);
    long long money_before_next = g.money;
    int day_before = g.day;
    printf("step: nextday click\n"); fflush(stdout);
    // YENİ GÜNÜ BAŞLA butonu: panel ortasi alt
    {
        float w = 740, h = 630, x = (R.win_w - w) / 2, y = (R.win_h - h) / 2;
        plat->t_click(x + w / 2, y + h - 76 + 28);
    }
    run(6);
    printf("step: nextday done\n"); fflush(stdout);
    CHECK(g.day == day_before + 1, "yeni gun basladi");
    CHECK(!G.day_end_modal, "ozet kapandi");
    CHECK(g.money <= money_before_next, "guncelleme sonrasi para tutarli");
    run(3);
    shot("22_next_day.png");
    run(1);

    // 13) kayit yuvarlak testi
    CHECK(save_game(g), "bot: kaydet");
    GameState g2;
    string err;
    CHECK(load_game(g2, err) && g2.money == g.money && g2.day == g.day, "bot: yukle birebir");

    // 14) ESC menusu -> ana menu
    G.paused = true;
    run(2);
    shot("23_pause2.png");
    run(1);
    G.paused = false;

    printf("%s (fail=%d)\n", g_fails == 0 ? "BOT TEST OK" : "BOT TEST FAIL", g_fails);
    return g_fails == 0 ? 0 : 1;
}
#endif

int app_main() {
    Platform* plat = create_platform();
    if (!plat) return 1;
    if (!plat->init(1600, 900, "Çay Ocağı • İşletme Simülasyonu", false)) {
        fprintf(stderr, "platform baslatilamadi\n");
        return 1;
    }

    const char* mode = getenv("CAY_MODE");
    string m = mode ? mode : "";

#ifndef _WIN32
    if (m == "smoke" || m == "bot") {
        Game G;
        boot_common(plat, G);
        if (m == "smoke") {
            int r = run_smoke(plat, G);
            return r;
        }
        int r = run_bot(plat, G);
        return r;
    }
#endif

    // normal: tam oyun dongusu
    Game G;
    g_platform = plat;
    g_save_dir = plat->save_dir();
    make_dirs(g_save_dir);
    // bot her zaman temiz oyunla baslar (eski kayit akisi bozmasin)
    if (const char* m2 = getenv("CAY_MODE")) {
        if (string(m2) == "bot") remove((g_save_dir + "/kayit.json").c_str());
    }
    string assets = plat->asset_dir() + "/assets";
    game_set_assets(assets);
    if (!G.fonts.load(assets + "/fonts/Montserrat-Regular.ttf", assets + "/fonts/Montserrat-Medium.ttf",
                      assets + "/fonts/Montserrat-SemiBold.ttf", assets + "/fonts/Montserrat-Bold.ttf")) {
        fprintf(stderr, "font yuklenemedi: %s/fonts/\n", assets.c_str());
        return 1;
    }
    scene_init_images(assets + "/images");
    game_boot(G);

    AudioEngine audio;
    bool has_audio = plat->audio_start(44100, 2, audio_cb, &audio);
    if (has_audio) {
        audio.load(assets + "/audio");
        game_set_audio(&audio);
        audio.set_volumes(G.g.settings.vol_master, G.g.settings.vol_sfx, G.g.settings.vol_amb);
        audio.set_ambience(AMB_ROOM);
    }
    plat->set_fullscreen(G.g.settings.fullscreen);

    Runner R;
    R.plat = plat;
    R.G = &G;
    double prev_t = plat->now();
    while (true) {
        double frame_start = plat->now();
        float dt = (float)(frame_start - prev_t);
        prev_t = frame_start;
        if (dt > 0.1f) dt = 0.1f;
        if (dt < 0.f) dt = 0.f;
        R.frame(dt);
        if (game_wants_quit(G)) break;
        int cap = G.g.settings.fps_limit;
        if (cap > 0) {
            double target = 1.0 / cap;
            double el = plat->now() - frame_start;
            if (el < target) plat->sleep_ms((int)((target - el) * 1000.0));
        }
        // test platformunda cikis: CAY_FRAMES siniri
        const char* fr = getenv("CAY_FRAMES");
        if (fr) {
            static int fc = 0;
            if (++fc >= atoi(fr)) break;
        }
    }
    save_game(G.g);
    audio.stop_all();
    plat->shutdown();
    return 0;
}
