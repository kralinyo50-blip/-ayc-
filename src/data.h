// data.h - oyunun sabit veri tablolari (urunler, stok, yukseltmeler, mekanlar, diyaloglar)
#pragma once
#include "util.h"

// ---------------- Ses kimlikleri ----------------
enum Sfx {
    SFX_CLICK = 0, SFX_CLICK2, SFX_ERROR, SFX_CASH, SFX_DOOR, SFX_POUR, SFX_BOIL,
    SFX_CLINK, SFX_WASH, SFX_SIZZLE, SFX_PAGE, SFX_FANFARE, SFX_BELL, SFX_CHAIR,
    SFX_CUP, SFX_POP, SFX_LEVELUP, SFX_TRAY, SFX_COUNT
};
enum Amb {
    AMB_ROOM = 0, AMB_STREET, AMB_RAIN, AMB_SEA, AMB_NIGHT, AMB_WINTER, AMB_KAHVEHANE, AMB_COUNT
};

// ---------------- Urunler ----------------
enum Prod {
    P_CAY_ACIK = 0, P_CAY_NORMAL, P_CAY_DEMLI,
    P_ORALET_KIVI, P_ORALET_MUZ, P_ORALET_LIMON, P_ORALET_KUSBURNU,
    P_KAHVE_SADE, P_KAHVE_ORTA, P_KAHVE_SEKERLI,
    P_GAZOZ, P_SODA,
    P_TOST_KASARLI, P_TOST_SUCUKLU, P_TOST_KARIK, P_TOST_TON,
    P_SALEP, P_IHLAMUR, P_CIKOLATA,
    P_COUNT
};

enum PrepKind { PREP_TEA = 0, PREP_COFFEE, PREP_MIX, PREP_FRIDGE, PREP_TOASTER, PREP_POT };

enum Cat { CAT_SICAK = 0, CAT_SOGUK = 1, CAT_KAHVE = 2, CAT_YIYECEK = 3 };

struct ProductInfo {
    const char* name;
    int price;
    PrepKind prep;
    int cat;
    int rec_stock[3];
    float rec_qty[3];
    float cost;   // birim malzeme maliyeti (TL)
    bool winter;  // kis aylarinda acilir
};

// ---------------- Stok ----------------
enum StockId {
    ST_CAY = 0, ST_SEKER, ST_KAHVE, ST_ORALET_KIVI, ST_ORALET_MUZ, ST_ORALET_LIMON, ST_ORALET_KUSBURNU,
    ST_SU, ST_GAZOZ, ST_SODA, ST_EKMEK, ST_KASAR, ST_SUCUK, ST_TON, ST_SALEP, ST_IHLAMUR, ST_CIKOLATA, ST_LIMON,
    ST_COUNT
};

struct StockInfo {
    const char* name;
    const char* unit;
    float cost;      // birim maliyet
    float pack_qty;  // toptanci paket miktari
    int pack_price;  // paket fiyati
    int big_qty;     // buyuk paket
    int big_price;
};

// ---------------- Yukseltmeler ----------------
enum UpId {
    UP_KAZAN = 0,   // demlik kapasitesi
    UP_OC,          // ocak/hiz + cezve sayisi
    UP_CEZVE,       // cezve kapasitesi
    UP_BARDAK,      // toplam bardak
    UP_BULASIK,     // bulaşık hizi
    UP_TEZGAH,      // tepsi kapasitesi
    UP_MASA,        // masa sayisi
    UP_TOST,        // tost makinesi
    UP_BUZDOLABI,   // soguk icecek hizi
    UP_DEPO,        // depo kapasitesi
    UP_CALISAN,     // calisan slotu
    UP_DEKOR,       // dekor: bekleme + itibar
    UP_MUSTERI,     // musait masa bekleme kapasitesi
    UP_COUNT
};

struct UpgradeInfo {
    const char* name;
    const char* desc[3];
    int cost[3];
    const char* effect; // ozet
};

// ---------------- Mekanlar ----------------
enum VenueId { V_ISTIKLAL = 0, V_KADIKOY, V_USKUDAR, V_GALATA, V_BUYUKADA, V_PIERRE, V_COUNT };

enum ObjType {
    O_NONE = 0, O_TABLE, O_CHAIR, O_COUNTER, O_STOVE, O_SINK, O_SHELF, O_FRIDGE, O_TOASTER,
    O_DOOR, O_WINDOW, O_PLANT, O_CLOCK, O_RUG, O_MENUBOARD, O_CABINET, O_OKEY, O_RADIATOR,
    O_FIREPLACE, O_CASHREG, O_NEWS, O_PALM, O_UMBRELLA, O_FERRY, O_TELEFERIK, O_SIMIT, O_BAR, O_STOOL
};

struct ObjDef {
    int type;
    int gx, gy;
    int variant;
};

struct VenueInfo {
    const char* name;
    const char* subtitle;
    const char* desc;
    int unlock_cost;
    int unlock_level;
    int gw, gh;
    vector<ObjDef> objects;
    const char* view_image;
    int ambience;
    u32 floor_a, floor_b, wall, wall_dark;
    float rent;        // gunluk kira
    float spawn_mult;
    int opening_min;   // 08:00 = 480
    int closing_min;   // 21:00 = 1260
    int menu_mask;     // bit = urun mevcut
    bool outdoor;      // acik hava
    const char* ambience_name;
};

// ---------------- Musteri tipleri ----------------
enum CusType {
    CT_ESNAF = 0, CT_SOHBET, CT_KAHVEHANE, CT_TURIST, CT_AILE, CT_OGRENCI, CT_DZENLI, CT_KADIN, CT_YASLI, CT_TYPE_COUNT
};

struct CusTypeInfo {
    const char* name;
    float patience;     // carpan
    float tip_rate;     // bahsiş olasiligi
    float tip_amount;   // bahsis carpani
    float tea_w, coffee_w, cold_w, food_w; // sipariş agirliklari
    float spend;        // butce carpani
    int group_min, group_max;
    float veresiye_p;   // veresiye olasiligi
};

// ---------------- Sabit yapilandirma ----------------
namespace CFG {
constexpr float TIME_SCALE = 3.f;      // 1 gercek saniye = 3 oyun dakikasi (hiz 1x)
constexpr int DAY_START = 8 * 60;      // 08:00
constexpr int DAY_END = 21 * 60;       // 21:00
constexpr float PLAYER_SPEED = 3.0f;   // kare/saniye (oyun zamani)
constexpr float CUS_SPEED = 2.4f;
constexpr float EMP_SPEED = 2.7f;
constexpr int START_MONEY = 5000;
constexpr float WASH_RATE = 14.f;      // dakikada yikanan bardak (1x)
constexpr float KETTLE_HEAT_MIN = 4.f; // su isinma suresi (oyun dk)
constexpr float STEEP_FULL_MIN = 95.f; // demligin tam demlenme suresi (oyun dk)
constexpr float STEEP_IDEAL_LO = 55.f; // ideal bant
constexpr float STEEP_IDEAL_HI = 120.f;
constexpr float STEEP_BURN_MIN = 150.f; // asiri demleme
constexpr int COUNTER_READY = 8;       // tezgah uzerinde hazir kapasite
constexpr int HAND_DIRTY = 4;          // elde tasinabilen kirli bardak
constexpr float RAIN_PATIENCE = 1.15f;
constexpr int SAVE_VERSION = 3;
}

// ---------------- Tablo erisimleri ----------------
const ProductInfo& prod(int id);
const StockInfo& stock_item(int id);
const UpgradeInfo& up_info(int id);
const VenueInfo& venue_info(int id);
const CusTypeInfo& cus_info(int id);
const char* cay_strength_name(int s); // 0 acik 1 normal 2 demli
float up_level_value(int up, int level, int which = 0); // yaygin degerler icin yardimci

// veri tablolarini kur (ilk cagirida)
void data_init();

// isimler
const char* random_customer_name(RNG& rng);
const char* random_employee_name(RNG& rng);
// diyaloglar
const char* dialogue_line(RNG& rng, int event, int cus_type);
enum DLG {
    DLG_GREET = 0, DLG_ORDER, DLG_WAITING, DLG_HAPPY, DLG_ANGRY, DLG_LEAVE_NO_ORDER,
    DLG_PAY_VERESIYE, DLG_PAY_THANKS, DLG_SMALLTALK, DLG_WEATHER, DLG_SERVED, DLG_COUNT
};
