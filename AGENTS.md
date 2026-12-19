# GOGUFW APRS Messenger — Codex proje devri

## Görev ve taban
- Kullanıcı Gökhan, GOGUFW geliştiricisi. Bu proje ana GOGUFW projesinden ayrı bir APRS Messenger firmware'idir; diğer firmware projelerine izinsiz değişiklik uygulama.
- Hedef: Quansheng UV-K1 / UV-K5 V3, GOGUFW 5.1.0 / F4HWN 7.0.0 tabanı; MultiBoot slotuna uygun paket. UV-K5 V1/V2 veya UV-K10 için aynı imajı üretme.
- Teslim edilen son sürüm v0.3.3; branch `aprs-rebuild`, firmware kaynak commit'i `252dbfbd0e0c1e61acc288f5b761793503e68602`. Bu handoff, önceki v0.3.2 Codex dalını ve v0.3.3 düzeltme commit'ini birleştirir. Release çıktıları ve AGENTS.md ek commit'tedir; firmware kaynakları değişmemiştir.
- ÖNEMLİ: İlk v0.1.0 kaynak ağacının tamamı geri kazanılamadı. v0.3.0'dan itibaren eldeki yedekler, önceki yamalar ve v0.2.3 disk yerleşimiyle yeniden oluşturulan bir kaynak ağacı var. Bu geçmişteki tüm sürümlerin birebir kaynağı değildir. `APRS-REBUILD.md` güncel devir notlarıdır; `APRS_MESSENGER_PLAN.md` eski plan olup bazı maddeleri artık geçersizdir. Güncel kod, bu dosya ve son kullanıcı istekleri önceliklidir.
- v0.3.3 ARM derlemesi, host protokol, kalıcı hafıza, UI ve CHIRP regresyon testleri geçti. Kullanıcı v0.3.1'de normal APRS RX bildirdi; v0.3.2'de ilk yüklemeden sonra yeşil LED yanıyor ancak paket çözülemiyor, kapatıp açınca düzeliyordu. v0.3.3'ün telsizde ilk açılış testi henüz kullanıcı tarafından doğrulanmadı. Önce mevcut durumu derle, test et ve gerçek doğrulama kapsamını söyle.

## Değişmez çalışma kuralları
1. Kaynak kodunu koru. Git durumunu, branch'i ve HEAD'i incele; kullanıcının mevcut değişikliklerini ezme, reset/clean ile silme. Her doğrulanmış aşamayı commit et, sürüm başına kaynak ZIP ve tam Git bundle oluştur veya kullanıcının mevcut Git yedekleme düzenini uygula. İzin olmadan uzak depoya push/yayınlama yapma.
2. Kullanıcıya sormadan özellik kapatma, yeni lisans/marka/arayüz değişikliği yapma. Gereksiz kod ve asset'leri mümkünse optimize et; özellik fedası gerekecekse seçenekleri ve beklenen bellek kazancını önce kullanıcıya sun.
3. Firmware genelinde dahili flash son derece kısıtlı. Mümkün olduğunda salt okunur tablolar, ikonlar, metinler ve pusula bitmap'leri `FW_ASSET` ile harici firmware asset pack'te; kod ve interrupt/overlay için güvenli erişim desenini koru. Yeni RAM tamponu, stack yükü ve flash harcamasını ölç. Asset taşımak için tüm overlay ya da çalışma zamanı belleğini plansız değiştirme. ÖNEMLİ istisna: v0.3.3'te APRS RX modeminin 56 B correlation/cosines tablosu dahili flash'a bilerek taşındı. İlk boot sırasında harici asset henüz yüklenmemiş/valid değilken FW_ASSETS_Read sıfır veriyordu, modem bu sıfırları RAM'de tutuyordu; yeşil RX LED çalışıp paket çözülemiyordu. Sonradan asset yüklenmesi bu tabloyu yenilemiyordu. Modem başlangıcını asset geçerliliğine yeniden bağımlı yapma. tests/aprs/test_samples.c ve run.py invalid asset başlangıcı regresyonunu test ediyor; eski sürüm bu senaryoda fail, v0.3.3 pass.
4. Diğer MultiBoot slotlarıyla ortak harici flash verilerini, kanal ayarlarını, RF kalibrasyonunu ve CHIRP protokolünü bozma. Eski kayıtları silmeden migration ve güç kesintisine dayanıklılık testleri yap. Yükleme yapmadan önce kullanıcıdan talimat al; donanım testi yapmadıysan yapıldı deme.
5. Her sürüm sonunda link edilmiş FLASH/RAM, paketli asset boyutu ve kalan alanı bayt olarak raporla. ELF, MAP ve MultiBoot paketini kontrol et; hash ve kaynak commit'i kaydet.

## Güncel kullanıcı gereksinimleri
### Resident APRS ve RF
- Eski özel FSK Messenger, HEARD, Range Check ve Auto Check yerine Bell 202 AFSK 1200 / AX.25 APRS mesajlaşma. Normal telsiz RX/TX, PTT ve frekans izinleri öncelikli; aynı tek RF alıcısında dinleme dönüşümlüdür, eşzamanlı üç bağımsız RX değildir.
- Değiştirilebilir APRS FREQ arka planda takip edilir; bu kanal seçilebilir C/D VFO'su değildir, ekran/aktif VFO APRS'ye geçmez. Arka plan APRS alım/gönderim sesi hoparlöre verilmez. Normal telsiz ses yoluna zarar verilmez. APRS ON iken statusbar'da kullanıcının son seçtiği çanak antenimsi 7px simge; orta satırda APRS Idle yazısı yok. DW/RX modu seçimine göre sabit gösterilir, gizli APRS tune yüzünden DW ve >< arasında gidip gelmez.
- Power save APRS ON iken mümkün olduğunca korunur; dinleme pencereleri paket kaybını sınırlamalı. APRS/overlay/normal RF arasında ADC, timer, audio path ve IRQ sahipliğinin bırakılması/yeniden kurulması gerekir. APRS RX overlay'e girip tuşa basınca ışığın sönmesi ve kilitlenme önceki cihaz şikayetidir; gerçek telsizde tekrar kontrol et.
- RX'te yeşil, TX'te kırmızı LED. Özel mesaj LED/beep/unread statusbar bildirimleri eski Messenger davranışına uygun. Normal kanal RX/TX LED'lerini bozma.
- APRS beacon, F1/F2 ve yan tuş kısa/uzun atama menülerinde seçilebilir. `APRS\nBEACON` iki satır. Kayıtlı callsign/SSID/path/symbol/comment/position/frequency ile gönder; başarılı mesaj veya beacon için floating “APRS SENT”, başarısız için “TX FAILED” ve sebep + eski olumsuz gönderim sesi. TXLOCK/busy/frequency policy kontrollerini koru.

### Menü/filtre/kalıcılık
- APRS ON/OFF, APRS FREQ, callsign, SSID 0–15, ACK, beep, LED, filter, path, symbol, comment, position, preview ayarları. Seçenekli menüler F4HWN seçim ekranı; text edit gereken callsign/comment büyük font, position APRS Edit overlay düzenine benzer, MENU kaydeder. Ana menüde Path/Symbol/Comment/Position güncel değerleri görülebilir; sadece Edit yazmasın. 188 APRS sembolünün her biri için bitmap/ad gösterimi.
- Filtreler: Other, Message, Position, Status, Weather, Telemetry, Object, Item, Query, Capability, Private Message, Mic-E ve NMEA bağımsız. Private Message ON + Message OFF yalnız kendi tam callsign+SSID adresine gelen mesajları açar (diğer izinli türler ayrıca açık olabilir). İkisi ve diğerleri OFF ise kabul yok. Engellenen paketleri harici flash'a yazıp silme; gerekli ACK/REJ receipt işlemleri Sent kaydını güncelleyebilir, ancak engellenen paketi log/preview olarak kaydetme.
- Inbox ve Sent kalıcı; APRS Log son 64 paket kalıcı. İzinli kişisel SMS hem Inbox hem Log'a düşebilen mevcut davranış; değiştirme. Unread LED, beep ve zarf yalnız gerçek Inbox okuması ile temizlenir; preview asla okundu saymaz.
- ACK standard APRS peer + ID eşleşmesi, Sent'te +/x durum. Duplicate bastırma farklı içerikli aynı ID'yi (ör. yeniden başlatılan göndericide ID 0,1) yanlışlıkla yutmamalı. Farklı SSID tam karşılaştırılır; tekrar alım gerekirse ACK'lenir.
- Inbox/Sent/Log listelerinde age: NOW, süreye göre m/h, restart öncesi kayıt OLD; sağ kenardan 1px hizalı. Sıralama ve kayıtların kalıcılığı korunmalıdır.

### UI
- F+MENU ekran başlığı APRS, sağ üstte ikinci küçük APRS etiketi yok. Ana seçenekler Inbox/Compose/Sent/APRS Log, sağ ikonlar; Drafts tamamen iptal, disket ikonu Log için. Eski Messenger/HEARD/Range Check/NoFSK işlev ve menü kısayolları APRS build'inde görünmemeli.
- Seçimli ekranlarda içerik üst kesik çizginin 1px altında; seçili çerçeve alt çizgiye değmesin. Tüm read/compose ekranlarında içerik 1px sonra; satırlar arasında en az 1px boşluk. Sayaçlar sağ üstte çizginin üstünde 1/N. Log listesi toplam sayı yerine 1/N gibi gösterim.
- Compose: önce ortalanmış büyük font TO: callsign-SSID alanı, geçerli adresle message body'ye geç; yazılan body büyük font, TO ve çağrı işaretinin tamamı küçük font. Reply gönderenden TO'yu doldurup direkt body edit açar. EXIT doğru geri döner; Draft etiketi/işlevi yok. 67 karakter APRS mesaj sınırı, geçersiz callsign ve FULL durumunda kilitlenme yok.
- Inbox/Sent read: To/From satırının tamamı küçük font, mesaj ekrana sığacak biçimde. Sol/sağ ile önceki/sonraki mesaj; sağ üstte sıra/toplam; doğru Reply/Resend. **Inbox'ta GeoNav istemiyor.**
- APRS Log read: başlık gönderen tam callsign+SSID; body'de göndereni tekrarlama. Küçük fontlu yapılandırılmış paket türü, uygun alanlar, simge, konum varsa küçük GeoNav benzeri kuzey-yukarı pusula, belirgin yön oku ve mesafe/bearing. Sol/sağ diğer kayıt; MENU Reply alıcıyı otomatik ayarlayıp body edit; yıldız RAW/structured geçiş; gerektiğinde RAW sayfalama. Konum varsa alt orta `1: GeoNav`: 1 ile aynı hedef koordinatla GeoNav overlay, EXIT ile tam aynı Log kaydına dön. Geonav tuş etiketi yalnız kullanılabiliyorken. Uzun paketlerin tam metni RAW'da kalır.
- Önizleme (`ApPrev` / doğru İngilizce kısaltma): OFF, ON NO BACKLIGHT ve ON BACKLIGHT. Yalnız boşta olan ana telsiz ekranında; RX/TX, menü, APRS UI, overlay, kilit, başka ekranlar açıkken çıkmasın. Mevcut açık ekranı zorla değiştirme. Tam gönderen callsign+SSID başlık, ID suffix'i (`{123`) metinde gösterme. Süre 8 sn; backlight seçimine göre ışık, bitince önceki normale dön. Tuş, PTT veya normal RX başlarsa hemen iptal.
- Preview konum/mesafe/istikamet ile hava durumu sıcaklık/nem/rüzgar/basınç gibi önemli değerler büyük ve kalın font; Log küçük font. Geometry ve semboller harici asset ile küçük pusula. Uzun gövde taşmamalı, alt satırlar üst üste gelmemeli.
- F uzun basış tuş kilidi/auto-lock APRS ekranlarında kullanıcıyı mahsur bırakmasın. Normal tuş kilidi davranışını sürdür veya APRS UI süresince güvenli şekilde engelle.

## Korunacak seçenekler ve alan sınırları
- v0.3.3 APRS preset `ENABLE_GOGUFW_APRS_CORE=ON`; devre dışı: eski Messenger/FSK resident, VOX, RF Log Lite, RXTX Log K5Viewer, K5Viewer, SetFont, AirCopy, Beam ve overlay Beam. Bağımsız overlay Broadcast FM ve diğer overlay uygulamalarını izinsiz kaldırma. Ana kaynak ağacında karşılaştırma için kalan eski fonksiyonlar olabilir; bunların APRS imajına linklenmemesini, menü ve CHIRP'te gösterilmemesini kontrol et. Gerçek derleme seçeneği `CMakePresets.json`; başka edition'ların seçeneklerine dokunma.
- Gönderilen v0.3.3: dahili FLASH 120792/120832 B (40 B boş), asset pack 16036/16384 B (348 B boş), RAM 14432/16384 B statik (1952 B stack/çalışma zamanı dahil kalan, gerçek stack payı testi gerekir). Package 136844 B. Bu sınırları aşma.
- `App/gogufw_storage.h` fiziksel harici adreslerin otoritesi:
  - eski FSK 0x1B2000–0x1B5FFF dokunulmaz;
  - APRS journal A/B 0x1B6000–0x1B9FFF: 2 × 8 KiB;
  - packet ring 0x1BA000–0x1C1FFF (64 kayıt);
  - guard 0x1C2000'dan itibaren; diğer asset/app/slot alanlarına taşma yasak.
  - v0.2.3 uyumlu journal magic 0x41505232, 144 B header, record magic 0x41505332, stride 128 B, body 92 B, order 88. Log APL1, header 22 B, stride 352 B. Ayrıntılar APRS-REBUILD.md.
- CHIRP: root'taki `GOGUFW_APRS_Messenger_v0.3.1_chirp_module.py` v0.3.3 ile uyumlu. UART/USB EEPROM virtual alias 0xF000 (128 B), fiziksel flash değildir. Exact readback, yanlış firmware/partial/invalid write engeli; profili power-safe journal ile kaydet. Kanal ABI, reserved offsets, side-key action ID, diğer edition'ların ayarlarını bozma. Eski NoFSK ve Messenger ayarlarını yeni CHIRP APRS ekranında göstermemeye dikkat et.

## Kaynak haritası
- `App/app/aprs/aprs_service.c`: resident RF/ADC/TIM2, hidden watch, TX/ACK ve notice/preview interrupt; `aprs_receive.inc`: filtre, mesaj, duplicate, kayıt, preview.
- `App/app/aprs/aprs_core.*`, `aprs_rx.*`, `aprs_watch.*`: protokol, RX sample feed, watch arbitration.
- `App/app/aprs/aprs_store.*`, `aprs_log.*`: profile, persistent SMS/packet ring, age, journal; `App/gogufw_storage.h`: harici harita.
- `App/app/aprs/aprs_ui.c`, `aprs_view.inc`, `aprs_view_assets.h`, `aprs_symbols.h`, `aprs_symbol_names.h`: menu/UI, decoded packet/RAW, symbol/compass. `App/ui/menu.c`, `App/ui/status.c`, `App/ui/main.c`: F4HWN entegrasyonu. `App/apps/geonav/`, `App/apps/aprsedit/`, `App/apps/aprsrx/`, `App/apps/app_overlay.c`: overlay paylaşımları.
- `tests/aprs/` ve `tests/aprs/view/`: host protokol, bellek, UI, CHIRP regresyonları; generator'ları güncelleyerek asset'leri yeniden üret.

## Mac üzerinde derleme ve test
Kullanıcının Mac'inde yerel toolchain'i incele; rastgele toolchain sürümünü zorla yükseltme. Son doğrulanmış Linux build xPack Arm GNU 15.2.1, CMake 4.5.1, Ninja ve Python 3 ile. Mac için aynı arm-none-eabi toolchain'i PATH'e koy; yerel kurulum gerekirse kullanıcıyla birlikte ayarla. Derleme:
```sh
arm-none-eabi-gcc --version
cmake --version
ninja --version
cmake --preset GOGUFW-aprs-baseline --fresh
cmake --build --preset GOGUFW-aprs-baseline
ASAN_OPTIONS=detect_leaks=0 python3 tests/aprs/run.py
sh tests/aprs/view/run-view-tests.sh
python3 tests/aprs/test_chirp_module.py
```
UI test script'i Linux `-no-pie` kullanıyor; macOS clang kabul etmezse platforma göre bu bayrağı koşullu yap, testin kendisini/sanitizer'ları kapatma. Mac üzerinde henüz bu komutlar çalıştırılmadı. Derleme çıktısı `build/GOGUFW-aprs-baseline/gogufw.aprs.0.3.3.bin`; `.image.bin` tek başına yükleme dosyası değildir. Pack doğrulaması `FWAT` trailer/CRC, FWA1 payload CRC ve ELF build ID, MultiBoot RAM stub izolasyonu. Yeni sürümde version/target/preset'i tutarlı değiştir.
v0.3.3 paket SHA256: `f2f29f2baa054df84a596f53a470d1a90bd9688ce7c5078dcfc56f29621426ed`. Farklı toolchain çıktı hash'ini/kullanımı değiştirebilir; yalnız hash farkıyla bozuk ilan etme.

## İlk iş / test beklentisi
1. Handoff branch HEAD (release commit'i ve önceki handoff geçmişi korunarak devir dokümanı ile release arşivi eklenmiştir) ve çalışma ağacını doğrula; Mac'in toolchain ve fiziksel proje konumunu bul. Bu devir dokümanı gerçek Git geçmişinin yerine geçmez.
2. v0.3.3'ü özellik değiştirmeden yeniden derle. Flash/RAM/asset ve host regresyon testlerini raporla. Cihaz testi alınmadan bütün özellikler donanımda çalışıyor deme.
3. Kullanıcının sonraki taleplerini mevcut fonksiyonlar üzerinde noktasal düzelt. Yeni ekranlar için gerçek 128×64 framebuffer render'larını, uzun metin, descender, tüm semboller, 16 pusula yönü, normal/boş/maximum/malformed packet, private filter, reboot/age, gerçek AX.25 ACK, interrupted write ve overlay/QTH testlerini koru.
4. Donanım test listesi: MultiBoot ilk kurulum/asset yükleme sonrası yeniden başlatmadan APRS RX (asset doğrulamada decoder yeniden başlatma dahil), private TA4CCG-6 → TA4CCG-3 (ID 0/1 tekrar da dahil), private+weather filtre kombinasyonu, ses/LED/zarf ve ACK, preview 8s ve erken iptal, menu/position kaydı, F1/F2 beacon, normal A/B ses ve PTT, RX overlay/kilit, PowerSave, Log 64 ve yeniden başlatma OLD, GeoNav return ve CHIRP upload/readback.

## Doğrulanmış release dosyaları
- `release/v0.3.3/` içinde derlenmiş MultiBoot BIN, ELF, MAP, derleme/test kayıtları ve SHA256 ile kaynak commit kimliği bulunur. Bunlar kaynak commit'inden alınmış çıktılardır; yeni kod düzenlemelerinden sonra yeniden üret. Mac'te derlemeden bu paket dosyasının değiştiğini varsayma.
