// state.h - oyun durumu: gunluk runtime + kayitli veri
#pragma once
#include "util.h"
#include "data.h"
#include "json.h"

// hazir urun (tezgah)
struct ReadyItem {
    int id = 0;
    int prod = 0;
    float quality = 1.f;
};

// ---------------- Siparis ----------------
enum OrderSt { OS_WAITING = 0, OS_PREP, OS_READY, OS_SERVED };
enum PayType { PAY_CASH = 0, PAY_VERESIYE = 1 };

struct Order {
    int id = 0;
    int prod = 0;
    int table = -1;
    int customer = -1;
    int status = OS_WAITING;
    float prep_t = 0, prep_total = 0;
    float quality = 1.f;     // hazirlama kalitesi
    int price = 0;
    int pay_type = PAY_CASH;
    float placed_at = 0;     // oyun dakikasi (siparis anı)
    float served_at = -1;
    int station = -1;        // hazirlanan istasyon
    int strength = -1;       // çay için 0/1/2
};

// ---------------- Musteri ----------------
enum CusSt {
    CS_ENTER = 0, CS_TO_SEAT, CS_TO_QUEUE, CS_QUEUE, CS_ORDERING, CS_WAITING,
    CS_PARTIAL, CS_DRINKING, CS_TO_LEAVE, CS_PAYING, CS_GONE
};

struct Customer {
    int id = 0;
    int type = 0;
    string name;
    int group = 1;
    int table = -1;
    float x = 0, y = 0, tx = 0, ty = 0;
    vector<float> path;   // duz (x,y) ara noktalar
    int path_i = 0;
    int state = CS_ENTER;
    float patience = 90, max_patience = 90;
    float timer = 0;
    vector<int> orders;
    float drink_t = 0, drink_total = 0;
    string bubble;
    float bubble_t = 0;
    int bubble_ev = -1;
    float c1 = 0.8f, c2 = 0.3f;  // kiyafet renkleri (hue benzeri)
    int hair = 0, face = 0;
    float speed = 1.f;
    bool angry_leave = false;
    float walk_phase = 0;
    int dir = 1;
    int seat = -1;
    float tip = 0;
    int pay_amount = 0;      // veresiye odemesi icin
    bool came_to_pay = false;
    float happy = 0;         // biriken memnuniyet (-1..1)
    float spawn_t = 0;
    float think_t = 0;
    bool counted_in = false;
};

// ---------------- Calisan ----------------
enum EmpTask { ET_SERVE = 0, ET_COLLECT = 1, ET_WASH = 2 };
enum EmpSt { ES_IDLE = 0, ES_WALK, ES_WORK };

struct Employee {
    string name;
    int task = ET_SERVE;
    int level = 1;
    int xp = 0;
    int wage = 600;
    float x = 0, y = 0, tx = 0, ty = 0;
    vector<float> path;
    int path_i = 0;
    int state = ES_IDLE;
    vector<ReadyItem> tray; // tasinan hazir urunler
    int dirty_carry = 0;
    float work_t = 0;
    float walk_phase = 0;
    int dir = 1;
    int mood = 0;           // 0 normal, 1 mutlu, 2 yorgun
    float speed_mult = 1.f;
    int carry_max = 3;
};

// ---------------- Masa ----------------
struct TableRt {
    float x = 0, y = 0;
    int variant = 0;        // 0 = 2 kisilik, 1 = 4 kisilik
    bool active = true;
    int dirty = 0;
    int seats[4] = {-1, -1, -1, -1};
    float seat_off[4][2] = {{0, 0}, {0, 0}, {0, 0}, {0, 0}};
};

// ---------------- Istasyonlar (demlik, kaynar, cezve...) ----------------
struct CezveRt {
    bool active = false;
    int prod = -1;
    float t = 0, total = 0;
    bool boiled = false;
    float over = 0;         // asiri kaynama suresi
};
struct PotRt {
    bool active = false;
    int prod = -1;
    float t = 0, total = 0;
};
struct TosterRt {
    bool active = false;
    int prod = -1;
    float t = 0, total = 0;
};
struct MixRt {
    bool active = false;
    int prod = -1;
    float t = 0, total = 0;
};
struct FridgeRt {
    bool active = false;
    int prod = -1;
    float t = 0, total = 0;
};

struct BrewRt {
    // kaynarlik
    float kettle_water = 0;   // lt
    float kettle_heat = 0;    // 0..1 (1 = kaynar)
    bool kettle_full = false;
    // demlik
    float dem_water = 0;      // lt
    float dem_tea = 0;        // gram
    float dem_steep = 0;      // dakika
    float dem_quality = 1.f;  // 0..1
    bool dem_on_stove = true;
    bool dem_dirty = false;   // yeniden demleme icin temizlenmeli
    float dem_overflow = 0;
    CezveRt cezve[3];
    PotRt pot;
    TosterRt toster;
    MixRt mix;
    FridgeRt fridge;
};

// ---------------- Oyuncu ----------------
enum Act {
    ACT_NONE = 0, ACT_STOVE, ACT_SINK, ACT_SHELF, ACT_FRIDGE, ACT_TOASTER, ACT_COUNTER,
    ACT_ORALET, ACT_TABLE_SERVE, ACT_TABLE_COLLECT, ACT_CASH, ACT_DOOR_LOOK
};

struct PlayerRt {
    float x = 6, y = 4, tx = 6, ty = 4;
    vector<float> path;
    int path_i = 0;
    int mode = 0;            // 0 bos, 1 tepsi, 2 kirli tasiyor
    vector<ReadyItem> tray;
    int dirty_hands = 0;
    int dir = 1;
    float walk_phase = 0;
    int pending_act = ACT_NONE;
    int pending_target = -1;
    int ui_open = -1;          // varis sonrasi acilacak panel (UI tuketir)
    bool moving = false;
    float speed_mult = 1.f;
};

// ---------------- Gun gorevi ----------------
enum TaskType { TT_ORDERS = 0, TT_SERVE_FAST, TT_EARN, TT_TEA, TT_COFFEE, TT_TOST, TT_WASH, TT_TIP };
struct DailyTask {
    int type = 0;
    int target = 0;
    int progress = 0;
    int reward = 0;
    bool done = false;
    bool claimed = false;
    string desc;
};

// ---------------- Kayitli gun raporu ----------------
struct DayRecord {
    int day = 0;
    int venue = 0;
    int income = 0;
    int expense = 0;
    int wages = 0;
    int rent = 0;
    int orders = 0;
    int lost = 0;
    float satisfaction = 1.f;
    int tips = 0;
    int score = 0;
    int xp = 0;
    int waste = 0;
};

struct Settings {
    bool fullscreen = false;
    int win_w = 1600, win_h = 900;
    int fps_limit = 60;
    int quality = 2;         // 0 dusuk, 1 orta, 2 yuksek
    float vol_master = 0.9f, vol_sfx = 1.f, vol_amb = 0.7f;
    int default_speed = 1;
    bool show_fps = false;
    bool hints = true;
};

struct Rival {
    string name;
    float skill = 1.f;
    int week_score = 0;
    int best = 0;
    int venue = 0;
};

struct VenueRt {
    bool unlocked = false;
    int up[UP_COUNT] = {0};
    float stock[ST_COUNT] = {0};
    int clean_glasses = 10;
    int sink_dirty = 0;
    float wash_progress = 0;
    vector<Employee> employees;
    int best_score = 0;
    int total_orders = 0;
    float sat_sum = 0;
    int sat_n = 0;
    float money_spent = 0;
    int money_earned = 0;
};

// ---------------- Tam oyun durumu ----------------
struct GameState {
    int version = CFG::SAVE_VERSION;
    long long money = CFG::START_MONEY;
    int day = 1;
    int level = 1;
    int xp = 0;
    float reputation = 50.f;
    int active_venue = V_ISTIKLAL;
    VenueRt venues[V_COUNT];
    struct VeresyeRec { string name; int amount; int day; int venue; };
    vector<VeresyeRec> veresye;
    vector<DayRecord> history;
    Settings settings;
    vector<Rival> rivals;
    int weather = 0;         // Weather enum
    int event_id = -1;
    vector<DailyTask> tasks;
    long long total_earn = 0;
    int total_days_played = 0;
    int tutorial_step = 0;
    RNG rng{12345};

    // runtime (gun icindeki anlik durum)
    bool in_day = false;      // gun basladi mi (kepenk acildi mi)
    float clock_min = CFG::DAY_START; // oyun dakikasi (0..1439)
    vector<Customer> customers;
    vector<Order> orders;
    vector<TableRt> tables;
    PlayerRt player;
    BrewRt brew;
    vector<ReadyItem> ready;  // tezgah hazir urunleri
    int next_order_id = 1;
    int next_customer_id = 1;
    float next_spawn_t = 0;
    float day_income = 0, day_expense = 0, day_tips = 0, day_wages = 0;
    int day_orders = 0, day_lost = 0, day_waste = 0;
    float day_sat_sum = 0;
    int day_sat_n = 0;
    int day_tea = 0, day_coffee = 0, day_tost = 0, day_washed = 0;
    float time_speed = 1.f;
    bool paused = false;
    int speed_idx = 1;        // 0 duraklat, 1..3 hizlar
    float delivery_t = -1;    // toptanci teslimat sayaci (dk), -1 = yok
    int delivery_item = -1;
    float delivery_qty = 0;
    float deliver_fee_free = 400; //cretsiz kargo esigi
    float wash_sound_t = 0;
    float kettle_was_hot = 0;
    float ambience_t = 0;
    int served_since_day = 0;

    VenueRt& V() { return venues[active_venue]; }
    const VenueRt& V() const { return venues[active_venue]; }
    const VenueInfo& vi() const { return venue_info(active_venue); }
};

// ---------------- Kayit / yukleme ----------------
string save_path();
bool save_game(const GameState& g);
bool load_game(GameState& g, string& err);
void new_game(GameState& g, int venue = V_ISTIKLAL);
void rebuild_tables(GameState& g);
string game_to_json(const GameState& g);
bool game_from_json(const string& text, GameState& g, string& err);

// mevsim & hava
enum Season { SE_SPRING = 0, SE_SUMMER, SE_AUTUMN, SE_WINTER };
enum Weather { W_SUNNY = 0, W_CLOUDY, W_RAIN, W_SNOW };
int season_of_day(int day);
const char* weather_name(int w);
const char* season_name(int s);
