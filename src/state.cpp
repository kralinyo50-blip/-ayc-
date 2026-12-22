// state.cpp - yeni oyun, kayit/yukleme, yardimcilar
#include "state.h"
#include "fileio.h"

int season_of_day(int day) {
    // her 20 gunde bir mevsim
    return ((day - 1) / 20) % 4;
}
const char* weather_name(int w) {
    switch (w) {
        case W_SUNNY: return "Güneşli";
        case W_CLOUDY: return "Bulutlu";
        case W_RAIN: return "Yağmurlu";
        case W_SNOW: return "Karlı";
    }
    return "-";
}
const char* season_name(int s) {
    switch (s) {
        case SE_SPRING: return "İlkbahar";
        case SE_SUMMER: return "Yaz";
        case SE_AUTUMN: return "Sonbahar";
        case SE_WINTER: return "Kış";
    }
    return "-";
}

string save_path() {
    // platform save_dir + kayit dosyasi (main tarfindan set edilir)
    extern string g_save_dir;
    return g_save_dir + "/kayit.json";
}

// ---------------- Yeni oyun ----------------
static void starting_stock(VenueRt& v) {
    for (int i = 0; i < ST_COUNT; i++) v.stock[i] = 0;
    v.stock[ST_CAY] = 1.5f;
    v.stock[ST_SEKER] = 5.f;
    v.stock[ST_SU] = 4.f;
    v.stock[ST_KAHVE] = 0.5f;
    v.stock[ST_ORALET_KIVI] = 0.5f;
    v.stock[ST_ORALET_MUZ] = 0.5f;
    v.stock[ST_ORALET_LIMON] = 0.5f;
    v.stock[ST_ORALET_KUSBURNU] = 0.5f;
    v.stock[ST_EKMEK] = 14;
    v.stock[ST_KASAR] = 1.f;
    v.stock[ST_SUCUK] = 0.5f;
    v.stock[ST_GAZOZ] = 12;
    v.stock[ST_SODA] = 12;
    v.stock[ST_LIMON] = 1.f;
    v.clean_glasses = 12;
}

static const char* RIVAL_NAMES[] = {
    "Çınar Çay Ocağı", "Nar Kahvesi", "Altın Kazan", "Lale Çay Evi", "Pınar Kıraathanesi",
    "Kestane Çay Bahçesi", "Meydan Çay Ocağı", "Yıldız Kahvehanesi", "Demlik Ustası",
    "Sarı Köşk Çay Evi", "Aslan Kıraathanesi", "Güneş Çay Bahçesi", "Fıstık Kahvesi",
    "Mavi Demlik", "Taş Köprü Çay Ocağı", "Kuş Cenneti Kahvesi", "Zümrüt Çay Evi",
    "Bahar Kıraathanesi", "Anadolu Çay Ocağı", "Kule Kahvehanesi", "Deniz Çay Bahçesi",
    "Gölge Çay Evi", "Akşamüstü Kahvesi"
};

void new_game(GameState& g, int venue) {
    g = GameState();
    g.money = CFG::START_MONEY;
    g.day = 1;
    g.level = 1;
    g.xp = 0;
    g.reputation = 50.f;
    g.active_venue = venue;
    g.rng.seed_rng(20261221ull);
    for (int i = 0; i < V_COUNT; i++) {
        g.venues[i].unlocked = (i == venue);
        starting_stock(g.venues[i]);
    }
    // rakipler (yerel lig - tamamen cevrimdisi simule edilir)
    for (int i = 0; i < 12; i++) {
        Rival r;
        r.name = RIVAL_NAMES[(i + 7) % (int)(sizeof(RIVAL_NAMES) / sizeof(RIVAL_NAMES[0]))];
        r.skill = g.rng.rangef(0.8f, 1.35f);
        r.week_score = (int)(g.rng.rangef(180, 420));
        r.best = r.week_score;
        r.venue = g.rng.range(0, 3);
        g.rivals.push_back(r);
    }
    g.weather = W_SUNNY;
    g.in_day = false;
    g.clock_min = CFG::DAY_START;
    g.tutorial_step = 0;
    g.total_earn = 0;
}

// ---------------- Masa kurulumu ----------------
void rebuild_tables(GameState& g) {
    const VenueInfo& vi = g.vi();
    int max_tables = (int)up_level_value(UP_MASA, g.V().up[UP_MASA]);
    g.tables.clear();
    int idx = 0;
    for (const ObjDef& o : vi.objects) {
        if (o.type != O_TABLE && o.type != O_OKEY) continue;
        TableRt t;
        t.x = (float)o.gx;
        t.y = (float)o.gy;
        t.variant = o.variant;
        t.active = idx < max_tables;
        // koltuk ofsetleri (tile)
        if (t.variant == 0) {
            t.seat_off[0][0] = -1.0f; t.seat_off[0][1] = 0.1f;
            t.seat_off[1][0] = 1.0f;  t.seat_off[1][1] = 0.1f;
            t.seat_off[2][0] = 0;     t.seat_off[2][1] = 0;
            t.seat_off[3][0] = 0;     t.seat_off[3][1] = 0;
        } else {
            t.seat_off[0][0] = -1.05f; t.seat_off[0][1] = 0.15f;
            t.seat_off[1][0] = 1.05f;  t.seat_off[1][1] = 0.15f;
            t.seat_off[2][0] = 0;      t.seat_off[2][1] = -0.95f;
            t.seat_off[3][0] = 0;      t.seat_off[3][1] = 1.05f;
        }
        g.tables.push_back(t);
        idx++;
    }
}

// ---------------- Kayit ----------------
static Json vec_f(const vector<float>& v) {
    Json a = Json::make_arr();
    for (float x : v) a.push(Json::make_num(x));
    return a;
}
static vector<float> from_vec_f(const Json& a) {
    vector<float> v;
    if (a.is_arr())
        for (auto& j : a.arr) v.push_back((float)j.num);
    return v;
}
static Json vec_i(const vector<int>& v) {
    Json a = Json::make_arr();
    for (int x : v) a.push(Json::make_num(x));
    return a;
}
static vector<int> from_vec_i(const Json& a) {
    vector<int> v;
    if (a.is_arr())
        for (auto& j : a.arr) v.push_back((int)j.num);
    return v;
}

static Json customer_json(const Customer& c) {
    Json j = Json::make_obj();
    j.set_num("id", c.id); j.set_num("type", c.type); j.set_str("name", c.name);
    j.set_num("group", c.group); j.set_num("table", c.table);
    j.set_num("x", c.x); j.set_num("y", c.y); j.set_num("tx", c.tx); j.set_num("ty", c.ty);
    j.set_num("state", c.state);
    j.set_num("patience", c.patience); j.set_num("maxp", c.max_patience);
    j.set_num("timer", c.timer);
    j["orders"] = vec_i(c.orders);
    j.set_num("drink_t", c.drink_t); j.set_num("drink_total", c.drink_total);
    j.set_str("bubble", c.bubble); j.set_num("bubble_t", c.bubble_t); j.set_num("bubble_ev", c.bubble_ev);
    j.set_num("c1", c.c1); j.set_num("c2", c.c2); j.set_num("hair", c.hair); j.set_num("face", c.face);
    j.set_num("speed", c.speed); j.set_num("angry", c.angry_leave ? 1 : 0);
    j.set_num("walk", c.walk_phase); j.set_num("dir", c.dir); j.set_num("seat", c.seat);
    j.set_num("tip", c.tip); j.set_num("pay", c.pay_amount); j.set_num("ctp", c.came_to_pay ? 1 : 0);
    j.set_num("happy", c.happy); j.set_num("spawn_t", c.spawn_t);
    j.set_num("counted", c.counted_in ? 1 : 0);
    return j;
}
static Customer customer_from(const Json& j) {
    Customer c;
    c.id = j.intv("id"); c.type = j.intv("type"); c.name = j.strv("name");
    c.group = j.intv("group", 1); c.table = j.intv("table", -1);
    c.x = (float)j.numv("x"); c.y = (float)j.numv("y");
    c.tx = (float)j.numv("tx"); c.ty = (float)j.numv("ty");
    c.state = j.intv("state");
    c.patience = (float)j.numv("patience", 90); c.max_patience = (float)j.numv("maxp", 90);
    c.timer = (float)j.numv("timer");
    if (const Json* o = j.find("orders")) c.orders = from_vec_i(*o);
    c.drink_t = (float)j.numv("drink_t"); c.drink_total = (float)j.numv("drink_total");
    c.bubble = j.strv("bubble"); c.bubble_t = (float)j.numv("bubble_t"); c.bubble_ev = j.intv("bubble_ev", -1);
    c.c1 = (float)j.numv("c1", 0.8f); c.c2 = (float)j.numv("c2", 0.3f);
    c.hair = j.intv("hair"); c.face = j.intv("face");
    c.speed = (float)j.numv("speed", 1.f); c.angry_leave = j.intv("angry") != 0;
    c.walk_phase = (float)j.numv("walk"); c.dir = j.intv("dir", 1); c.seat = j.intv("seat", -1);
    c.tip = (float)j.numv("tip"); c.pay_amount = j.intv("pay"); c.came_to_pay = j.intv("ctp") != 0;
    c.happy = (float)j.numv("happy"); c.spawn_t = (float)j.numv("spawn_t");
    c.counted_in = j.intv("counted") != 0;
    return c;
}

static Json order_json(const Order& o) {
    Json j = Json::make_obj();
    j.set_num("id", o.id); j.set_num("prod", o.prod); j.set_num("table", o.table);
    j.set_num("customer", o.customer); j.set_num("status", o.status);
    j.set_num("prep_t", o.prep_t); j.set_num("prep_total", o.prep_total);
    j.set_num("quality", o.quality); j.set_num("price", o.price);
    j.set_num("pay", o.pay_type); j.set_num("placed", o.placed_at);
    j.set_num("served", o.served_at); j.set_num("station", o.station);
    j.set_num("strength", o.strength);
    return j;
}
static Order order_from(const Json& j) {
    Order o;
    o.id = j.intv("id"); o.prod = j.intv("prod"); o.table = j.intv("table", -1);
    o.customer = j.intv("customer", -1); o.status = j.intv("status");
    o.prep_t = (float)j.numv("prep_t"); o.prep_total = (float)j.numv("prep_total");
    o.quality = (float)j.numv("quality", 1); o.price = j.intv("price");
    o.pay_type = j.intv("pay"); o.placed_at = (float)j.numv("placed");
    o.served_at = (float)j.numv("served", -1); o.station = j.intv("station", -1);
    o.strength = j.intv("strength", -1);
    return o;
}

static Json ready_arr(const vector<ReadyItem>& v) {
    Json a = Json::make_arr();
    for (auto& r : v) {
        Json o = Json::make_obj();
        o.set_num("id", r.id); o.set_num("prod", r.prod); o.set_num("q", r.quality);
        a.push(o);
    }
    return a;
}
static vector<ReadyItem> ready_from(const Json& a) {
    vector<ReadyItem> v;
    if (a.is_arr())
        for (auto& o : a.arr) {
            ReadyItem r;
            r.id = o.intv("id"); r.prod = o.intv("prod"); r.quality = (float)o.numv("q", 1);
            v.push_back(r);
        }
    return v;
}

static Json employee_json(const Employee& e) {
    Json j = Json::make_obj();
    j.set_str("name", e.name); j.set_num("task", e.task); j.set_num("level", e.level);
    j.set_num("xp", e.xp); j.set_num("wage", e.wage);
    j.set_num("x", e.x); j.set_num("y", e.y); j.set_num("tx", e.tx); j.set_num("ty", e.ty);
    j["tray"] = ready_arr(e.tray);
    j.set_num("dirty", e.dirty_carry); j.set_num("state", e.state);
    j.set_num("speed", e.speed_mult); j.set_num("carry", e.carry_max);
    return j;
}
static Employee employee_from(const Json& j) {
    Employee e;
    e.name = j.strv("name", "Çırak"); e.task = j.intv("task"); e.level = j.intv("level", 1);
    e.xp = j.intv("xp"); e.wage = j.intv("wage", 600);
    e.x = (float)j.numv("x"); e.y = (float)j.numv("y");
    e.tx = (float)j.numv("tx"); e.ty = (float)j.numv("ty");
    if (const Json* t = j.find("tray")) e.tray = ready_from(*t);
    e.dirty_carry = j.intv("dirty"); e.state = j.intv("state");
    e.speed_mult = (float)j.numv("speed", 1.f); e.carry_max = j.intv("carry", 3);
    return e;
}

string game_to_json(const GameState& g) {
    Json j = Json::make_obj();
    j.set_num("version", CFG::SAVE_VERSION);
    j.set_num("money", (double)g.money);
    j.set_num("day", g.day);
    j.set_num("level", g.level);
    j.set_num("xp", g.xp);
    j.set_num("rep", g.reputation);
    j.set_num("venue", g.active_venue);
    j.set_num("weather", g.weather);
    j.set_num("event", g.event_id);
    j.set_num("total_earn", (double)g.total_earn);
    j.set_num("total_days", g.total_days_played);
    j.set_num("tutorial", g.tutorial_step);
    j.set_num("rng0", (double)g.rng.s0);
    j.set_num("rng1", (double)g.rng.s1);

    Json vs = Json::make_arr();
    for (int i = 0; i < V_COUNT; i++) {
        const VenueRt& v = g.venues[i];
        Json o = Json::make_obj();
        o.set_num("unlocked", v.unlocked ? 1 : 0);
        Json up = Json::make_arr();
        for (int k = 0; k < UP_COUNT; k++) up.push(Json::make_num(v.up[k]));
        o["up"] = up;
        Json st = Json::make_arr();
        for (int k = 0; k < ST_COUNT; k++) st.push(Json::make_num(v.stock[k]));
        o["stock"] = st;
        o.set_num("clean", v.clean_glasses);
        o.set_num("sink", v.sink_dirty);
        o.set_num("wash", v.wash_progress);
        o.set_num("best", v.best_score);
        o.set_num("tot_ord", v.total_orders);
        o.set_num("sat_sum", v.sat_sum);
        o.set_num("sat_n", v.sat_n);
        Json em = Json::make_arr();
        for (auto& e : v.employees) em.push(employee_json(e));
        o["employees"] = em;
        vs.push(o);
    }
    j["venues"] = vs;

    Json ver = Json::make_arr();
    for (auto& v : g.veresye) {
        Json o = Json::make_obj();
        o.set_str("name", v.name); o.set_num("amount", v.amount);
        o.set_num("day", v.day); o.set_num("venue", v.venue);
        ver.push(o);
    }
    j["veresye"] = ver;

    Json hist = Json::make_arr();
    for (auto& h : g.history) {
        Json o = Json::make_obj();
        o.set_num("day", h.day); o.set_num("venue", h.venue);
        o.set_num("income", h.income); o.set_num("expense", h.expense);
        o.set_num("wages", h.wages); o.set_num("rent", h.rent);
        o.set_num("orders", h.orders); o.set_num("lost", h.lost);
        o.set_num("sat", h.satisfaction); o.set_num("tips", h.tips);
        o.set_num("score", h.score); o.set_num("xp", h.xp); o.set_num("waste", h.waste);
        hist.push(o);
    }
    j["history"] = hist;

    Json st = Json::make_obj();
    st.set_bool("fullscreen", g.settings.fullscreen);
    st.set_num("win_w", g.settings.win_w); st.set_num("win_h", g.settings.win_h);
    st.set_num("fps", g.settings.fps_limit); st.set_num("quality", g.settings.quality);
    st.set_num("vm", g.settings.vol_master); st.set_num("vs", g.settings.vol_sfx);
    st.set_num("va", g.settings.vol_amb); st.set_num("speed", g.settings.default_speed);
    st.set_num("fps_show", g.settings.show_fps ? 1 : 0);
    st.set_num("hints", g.settings.hints ? 1 : 0);
    j["settings"] = st;

    Json rl = Json::make_arr();
    for (auto& r : g.rivals) {
        Json o = Json::make_obj();
        o.set_str("name", r.name); o.set_num("skill", r.skill);
        o.set_num("ws", r.week_score); o.set_num("best", r.best); o.set_num("venue", r.venue);
        rl.push(o);
    }
    j["rivals"] = rl;

    Json tk = Json::make_arr();
    for (auto& t : g.tasks) {
        Json o = Json::make_obj();
        o.set_num("type", t.type); o.set_num("target", t.target); o.set_num("progress", t.progress);
        o.set_num("reward", t.reward); o.set_num("done", t.done ? 1 : 0);
        o.set_num("claimed", t.claimed ? 1 : 0); o.set_str("desc", t.desc);
        tk.push(o);
    }
    j["tasks"] = tk;

    // runtime (gun icindeyken)
    j.set_bool("in_day", g.in_day);
    if (g.in_day) {
        j.set_num("clock", g.clock_min);
        Json cs = Json::make_arr();
        for (auto& c : g.customers) cs.push(customer_json(c));
        j["customers"] = cs;
        Json os = Json::make_arr();
        for (auto& o : g.orders) os.push(order_json(o));
        j["orders"] = os;
        Json tb = Json::make_arr();
        for (auto& t : g.tables) {
            Json o = Json::make_obj();
            o.set_num("x", t.x); o.set_num("y", t.y); o.set_num("v", t.variant);
            o.set_num("active", t.active ? 1 : 0); o.set_num("dirty", t.dirty);
            Json s = Json::make_arr();
            for (int k = 0; k < 4; k++) s.push(Json::make_num(t.seats[k]));
            o["seats"] = s;
            tb.push(o);
        }
        j["tables"] = tb;
        Json pl = Json::make_obj();
        pl.set_num("x", g.player.x); pl.set_num("y", g.player.y);
        pl.set_num("tx", g.player.tx); pl.set_num("ty", g.player.ty);
        pl.set_num("mode", g.player.mode); pl["tray"] = ready_arr(g.player.tray);
        pl.set_num("dirty", g.player.dirty_hands); pl.set_num("dir", g.player.dir);
        pl.set_num("act", g.player.pending_act); pl.set_num("tgt", g.player.pending_target);
        j["player"] = pl;
        Json br = Json::make_obj();
        br.set_num("kw", g.brew.kettle_water); br.set_num("kh", g.brew.kettle_heat);
        br.set_num("dw", g.brew.dem_water); br.set_num("dt", g.brew.dem_tea);
        br.set_num("ds", g.brew.dem_steep); br.set_num("dq", g.brew.dem_quality);
        br.set_num("don", g.brew.dem_on_stove ? 1 : 0); br.set_num("ddirty", g.brew.dem_dirty ? 1 : 0);
        Json cz = Json::make_arr();
        for (int i = 0; i < 3; i++) {
            Json o = Json::make_obj();
            o.set_num("a", g.brew.cezve[i].active ? 1 : 0); o.set_num("p", g.brew.cezve[i].prod);
            o.set_num("t", g.brew.cezve[i].t); o.set_num("tot", g.brew.cezve[i].total);
            o.set_num("b", g.brew.cezve[i].boiled ? 1 : 0); o.set_num("ov", g.brew.cezve[i].over);
            cz.push(o);
        }
        br["cezve"] = cz;
        br.set_num("pa", g.brew.pot.active ? 1 : 0); br.set_num("pp", g.brew.pot.prod);
        br.set_num("pt", g.brew.pot.t); br.set_num("ptot", g.brew.pot.total);
        br.set_num("ta", g.brew.toster.active ? 1 : 0); br.set_num("tp", g.brew.toster.prod);
        br.set_num("tt", g.brew.toster.t); br.set_num("ttot", g.brew.toster.total);
        br.set_num("ma", g.brew.mix.active ? 1 : 0); br.set_num("mp", g.brew.mix.prod);
        br.set_num("mt", g.brew.mix.t); br.set_num("mtot", g.brew.mix.total);
        br.set_num("fa", g.brew.fridge.active ? 1 : 0); br.set_num("fp", g.brew.fridge.prod);
        br.set_num("ft", g.brew.fridge.t); br.set_num("ftot", g.brew.fridge.total);
        j["brew"] = br;
        Json rd = Json::make_arr();
        for (auto& r : g.ready) {
            Json o = Json::make_obj();
            o.set_num("id", r.id); o.set_num("prod", r.prod); o.set_num("q", r.quality);
            rd.push(o);
        }
        j["ready"] = rd;
        j.set_num("next_oid", g.next_order_id);
        j.set_num("next_cid", g.next_customer_id);
        j.set_num("next_spawn", g.next_spawn_t);
        j.set_num("di", g.day_income); j.set_num("de", g.day_expense);
        j.set_num("dtips", g.day_tips); j.set_num("dwages", g.day_wages);
        j.set_num("dord", g.day_orders); j.set_num("dlost", g.day_lost);
        j.set_num("dwaste", g.day_waste);
        j.set_num("dsat", g.day_sat_sum); j.set_num("dsatn", g.day_sat_n);
        j.set_num("dtea", g.day_tea); j.set_num("dcof", g.day_coffee);
        j.set_num("dtost", g.day_tost); j.set_num("dwash", g.day_washed);
        j.set_num("deliv_t", g.delivery_t); j.set_num("deliv_item", g.delivery_item);
        j.set_num("deliv_qty", g.delivery_qty);
        Json em = Json::make_arr();
        for (auto& e : g.V().employees) em.push(employee_json(e));
        j["active_employees"] = em;
    }
    return j.dump(1);
}

bool game_from_json(const string& text, GameState& g, string& err) {
    Json j;
    if (!Json::parse(text, j, &err)) return false;
    if (j.intv("version", 0) > CFG::SAVE_VERSION) {
        err = "kayit surumu yeni";
        return false;
    }
    g = GameState();
    g.money = (long long)j.numv("money", CFG::START_MONEY);
    g.day = j.intv("day", 1);
    g.level = j.intv("level", 1);
    g.xp = j.intv("xp");
    g.reputation = (float)j.numv("rep", 50);
    g.active_venue = clampi(j.intv("venue", 0), 0, V_COUNT - 1);
    g.weather = j.intv("weather", 0);
    g.event_id = j.intv("event", -1);
    g.total_earn = (long long)j.numv("total_earn");
    g.total_days_played = j.intv("total_days");
    g.tutorial_step = j.intv("tutorial");
    g.rng.s0 = (u64)j.numv("rng0", 1);
    g.rng.s1 = (u64)j.numv("rng1", 2);
    if (!g.rng.s0) g.rng.s0 = 1;

    if (const Json* vs = j.find("venues")) {
        for (size_t i = 0; i < vs->arr.size() && i < V_COUNT; i++) {
            const Json& o = vs->arr[i];
            VenueRt& v = g.venues[i];
            v.unlocked = o.intv("unlocked") != 0;
            if (const Json* up = o.find("up"))
                for (size_t k = 0; k < up->arr.size() && k < UP_COUNT; k++) v.up[k] = (int)up->arr[k].num;
            if (const Json* st = o.find("stock"))
                for (size_t k = 0; k < st->arr.size() && k < ST_COUNT; k++) v.stock[k] = (float)st->arr[k].num;
            v.clean_glasses = o.intv("clean", 10);
            v.sink_dirty = o.intv("sink");
            v.wash_progress = (float)o.numv("wash");
            v.best_score = o.intv("best");
            v.total_orders = o.intv("tot_ord");
            v.sat_sum = (float)o.numv("sat_sum");
            v.sat_n = o.intv("sat_n");
            if (const Json* em = o.find("employees"))
                for (auto& e : em->arr) v.employees.push_back(employee_from(e));
        }
    }
    if (const Json* ver = j.find("veresye")) {
        for (auto& o : ver->arr) {
            GameState::VeresyeRec r;
            r.name = o.strv("name"); r.amount = o.intv("amount");
            r.day = o.intv("day"); r.venue = o.intv("venue");
            g.veresye.push_back(r);
        }
    }
    if (const Json* hist = j.find("history")) {
        for (auto& o : hist->arr) {
            DayRecord h;
            h.day = o.intv("day"); h.venue = o.intv("venue");
            h.income = o.intv("income"); h.expense = o.intv("expense");
            h.wages = o.intv("wages"); h.rent = o.intv("rent");
            h.orders = o.intv("orders"); h.lost = o.intv("lost");
            h.satisfaction = (float)o.numv("sat", 1); h.tips = o.intv("tips");
            h.score = o.intv("score"); h.xp = o.intv("xp"); h.waste = o.intv("waste");
            g.history.push_back(h);
        }
    }
    if (const Json* st = j.find("settings")) {
        g.settings.fullscreen = st->boolv("fullscreen");
        g.settings.win_w = st->intv("win_w", 1600);
        g.settings.win_h = st->intv("win_h", 900);
        g.settings.fps_limit = st->intv("fps", 60);
        g.settings.quality = st->intv("quality", 2);
        g.settings.vol_master = (float)st->numv("vm", 0.9f);
        g.settings.vol_sfx = (float)st->numv("vs", 1.f);
        g.settings.vol_amb = (float)st->numv("va", 0.7f);
        g.settings.default_speed = st->intv("speed", 1);
        g.settings.show_fps = st->boolv("fps_show");
        g.settings.hints = st->boolv("hints", true);
    }
    if (const Json* rl = j.find("rivals")) {
        for (auto& o : rl->arr) {
            Rival r;
            r.name = o.strv("name", "?"); r.skill = (float)o.numv("skill", 1);
            r.week_score = o.intv("ws"); r.best = o.intv("best"); r.venue = o.intv("venue");
            g.rivals.push_back(r);
        }
    }
    if (const Json* tk = j.find("tasks")) {
        for (auto& o : tk->arr) {
            DailyTask t;
            t.type = o.intv("type"); t.target = o.intv("target"); t.progress = o.intv("progress");
            t.reward = o.intv("reward"); t.done = o.intv("done") != 0;
            t.claimed = o.intv("claimed") != 0; t.desc = o.strv("desc");
            g.tasks.push_back(t);
        }
    }

    g.in_day = j.boolv("in_day");
    if (g.in_day) {
        g.clock_min = (float)j.numv("clock", CFG::DAY_START);
        if (const Json* cs = j.find("customers"))
            for (auto& o : cs->arr) g.customers.push_back(customer_from(o));
        if (const Json* os = j.find("orders"))
            for (auto& o : os->arr) g.orders.push_back(order_from(o));
        if (const Json* tb = j.find("tables")) {
            for (auto& o : tb->arr) {
                TableRt t;
                t.x = (float)o.numv("x"); t.y = (float)o.numv("y"); t.variant = o.intv("v");
                t.active = o.intv("active") != 0; t.dirty = o.intv("dirty");
                if (const Json* s = o.find("seats"))
                    for (size_t k = 0; k < s->arr.size() && k < 4; k++) t.seats[k] = (int)s->arr[k].num;
                g.tables.push_back(t);
            }
        }
        if (const Json* pl = j.find("player")) {
            g.player.x = (float)pl->numv("x"); g.player.y = (float)pl->numv("y");
            g.player.tx = (float)pl->numv("tx"); g.player.ty = (float)pl->numv("ty");
            g.player.mode = pl->intv("mode");
            if (const Json* t = pl->find("tray")) g.player.tray = ready_from(*t);
            g.player.dirty_hands = pl->intv("dirty"); g.player.dir = pl->intv("dir", 1);
            g.player.pending_act = pl->intv("act"); g.player.pending_target = pl->intv("tgt");
        }
        if (const Json* br = j.find("brew")) {
            g.brew.kettle_water = (float)br->numv("kw"); g.brew.kettle_heat = (float)br->numv("kh");
            g.brew.dem_water = (float)br->numv("dw"); g.brew.dem_tea = (float)br->numv("dt");
            g.brew.dem_steep = (float)br->numv("ds"); g.brew.dem_quality = (float)br->numv("dq");
            g.brew.dem_on_stove = br->intv("don") != 0; g.brew.dem_dirty = br->intv("ddirty") != 0;
            if (const Json* cz = br->find("cezve")) {
                for (size_t i = 0; i < cz->arr.size() && i < 3; i++) {
                    const Json& o = cz->arr[i];
                    g.brew.cezve[i].active = o.intv("a") != 0;
                    g.brew.cezve[i].prod = o.intv("p", -1);
                    g.brew.cezve[i].t = (float)o.numv("t"); g.brew.cezve[i].total = (float)o.numv("tot");
                    g.brew.cezve[i].boiled = o.intv("b") != 0; g.brew.cezve[i].over = (float)o.numv("ov");
                }
            }
            g.brew.pot.active = br->intv("pa") != 0; g.brew.pot.prod = br->intv("pp", -1);
            g.brew.pot.t = (float)br->numv("pt"); g.brew.pot.total = (float)br->numv("ptot");
            g.brew.toster.active = br->intv("ta") != 0; g.brew.toster.prod = br->intv("tp", -1);
            g.brew.toster.t = (float)br->numv("tt"); g.brew.toster.total = (float)br->numv("ttot");
            g.brew.mix.active = br->intv("ma") != 0; g.brew.mix.prod = br->intv("mp", -1);
            g.brew.mix.t = (float)br->numv("mt"); g.brew.mix.total = (float)br->numv("mtot");
            g.brew.fridge.active = br->intv("fa") != 0; g.brew.fridge.prod = br->intv("fp", -1);
            g.brew.fridge.t = (float)br->numv("ft"); g.brew.fridge.total = (float)br->numv("ftot");
        }
        if (const Json* r = j.find("ready"))
            for (auto& o : r->arr) {
                ReadyItem ri;
                ri.id = o.intv("id"); ri.prod = o.intv("prod"); ri.quality = (float)o.numv("q", 1);
                g.ready.push_back(ri);
            }
        g.next_order_id = j.intv("next_oid", 1);
        g.next_customer_id = j.intv("next_cid", 1);
        g.next_spawn_t = (float)j.numv("next_spawn");
        g.day_income = (float)j.numv("di"); g.day_expense = (float)j.numv("de");
        g.day_tips = (float)j.numv("dtips"); g.day_wages = (float)j.numv("dwages");
        g.day_orders = j.intv("dord"); g.day_lost = j.intv("dlost");
        g.day_waste = j.intv("dwaste");
        g.day_sat_sum = (float)j.numv("dsat"); g.day_sat_n = j.intv("dsatn");
        g.day_tea = j.intv("dtea"); g.day_coffee = j.intv("dcof");
        g.day_tost = j.intv("dtost"); g.day_washed = j.intv("dwash");
        g.delivery_t = (float)j.numv("deliv_t", -1); g.delivery_item = j.intv("deliv_item", -1);
        g.delivery_qty = (float)j.numv("deliv_qty");
        if (const Json* em = j.find("active_employees")) {
            g.V().employees.clear();
            for (auto& o : em->arr) g.V().employees.push_back(employee_from(o));
        }
    }
    return true;
}

bool save_game(const GameState& g) {
    string path = save_path();
    string tmp = path + ".tmp";
    if (!write_text_file(tmp, game_to_json(g))) return false;
    // guvenli degistir
    remove(path.c_str());
    return rename(tmp.c_str(), path.c_str()) == 0;
}

bool load_game(GameState& g, string& err) {
    string text;
    if (!read_text_file(save_path(), text)) {
        err = "kayit dosyasi yok";
        return false;
    }
    if (!game_from_json(text, g, err)) return false;
    return true;
}
