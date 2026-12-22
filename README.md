# Çay Ocağı — İşletme Simülasyonu

Türk çay ocağı işletme simülasyonu. Tamamen oynanabilen, tek oyunculu, çevrimdışı bir PC oyunu.

## Dağıtım (Windows)

- `dist/CayOcagi_Windows.zip` — hazır paket (exe + tüm varlıklar + bilgi dosyası)
- `dist/CayOcagi_Windows/` — aynı paketin klasör hali
- `dist/CayOcagi.exe` — yalnızca çalıştırılabilir dosya (assets/ klasörü yanında olmalı)

Windows 10/11 64-bit. `CayOcagi.exe` çift tıklanır; tam ekran/pencere, FPS sınırı ve
görüntü kalitesi oyun içi Ayarlar'dan değiştirilir. Kayıtlar `%APPDATA%\CayOcagi` altında
otomatik saklanır.

## Oynanış

Gün döngüsü: ocağı aç → kaynarlık/çay demle → masalardan sipariş al (açık/normal/demli) →
tepside servis et → hesabı topla → kirli bardakları topla/yıka → toptan stok al →
gün sonu muhasebesi. Müşteri sabrı, bütçesi ve tercihi vardır; veresiye defteri,
çıraklar (maaş/görev/yükseltme),6 mekan, işletme yükseltmeleri, hava/durum/mevsim,
olaylar, günlük görevler ve yerel (çevrimdışı) lig bulunur.

### Kontroller

| Tuş | İşlev |
|---|---|
| Sol tık | Nesne / masa / müşteri seç, istasyon aç |
| Sağ tık | Açık paneli kapat |
| Tekerlek | Yakınlaştır / uzaklaştır |
| Sürük (boş zemin) | Kamerayı kaydır |
| E | En yakın istasyonla etkileşim |
| TAB | İşletme paneli |
| ESC | Duraklat menüsü |
| Boşluk | Duraklat / devam |
| 1 2 3 4 | Hız: duraklat / 1× / 2× / 4× |
| S | Kaydet |
| F1 | Yardım paneli |

Her şey ayrıca fareyle de oynanabilir.

## Teknik

- Taşınabilir C++17; yazılım rasterizer (harici grafik bağımlılığı yok)
- Tek pencere,1920×1080 hedefli; pencere/tam ekran,60 FPS varsayılan
- SDL/Win32 yok: doğrudan Win32 API (waveOut ses, DIB blit)
- Godot tercih edilmişti; ortam kısıtları nedeniyle (indirilebilir Godot/Wine yok)
  oyun özel bir C++ yığınıyla geliştirildi — mimari ve tüm sistemler spesifikasyona göre

## Derleme

### Linux test derlemesi

```bash
./build.sh          # build/cayocagi_test
```

### Windows çapraz derleme (Zig)

```bash
python3 -m pip install --target tools ziglang==0.17.1
./tools/ziglang/zig c++ -O2 -target x86_64-windows-gnu \
  src/main.cpp src/platform_win.cpp src/font.cpp src/image.cpp src/json.cpp \
  src/audio.cpp src/data.cpp src/state.cpp src/sim.cpp src/scene.cpp \
  src/game.cpp src/fileio.cpp -Isrc -Ivendor \
  -lwinmm -lgdi32 -luser32 -lshell32 -Wl,--subsystem,windows \
  -o dist/CayOcagi.exe
```

Windows derlemesinde `platform_win.cpp` listelenir (`platform_test.cpp` yalnızca Linux testi).

## Testler

```bash
CAY_MODE=smoke ./build/cayocagi_test    # mantık uçtan uca (para/kayıt/stok matematiği)
CAY_MODE=bot   ./build/cayocagi_test    # tam oyun akışı +24 ekran görüntüsü (build/screens/)
```

Bot testi yeni oyun → mekan seçimi → gün açma → kaynarlık/çay demleme → dökme →
tüm popup panelleri → yan paneller → stok alımı → E etkileşimi → gün sonu →
yeni gün → kayıt/yükleme doğruluğunu uçtan uca doğrular.

## Varlıklar

- `assets/fonts/` — Montserrat (OFL, `tools/gen_audio.py` hariç)
- `assets/images/` — mekan görünüm görselleri (özgün, metinsiz)
- `assets/audio/` — `tools/gen_audio.py` ile prosedürel üretilen18 SFX +7 ambiyans WAV
- `vendor/stb/` — stb_image / stb_image_write / stb_truetype

## Kaynak düzeni

```
src/
  main.cpp       giriş, test modları (smoke/bot), oyun döngüsü
  platform.h     platform arayüzü (Win32 + test)
  platform_win.cpp  Win32: pencere, girdi, waveOut ses
  platform_test.cpp test: kayıt/kare yakalama, girdi enjeksiyonu
  render.h       yazılım rasterizer (painter)
  font/image     stb_truetype metin, PNG/JPG yükleme-kaydetme
  data.*         ürün/mekan/dialog/upgrade verisi (Türkçe)
  state.*        GameState, kayıt/yükleme (JSON)
  sim.*          gün döngüsü, müşteri AI, veresiye, çırak, görevler, lig
  scene.*        izometrik sahne çizimi, hava durumu, FX
  game.*         menü, HUD, paneller, gün sonu, ayarlar, girdi bağlama
  audio.*        mikser + WAV yükleyici
  fileio.*       dosya/dizin yardımcıları
```
