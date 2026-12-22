// sim.h - oyun simulasyon motoru
#pragma once
#include "state.h"

struct SimCtx {
    GameState* g = nullptr;
    int gw = 0, gh = 0;
    vector<u8> blocked;       // herkes
    vector<u8> cust_blocked;  // musteriler
    // cikis olaylari
    vector<int> sfx_ids;
    vector<float> sfx_vols;
    vector<string> toasts;
    bool day_end_request = false;
    bool level_up = false;
    int new_level = 0;
    bool new_unlock = -1;
    float ambience_t = 0;
    int ambience_req = -1;
    int ambience_venue = -1;

    void toast(const string& t) { toasts.push_back(t); }
    void sfx(int id, float vol = 1.f) { sfx_ids.push_back(id); sfx_vols.push_back(vol); }
    void build_grid();
    bool walkable(int x, int y, bool customer) const;
    bool find_path(float sx, float sy, float tx, float ty, bool customer, vector<float>& out) const;
    // en yakin yurunebilir kare (hedef engelli ise)
    bool nearest_free(int& x, int& y, bool customer) const;
};

void sim_init_day(SimCtx& c);          // gun basi kurulumu (masalar, gostergeler)
void sim_open_day(SimCtx& c);          // kepenk acma
void sim_update(SimCtx& c, float real_dt);
bool sim_all_customers_gone(const GameState& g);

void player_go(SimCtx& c, int act, int target, float tx, float ty, bool staff);
void execute_action(SimCtx& c, int act, int target);
const char* stock_item_name(int id);
const ProductInfo& prod_info_ref(int id);
void sim_next_day(SimCtx& c);
int xp_need(int level);

// eylemler (UI tarafindan cagrilir; false = yapilamadi)
bool act_start_day(SimCtx& c);
bool act_pour_tea(SimCtx& c, int strength);        // 0/1/2
bool act_start_prep(SimCtx& c, int prep_kind, int prod);
bool act_take_ready(SimCtx& c, int ready_index);   // tezgahtan tepsiye
bool act_take_ready_emp(int emp, int ready_index); // (simde kullanilmaz)
void deliver_tray(SimCtx& c, vector<ReadyItem>& tray, int table, bool by_emp);
bool act_serve_table(SimCtx& c, int table);
bool act_collect_table(SimCtx& c, int table);
bool act_deposit_sink(SimCtx& c);
bool act_fill_kettle(SimCtx& c);
bool act_add_tea(SimCtx& c);
bool act_add_dem_water(SimCtx& c);
bool act_clean_demlik(SimCtx& c);
bool act_toggle_stove(SimCtx& c);
bool act_discard_ready(SimCtx& c, int ready_index);

// yonetim
bool buy_stock(SimCtx& c, int item, bool big_pack);
bool buy_upgrade(SimCtx& c, int up);
bool hire_employee(SimCtx& c);
bool fire_employee(SimCtx& c, int idx);
bool set_employee_task(SimCtx& c, int idx, int task);
bool unlock_venue(SimCtx& c, int venue);
bool switch_venue(SimCtx& c, int venue);
void collect_task_rewards(SimCtx& c, bool auto_claim);

// gun sonu
void sim_finish_day(SimCtx& c);          // rapor hesaplari (money kesintileri dahil)
int day_score(const GameState& g);
void apply_xp(SimCtx& c, int xp);
void generate_tasks(SimCtx& c);
void update_league(SimCtx& c);

// demlik yardimcilari
float dem_strength(const BrewRt& b);
float dem_quality(const BrewRt& b);

// yardimci
int stock_total(const VenueRt& v);
int warehouse_cap(const GameState& g);
float tray_cap(const GameState& g);
int glass_cap(const GameState& g);
bool product_available(const GameState& g, int prod);
int order_wait(const Order& o);
