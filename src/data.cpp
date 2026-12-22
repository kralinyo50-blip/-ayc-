// data.cpp - sabit veri tablolari
#include "data.h"

static ProductInfo g_products[P_COUNT];
static StockInfo g_stocks[ST_COUNT];
static UpgradeInfo g_ups[UP_COUNT];
static VenueInfo g_venues[V_COUNT];
static CusTypeInfo g_types[CT_TYPE_COUNT];
static bool g_init = false;

static const char* S(const char* s) { return s; }

// Yardimci: mask
static int mask(std::initializer_list<int> ids) {
    int m = 0;
    for (int i : ids) m |= (1 << i);
    return m;
}
static int ALL_DRINKS = 0;

const ProductInfo& prod(int id) { return g_products[id]; }
const StockInfo& stock_item(int id) { return g_stocks[id]; }
const UpgradeInfo& up_info(int id) { return g_ups[id]; }
const VenueInfo& venue_info(int id) { return g_venues[id]; }
const CusTypeInfo& cus_info(int id) { return g_types[id]; }

const char* cay_strength_name(int s) {
    switch (s) {
        case 0: return "Açık Çay";
        case 1: return "Normal Çay";
        case 2: return "Demli Çay";
    }
    return "Çay";
}

// ---------------- Mekan düzenleri ----------------
static void istiklal_layout(vector<ObjDef>& o) {
    // 14x11 - klasik mahalle çay ocağı
    o = {
        // duvar pencereleri (y=0)
        {O_WINDOW, 3, 0, 0}, {O_WINDOW, 4, 0, 0}, {O_WINDOW, 5, 0, 0}, {O_WINDOW, 6, 0, 0},
        {O_WINDOW, 7, 0, 0}, {O_WINDOW, 8, 0, 0},
        {O_DOOR, 12, 0, 0},
        {O_MENUBOARD, 1, 0, 0},
        {O_CLOCK, 10, 0, 0},
        // arka alan (y=1) ekipmanlar
        {O_STOVE, 2, 1, 0}, {O_SINK, 4, 1, 0}, {O_SHELF, 6, 1, 0}, {O_FRIDGE, 8, 1, 0},
        {O_TOASTER, 9, 1, 0}, {O_CABINET, 11, 1, 0}, {O_CASHREG, 3, 1, 0},
        // tezgah (y=2)
        {O_COUNTER, 1, 2, 0}, {O_COUNTER, 2, 2, 0}, {O_COUNTER, 3, 2, 0}, {O_COUNTER, 4, 2, 0},
        {O_COUNTER, 5, 2, 0}, {O_COUNTER, 6, 2, 0}, {O_COUNTER, 7, 2, 0}, {O_COUNTER, 8, 2, 0},
        {O_COUNTER, 9, 2, 0},
        // halı + bitkiler
        {O_RUG, 5, 6, 0}, {O_RUG, 6, 6, 0}, {O_RUG, 5, 7, 0}, {O_RUG, 6, 7, 0},
        {O_PLANT, 0, 0, 0}, {O_PLANT, 13, 1, 0}, {O_PLANT, 0, 9, 0},
        // masalar (10 aday - yukseltme ile acilir)
        {O_TABLE, 2, 5, 0}, {O_TABLE, 5, 5, 1}, {O_TABLE, 8, 5, 0}, {O_TABLE, 11, 5, 0},
        {O_TABLE, 2, 8, 0}, {O_TABLE, 5, 8, 1}, {O_TABLE, 8, 8, 0}, {O_TABLE, 11, 8, 0},
        {O_TABLE, 3, 10, 0}, {O_TABLE, 9, 10, 0},
    };
}
static void kadikoy_layout(vector<ObjDef>& o) {
    // 15x11 - kahvehane
    o = {
        {O_WINDOW, 2, 0, 0}, {O_WINDOW, 3, 0, 0}, {O_WINDOW, 4, 0, 0}, {O_WINDOW, 5, 0, 0},
        {O_WINDOW, 6, 0, 0}, {O_WINDOW, 7, 0, 0}, {O_WINDOW, 8, 0, 0},
        {O_DOOR, 13, 0, 0},
        {O_NEWS, 12, 0, 0},
        {O_STOVE, 2, 1, 0}, {O_SINK, 4, 1, 0}, {O_SHELF, 6, 1, 0}, {O_FRIDGE, 8, 1, 0},
        {O_TOASTER, 9, 1, 0}, {O_CABINET, 11, 1, 0}, {O_CASHREG, 3, 1, 0},
        {O_COUNTER, 1, 2, 0}, {O_COUNTER, 2, 2, 0}, {O_COUNTER, 3, 2, 0}, {O_COUNTER, 4, 2, 0},
        {O_COUNTER, 5, 2, 0}, {O_COUNTER, 6, 2, 0}, {O_COUNTER, 7, 2, 0}, {O_COUNTER, 8, 2, 0},
        {O_COUNTER, 9, 2, 0}, {O_COUNTER, 10, 2, 0},
        {O_RUG, 6, 6, 1}, {O_RUG, 7, 6, 1}, {O_RUG, 6, 7, 1}, {O_RUG, 7, 7, 1},
        {O_PLANT, 0, 0, 0}, {O_PLANT, 14, 1, 0}, {O_PLANT, 0, 10, 0},
        // okey masalari + klasik masalar
        {O_OKEY, 3, 5, 1}, {O_OKEY, 10, 5, 1}, {O_OKEY, 3, 8, 1}, {O_OKEY, 10, 8, 1},
        {O_TABLE, 6, 5, 1}, {O_TABLE, 8, 5, 1}, {O_TABLE, 6, 8, 1}, {O_TABLE, 8, 8, 1},
        {O_TABLE, 5, 10, 0}, {O_TABLE, 9, 10, 0}, {O_TABLE, 13, 4, 0}, {O_TABLE, 13, 9, 0},
    };
}
static void uskudar_layout(vector<ObjDef>& o) {
    // 14x11 - kıraathane
    o = {
        {O_WINDOW, 3, 0, 0}, {O_WINDOW, 4, 0, 0}, {O_WINDOW, 5, 0, 0}, {O_WINDOW, 6, 0, 0},
        {O_WINDOW, 7, 0, 0}, {O_WINDOW, 8, 0, 0}, {O_WINDOW, 9, 0, 0},
        {O_DOOR, 1, 0, 0},
        {O_NEWS, 11, 0, 0}, {O_CLOCK, 12, 0, 0},
        {O_STOVE, 5, 1, 0}, {O_SINK, 7, 1, 0}, {O_SHELF, 9, 1, 0}, {O_FRIDGE, 10, 1, 0},
        {O_TOASTER, 11, 1, 0}, {O_CABINET, 12, 1, 0}, {O_CASHREG, 6, 1, 0},
        {O_COUNTER, 4, 2, 0}, {O_COUNTER, 5, 2, 0}, {O_COUNTER, 6, 2, 0}, {O_COUNTER, 7, 2, 0},
        {O_COUNTER, 8, 2, 0}, {O_COUNTER, 9, 2, 0}, {O_COUNTER, 10, 2, 0}, {O_COUNTER, 11, 2, 0},
        {O_COUNTER, 12, 2, 0},
        {O_RUG, 6, 6, 0}, {O_RUG, 7, 6, 0}, {O_RUG, 6, 7, 0}, {O_RUG, 7, 7, 0},
        {O_PLANT, 13, 0, 0}, {O_PLANT, 0, 5, 0},
        {O_TABLE, 2, 5, 0}, {O_TABLE, 4, 5, 1}, {O_TABLE, 7, 5, 0}, {O_TABLE, 10, 5, 1},
        {O_TABLE, 2, 8, 0}, {O_TABLE, 4, 8, 1}, {O_TABLE, 7, 8, 0}, {O_TABLE, 10, 8, 1},
        {O_TABLE, 5, 10, 0}, {O_TABLE, 9, 10, 0},
    };
}
static void galata_layout(vector<ObjDef>& o) {
    // 13x11 - gece çay ocağı
    o = {
        {O_WINDOW, 2, 0, 0}, {O_WINDOW, 3, 0, 0}, {O_WINDOW, 4, 0, 0}, {O_WINDOW, 5, 0, 0},
        {O_WINDOW, 6, 0, 0}, {O_WINDOW, 7, 0, 0}, {O_WINDOW, 8, 0, 0}, {O_WINDOW, 9, 0, 0},
        {O_DOOR, 11, 0, 0},
        {O_CLOCK, 1, 0, 0},
        {O_STOVE, 2, 1, 0}, {O_SINK, 4, 1, 0}, {O_SHELF, 6, 1, 0}, {O_FRIDGE, 7, 1, 0},
        {O_TOASTER, 8, 1, 0}, {O_CABINET, 10, 1, 0}, {O_CASHREG, 3, 1, 0},
        {O_COUNTER, 1, 2, 0}, {O_COUNTER, 2, 2, 0}, {O_COUNTER, 3, 2, 0}, {O_COUNTER, 4, 2, 0},
        {O_COUNTER, 5, 2, 0}, {O_COUNTER, 6, 2, 0}, {O_COUNTER, 7, 2, 0}, {O_COUNTER, 8, 2, 0},
        {O_COUNTER, 9, 2, 0},
        {O_RUG, 5, 6, 1}, {O_RUG, 6, 6, 1}, {O_RUG, 5, 7, 1}, {O_RUG, 6, 7, 1},
        {O_PLANT, 12, 1, 0}, {O_PLANT, 0, 9, 0},
        {O_TABLE, 2, 5, 0}, {O_TABLE, 5, 5, 1}, {O_TABLE, 8, 5, 0}, {O_TABLE, 11, 5, 1},
        {O_TABLE, 2, 8, 0}, {O_TABLE, 5, 8, 1}, {O_TABLE, 8, 8, 0}, {O_TABLE, 11, 8, 1},
        {O_TABLE, 3, 10, 0}, {O_TABLE, 9, 10, 0},
    };
}
static void buyukada_layout(vector<ObjDef>& o) {
    // 15x11 - acik hava çay bahçesi
    o = {
        {O_DOOR, 14, 0, 0},
        {O_PALM, 1, 0, 0}, {O_PALM, 13, 0, 0}, {O_PALM, 0, 6, 0}, {O_PALM, 14, 6, 0},
        {O_UMBRELLA, 3, 4, 0}, {O_UMBRELLA, 7, 4, 0}, {O_UMBRELLA, 11, 4, 0},
        {O_UMBRELLA, 3, 8, 0}, {O_UMBRELLA, 7, 8, 0}, {O_UMBRELLA, 11, 8, 0},
        {O_STOVE, 5, 1, 0}, {O_SINK, 7, 1, 0}, {O_SHELF, 8, 1, 0}, {O_FRIDGE, 9, 1, 0},
        {O_TOASTER, 10, 1, 0}, {O_CABINET, 11, 1, 0}, {O_CASHREG, 6, 1, 0},
        {O_COUNTER, 4, 2, 0}, {O_COUNTER, 5, 2, 0}, {O_COUNTER, 6, 2, 0}, {O_COUNTER, 7, 2, 0},
        {O_COUNTER, 8, 2, 0}, {O_COUNTER, 9, 2, 0}, {O_COUNTER, 10, 2, 0}, {O_COUNTER, 11, 2, 0},
        {O_COUNTER, 12, 2, 0},
        {O_PLANT, 0, 0, 0}, {O_PLANT, 14, 10, 0},
        {O_TABLE, 2, 5, 0}, {O_TABLE, 5, 5, 1}, {O_TABLE, 8, 5, 1}, {O_TABLE, 11, 5, 0},
        {O_TABLE, 2, 8, 0}, {O_TABLE, 5, 8, 1}, {O_TABLE, 8, 8, 1}, {O_TABLE, 11, 8, 0},
        {O_TABLE, 3, 10, 0}, {O_TABLE, 9, 10, 0},
    };
}
static void pierre_layout(vector<ObjDef>& o) {
    // 14x11 - karli tepede kis kahvesi
    o = {
        {O_WINDOW, 2, 0, 0}, {O_WINDOW, 3, 0, 0}, {O_WINDOW, 4, 0, 0}, {O_WINDOW, 5, 0, 0},
        {O_WINDOW, 6, 0, 0}, {O_WINDOW, 7, 0, 0}, {O_WINDOW, 8, 0, 0}, {O_WINDOW, 9, 0, 0},
        {O_DOOR, 12, 0, 0},
        {O_FIREPLACE, 11, 1, 0},
        {O_RADIATOR, 1, 1, 0},
        {O_STOVE, 3, 1, 0}, {O_SINK, 5, 1, 0}, {O_SHELF, 7, 1, 0}, {O_FRIDGE, 8, 1, 0},
        {O_TOASTER, 9, 1, 0}, {O_CABINET, 10, 1, 0}, {O_CASHREG, 4, 1, 0},
        {O_COUNTER, 2, 2, 0}, {O_COUNTER, 3, 2, 0}, {O_COUNTER, 4, 2, 0}, {O_COUNTER, 5, 2, 0},
        {O_COUNTER, 6, 2, 0}, {O_COUNTER, 7, 2, 0}, {O_COUNTER, 8, 2, 0}, {O_COUNTER, 9, 2, 0},
        {O_COUNTER, 10, 2, 0},
        {O_RUG, 6, 6, 0}, {O_RUG, 7, 6, 0}, {O_RUG, 6, 7, 0}, {O_RUG, 7, 7, 0},
        {O_PLANT, 0, 0, 0}, {O_PLANT, 13, 5, 0},
        {O_TABLE, 2, 5, 0}, {O_TABLE, 5, 5, 1}, {O_TABLE, 8, 5, 0}, {O_TABLE, 11, 5, 1},
        {O_TABLE, 2, 8, 0}, {O_TABLE, 5, 8, 1}, {O_TABLE, 8, 8, 0}, {O_TABLE, 11, 8, 1},
        {O_TABLE, 3, 10, 0}, {O_TABLE, 9, 10, 0},
    };
}

// ---------------- Kurulum ----------------
void data_init() {
    if (g_init) return;
    g_init = true;

    // Stok: ad, birim, birim maliyet, paket(miktar, fiyat), buyuk paket
    g_stocks[ST_CAY] = {"Çay", "kg", 380, 1, 380, 5, 1700};
    g_stocks[ST_SEKER] = {"Şeker", "kg", 34, 5, 160, 25, 720};
    g_stocks[ST_KAHVE] = {"Kahve", "kg", 760, 0.25f, 210, 1, 780};
    g_stocks[ST_ORALET_KIVI] = {"Kivi Oralet", "kg", 300, 0.5f, 160, 2, 580};
    g_stocks[ST_ORALET_MUZ] = {"Muz Oralet", "kg", 300, 0.5f, 160, 2, 580};
    g_stocks[ST_ORALET_LIMON] = {"Limon Oralet", "kg", 280, 0.5f, 150, 2, 540};
    g_stocks[ST_ORALET_KUSBURNU] = {"Kuşburnu Oralet", "kg", 340, 0.5f, 180, 2, 650};
    g_stocks[ST_SU] = {"Su (damacana)", "bidon", 45, 1, 45, 6, 240};
    g_stocks[ST_GAZOZ] = {"Gazoz", "adet", 18, 12, 220, 48, 800};
    g_stocks[ST_SODA] = {"Soda", "adet", 12, 12, 150, 48, 540};
    g_stocks[ST_EKMEK] = {"Tost Ekmeği", "adet", 12, 10, 130, 40, 460};
    g_stocks[ST_KASAR] = {"Kaşar", "kg", 430, 1, 430, 3, 1200};
    g_stocks[ST_SUCUK] = {"Sucuk", "kg", 560, 0.5f, 290, 2, 1080};
    g_stocks[ST_TON] = {"Ton Balığı", "kg", 300, 0.4f, 130, 2, 560};
    g_stocks[ST_SALEP] = {"Salep", "kg", 920, 0.25f, 250, 1, 900};
    g_stocks[ST_IHLAMUR] = {"Ihlamur", "kg", 470, 0.2f, 110, 1, 480};
    g_stocks[ST_CIKOLATA] = {"Sıcak Çikolata", "kg", 400, 0.5f, 220, 2, 800};
    g_stocks[ST_LIMON] = {"Limon", "kg", 62, 1, 62, 5, 280};

    // Urunler: ad, fiyat, hazirlama, kategori, rec(stok,miktar), maliyet, kis
    auto P = [](int id, const char* n, int pr, PrepKind pk, int cat, int s0, float q0, int s1, float q1,
                int s2, float q2, bool winter = false) {
        ProductInfo& p = g_products[id];
        p.name = n; p.price = pr; p.prep = pk; p.cat = cat;
        p.rec_stock[0] = s0; p.rec_qty[0] = q0;
        p.rec_stock[1] = s1; p.rec_qty[1] = q1;
        p.rec_stock[2] = s2; p.rec_qty[2] = q2;
        p.cost = 0;
        if (s0 >= 0) p.cost += stock_item(s0).cost * q0;
        if (s1 >= 0) p.cost += stock_item(s1).cost * q1;
        if (s2 >= 0) p.cost += stock_item(s2).cost * q2;
        p.winter = winter;
    };
    P(P_CAY_ACIK, "Açık Çay", 20, PREP_TEA, CAT_SICAK, ST_CAY, 0.003f, ST_SU, 0.16f, -1, 0);
    P(P_CAY_NORMAL, "Normal Çay", 20, PREP_TEA, CAT_SICAK, ST_CAY, 0.004f, ST_SU, 0.12f, -1, 0);
    P(P_CAY_DEMLI, "Demli Çay", 20, PREP_TEA, CAT_SICAK, ST_CAY, 0.005f, ST_SU, 0.08f, -1, 0);
    P(P_ORALET_KIVI, "Kivi Oralet", 30, PREP_MIX, CAT_SOGUK, ST_ORALET_KIVI, 0.015f, ST_SU, 0.2f, -1, 0);
    P(P_ORALET_MUZ, "Muz Oralet", 30, PREP_MIX, CAT_SOGUK, ST_ORALET_MUZ, 0.015f, ST_SU, 0.2f, -1, 0);
    P(P_ORALET_LIMON, "Limon Oralet", 30, PREP_MIX, CAT_SOGUK, ST_ORALET_LIMON, 0.015f, ST_SU, 0.18f, ST_LIMON, 0.03f);
    P(P_ORALET_KUSBURNU, "Kuşburnu Oralet", 32, PREP_MIX, CAT_SOGUK, ST_ORALET_KUSBURNU, 0.015f, ST_SU, 0.2f, -1, 0);
    P(P_KAHVE_SADE, "Sade Türk Kahvesi", 50, PREP_COFFEE, CAT_KAHVE, ST_KAHVE, 0.008f, ST_SU, 0.07f, ST_SEKER, 0);
    P(P_KAHVE_ORTA, "Orta Şekerli Kahve", 55, PREP_COFFEE, CAT_KAHVE, ST_KAHVE, 0.008f, ST_SU, 0.07f, ST_SEKER, 0.007f);
    P(P_GAZOZ, "Gazoz", 35, PREP_FRIDGE, CAT_SOGUK, ST_GAZOZ, 1, -1, 0, -1, 0);
    P(P_SODA, "Soda", 30, PREP_FRIDGE, CAT_SOGUK, ST_SODA, 1, -1, 0, -1, 0);
    P(P_TOST_KASARLI, "Kaşarlı Tost", 75, PREP_TOASTER, CAT_YIYECEK, ST_EKMEK, 1, ST_KASAR, 0.05f, -1, 0);
    P(P_TOST_SUCUKLU, "Sucuklu Tost", 95, PREP_TOASTER, CAT_YIYECEK, ST_EKMEK, 1, ST_SUCUK, 0.04f, ST_KASAR, 0.03f);
    P(P_TOST_KARIK, "Karışık Tost", 105, PREP_TOASTER, CAT_YIYECEK, ST_EKMEK, 1, ST_SUCUK, 0.03f, ST_KASAR, 0.05f);
    P(P_TOST_TON, "Ton Balıklı Tost", 90, PREP_TOASTER, CAT_YIYECEK, ST_EKMEK, 1, ST_TON, 0.06f, ST_KASAR, 0.03f);
    P(P_SALEP, "Salep", 60, PREP_POT, CAT_SICAK, ST_SALEP, 0.02f, ST_SU, 0.25f, ST_SEKER, 0.01f, true);
    P(P_IHLAMUR, "Ihlamur Çayı", 50, PREP_POT, CAT_SICAK, ST_IHLAMUR, 0.008f, ST_SU, 0.25f, ST_SEKER, 0.01f, true);
    P(P_CIKOLATA, "Sıcak Çikolata", 65, PREP_POT, CAT_SICAK, ST_CIKOLATA, 0.03f, ST_SU, 0.22f, -1, 0, true);

    P(P_KAHVE_SEKERLI, "Şekerli Türk Kahvesi", 60, PREP_COFFEE, CAT_KAHVE, ST_KAHVE, 0.008f, ST_SU, 0.07f, ST_SEKER, 0.014f);

    ALL_DRINKS = mask({P_CAY_ACIK, P_CAY_NORMAL, P_CAY_DEMLI, P_ORALET_KIVI, P_ORALET_MUZ,
                       P_ORALET_LIMON, P_ORALET_KUSBURNU, P_KAHVE_SADE, P_KAHVE_ORTA, P_KAHVE_SEKERLI,
                       P_GAZOZ, P_SODA, P_TOST_KASARLI, P_TOST_SUCUKLU, P_TOST_KARIK, P_TOST_TON});

    // Yukseltmeler
    auto U = [](int id, const char* n, const char* d1, const char* d2, const char* d3,
                int c1, int c2, int c3, const char* eff) {
        g_ups[id] = UpgradeInfo{n, {d1, d2, d3}, {c1, c2, c3}, eff};
    };
    U(UP_KAZAN, "Büyük Demlik", "1,5 lt demlik", "2,5 lt demlik", "4 lt demlik", 3500, 9000, 22000,
      "Demleme kapasitesi: 6 / 10 / 16 bardak");
    U(UP_OC, "Güçlü Ocak", "Standart ocak", "Hızlı ocak", "Çift alev ocak", 2500, 7000, 16000,
      "Su kaynama ve demleme hızı: %0 / %50 / %120");
    U(UP_CEZVE, "Cezve Seti", "1 cezve", "2 cezve", "3 cezve", 2800, 8500, 19000,
      "Aynı anda pişirilebilen kahve sayısı");
    U(UP_BARDAK, "Bardak Stoğu", "14 bardak", "22 bardak", "32 bardak", 1800, 5200, 14000,
      "Temiz + kirli toplam bardak kapasitesi");
    U(UP_BULASIK, "Bulaşık Makinesi", "Elle yıkama", "Küçük makine", "Sanayi makinesi", 2200, 6500, 15000,
      "Yıkama hızı: x1 / x1.7 / x2.6 (başlangıç x0.7)");
    U(UP_TEZGAH, "Servis Tepsisi", "3 bardaklı tepsi", "4 bardaklı tepsi", "5 bardaklı tepsi", 2000, 6000, 14000,
      "Bir seferde taşınan içecek sayısı: 2 / 3 / 4 / 5");
    U(UP_MASA, "Masalar", "6 masa", "8 masa", "10 masa", 3000, 9000, 21000,
      "Açık masa sayısı: 4 / 6 / 8 / 10");
    U(UP_TOST, "Tost Makinesi", "Standart tost makinesi", "Çift plakalı", "Sanayi tipi", 2500, 7000, 15000,
      "Tost hazırlama hızı: x1.6 / x2.4 / x3.2");
    U(UP_BUZDOLABI, "Buzdolabı", "Küçük dolap", "Geniş dolap", "Sanayi dolabı", 2400, 7000, 16000,
      "Soğuk içecek hazırlama hızı: x1.6 / x2.4 / x3.2");
    U(UP_DEPO, "Depo", "160 birim", "280 birim", "450 birim", 2500, 8000, 20000,
      "Toplam malzeme depolama kapasitesi");
    U(UP_CALISAN, "Çalışan Kadrosu", "1 çırak", "2 çırak", "3 çırak", 4000, 12000, 26000,
      "Aynı anda çalıştırılabilir çırak sayısı");
    U(UP_DEKOR, "Dekorasyon", "Sade dekor", "Şık dekor", "Lüks dekor", 3000, 10000, 24000,
      "Bekleme sabrı +%15 / +%30 / +%45, itibar kazancı artar");
    U(UP_MUSTERI, "Müşteri Kapasitesi", "9 bekleme", "12 bekleme", "16 bekleme", 2000, 6000, 13000,
      "İçeride bekleyen maksimum müşteri sayısı");

    // Mekanlar
    auto V = [&](int id, const char* n, const char* sub, const char* dsc, int cost, int lvl,
                 int w, int h, void (*layout)(vector<ObjDef>&), const char* img, int amb,
                 u32 fa, u32 fb, u32 wall, u32 wall_d, float rent, float smul, int open, int close,
                 int mm, bool outdoor, const char* ambname) {
        VenueInfo& v = g_venues[id];
        v.name = n; v.subtitle = sub; v.desc = dsc;
        v.unlock_cost = cost; v.unlock_level = lvl;
        v.gw = w; v.gh = h;
        layout(v.objects);
        v.view_image = img; v.ambience = amb;
        v.floor_a = fa; v.floor_b = fb; v.wall = wall; v.wall_dark = wall_d;
        v.rent = rent; v.spawn_mult = smul;
        v.opening_min = open; v.closing_min = close;
        v.menu_mask = mm; v.outdoor = outdoor; v.ambience_name = ambname;
    };
    int winter_mask = mask({P_SALEP, P_IHLAMUR, P_CIKOLATA});
    V(V_ISTIKLAL, "İstiklal Çay Ocağı", "Mahallenin gözdesi",
      "Kuyumcu, berber ve terzilerin uğrak yeri. İşine ilk burada başlıyorsun.",
      0, 1, 14, 11, istiklal_layout, "view_istiklal.jpg", AMB_STREET,
      0xC9A66B, 0xB8935A, 0x8C6A4A, 0x6E5138, 350, 1.0f, 480, 1260, ALL_DRINKS | winter_mask, false, "Sokak sesleri");
    V(V_KADIKOY, "Kadıköy Kahvehanesi", "Okey ve tavla mavisi",
      "Sabah vapuruyla gelen kalabalık, okey taşları ve bol kahve.",
      12000, 3, 15, 11, kadikoy_layout, "view_kadikoy.jpg", AMB_KAHVEHANE,
      0xB08D5B, 0x9E7D4F, 0x7A5C3E, 0x5F4731, 650, 1.15f, 480, 1260, ALL_DRINKS | winter_mask, false, "Okey taşları");
    V(V_USKUDAR, "Üsküdar Kıraathanesi", "İskele başı muhabbet",
      "Vapur sesleri, simitçiler ve kalabalık müşteri grupları.",
      30000, 6, 14, 11, uskudar_layout, "view_uskudar.jpg", AMB_SEA,
      0xB59A72, 0xA48B64, 0x85684B, 0x6A5239, 900, 1.3f, 480, 1290, ALL_DRINKS | winter_mask, false, "Vapur düdükleri");
    V(V_GALATA, "Galata Çay Ocağı", "Gece vardiyası",
      "Turistler, gece çalışanları ve sabaha karşı gelen misafirler.",
      65000, 10, 13, 11, galata_layout, "view_galata.jpg", AMB_NIGHT,
      0x9A8574, 0x8A7666, 0x6B5A4D, 0x54463C, 1300, 1.35f, 600, 1500, ALL_DRINKS | winter_mask, false, "Gece şehri");
    V(V_BUYUKADA, "Büyükada Çay Bahçesi", "Deniz ve çam kokusu",
      "Açık hava masaları, vapurlar ve yaz kalabalığı.",
      130000, 15, 15, 11, buyukada_layout, "view_buyukada.jpg", AMB_SEA,
      0xD8C08A, 0xC9B17C, 0x9E8B6B, 0x7F6F53, 1800, 1.5f, 480, 1320, ALL_DRINKS | winter_mask, true, "Deniz dalgaları");
    V(V_PIERRE, "Pierre Loti Kış Kahvesi", "Kar üstünde Haliç manzarası",
      "Teleferik, soba ve kar; salep, ıhlamur ve sıcak çikolata burada.",
      240000, 20, 14, 11, pierre_layout, "view_pierreloti.jpg", AMB_WINTER,
      0xC4CBD6, 0xB4BCC8, 0x7E8794, 0x646D79, 2400, 1.45f, 540, 1260,
      ALL_DRINKS | winter_mask | mask({P_SALEP, P_IHLAMUR, P_CIKOLATA}), false, "Kış rüzgârı");

    // Musteri tipleri
    auto C = [](int id, const char* n, float pat, float tipr, float tipa,
                float tw, float cw, float dw, float fw, float spend, int gmin, int gmax, float ver) {
        g_types[id] = CusTypeInfo{n, pat, tipr, tipa, tw, cw, dw, fw, spend, gmin, gmax, ver};
    };
    C(CT_ESNAF, "Esnaf", 0.75f, 0.35f, 1.2f, 3.0f, 1.0f, 0.5f, 1.0f, 1.0f, 1, 2, 0.35f);
    C(CT_SOHBET, "Sohbetci", 1.5f, 0.2f, 0.8f, 2.5f, 1.5f, 0.5f, 1.0f, 1.0f, 1, 3, 0.3f);
    C(CT_KAHVEHANE, "Müdavim", 1.6f, 0.25f, 1.0f, 1.0f, 4.0f, 0.3f, 0.5f, 1.1f, 1, 2, 0.45f);
    C(CT_TURIST, "Turist", 1.1f, 0.8f, 2.2f, 2.0f, 1.0f, 2.5f, 1.5f, 1.6f, 2, 4, 0.02f);
    C(CT_AILE, "Aile", 1.2f, 0.4f, 1.3f, 2.0f, 1.0f, 2.0f, 2.5f, 1.4f, 3, 4, 0.1f);
    C(CT_OGRENCI, "Öğrenci", 0.9f, 0.15f, 0.6f, 1.5f, 0.5f, 3.0f, 2.0f, 0.7f, 2, 4, 0.05f);
    C(CT_DZENLI, "Düzenli Müşteri", 1.35f, 0.5f, 1.4f, 2.5f, 1.5f, 1.0f, 1.0f, 1.2f, 1, 2, 0.55f);
    C(CT_KADIN, "Mahalli", 1.15f, 0.45f, 1.3f, 2.0f, 1.0f, 2.0f, 2.0f, 1.1f, 2, 4, 0.15f);
    C(CT_YASLI, "Yaşlı Amca", 1.8f, 0.3f, 1.0f, 3.5f, 1.5f, 0.3f, 0.5f, 1.0f, 1, 2, 0.5f);
}

// ---------------- isimler ----------------
static const char* NAMES[] = {
    "Ahmet Abi", "Mehmet Usta", "Hacı Şakir", "Cemal Emmi", "Nazmi Bey", "Fikret",
    "Şaban", "İsmail", "Kadir", "Rıza", "Sabri", "Turgut", "Yılmaz", "Zeki",
    "Ayşe Teyze", "Fatma Hanım", "Emine Nine", "Hatice", "Şerife", "Zehra",
    "Ayşe", "Merve", "Selin", "Deniz", "Elif", "Zeynep",
    "Ali", "Veli", "Hasan", "Hüseyin", "Ömer", "Mustafa",
    "Berber Şevket", "Terzi Fikri", "Kuyumcu Rıfat", "Manav Cafer", "Bakkal Nuri",
    "Fırıncı Basri", "Marangoz Kemal", "Kasap Zeki", "Tamirci Erol", "Postacı Kamil",
    "Turist John", "Turist Emma", "Turist Marco", "Rehber Aylin",
    "Öğrenci Burak", "Öğrenci Cansu", "Öğrenci Ece", "Öğrenci Mert",
    "Doktor Selim", "Avukat Pınar", "Mühendis Kaan", "Öğretmen Nurcan",
    "Kahveci Rasim", "Muhtar Adnan", "Bekçi Galip", "Şoför İsmet",
    "Komşu Nermin", "Komşu Suzan", "Dayı Adnan", "Teyze Mukadder",
};
static const char* EMP_NAMES[] = {
    "Keloğlan", "Şakir", "Aydoğan", "Bahri", "Cengiz", "Dursun", "Erdem", "Fuat",
    "Gökhan", "Hakan", "İlker", "Levent", "Murat", "Necmi", "Orhan", "Peker",
    "Rıdvan", "Serkan", "Tolga", "Uğur", "Volkan", "Yusuf", "Zafer", "Aslı", "Burcu",
    "Ceren", "Derya", "Ebru", "Gizlem", "Hande", "İpek", "Melis", "Pınar", "Seda",
};

const char* random_customer_name(RNG& rng) {
    return NAMES[rng.next() % (sizeof(NAMES) / sizeof(NAMES[0]))];
}
const char* random_employee_name(RNG& rng) {
    return EMP_NAMES[rng.next() % (sizeof(EMP_NAMES) / sizeof(EMP_NAMES[0]))];
}

// ---------------- Diyaloglar ----------------
static const char* DLG_TABLE[DLG_COUNT][CT_TYPE_COUNT] = {
    // DLG_GREET
    {
        "Ustam iki çay alabilir miyiz?", "Selamünaleyküm, bir çay alalım.", "Günaydın, klasikten bir tane.",
        "Merhaba! Çay var mı?", "Selam çocuklar, oturun bakalım.", "Abi bir çay lütfen.",
        "Ustam her zamankinden.", "Merhaba, bir çay alalım.", "Selam olsun, bir demli çay.",
    },
    // DLG_ORDER
    {
        "İki demli çay, çabuk olsun.", "Bir normal bir açık, acelesi yok.", "Orta şekerli kahve lütfen.",
        "İki çay bir de gazoz, fotoğraf çekiyoruz!", "Dört çay, çocuklar aç.", "Bir açık çay, bir gazoz.",
        "Her zamankinden lütfen usta.", "Bir oralet bir çay alalım.", "Şu demliden bir tane ver.",
    },
    // DLG_WAITING
    {
        "Çaylar nerede kaldı be abi?", "Usta acele etmiyoruz, muhabbetimiz var.", "Kahvem hâlâ gelmedi mi?",
        "Excuse me, çay ne zaman gelir?", "Çocuklar acıktı, çabuk olsun.", "Abi sipariş geldi mi?",
        "Ustam benimki unutuldu mu?", "Biraz bekliyoruz ama olsun.", "Çaylar biraz geç geldi ha.",
    },
    // DLG_HAPPY
    {
        "Helal olsun, tam kıvamında!", "Afiyet olsun, muhabbet güzel.", "Kahve tam kıvamında, teşekkürler.",
        "Wonderful! Very good tea.", "Harika, çocuklar doydu.", "Eyvallah, taze gazoz.",
        "Aynen her zamanki gibi, sağ ol.", "Oralet de güzelmiş, teşekkürler.", "Demli çay bağımlılık yapıyor.",
    },
    // DLG_ANGRY
    {
        "Bu çay soğuk be, yazık!", "Usta bu ne, bekliyoruz saatlerce.", "Kahve yanmış gibi, olmamış.",
        "We waited too long, arkadaşlar...", "Çocuklar ağlıyor, sipariş yok!", "Abi bu gazoz ılıkmış.",
        "Bugün bozulmuşsun usta.", "Bu ne acele, hiç memnun kalmadık.", "Çay bu mu, su gibi!",
    },
    // DLG_LEAVE_NO_ORDER
    {
        "Boşuna geldik, başka yere gidiyoruz.", "Yok biz başka yere bakalım.", "Kalabalık, oturacak yer yok.",
        "Sonra geliriz, sağ ol.", "Çok kalabalık, sonra geliriz.", "Sıra çok uzun, çıkalım.",
        "Ustam meşgulsün, sonra gelirim.", "Bir sonraki sefere inşallah.", "Görüşürüz, başka yerde içelim.",
    },
    // DLG_PAY_VERESIYE
    {
        "Hesaba yaz gardaş, haftaya öderim.", "Yaz deftere, maaş gününde veririm.", "İskelede ödeme günü var, yaz.",
        "Haftaya öderim, kusura bakma.", "Kocam gelince öder, yaz.", "Harçlık gelince öderim usta.",
        "Yaz deftere, ay sonu gelirim.", "Son ödeme gününde gelirim, yaz.", "Al şunu yaz, haftaya gelirim.",
    },
    // DLG_PAY_THANKS
    {
        "Al usta, üstü kalsın.", "Eyvallah, bereket versin.", "Para üstü gerekmez.", "Üstü kalsın, sağ ol.",
        "Alın, hayırlı işler.", "Para üstü yok, simit alırım.", "Sağ ol usta, tam zamanında.",
        "Buyur, hesap tam.", "Helal olsun, tam veresiye.",
    },
    // DLG_SMALLTALK
    {
        "Mahallede herkes aynı, değişen yok.", "Dün Berber Şevket'i gördün mü?", "Kahvehane kalabalık bugün.",
        "Şehir ne güzel, ne hareketli.", "Çocuklar okuldan geldi mi?", "Sınavlar başladı, moral yok.",
        "Vapur gecikti sabah.", "Manavda domates iyiymiş.", "Hava buz gibi oldu.",
    },
    // DLG_WEATHER
    {
        "Yağmurda çay keyfi başka güzel.", "Bu havada bir çay iyi gitti.", "Soğukta çay şart.",
        "I love this rainy weather!", "Çocukları üşütmeyelim, çay içelim.", "Yağmur bastırdı, oturalım.",
        "Yağmurda vapur gecikti, çay içelim.", "Kar yağsa hiç fena olmaz.", "Rüzgâr çıktı, soba yaksak.",
    },
    // DLG_SERVED
    {
        "Eyvallah usta, buyur.", "Güle güle iç.", "Afiyet olsun.", "Thank you!", "Buyur evladım.",
        "Sağ olasın.", "Tam zamanında.", "Güzeldi, eline sağlık.", "Helal olsun.",
    },
};

static int g_last_line[DLG_COUNT] = {-1};

const char* dialogue_line(RNG& rng, int event, int cus_type) {
    if (event < 0 || event >= DLG_COUNT) return "";
    if (cus_type < 0 || cus_type >= CT_TYPE_COUNT) cus_type = 0;
    // ayni satiri art arda tekrarlama
    int idx = rng.range(0, CT_TYPE_COUNT - 1);
    for (int tries = 0; tries < 6; tries++) {
        if (idx != g_last_line[event]) break;
        idx = rng.range(0, CT_TYPE_COUNT - 1);
    }
    g_last_line[event] = idx;
    // (event, tipler) tablosunda tip kolonunu kullan
    return DLG_TABLE[event][cus_type] ? DLG_TABLE[event][cus_type] : DLG_TABLE[event][idx];
}

// Yukseltme degeri yardimcisi: level 0 = baslangic, 1..3 = alinan seviyeler
float up_level_value(int up, int level, int which) {
    (void)which;
    int lv = clampi(level, 0, 3);
    switch (up) {
        case UP_KAZAN: { float t[] = {1.0f, 1.5f, 2.5f, 4.0f}; return t[lv]; }
        case UP_OC:    { float t[] = {1.0f, 1.5f, 2.2f, 2.8f}; return t[lv]; }
        case UP_CEZVE: { int t[] = {1, 2, 2, 3}; return (float)t[lv]; }
        case UP_BARDAK:{ int t[] = {12, 14, 22, 32}; return (float)t[lv]; }
        case UP_BULASIK:{float t[] = {0.7f, 1.0f, 1.7f, 2.6f}; return t[lv]; }
        case UP_TEZGAH:{ int t[] = {2, 3, 4, 5}; return (float)t[lv]; }
        case UP_MASA:  { int t[] = {4, 6, 8, 10}; return (float)t[lv]; }
        case UP_TOST:  { float t[] = {1.0f, 1.6f, 2.4f, 3.2f}; return t[lv]; }
        case UP_BUZDOLABI:{ float t[] = {1.0f, 1.6f, 2.4f, 3.2f}; return t[lv]; }
        case UP_DEPO:  { int t[] = {100, 160, 280, 450}; return (float)t[lv]; }
        case UP_CALISAN:{int t[] = {0, 1, 2, 3}; return (float)t[lv]; }
        case UP_DEKOR: { float t[] = {0.f, 0.15f, 0.30f, 0.45f}; return t[lv]; }
        case UP_MUSTERI:{int t[] = {6, 9, 12, 16}; return (float)t[lv]; }
    }
    return 1.f;
}
