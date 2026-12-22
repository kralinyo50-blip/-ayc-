// sim.cpp - oyun simulasyon motoru
#include "sim.h"
#include <deque>

static const float SPEEDS[4] = {0.f, 1.f, 2.f, 4.f};

// ================= Izgara & yol =================
void SimCtx::build_grid() {
    const VenueInfo& vi = venue_info(g->active_venue);
    gw = vi.gw; gh = vi.gh;
    blocked.assign((size_t)gw * gh, 0);
    cust_blocked.assign((size_t)gw * gh, 0);
    for (int x = 0; x < gw; x++) {
        blocked[(size_t)0 * gw + x] = 1;
        cust_blocked[(size_t)0 * gw + x] = 1;
    }
    int cmin = 999, cmax = -1;
    for (const ObjDef& o : vi.objects) {
        if (o.gx < 0 || o.gx >= gw || o.gy < 0 || o.gy >= gh) continue;
        if (o.type == O_DOOR) {
            blocked[(size_t)o.gy * gw + o.gx] = 0;
            cust_blocked[(size_t)o.gy * gw + o.gx] = 0;
        }
        if (o.type == O_COUNTER) {
            if (o.gx < cmin) cmin = o.gx;
            if (o.gx > cmax) cmax = o.gx;
        }
        bool hard =
            o.type == O_COUNTER || o.type == O_STOVE || o.type == O_SINK || o.type == O_SHELF ||
            o.type == O_FRIDGE || o.type == O_TOASTER || o.type == O_CABINET || o.type == O_CASHREG ||
            o.type == O_RADIATOR || o.type == O_FIREPLACE || o.type == O_MENUBOARD || o.type == O_NEWS ||
            o.type == O_PLANT || o.type == O_PALM || o.type == O_TABLE || o.type == O_OKEY;
        if (hard) blocked[(size_t)o.gy * gw + o.gx] = 1;
    }
    if (cmin <= cmax) {
        int x0 = clampi(cmin - 1, 0, gw - 1), x1 = clampi(cmax + 1, 0, gw - 1);
        for (int x = x0; x <= x1; x++) cust_blocked[(size_t)1 * gw + x] = 1;
    }
}
bool SimCtx::walkable(int x, int y, bool customer) const {
    if (x < 0 || y < 0 || x >= gw || y >= gh) return false;
    return !(customer ? cust_blocked[(size_t)y * gw + x] : blocked[(size_t)y * gw + x]);
}
bool SimCtx::nearest_free(int& x, int& y, bool customer) const {
    if (walkable(x, y, customer)) return true;
    for (int r = 1; r <= 6; r++)
        for (int dy = -r; dy <= r; dy++)
            for (int dx = -r; dx <= r; dx++) {
                if (maxv(absi(dx), absi(dy)) != r) continue;
                int nx = x + dx, ny = y + dy;
                if (walkable(nx, ny, customer)) { x = nx; y = ny; return true; }
            }
    return false;
}
bool SimCtx::find_path(float sx, float sy, float tx, float ty, bool customer, vector<float>& out) const {
    out.clear();
    int x0 = clampi((int)sx, 0, gw - 1), y0 = clampi((int)sy, 0, gh - 1);
    int x1 = clampi((int)tx, 0, gw - 1), y1 = clampi((int)ty, 0, gh - 1);
    if (!walkable(x1, y1, customer)) {
        if (!nearest_free(x1, y1, customer)) return false;
    }
    if (!walkable(x0, y0, customer)) {
        if (!nearest_free(x0, y0, customer)) return false;
    }
    if (x0 == x1 && y0 == y1) return true;
    const int N = gw * gh;
    vector<int> prev(N, -2);
    vector<u8> seen(N, 0);
    std::deque<int> q;
    int start = y0 * gw + x0, goal = y1 * gw + x1;
    seen[start] = 1;
    q.push_back(start);
    const int DX[4] = {1, -1, 0, 0}, DY[4] = {0, 0, 1, -1};
    bool found = false;
    while (!q.empty()) {
        int cur = q.front(); q.pop_front();
        if (cur == goal) { found = true; break; }
        int cx = cur % gw, cy = cur / gw;
        for (int k = 0; k < 4; k++) {
            int nx = cx + DX[k], ny = cy + DY[k];
            if (!walkable(nx, ny, customer)) continue;
            int ni = ny * gw + nx;
            if (seen[ni]) continue;
            seen[ni] = 1;
            prev[ni] = cur;
            q.push_back(ni);
        }
    }
    if (!found) return false;
    vector<int> rev;
    for (int cur = goal; cur != start && cur != -2; cur = prev[cur]) rev.push_back(cur);
    for (int i = (int)rev.size() - 1; i >= 0; i--) {
        int t = rev[i];
        out.push_back((float)(t % gw) + 0.5f);
        out.push_back((float)(t / gw) + 0.5f);
    }
    return true;
}

static bool move_agent(float& x, float& y, vector<float>& path, int& path_i, float speed, float dt, int& dir) {
    if (path_i >= (int)path.size()) return true;
    float tx = path[path_i], ty = path[path_i + 1];
    float dx = tx - x, dy = ty - y;
    float d = std::sqrt(dx * dx + dy * dy);
    float step = speed * dt;
    if (d <= step || d < 0.001f) {
        x = tx; y = ty;
        path_i += 2;
        return path_i >= (int)path.size();
    }
    x += dx / d * step;
    y += dy / d * step;
    if (fabsf(dx) > 0.02f) dir = dx > 0 ? 1 : -1;
    return false;
}

// ================= Yardimcilar =================
int stock_total(const VenueRt& v) {
    int s = 0;
    for (int i = 0; i < ST_COUNT; i++) s += (int)v.stock[i];
    return s;
}
int warehouse_cap(const GameState& g) { return (int)up_level_value(UP_DEPO, g.V().up[UP_DEPO]); }
float tray_cap(const GameState& g) { return up_level_value(UP_TEZGAH, g.V().up[UP_TEZGAH]); }
int glass_cap(const GameState& g) { return (int)up_level_value(UP_BARDAK, g.V().up[UP_BARDAK]); }
const char* stock_item_name(int id) { return stock_item(id).name; }
const ProductInfo& prod_info_ref(int id) { return prod(id); }
int xp_need(int level) { return 100 + level * 80 + level * level * 10; }

bool product_available(const GameState& g, int prod_id) {
    const VenueInfo& vi = g.vi();
    if (!(vi.menu_mask & (1 << prod_id))) return false;
    const ProductInfo& p = prod(prod_id);
    if (p.winter) {
        bool winter_ok = season_of_day(g.day) == SE_WINTER || g.active_venue == V_PIERRE;
        if (!winter_ok) return false;
    }
    return true;
}
int order_wait(const Order& o) { return (int)(o.served_at - o.placed_at); }

static bool use_recipe(SimCtx& c, int prod_id, bool consume) {
    GameState& g = *c.g;
    const ProductInfo& p = prod(prod_id);
    for (int k = 0; k < 3; k++) {
        if (p.rec_stock[k] < 0) continue;
        if (g.V().stock[p.rec_stock[k]] < p.rec_qty[k] - 0.0001f) return false;
    }
    if (consume)
        for (int k = 0; k < 3; k++) {
            if (p.rec_stock[k] < 0) continue;
            g.V().stock[p.rec_stock[k]] -= p.rec_qty[k];
            if (g.V().stock[p.rec_stock[k]] < 0.0001f) g.V().stock[p.rec_stock[k]] = 0;
        }
    return true;
}
static bool has_recipe(SimCtx& c, int prod_id) { return use_recipe(c, prod_id, false); }

static bool push_ready(SimCtx& c, int prod_id, float quality) {
    GameState& g = *c.g;
    if ((int)g.ready.size() >= CFG::COUNTER_READY) return false;
    ReadyItem r;
    r.id = g.next_order_id++;
    r.prod = prod_id;
    r.quality = clampf(quality, 0.f, 1.f);
    g.ready.push_back(r);
    return true;
}

static Order* find_order(GameState& g, int id) {
    for (auto& o : g.orders)
        if (o.id == id) return &o;
    return nullptr;
}
static Customer* find_cust(GameState& g, int id) {
    for (auto& cu : g.customers)
        if (cu.id == id) return &cu;
    return nullptr;
}
static int find_ready_index(GameState& g, int rid) {
    for (int i = 0; i < (int)g.ready.size(); i++)
        if (g.ready[i].id == rid) return i;
    return -1;
}

// ================= Urun secimi =================
static int pick_product(SimCtx& c, int cus_type, RNG& rng) {
    GameState& g = *c.g;
    const CusTypeInfo& t = cus_info(cus_type);
    vector<int> cands;
    vector<float> wts;
    int hour = (int)(g.clock_min / 60);
    bool food_time = (hour >= 11 && hour <= 14) || (hour >= 17 && hour <= 19);
    for (int p = 0; p < P_COUNT; p++) {
        if (!product_available(g, p)) continue;
        const ProductInfo& pi = prod(p);
        float w = 0;
        switch (pi.cat) {
            case CAT_SICAK:
                w = t.tea_w * 0.5f;
                if (p == P_CAY_ACIK || p == P_CAY_NORMAL || p == P_CAY_DEMLI) w = t.tea_w;
                if (p == P_CAY_DEMLI) w *= (cus_type == CT_YASLI || cus_type == CT_ESNAF ? 1.8f : 1.f);
                if (p == P_CAY_ACIK) w *= (cus_type == CT_KADIN || cus_type == CT_OGRENCI ? 1.5f : 0.85f);
                break;
            case CAT_KAHVE: w = t.coffee_w; break;
            case CAT_SOGUK: w = t.cold_w; break;
            case CAT_YIYECEK: w = t.food_w * (food_time ? 2.2f : 0.2f); break;
        }
        if (g.weather == W_RAIN || g.weather == W_SNOW) {
            if (pi.cat == CAT_SICAK) w *= 1.5f;
            if (pi.cat == CAT_SOGUK) w *= 0.4f;
        }
        if (season_of_day(g.day) == SE_SUMMER) {
            if (pi.cat == CAT_SOGUK) w *= 1.7f;
        }
        if (g.event_id == 1 && pi.cat == CAT_SOGUK) w *= 2.f;
        if (g.event_id == 0 && pi.cat == CAT_YIYECEK) w *= 1.8f;
        if (w <= 0) continue;
        if (pi.prep != PREP_TEA && pi.prep != PREP_FRIDGE && !has_recipe(c, p)) w *= 0.1f;
        if (pi.prep == PREP_FRIDGE && g.V().stock[p == P_GAZOZ ? ST_GAZOZ : ST_SODA] < 1) w *= 0.05f;
        if (w > 0.001f) { cands.push_back(p); wts.push_back(w); }
    }
    if (cands.empty()) return P_CAY_NORMAL;
    return cands[rng.weighted(wts)];
}

// ================= Teslimat =================
static void deliver_order(SimCtx& c, Order& o, float quality) {
    GameState& g = *c.g;
    o.status = OS_SERVED;
    o.served_at = g.clock_min;
    o.quality = quality;
    Customer* cu = o.customer >= 0 ? find_cust(g, o.customer) : nullptr;

    float wait = g.clock_min - o.placed_at;
    float sat = clampf(1.f - (wait - 30.f) / 70.f, 0.25f, 1.f);
    sat *= (0.6f + 0.4f * quality);
    if (cu) {
        cu->happy += (sat - 0.6f);
        if (sat > 0.75f && cu->bubble_t <= 0) {
            cu->bubble = dialogue_line(g.rng, DLG_HAPPY, cu->type);
            cu->bubble_t = 4.f;
        } else if (sat < 0.45f && cu->bubble_t <= 0) {
            cu->bubble = dialogue_line(g.rng, DLG_ANGRY, cu->type);
            cu->bubble_t = 4.f;
        }
    }
    g.day_sat_sum += sat;
    g.day_sat_n++;
    g.day_orders++;
    g.V().total_orders++;
    g.V().sat_sum += sat;
    g.V().sat_n++;
    if (o.prod <= P_CAY_DEMLI) g.day_tea++;
    else if (prod(o.prod).cat == CAT_KAHVE) g.day_coffee++;
    else if (prod(o.prod).cat == CAT_YIYECEK) g.day_tost++;

    if (o.pay_type == PAY_CASH) {
        int tip = 0;
        if (cu && wait < 40.f) {
            const CusTypeInfo& t = cus_info(cu->type);
            if (g.rng.chance(t.tip_rate * (sat > 0.8f ? 1.3f : 0.6f)))
                tip = (int)std::round(o.price * 0.15f * t.tip_amount * g.rng.rangef(0.5f, 1.5f));
        }
        g.money += o.price + tip;
        g.day_income += o.price;
        g.day_tips += (float)tip;
        g.total_earn += o.price + tip;
        if (cu) cu->tip = (float)tip;
        c.sfx(SFX_CASH, 0.45f);
    } else {
        bool found = false;
        if (cu)
            for (auto& v : g.veresye)
                if (v.name == cu->name) { v.amount += o.price; found = true; break; }
        if (!found && cu) {
            GameState::VeresyeRec r;
            r.name = cu->name; r.amount = o.price; r.day = g.day; r.venue = g.active_venue;
            g.veresye.push_back(r);
        }
        c.sfx(SFX_PAGE, 0.6f);
    }
    c.sfx(SFX_CUP, 0.6f);
    for (auto& t : g.tasks) {
        if (t.done || t.claimed) continue;
        if (t.type == TT_ORDERS) t.progress++;
        if (t.type == TT_SERVE_FAST && wait < 35.f) t.progress++;
        if (t.type == TT_EARN) t.progress += o.price;
        if (t.type == TT_TEA && o.prod <= P_CAY_DEMLI) t.progress++;
        if (t.type == TT_COFFEE && prod(o.prod).cat == CAT_KAHVE) t.progress++;
        if (t.type == TT_TOST && prod(o.prod).cat == CAT_YIYECEK) t.progress++;
        if (t.type == TT_TIP) t.progress += o.price;
        if (t.type == TT_WASH) { /* yikama sayaci ayri */ }
        if (t.progress >= t.target) { t.progress = t.target; t.done = true; }
    }
}

// tepsideki hazir urunleri masaya teslim et
void deliver_tray(SimCtx& c, vector<ReadyItem>& tray, int table, bool by_emp) {
    GameState& g = *c.g;
    for (size_t i = 0; i < tray.size();) {
        ReadyItem& r = tray[i];
        Order* match = nullptr;
        for (auto& o : g.orders) {
            if (o.status == OS_WAITING && o.table == table && o.prod == r.prod) { match = &o; break; }
        }
        if (match) {
            deliver_order(c, *match, r.quality);
            tray.erase(tray.begin() + i);
        } else {
            i++;
        }
    }
    (void)by_emp;
}

// ================= Gun basi / acis =================
void sim_init_day(SimCtx& c) {
    if (c.g->tasks.empty()) generate_tasks(c);  // gun1 gorevleri
    GameState& g = *c.g;
    c.build_grid();
    rebuild_tables(g);
    g.customers.clear();
    g.orders.clear();
    g.ready.clear();
    g.player = PlayerRt();
    const VenueInfo& vi = g.vi();
    g.player.x = clampf(vi.gw * 0.5f, 2.f, vi.gw - 2.f);
    g.player.y = 1.5f;
    g.player.tx = g.player.x;
    g.player.ty = g.player.y;
    g.brew = BrewRt();
    g.brew.dem_on_stove = true;
    g.brew.dem_quality = 1.f;
    g.day_income = g.day_expense = g.day_tips = g.day_wages = 0;
    g.day_orders = g.day_lost = g.day_waste = 0;
    g.day_sat_sum = 0;
    g.day_sat_n = 0;
    g.day_tea = g.day_coffee = g.day_tost = g.day_washed = 0;
    g.served_since_day = 0;
    g.clock_min = (float)vi.opening_min;
    g.in_day = false;
    g.next_spawn_t = g.clock_min + 10;
    g.delivery_t = -1;
    g.delivery_item = -1;
    g.delivery_qty = 0;
    int ei = 0;
    for (auto& e : g.V().employees) {
        e.x = 2.5f + ei * 1.3f;
        e.y = 1.5f;
        e.tx = e.x;
        e.ty = e.y;
        e.tray.clear();
        e.dirty_carry = 0;
        e.state = ES_IDLE;
        e.path.clear();
        e.path_i = 0;
        ei++;
    }
}

bool act_start_day(SimCtx& c) {
    GameState& g = *c.g;
    if (g.in_day) return false;
    g.in_day = true;
    g.next_spawn_t = g.clock_min + 5;
    c.toast("Kepenk açıldı! Müşteriler geliyor.");
    c.sfx(SFX_DOOR, 1.f);
    return true;
}

// ================= Musteri =================
static int free_seats_at(const TableRt& t) {
    int n = 0;
    for (int i = 0; i < 4; i++)
        if (t.seats[i] == -1) n++;
    return n;
}

static int find_table_for_group(GameState& g, int group, RNG& rng) {
    vector<int> best;
    int best_free = 99;
    for (int i = 0; i < (int)g.tables.size(); i++) {
        auto& t = g.tables[i];
        if (!t.active) continue;
        int free = free_seats_at(t);
        if (free < group) continue;
        if (free < best_free) {
            best_free = free;
            best.clear();
            best.push_back(i);
        } else if (free == best_free) {
            best.push_back(i);
        }
    }
    if (best.empty()) return -1;
    return best[rng.next() % best.size()];
}

static void door_pos(const GameState& g, float& dx, float& dy) {
    dx = g.vi().gw * 0.5f;
    dy = 0.5f;
    for (auto& o : g.vi().objects)
        if (o.type == O_DOOR) { dx = o.gx + 0.5f; dy = o.gy + 0.5f; }
}

static void spawn_customer(SimCtx& c) {
    GameState& g = *c.g;
    int inside = 0;
    for (auto& cu : g.customers)
        if (cu.state != CS_GONE && cu.state != CS_TO_LEAVE && cu.state != CS_ENTER) inside++;
    int cap = (int)up_level_value(UP_MUSTERI, g.V().up[UP_MUSTERI]);
    if (inside >= cap) return;

    vector<int> types;
    vector<float> w;
    int hour = (int)(g.clock_min / 60);
    for (int t = 0; t < CT_TYPE_COUNT; t++) {
        float ww = 1.f;
        if (t == CT_ESNAF) ww = (hour < 11 ? 2.2f : (hour > 17 ? 0.7f : 1.f));
        if (t == CT_OGRENCI) ww = (hour >= 12 && hour <= 16 ? 1.8f : 0.7f);
        if (t == CT_AILE) ww = (hour >= 17 ? 1.9f : 0.8f);
        if (t == CT_TURIST) ww = (g.active_venue == V_GALATA || g.active_venue == V_BUYUKADA ? 2.0f : 0.6f);
        if (t == CT_KAHVEHANE) ww = (g.active_venue == V_KADIKOY || g.active_venue == V_USKUDAR ? 2.3f : 0.7f);
        if (t == CT_SOHBET) ww = (hour >= 9 && hour <= 14 ? 1.5f : 1.f);
        if (t == CT_DZENLI) ww = 1.2f;
        if (t == CT_YASLI) ww = (hour < 12 ? 1.8f : 1.f);
        if (t == CT_KADIN) ww = 1.1f;
        types.push_back(t);
        w.push_back(ww);
    }
    int type = types[g.rng.weighted(w)];

    Customer cu;
    cu.id = g.next_customer_id++;
    cu.type = type;
    cu.name = random_customer_name(g.rng);
    const CusTypeInfo& ti = cus_info(type);
    cu.group = g.rng.range(ti.group_min, ti.group_max);
    if (g.event_id == 0) cu.group = minv(cu.group + 1, 4);
    cu.patience = cu.max_patience = 55.f * ti.patience * g.rng.rangef(0.85f, 1.2f);
    if (g.weather == W_RAIN || g.weather == W_SNOW) cu.patience *= CFG::RAIN_PATIENCE;
    cu.patience *= (1.f + up_level_value(UP_DEKOR, g.V().up[UP_DEKOR]));
    cu.speed = g.rng.rangef(0.85f, 1.15f);
    cu.c1 = g.rng.f01();
    cu.c2 = g.rng.f01();
    cu.hair = g.rng.range(0, 4);
    cu.face = g.rng.range(0, 3);
    cu.spawn_t = g.clock_min;
    float dx, dy;
    door_pos(g, dx, dy);
    cu.x = dx;
    cu.y = dy;
    cu.tx = dx;
    cu.ty = dy;

    if (!g.veresye.empty() && g.rng.chance(0.28f)) {
        auto& v = g.veresye[g.rng.next() % g.veresye.size()];
        cu.came_to_pay = true;
        cu.pay_amount = v.amount;
        cu.name = v.name;
        cu.state = CS_ENTER;
    }

    if (!cu.came_to_pay) {
        int ti2 = find_table_for_group(g, cu.group, g.rng);
        if (ti2 >= 0) {
            cu.table = ti2;
            TableRt& t = g.tables[ti2];
            int assigned = 0;
            cu.seat = -1;
            for (int s = 0; s < 4 && assigned < cu.group; s++) {
                if (t.seats[s] == -1) {
                    t.seats[s] = cu.id;
                    if (cu.seat < 0) cu.seat = s;
                    assigned++;
                }
            }
            float sx = t.x + t.seat_off[cu.seat < 0 ? 0 : cu.seat][0];
            float sy = t.y + t.seat_off[cu.seat < 0 ? 0 : cu.seat][1];
            c.find_path(cu.x, cu.y, sx, sy, true, cu.path);
            cu.path_i = 0;
            cu.state = CS_TO_SEAT;
        } else {
            cu.state = CS_TO_QUEUE;
            c.find_path(cu.x, cu.y, dx, dy + 1.6f, true, cu.path);
            cu.path_i = 0;
        }
    } else {
        int cx = g.vi().gw / 2;
        for (auto& o : g.vi().objects)
            if (o.type == O_CASHREG) cx = o.gx;
        c.find_path(cu.x, cu.y, cx + 0.5f, 3.4f, true, cu.path);
        cu.path_i = 0;
        cu.state = CS_TO_QUEUE;
    }
    cu.timer = 0;
    cu.bubble = dialogue_line(g.rng, DLG_GREET, type);
    cu.bubble_t = 4.f;
    g.customers.push_back(cu);
    c.sfx(SFX_DOOR, 0.5f);
}

static void place_orders(SimCtx& c, Customer& cu) {
    GameState& g = *c.g;
    for (int i = 0; i < cu.group; i++) {
        Order o;
        o.id = g.next_order_id++;
        o.prod = pick_product(c, cu.type, g.rng);
        o.table = cu.table;
        o.customer = cu.id;
        o.status = OS_WAITING;
        o.price = prod(o.prod).price;
        o.placed_at = g.clock_min;
        o.pay_type = PAY_CASH;
        if (g.rng.chance(cus_info(cu.type).veresiye_p)) o.pay_type = PAY_VERESIYE;
        if (o.prod == P_CAY_ACIK || o.prod == P_CAY_NORMAL || o.prod == P_CAY_DEMLI)
            o.strength = o.prod - P_CAY_ACIK;
        cu.orders.push_back(o.id);
        g.orders.push_back(o);
    }
    cu.state = CS_WAITING;
    cu.bubble = dialogue_line(g.rng, DLG_ORDER, cu.type);
    cu.bubble_t = 5.f;
    c.sfx(SFX_BELL, 0.4f);
}

static void customer_leave_angry(SimCtx& c, Customer& cu) {
    GameState& g = *c.g;
    cu.angry_leave = true;
    for (int oid : cu.orders) {
        Order* o = find_order(g, oid);
        if (o && o->status == OS_WAITING) {
            o->status = OS_SERVED;
            o->served_at = -1;
        }
    }
    int served = 0;
    for (int oid : cu.orders) {
        Order* o = find_order(g, oid);
        if (o && o->served_at >= 0) served++;
    }
    if (cu.table >= 0 && cu.table < (int)g.tables.size() && served > 0)
        g.tables[cu.table].dirty += served;
    g.reputation = clampf(g.reputation - 1.5f, 0.f, 100.f);
    cu.bubble = dialogue_line(g.rng, DLG_ANGRY, cu.type);
    cu.bubble_t = 5.f;
    cu.state = CS_TO_LEAVE;
    float dx, dy;
    door_pos(g, dx, dy);
    c.find_path(cu.x, cu.y, dx, dy, true, cu.path);
    cu.path_i = 0;
    c.sfx(SFX_ERROR, 0.55f);
}

static void release_table(GameState& g, Customer& cu) {
    if (cu.table < 0 || cu.table >= (int)g.tables.size()) return;
    TableRt& t = g.tables[cu.table];
    for (int i = 0; i < 4; i++)
        if (t.seats[i] == cu.id) t.seats[i] = -1;
    cu.table = -1;
}

static void update_customer(SimCtx& c, Customer& cu, float dmin) {
    GameState& g = *c.g;
    if (cu.bubble_t > 0) cu.bubble_t -= dmin * 0.35f;
    switch (cu.state) {
        case CS_TO_SEAT:
        case CS_TO_QUEUE:
        case CS_TO_LEAVE: {
            bool done = move_agent(cu.x, cu.y, cu.path, cu.path_i, CFG::CUS_SPEED * cu.speed, dmin, cu.dir);
            if (!done) { cu.walk_phase += dmin * 4.5f * cu.speed; return; }
            if (cu.state == CS_TO_SEAT) {
                cu.state = CS_ORDERING;
                cu.timer = g.rng.rangef(1.5f, 4.5f);
            } else if (cu.state == CS_TO_QUEUE) {
                if (cu.came_to_pay) cu.state = CS_PAYING;
                else cu.state = CS_QUEUE;
            } else {
                release_table(g, cu);
                cu.state = CS_GONE;
            }
            return;
        }
        case CS_QUEUE: {
            cu.patience -= dmin;
            if (cu.patience <= 0) { customer_leave_angry(c, cu); return; }
            if (!cu.came_to_pay) {
                int ti = find_table_for_group(g, cu.group, g.rng);
                if (ti >= 0) {
                    cu.table = ti;
                    TableRt& t = g.tables[ti];
                    int assigned = 0;
                    cu.seat = -1;
                    for (int s = 0; s < 4 && assigned < cu.group; s++) {
                        if (t.seats[s] == -1) {
                            t.seats[s] = cu.id;
                            if (cu.seat < 0) cu.seat = s;
                            assigned++;
                        }
                    }
                    float sx = t.x + t.seat_off[cu.seat < 0 ? 0 : cu.seat][0];
                    float sy = t.y + t.seat_off[cu.seat < 0 ? 0 : cu.seat][1];
                    c.find_path(cu.x, cu.y, sx, sy, true, cu.path);
                    cu.path_i = 0;
                    cu.state = CS_TO_SEAT;
                }
            }
            return;
        }
        case CS_PAYING: {
            bool found = false;
            int paid = 0;
            for (size_t i = 0; i < g.veresye.size(); i++) {
                if (g.veresye[i].name == cu.name) {
                    paid = g.veresye[i].amount;
                    g.money += g.veresye[i].amount;
                    g.day_income += g.veresye[i].amount;
                    g.total_earn += g.veresye[i].amount;
                    g.veresye.erase(g.veresye.begin() + i);
                    found = true;
                    break;
                }
            }
            if (found) {
                cu.bubble = dialogue_line(g.rng, DLG_PAY_THANKS, cu.type);
                cu.bubble_t = 5.f;
                c.sfx(SFX_CASH, 1.f);
                c.toast(cu.name + " veresyesini ödedi: " + money_str(paid));
            }
            cu.state = CS_TO_LEAVE;
            float dx, dy;
            door_pos(g, dx, dy);
            c.find_path(cu.x, cu.y, dx, dy, true, cu.path);
            cu.path_i = 0;
            return;
        }
        case CS_ORDERING: {
            cu.timer -= dmin;
            if (cu.timer <= 0) place_orders(c, cu);
            return;
        }
        case CS_WAITING: {
            cu.patience -= dmin;
            int waiting = 0, served = 0;
            for (int oid : cu.orders) {
                Order* o = find_order(g, oid);
                if (!o) continue;
                if (o->status == OS_WAITING) waiting++;
                else if (o->served_at >= 0) served++;
            }
            if (waiting == 0 && served > 0) {
                cu.state = CS_DRINKING;
                cu.drink_t = 0;
                cu.drink_total = g.rng.rangef(5.f, 12.f);
                if (cu.bubble_t <= 0) {
                    cu.bubble = dialogue_line(g.rng, DLG_SERVED, cu.type);
                    cu.bubble_t = 4.f;
                }
                return;
            }
            if (cu.patience <= 0) { customer_leave_angry(c, cu); return; }
            if (cu.bubble_t <= 0 && waiting > 0 && g.rng.chance(dmin * 0.05f)) {
                cu.bubble = dialogue_line(g.rng, DLG_WAITING, cu.type);
                cu.bubble_t = 5.f;
            } else if (cu.bubble_t <= 0 && g.rng.chance(dmin * 0.012f)) {
                cu.bubble = dialogue_line(g.rng, DLG_SMALLTALK, cu.type);
                cu.bubble_t = 5.f;
            }
            return;
        }
        case CS_DRINKING: {
            cu.drink_t += dmin;
            if (cu.drink_t >= cu.drink_total) {
                int served = 0;
                for (int oid : cu.orders) {
                    Order* o = find_order(g, oid);
                    if (o && o->served_at >= 0) served++;
                }
                if (cu.table >= 0 && cu.table < (int)g.tables.size()) g.tables[cu.table].dirty += served;
                release_table(g, cu);
                cu.state = CS_TO_LEAVE;
                float dx, dy;
                door_pos(g, dx, dy);
                c.find_path(cu.x, cu.y, dx, dy, true, cu.path);
                cu.path_i = 0;
            }
            return;
        }
        default:
            return;
    }
}

// ================= Demleme =================
float dem_strength(const BrewRt& b) {
    if (b.dem_water <= 0.01f || b.dem_tea <= 0.1f) return 0.f;
    float conc = clampf(b.dem_tea / (b.dem_water * 26.f), 0.f, 1.f);
    float steep_f = clampf(b.dem_steep / 55.f, 0.f, 1.f);
    return conc * steep_f;
}
float dem_quality(const BrewRt& b) {
    float q = 1.f;
    if (b.dem_steep < CFG::STEEP_IDEAL_LO) q = 0.7f + 0.3f * (b.dem_steep / CFG::STEEP_IDEAL_LO);
    if (b.dem_steep > CFG::STEEP_IDEAL_HI) {
        float over = (b.dem_steep - CFG::STEEP_IDEAL_HI) / (CFG::STEEP_BURN_MIN - CFG::STEEP_IDEAL_HI);
        q = clampf(1.f - over * 0.8f, 0.25f, 1.f);
    }
    return q;
}

static void update_brew(SimCtx& c, float dmin) {
    GameState& g = *c.g;
    BrewRt& b = g.brew;
    float oc = up_level_value(UP_OC, g.V().up[UP_OC]);
    if (b.kettle_water > 0.01f && b.kettle_heat < 1.f) {
        float before = b.kettle_heat;
        b.kettle_heat += dmin / (CFG::KETTLE_HEAT_MIN / oc);
        if (b.kettle_heat >= 1.f) b.kettle_heat = 1.f;
        if (before < 1.f && b.kettle_heat >= 1.f) c.sfx(SFX_BOIL, 0.7f);
    }
    if (b.dem_on_stove && b.dem_water > 0.01f && b.dem_tea > 0.1f)
        b.dem_steep += dmin * (0.75f + 0.25f * oc);

    auto run_station = [&](auto& st, float speed_mult) {
        if (!st.active) return;
        st.t += dmin * speed_mult;
        if (st.t >= st.total) {
            if (push_ready(c, st.prod, 1.f)) {
                st.active = false;
                c.sfx(SFX_POP, 0.45f);
            } else {
                st.t = st.total;
            }
        }
    };
    run_station(b.cezve[0], oc);
    run_station(b.cezve[1], oc);
    run_station(b.cezve[2], oc);
    run_station(b.pot, oc);
    run_station(b.toster, up_level_value(UP_TOST, g.V().up[UP_TOST]));
    run_station(b.mix, up_level_value(UP_BUZDOLABI, g.V().up[UP_BUZDOLABI]) * 1.3f);
    run_station(b.fridge, up_level_value(UP_BUZDOLABI, g.V().up[UP_BUZDOLABI]) * 1.3f);
}

// ================= Yikama =================
static void update_wash(SimCtx& c, float dmin) {
    GameState& g = *c.g;
    VenueRt& v = g.V();
    if (v.sink_dirty <= 0) { v.wash_progress = 0; return; }
    float rate = CFG::WASH_RATE * up_level_value(UP_BULASIK, v.up[UP_BULASIK]);
    for (auto& e : v.employees)
        if (e.task == ET_WASH) rate += 4.f * e.level;
    v.wash_progress += dmin * rate;
    bool washed = false;
    while (v.wash_progress >= 1.f && v.sink_dirty > 0) {
        v.wash_progress -= 1.f;
        v.sink_dirty--;
        v.clean_glasses++;
        g.day_washed++;
        washed = true;
    }
    if (washed && g.rng.chance(0.3f)) c.sfx(SFX_WASH, 0.35f);
    // gorev
    for (auto& t : g.tasks) {
        if (t.type != TT_WASH || t.done || t.claimed) continue;
        t.progress = g.day_washed;
        if (t.progress >= t.target) { t.progress = t.target; t.done = true; }
    }
}

// ================= Teslimat (toptanci) =================
static void update_delivery(SimCtx& c, float dmin) {
    GameState& g = *c.g;
    if (g.delivery_t < 0) return;
    g.delivery_t -= dmin;
    if (g.delivery_t <= 0) {
        if (g.delivery_item >= 0) {
            g.V().stock[g.delivery_item] += g.delivery_qty;
            c.toast(string(stock_item(g.delivery_item).name) + " teslim edildi.");
            c.sfx(SFX_DOOR, 0.9f);
        }
        g.delivery_t = -1;
        g.delivery_item = -1;
        g.delivery_qty = 0;
    }
}

// ================= Eylemler =================
void execute_action(SimCtx& c, int act, int target) {
    GameState& g = *c.g;
    PlayerRt& p = g.player;
    switch (act) {
        case ACT_STOVE:
        case ACT_FRIDGE:
        case ACT_TOASTER:
        case ACT_COUNTER:
        case ACT_SHELF:
        case ACT_ORALET:
        case ACT_CASH:
            p.ui_open = act;
            break;
        case ACT_SINK:
            if (p.dirty_hands > 0) act_deposit_sink(c);
            else p.ui_open = ACT_SINK;
            break;
        case ACT_TABLE_SERVE:
            act_serve_table(c, target);
            break;
        case ACT_TABLE_COLLECT:
            act_collect_table(c, target);
            break;
        default:
            break;
    }
}

void player_go(SimCtx& c, int act, int target, float tx, float ty, bool staff) {
    GameState& g = *c.g;
    PlayerRt& p = g.player;
    float d = len2f(tx - p.x, ty - p.y);
    if (d < 1.4f) {
        p.pending_act = ACT_NONE;
        p.pending_target = -1;
        execute_action(c, act, target);
        return;
    }
    int gx = (int)tx, gy = (int)ty;
    c.nearest_free(gx, gy, !staff);
    vector<float> path;
    if (c.find_path(p.x, p.y, gx + 0.5f, gy + 0.5f, !staff, path)) {
        p.path = path;
        p.path_i = 0;
        p.pending_act = act;
        p.pending_target = target;
        p.moving = true;
    } else {
        c.toast("Oraya gidilemiyor.");
    }
}

static void update_player(SimCtx& c, float dmin) {
    GameState& g = *c.g;
    PlayerRt& p = g.player;
    if (p.path_i < (int)p.path.size()) {
        bool done = move_agent(p.x, p.y, p.path, p.path_i, CFG::PLAYER_SPEED * p.speed_mult, dmin, p.dir);
        if (!done) p.walk_phase += dmin * 5.f * p.speed_mult;
        p.moving = !done;
        if (done && p.pending_act != ACT_NONE) {
            int act = p.pending_act, tgt = p.pending_target;
            p.pending_act = ACT_NONE;
            p.pending_target = -1;
            execute_action(c, act, tgt);
        }
    } else {
        p.moving = false;
    }
}

bool act_pour_tea(SimCtx& c, int strength) {
    GameState& g = *c.g;
    BrewRt& b = g.brew;
    strength = clampi(strength, 0, 2);
    const float need[3] = {0.34f, 0.58f, 0.82f};
    const float hot_need[3] = {0.12f, 0.08f, 0.02f};
    const float tea_frac[3] = {0.30f, 0.55f, 0.80f};
    const float wat_frac[3] = {0.28f, 0.18f, 0.06f};

    if (g.V().clean_glasses <= 0) {
        c.toast("Temiz bardak yok! Önce bardak yıkayın.");
        c.sfx(SFX_ERROR, 0.6f);
        return false;
    }
    if ((int)g.ready.size() >= CFG::COUNTER_READY) {
        c.toast("Tezgâh dolu - önce sipariş servis edin.");
        return false;
    }
    float str = dem_strength(b);
    if (str < need[strength] - 0.02f) {
        c.toast("Demlik henüz bu kıvamda değil - daha fazla demlenmeli.");
        c.sfx(SFX_ERROR, 0.5f);
        return false;
    }
    if (b.kettle_heat < 0.99f || b.kettle_water < hot_need[strength]) {
        c.toast("Kaynar su yok - kaynarlığı doldurup ısıtın.");
        c.sfx(SFX_ERROR, 0.5f);
        return false;
    }
    float q = dem_quality(b);
    if (!push_ready(c, P_CAY_ACIK + strength, q)) return false;
    // tuketim
    b.kettle_water -= hot_need[strength];
    if (b.kettle_water < 0.001f) { b.kettle_water = 0; b.kettle_heat = 0; }
    float tea_out = b.dem_tea * tea_frac[strength] * 0.35f;
    float wat_out = b.dem_water * wat_frac[strength];
    b.dem_tea -= tea_out;
    b.dem_water -= wat_out;
    if (b.dem_tea < 0.5f) b.dem_tea = 0;
    if (b.dem_water < 0.02f) { b.dem_water = 0; b.dem_tea = 0; }
    g.V().clean_glasses--;
    c.sfx(SFX_POUR, 0.9f);
    return true;
}

bool act_start_prep(SimCtx& c, int prep_kind, int prod_id) {
    GameState& g = *c.g;
    BrewRt& b = g.brew;
    if (!product_available(g, prod_id)) return false;
    if (!use_recipe(c, prod_id, true)) {
        c.toast("Malzeme yetersiz: " + string(prod(prod_id).name));
        c.sfx(SFX_ERROR, 0.6f);
        return false;
    }
    switch (prep_kind) {
        case PREP_COFFEE: {
            int slots = (int)up_level_value(UP_CEZVE, g.V().up[UP_CEZVE]);
            for (int i = 0; i < slots; i++)
                if (!b.cezve[i].active) {
                    b.cezve[i].active = true;
                    b.cezve[i].prod = prod_id;
                    b.cezve[i].t = 0;
                    b.cezve[i].total = 11.f;
                    b.cezve[i].boiled = false;
                    b.cezve[i].over = 0;
                    c.sfx(SFX_CUP, 0.4f);
                    return true;
                }
            c.toast("Tüm cezveler dolu.");
            return false;
        }
        case PREP_POT:
            if (b.pot.active) { c.toast("Tencerede içecek var."); return false; }
            b.pot.active = true;
            b.pot.prod = prod_id;
            b.pot.t = 0;
            b.pot.total = 12.f;
            return true;
        case PREP_TOASTER:
            if (b.toster.active) { c.toast("Tost makinesi meşgul."); return false; }
            b.toster.active = true;
            b.toster.prod = prod_id;
            b.toster.t = 0;
            b.toster.total = 14.f;
            c.sfx(SFX_SIZZLE, 0.5f);
            return true;
        case PREP_MIX:
            if (b.mix.active) { c.toast("Oralet karıştırılıyor."); return false; }
            b.mix.active = true;
            b.mix.prod = prod_id;
            b.mix.t = 0;
            b.mix.total = 6.f;
            return true;
        case PREP_FRIDGE:
            if (b.fridge.active) { c.toast("Dolap meşgul."); return false; }
            b.fridge.active = true;
            b.fridge.prod = prod_id;
            b.fridge.t = 0;
            b.fridge.total = 4.f;
            c.sfx(SFX_POP, 0.5f);
            return true;
        default:
            return false;
    }
}

bool act_take_ready(SimCtx& c, int ready_index) {
    GameState& g = *c.g;
    if (ready_index < 0 || ready_index >= (int)g.ready.size()) return false;
    if ((int)g.player.tray.size() >= (int)tray_cap(g)) {
        c.toast("Tepsi dolu.");
        c.sfx(SFX_ERROR, 0.5f);
        return false;
    }
    g.player.tray.push_back(g.ready[ready_index]);
    g.ready.erase(g.ready.begin() + ready_index);
    c.sfx(SFX_CLINK, 0.5f);
    return true;
}

bool act_discard_ready(SimCtx& c, int ready_index) {
    GameState& g = *c.g;
    if (ready_index < 0 || ready_index >= (int)g.ready.size()) return false;
    g.ready.erase(g.ready.begin() + ready_index);
    g.day_waste++;
    c.toast("İçecek çöpe gitti (israf).");
    return true;
}

bool act_serve_table(SimCtx& c, int table) {
    GameState& g = *c.g;
    if (table < 0 || table >= (int)g.tables.size()) return false;
    if (g.player.tray.empty()) {
        c.toast("Tepsi boş - önce tezgâhtan içecek alın.");
        return false;
    }
    size_t before = g.player.tray.size();
    deliver_tray(c, g.player.tray, table, false);
    if (g.player.tray.size() == before) {
        c.toast("Bu masada tepsideki içeceklerin siparişi yok.");
        return false;
    }
    return true;
}

bool act_collect_table(SimCtx& c, int table) {
    GameState& g = *c.g;
    if (table < 0 || table >= (int)g.tables.size()) return false;
    TableRt& t = g.tables[table];
    if (t.dirty <= 0) return false;
    if (!g.player.tray.empty()) {
        c.toast("Önce tepsiyi boşaltın.");
        c.sfx(SFX_ERROR, 0.5f);
        return false;
    }
    int take = minv(t.dirty, CFG::HAND_DIRTY - g.player.dirty_hands);
    if (take <= 0) return false;
    t.dirty -= take;
    g.player.dirty_hands += take;
    g.player.mode = 2;
    c.sfx(SFX_CLINK, 0.8f);
    return true;
}

bool act_deposit_sink(SimCtx& c) {
    GameState& g = *c.g;
    if (g.player.dirty_hands <= 0) return false;
    g.V().sink_dirty += g.player.dirty_hands;
    g.player.dirty_hands = 0;
    g.player.mode = 0;
    c.sfx(SFX_WASH, 0.7f);
    return true;
}

bool act_fill_kettle(SimCtx& c) {
    GameState& g = *c.g;
    const float cap = 1.6f;
    if (g.brew.kettle_water >= cap - 0.01f) { c.toast("Kaynarlık zaten dolu."); return false; }
    if (g.V().stock[ST_SU] < 0.5f) {
        c.toast("Su bidonu bitti - toptancıdan su alın.");
        c.sfx(SFX_ERROR, 0.6f);
        return false;
    }
    g.V().stock[ST_SU] -= 0.5f;
    g.brew.kettle_water = cap;
    g.brew.kettle_heat = 0.f;
    c.sfx(SFX_POUR, 0.8f);
    c.toast("Kaynarlık dolduruldu - su ısınıyor.");
    return true;
}

bool act_add_tea(SimCtx& c) {
    GameState& g = *c.g;
    float kazan = up_level_value(UP_KAZAN, g.V().up[UP_KAZAN]);
    float need_su = kazan * 0.75f;
    float need_cay = kazan * 0.026f; // kg
    if (g.V().stock[ST_CAY] < need_cay - 0.001f) {
        c.toast("Çay bitti - toptancıdan çay alın.");
        c.sfx(SFX_ERROR, 0.6f);
        return false;
    }
    if (g.V().stock[ST_SU] < need_su - 0.01f) {
        c.toast("Su yetersiz (bidon).");
        c.sfx(SFX_ERROR, 0.6f);
        return false;
    }
    g.V().stock[ST_CAY] -= need_cay;
    g.V().stock[ST_SU] -= need_su;
    g.brew.dem_water = need_su;
    g.brew.dem_tea = need_cay * 1000.f;
    g.brew.dem_steep = 0;
    g.brew.dem_quality = 1.f;
    g.brew.dem_dirty = false;
    g.brew.dem_on_stove = true;
    c.sfx(SFX_CUP, 0.6f);
    c.toast("Demliğe çay ve su eklendi - demleniyor.");
    return true;
}

bool act_add_dem_water(SimCtx& c) {
    GameState& g = *c.g;
    if (g.brew.kettle_heat < 0.99f || g.brew.kettle_water < 0.15f) {
        c.toast("Kaynar su hazır değil.");
        return false;
    }
    g.brew.kettle_water -= 0.15f;
    g.brew.dem_water += 0.15f;
    if (g.brew.kettle_water < 0.01f) { g.brew.kettle_water = 0; g.brew.kettle_heat = 0; }
    c.sfx(SFX_POUR, 0.7f);
    return true;
}

bool act_clean_demlik(SimCtx& c) {
    GameState& g = *c.g;
    g.brew.dem_water = 0;
    g.brew.dem_tea = 0;
    g.brew.dem_steep = 0;
    g.brew.dem_dirty = false;
    g.brew.dem_quality = 1.f;
    c.sfx(SFX_WASH, 0.6f);
    c.toast("Demlik boşaltıldı.");
    return true;
}

bool act_toggle_stove(SimCtx& c) {
    GameState& g = *c.g;
    g.brew.dem_on_stove = !g.brew.dem_on_stove;
    c.toast(g.brew.dem_on_stove ? "Demlik ocakta." : "Demlik ocaktan alındı.");
    return true;
}

// ================= Yonetim =================
bool buy_stock(SimCtx& c, int item, bool big_pack) {
    GameState& g = *c.g;
    if (item < 0 || item >= ST_COUNT) return false;
    const StockInfo& s = stock_item(item);
    float qty = big_pack ? (float)s.big_qty : s.pack_qty;
    int price = big_pack ? s.big_price : s.pack_price;
    if (g.money < price) {
        c.toast("Yeterli para yok.");
        c.sfx(SFX_ERROR, 0.6f);
        return false;
    }
    if (stock_total(g.V()) + (int)ceilf(qty) > warehouse_cap(g)) {
        c.toast("Depo dolu! Depo yükseltmesi alın.");
        c.sfx(SFX_ERROR, 0.6f);
        return false;
    }
    g.money -= price;
    g.day_expense += price;
    g.V().stock[item] += qty;
    c.sfx(SFX_CASH, 0.9f);
    c.toast(string(s.name) + " satın alındı (-" + money_str(price) + ")");
    return true;
}

bool buy_upgrade(SimCtx& c, int up) {
    GameState& g = *c.g;
    if (up < 0 || up >= UP_COUNT) return false;
    int lvl = g.V().up[up];
    if (lvl >= 3) return false;
    int cost = up_info(up).cost[lvl];
    if (g.money < cost) {
        c.toast("Yeterli para yok.");
        c.sfx(SFX_ERROR, 0.6f);
        return false;
    }
    int old_bars = glass_cap(g);
    int old_masa = (int)up_level_value(UP_MASA, g.V().up[UP_MASA]);
    // masa korumasi
    vector<int> seat_snap, dirty_snap;
    for (auto& t : g.tables) {
        for (int i = 0; i < 4; i++) seat_snap.push_back(t.seats[i]);
        dirty_snap.push_back(t.dirty);
    }
    g.money -= cost;
    g.day_expense += cost;
    g.V().up[up] = lvl + 1;
    if (up == UP_BARDAK) {
        int nb = glass_cap(g);
        g.V().clean_glasses += (nb - old_bars);
    }
    if (up == UP_MASA) {
        rebuild_tables(g);
        for (size_t i = 0, k = 0; i < g.tables.size() && k < seat_snap.size(); i++) {
            for (int s = 0; s < 4; s++, k++) g.tables[i].seats[s] = seat_snap[k];
            if (i < dirty_snap.size()) g.tables[i].dirty = dirty_snap[i];
        }
    }
    c.sfx(SFX_FANFARE, 0.9f);
    c.toast(string(up_info(up).name) + " yükseltildi!");
    (void)old_masa;
    return true;
}

bool hire_employee(SimCtx& c) {
    GameState& g = *c.g;
    int slots = (int)up_level_value(UP_CALISAN, g.V().up[UP_CALISAN]);
    if ((int)g.V().employees.size() >= slots) {
        c.toast("Önce 'Çalışan Kadrosu' yükseltmesi alın.");
        c.sfx(SFX_ERROR, 0.6f);
        return false;
    }
    Employee e;
    e.name = random_employee_name(g.rng);
    // ayni isim tekrari olmasin
    for (int tries = 0; tries < 10; tries++) {
        bool dup = false;
        for (auto& x : g.V().employees)
            if (x.name == e.name) dup = true;
        if (!dup) break;
        e.name = random_employee_name(g.rng);
    }
    e.task = ET_SERVE;
    e.level = 1;
    e.wage = g.rng.range(550, 800);
    e.x = 3.5f;
    e.y = 1.5f;
    e.tx = e.x;
    e.ty = e.y;
    e.speed_mult = 1.f;
    e.carry_max = 3;
    g.V().employees.push_back(e);
    c.sfx(SFX_FANFARE, 0.8f);
    c.toast(e.name + " işe alındı! Günlük maaş: " + money_str(e.wage));
    return true;
}

bool fire_employee(SimCtx& c, int idx) {
    GameState& g = *c.g;
    if (idx < 0 || idx >= (int)g.V().employees.size()) return false;
    string name = g.V().employees[idx].name;
    g.V().employees.erase(g.V().employees.begin() + idx);
    c.toast(name + " ile yollar ayrıldı.");
    return true;
}

bool set_employee_task(SimCtx& c, int idx, int task) {
    GameState& g = *c.g;
    if (idx < 0 || idx >= (int)g.V().employees.size()) return false;
    g.V().employees[idx].task = clampi(task, 0, 2);
    g.V().employees[idx].state = ES_IDLE;
    g.V().employees[idx].path.clear();
    g.V().employees[idx].path_i = 0;
    return true;
}

bool unlock_venue(SimCtx& c, int venue) {
    GameState& g = *c.g;
    if (venue < 0 || venue >= V_COUNT || g.venues[venue].unlocked) return false;
    const VenueInfo& vi = venue_info(venue);
    if (g.level < vi.unlock_level) {
        c.toast("Seviye yetersiz (gereken: " + int_str(vi.unlock_level) + ")");
        return false;
    }
    if (g.money < vi.unlock_cost) {
        c.toast("Yeterli para yok.");
        c.sfx(SFX_ERROR, 0.6f);
        return false;
    }
    g.money -= vi.unlock_cost;
    g.venues[venue].unlocked = true;
    c.sfx(SFX_FANFARE, 1.f);
    c.toast(string(vi.name) + " açıldı!");
    c.new_unlock = venue;
    return true;
}

bool switch_venue(SimCtx& c, int venue) {
    GameState& g = *c.g;
    if (g.in_day) {
        c.toast("Gün içinde mekân değiştirilemez.");
        return false;
    }
    if (venue < 0 || venue >= V_COUNT || !g.venues[venue].unlocked) return false;
    g.active_venue = venue;
    c.build_grid();
    rebuild_tables(g);
    sim_init_day(c);
    c.sfx(SFX_CLICK2, 0.8f);
    return true;
}

void collect_task_rewards(SimCtx& c, bool auto_claim) {
    GameState& g = *c.g;
    for (auto& t : g.tasks) {
        if (t.done && !t.claimed && auto_claim) {
            t.claimed = true;
            g.money += t.reward;
            g.day_income += t.reward;
            c.toast("Görev tamamlandı: +" + money_str(t.reward));
            c.sfx(SFX_CASH, 0.9f);
        }
    }
}

// ================= Calisanlar =================
static void update_employee(SimCtx& c, Employee& e, float dmin) {
    GameState& g = *c.g;
    float spd = CFG::EMP_SPEED * e.speed_mult;
    while (e.xp >= e.level * 10 && e.level < 6) {
        e.xp -= e.level * 10;
        e.level++;
        e.speed_mult += 0.12f;
        e.wage += 150;
        if (e.level % 2 == 1) e.carry_max++;
        c.toast(e.name + " terfi etti! Seviye " + int_str(e.level));
        c.sfx(SFX_LEVELUP, 0.8f);
    }
    if (e.state == ES_WALK) {
        bool done = move_agent(e.x, e.y, e.path, e.path_i, spd, dmin, e.dir);
        if (!done) { e.walk_phase += dmin * 4.5f * e.speed_mult; return; }
        e.state = ES_IDLE;
    }
    int sx = -1, sy = -1;
    for (auto& o : g.vi().objects)
        if (o.type == O_SINK) { sx = o.gx; sy = o.gy; }

    if (e.task == ET_WASH) {
        if (sx >= 0 && len2f(e.x - (sx + 0.5f), e.y - (sy + 1.5f)) > 1.3f) {
            vector<float> path;
            if (c.find_path(e.x, e.y, sx + 0.5f, sy + 1.5f, false, path)) {
                e.path = path;
                e.path_i = 0;
                e.state = ES_WALK;
            }
        } else {
            e.state = ES_WORK;
        }
        return;
    }

    if (e.task == ET_COLLECT) {
        if (e.dirty_carry > 0) {
            if (sx >= 0 && len2f(e.x - (sx + 0.5f), e.y - (sy + 1.5f)) < 1.3f) {
                g.V().sink_dirty += e.dirty_carry;
                e.dirty_carry = 0;
                c.sfx(SFX_CLINK, 0.4f);
            } else if (e.state != ES_WALK && sx >= 0) {
                vector<float> path;
                if (c.find_path(e.x, e.y, sx + 0.5f, sy + 1.5f, false, path)) {
                    e.path = path;
                    e.path_i = 0;
                    e.state = ES_WALK;
                }
            }
            return;
        }
        int best = -1;
        for (int i = 0; i < (int)g.tables.size(); i++)
            if (g.tables[i].active && g.tables[i].dirty > 0) { best = i; break; }
        if (best >= 0) {
            TableRt& t = g.tables[best];
            if (len2f(e.x - (t.x + 0.5f), e.y - (t.y + 0.5f)) < 1.4f) {
                int take = minv(t.dirty, CFG::HAND_DIRTY);
                t.dirty -= take;
                e.dirty_carry += take;
                e.xp += take;
                e.state = ES_IDLE;
                c.sfx(SFX_CLINK, 0.4f);
            } else if (e.state != ES_WALK) {
                vector<float> path;
                if (c.find_path(e.x, e.y, t.x + 0.5f, t.y + 1.4f, false, path)) {
                    e.path = path;
                    e.path_i = 0;
                    e.state = ES_WALK;
                }
            }
        } else if (e.state != ES_WALK) {
            float hx = 3.5f, hy = 3.8f;
            if (len2f(e.x - hx, e.y - hy) > 1.2f) {
                vector<float> path;
                if (c.find_path(e.x, e.y, hx, hy, false, path)) {
                    e.path = path;
                    e.path_i = 0;
                    e.state = ES_WALK;
                }
            }
        }
        return;
    }

    // ET_SERVE
    if (e.tray.empty()) {
        for (size_t i = 0; i < g.ready.size(); i++) {
            if ((int)e.tray.size() >= e.carry_max) break;
            int prod_id = g.ready[i].prod;
            bool match = false;
            for (auto& o : g.orders)
                if (o.status == OS_WAITING && o.prod == prod_id) { match = true; break; }
            if (!match) continue;
            e.tray.push_back(g.ready[i]);
            g.ready.erase(g.ready.begin() + i);
            i--;
            c.sfx(SFX_CLINK, 0.35f);
        }
        if (e.tray.empty()) {
            float hx = 4.5f, hy = 3.8f;
            if (e.state != ES_WALK && len2f(e.x - hx, e.y - hy) > 1.2f) {
                vector<float> path;
                if (c.find_path(e.x, e.y, hx, hy, false, path)) {
                    e.path = path;
                    e.path_i = 0;
                    e.state = ES_WALK;
                }
            }
            return;
        }
    }
    // hedef masa: tepsideki ilk urun icin bekleyen siparis
    int target_table = -1;
    for (auto& r : e.tray) {
        for (auto& o : g.orders)
            if (o.status == OS_WAITING && o.prod == r.prod) { target_table = o.table; break; }
        if (target_table >= 0) break;
    }
    if (target_table < 0) {
        // hicbiri eslesmiyorsa (iptal) - temizle
        e.tray.clear();
        return;
    }
    TableRt& t = g.tables[target_table];
    if (len2f(e.x - (t.x + 0.5f), e.y - (t.y + 0.5f)) < 1.4f) {
        size_t before = e.tray.size();
        deliver_tray(c, e.tray, target_table, true);
        for (auto& o : g.orders) {
            (void)o;
        }
        // xp: her teslim
        if (e.tray.size() < before) e.xp += (int)(before - e.tray.size());
        e.state = ES_IDLE;
    } else if (e.state != ES_WALK) {
        vector<float> path;
        if (c.find_path(e.x, e.y, t.x + 0.5f, t.y + 1.4f, false, path)) {
            e.path = path;
            e.path_i = 0;
            e.state = ES_WALK;
        }
    }
}

// ================= Ana guncelleme =================
void sim_update(SimCtx& c, float real_dt) {
    GameState& g = *c.g;
    if (g.paused) return;
    float spd = SPEEDS[clampi(g.speed_idx, 0, 3)];
    if (spd <= 0) return;
    float dmin = real_dt * CFG::TIME_SCALE * spd;
    if (g.in_day) g.clock_min += dmin;

    update_player(c, dmin);

    for (auto& cu : g.customers) update_customer(c, cu, dmin);
    for (size_t i = 0; i < g.customers.size();) {
        if (g.customers[i].state == CS_GONE) {
            if (g.customers[i].angry_leave) g.day_lost++;
            g.customers.erase(g.customers.begin() + i);
        } else i++;
    }

    update_brew(c, dmin);
    update_wash(c, dmin);
    update_delivery(c, dmin);
    for (auto& e : g.V().employees) update_employee(c, e, dmin);

    if (g.in_day && g.clock_min < g.vi().closing_min && g.clock_min >= g.next_spawn_t) {
        int hour = clampi((int)(g.clock_min / 60), 8, 21);
        static const float RATES[14] = {1.f, 1.5f, 2.f, 3.f, 4.f, 3.5f, 2.5f, 2.f, 2.f, 3.f, 3.5f, 3.f, 2.f, 1.f};
        float rate = RATES[clampi(hour - 8, 0, 13)];
        float mult = g.vi().spawn_mult;
        mult *= (0.7f + (g.reputation / 100.f) * 0.6f);
        if (g.weather == W_RAIN) mult *= 0.9f;
        if (g.weather == W_SNOW) mult *= 0.95f;
        if (g.event_id == 0) mult *= 1.6f;
        if (g.event_id == 2) mult *= 1.4f;
        if (g.event_id == 3 && hour >= 19) mult *= 1.7f;
        float interval = (60.f / maxv(rate, 0.5f)) / maxv(mult, 0.1f);
        interval *= g.rng.rangef(0.8f, 1.25f);
        spawn_customer(c);
        g.next_spawn_t = g.clock_min + maxv(interval, 2.f);
    }

    if (g.in_day && g.clock_min >= g.vi().closing_min) {
        if (g.customers.empty() || g.clock_min >= g.vi().closing_min + 45)
            c.day_end_request = true;
    }

    c.ambience_t -= real_dt;
    if (c.ambience_t <= 0) {
        c.ambience_t = 0.5f;
        int amb = g.vi().ambience;
        if (g.weather == W_RAIN) amb = AMB_RAIN;
        if (g.weather == W_SNOW) amb = AMB_WINTER;
        if (g.active_venue == V_KADIKOY) amb = AMB_KAHVEHANE;
        if (g.active_venue == V_GALATA && g.clock_min > 1200) amb = AMB_NIGHT;
        c.ambience_req = amb;
        c.ambience_venue = g.active_venue;
    }
}

bool sim_all_customers_gone(const GameState& g) { return g.customers.empty(); }

// ================= Gun sonu =================
int day_score(const GameState& g) {
    float sat = g.day_sat_sum / maxv((float)g.day_sat_n, 1.f);
    int score = g.day_orders * 12 + (int)(sat * 100.f) + (int)g.day_tips * 2;
    score -= g.day_lost * 40;
    score -= g.day_waste * 5;
    if (g.day_orders == 0) score -= 50;
    return maxv(score, 0);
}

void apply_xp(SimCtx& c, int xp) {
    GameState& g = *c.g;
    g.xp += xp;
    while (g.xp >= xp_need(g.level)) {
        g.xp -= xp_need(g.level);
        g.level++;
        c.level_up = true;
        c.new_level = g.level;
    }
}

void generate_tasks(SimCtx& c) {
    GameState& g = *c.g;
    g.tasks.clear();
    RNG& rng = g.rng;
    float m = g.vi().spawn_mult;
    struct TDef { int type; const char* desc; int base; int reward; };
    TDef defs[] = {
        {TT_ORDERS, "sipariş tamamla", 0, 350},
        {TT_SERVE_FAST, "hızlı teslim yap", 0, 400},
        {TT_EARN, "kazanç elde et", 0, 450},
        {TT_TEA, "çay servis et", 0, 300},
        {TT_COFFEE, "kahve servis et", 0, 350},
        {TT_TOST, "tost sat", 0, 300},
        {TT_WASH, "bardak yıka", 0, 250},
    };
    vector<int> idx = {0, 1, 2, 3, 4, 5, 6};
    for (int i = (int)idx.size() - 1; i > 0; i--) {
        int j = (int)(rng.next() % (u64)(i + 1));
        std::swap(idx[i], idx[j]);
    }
    for (int k = 0; k < 3; k++) {
        TDef& d = defs[idx[k]];
        DailyTask t;
        t.type = d.type;
        int base;
        switch (d.type) {
            case TT_ORDERS: base = (int)(26 * m); break;
            case TT_SERVE_FAST: base = (int)(14 * m); break;
            case TT_EARN: base = (int)(1400 * m); break;
            case TT_TEA: base = (int)(18 * m); break;
            case TT_COFFEE: base = (int)(6 * m); break;
            case TT_TOST: base = (int)(5 * m); break;
            case TT_WASH: base = 14; break;
            default: base = 10;
        }
        t.target = maxv(base, 1);
        t.reward = d.reward + rng.range(0, 150);
        char buf[128];
        if (d.type == TT_EARN)
            snprintf(buf, sizeof buf, "Bugün %s ₺ kazan", int_str(t.target).c_str());
        else
            snprintf(buf, sizeof buf, "Bugün %d %s", t.target, d.desc);
        t.desc = buf;
        g.tasks.push_back(t);
    }
}

void update_league(SimCtx& c) {
    GameState& g = *c.g;
    // haftalik puan: son 7 gunun skoru
    int week = 0;
    for (int i = (int)g.history.size() - 1; i >= 0 && i >= (int)g.history.size() - 7; i--)
        week += g.history[i].score;
    for (auto& r : g.rivals) {
        r.week_score = (int)(r.skill * (260 + g.rng.rangef(0, 220) + g.day * 4));
        r.best = maxv(r.best, r.week_score);
    }
    (void)week;
    (void)c;
}

void sim_finish_day(SimCtx& c) {
    GameState& g = *c.g;
    // maas + kira
    int wages = 0;
    for (auto& e : g.V().employees) wages += e.wage;
    int rent = (int)g.vi().rent;
    g.money -= wages + rent;
    g.day_wages = (float)wages;
    g.day_expense += wages + rent;
    if (g.money < 0) {
        // iflas eşiği: itibar düşer
        g.reputation = clampf(g.reputation - 5.f, 0.f, 100.f);
    }
    collect_task_rewards(c, true);

    float sat = g.day_sat_sum / maxv((float)g.day_sat_n, 1.f);
    if (g.day_sat_n == 0) sat = 0.5f;
    int score = day_score(g);
    int xp = maxv(60, score / 3);

    DayRecord rec;
    rec.day = g.day;
    rec.venue = g.active_venue;
    rec.income = (int)g.day_income;
    rec.expense = (int)g.day_expense;
    rec.wages = wages;
    rec.rent = rent;
    rec.orders = g.day_orders;
    rec.lost = g.day_lost;
    rec.satisfaction = sat;
    rec.tips = (int)g.day_tips;
    rec.score = score;
    rec.xp = xp;
    rec.waste = g.day_waste;
    g.history.push_back(rec);
    if ((int)g.history.size() > 90) g.history.erase(g.history.begin());

    VenueRt& v = g.V();
    v.best_score = maxv(v.best_score, score);
    v.money_earned += (int)g.day_income;
    v.money_spent += (float)g.day_expense;

    apply_xp(c, xp);
    g.reputation = clampf(g.reputation + (sat - 0.68f) * 8.f - (float)g.day_lost * 0.4f, 0.f, 100.f);
    g.total_days_played++;

    // sonraki gun hava + etkinlik
    RNG& rng = g.rng;
    int season = season_of_day(g.day + 1);
    int roll = rng.range(0, 9);
    if (season == SE_WINTER) g.weather = (roll < 4) ? W_SNOW : (roll < 7 ? W_CLOUDY : W_SUNNY);
    else if (season == SE_SUMMER) g.weather = (roll < 6) ? W_SUNNY : (roll < 9 ? W_CLOUDY : W_RAIN);
    else g.weather = (roll < 4) ? W_SUNNY : (roll < 6 ? W_CLOUDY : (roll < 9 ? W_RAIN : W_SNOW));
    g.event_id = -1;
    if (rng.chance(0.18f)) g.event_id = rng.range(0, 3);

    if ((g.day + 1) % 7 == 0) update_league(c);
}

void sim_next_day(SimCtx& c) {
    GameState& g = *c.g;
    g.day++;
    g.speed_idx = clampi(g.settings.default_speed, 1, 3);
    g.paused = false;
    generate_tasks(c);
    sim_init_day(c);
    save_game(g);
}
