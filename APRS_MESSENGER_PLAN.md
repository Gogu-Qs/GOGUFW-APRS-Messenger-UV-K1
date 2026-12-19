# GOGUFW APRS Messenger — geliştirme planı

## Taban ve çalışma alanı

- Bağımsız kaynak ağacı: `GOGUFW-APRS-Messenger`.
- Taban: GOGUFW 5.1.0 / F4HWN 7.0.0, upstream main
  `f543e81df3cbf9d74f41f0332b0838949b3bbd83` (2026-12-12).
- Yeni yerel dal: `aprs-messenger`. Upstream push devre dışı.
- Hedef: UV-K1 / UV-K5 V3, PY32F071, BK4829, 118 KiB çalıştırılabilir flash,
  16 KiB RAM, 2 MiB harici flash. UV-K5 V1/V2 hedef değildir.
- `GOGUFW-aprs-baseline` önayarında özel FSK Messenger kapatıldı. AirCopy ve
  resident/overlay Beam kapalı. Eski FSK Messenger, HEARD, Range Check, Auto
  Check kaynakları bu önayarda derlenmez; karşılaştırma ve UI portu için
  mevcut kaynak ağacında tutulur. Ortak RF sürücüsü, analog ses işlevleri ve
  diğer ilgisiz GOGUFW işlevleri korunur.
- Bu ilk önayar sadece geliştirme tabanıdır: APRS çekirdeği kaynak listesine
  dahil, ancak henüz scheduler/radio/UI/kalıcı ayarlarla bağlanmadı. Linker
  kullanılmayan kısımları atabilir. Bu önayardan çıkan bir imaj yüklenmemelidir.
  Eski FSK 5.1.0 önayarı karşılaştırma için korunmuştur.

## Kullanıcı tarafından kararlaştırılan işlevler

1. Mevcut Messenger arayüzünün görsel yapısı, Inbox, Compose, Sent, Drafts,
   T9 editörü, Reply/Resend akışı korunur. FSK protokolü yerine standart
   Bell 202 AFSK 1200 baud / AX.25 UI üzerinden APRS SMS ve ACK/REJ kullanılır.
2. COMPOSE ekranında **TO:** (callsign ve SSID, ör. TA4CCG-6). REPLY alıcıyı
   gönderen üzerinden, RESEND eski kaydın alıcısından doldurur. APRS'nin
   67 karakteri desteklenir; gelen SMS'in tamamı bir okuma ekranına sığmalı.
3. HEARD, Range Check, Auto Check ve FSK paket/ACK/PING/PONG kodu kaldırılır.
   Messenger ana ekranına **APRS LOG** eklenir. Filtreyle seçilen paketler
   arka planda alınır, ham çerçeve ve metadata saklanır. Logda SMS de MSG
   tipiyle gösterilebilir; kişiye gelen SMS'ler Inbox'ta da vardır.
   Paket detay ve SMS okuma görünümü tek ekran hedefler; uzun ham paket
   fiziksel LCD kapasitesine sığmadığında tam ham veri saklanır ve ayrı
   detay sayfasından erişilir.
4. Ana menü eski Messenger ayarları yerine:
   - APRS ON/OFF
   - APRS FREQ (varsayılan 144.800 MHz; değiştirilebilir)
   - CALLSIGN, SSID (0–15)
   - ACK, BEEP, LED
   - APRS FILTER
   - APRS PATH, SYMBOL, COMMENT, POSITION
5. APRS BEACON yan tuş kısa/uzun basış işlevi olarak atanır. Tek eylemle
   kayıtlı konum/simge/yorum/callsign/SSID/path ve frekansla beacon gönderir.
   Mesaj gönderen bir firmware olarak konum DTI'si `=` kullanılır.
6. APRS RX sürekli resident görev olarak ana ekrandan bağımsız çalışır.
   APRS FREQ, Full Watch gibi ayrı gizli dinleme penceresi olur; A/B
   VFO listesinin parçası değildir ve C/D gibi seçilemez, görünen kanal
   değiştirilmez. İki ana VFO arasındaki Triple/Quad etiketi konumunda
   APRS etkin iken **APRS** gösterilir. Normal ses/PTT önceliği korunur.
7. A/B'ye ve APRS'ye aynı anda fiziksel RX yapılamaz. RF alıcısı sırayla
   izler; APRS sinyali/valid modem etkinliği görülünce çerçeve bitene kadar
   beklemesi, boşsa A/B'ye dönmesi gerekir. PTT/TX/config/çakışan overlay
   öncesinde APRS RF/ADC kaynağı serbest bırakılmalıdır. APRS dinleme
   durumunda A/B ses sinyalinin başı kaçabilir; bunu donanım testinde ölçeceğiz.

## Tasarım kararları / doğrulanacak noktalar

- Genel APRS Log filtresi: Position (Mic-E dahil), Message, Status, Weather,
  Telemetry, Object, Item, Query, Capabilities, Other. DTI tabanlı ilk
  sınıflandırma; konum içine gömülü weather/telemetry gibi alt türler
  ayrıntılı ayrıştırıcıyla sonraki aşamada ayırt edilebilir.
- Öneri: kendimize adreslenmiş SMS/ACK, genel log filtresinden bağımsızdır;
  APRS OFF iken hiçbir resident APRS işlemi çalışmaz. ACK yalnızca doğru
  addressee + peer + mesaj ID eşleşmesi ve normal TX policy ile çalışır.
  Tekrar alınan numaralı SMS yeniden ACK'lenebilir ancak Inbox'a tekrar
  kaydedilmemeli. Henüz ACK kuyruğu/retry uygulanmadı.
- Başlangıç profili: APRS OFF, çağrı işareti boş, ACK/BEEP/LED açık, tüm
  log filtreleri açık, DIRECT path, yaya simgesi. Kayıtlı konum olmadan
  beacon oluşturulmaz. Konum 13 digit ve N/S/E/W, yorum en fazla 89 ASCII.
  Kullanıcının path/SSID/konumu varsayılan olarak yüklenmez.
- 128×64 LCD: ana Messenger menüsünde 4 satır görünür; beşinci APRS LOG
  seçeneği için nav scroll. Mevcut ikonlar/fontlar korunur. TO alanı için
  mevcut T9 editörü ve callsign/SSID doğrulaması; mesaj ekranında 67
  karakter, standart 6×8 veya 3×5/4×6 küçük font ile tam gövde gösterimi.
  APRS Log satırlarında çağrı işareti+SSID, tür, yaş ve RSSI. Kendi SMS'leri
  bir tür olarak listelenebilir ve kişiye özel Inbox da ayrı kalır.
- Flash: eski Message Vault yalnız ilk iki 8 KiB bankını kullanıyor.
  `0x1B6000..0x1C1FFF` 48 KiB genişleme rezervi. Önerilen, mevcut eski
  SMS'lere/calibration/app/firmware assets alanına dokunmaksızın APRS SMS
  için yeni formatlı 2×8 KiB vault ve Log için 32 KiB dairesel kayıt alanı.
  Bu bölümleme şimdilik öneridir; gerçek Flash sürücüsüne bağlanmadı.
  32 KiB'de sektör başına 11 tam 330 B frame slotu ile tepe 88 slot,
  bir sektör dönerken daha az. Protokol çekirdeğinde gerçek fiziksel
  adres hardcode edilmedi; adapter yalnız doğrulanmış özel bölge almalı.
- RX: mevcut overlay Bell 202 çözücüsü PA4 ADC ve 9600 sample/s ile
  çalışıyor. Bloklayan overlay listen döngüsü resident olarak kopyalanmaz;
  tek örnek besleme + iki tamamlanmış paket kuyruğu kullanılır. Timer/ADC
  veya DMA adapter, battery ADC/overlay ownership ile koordineli olmalı.
  Flash programlama örnek interrupt'ı içinde yapılmaz.
- Watch: AP(RS) lane FullWatchAlternate'dan ayrı tutulur; mevcut A/B/C/D
  VFO seçme ve promote fonksiyonuna APRS eklenmez. Deneysel watch modeli
  150 ms minimum pencere, 80 ms sessiz tail, 4 s sert max; gerçek RF
  settle/preamble ve ses gecikmesi ölçülene kadar bunlar kilitli ayar değildir.

## İlk checkpoint: tamamlanan taşınabilir çekirdek

- `App/app/aprs/aprs_core.*`: callsign/SSID normalizasyonu, 67 karakter
  SMS çerçevesi, ACK/REJ ayrımı ve receipt eşleştirme, FCS/AX.25 doğrulama,
  paket türü ve filtre, beacon çerçevesi + profile modeli.
- `App/app/aprs/aprs_rx.*`: mevcut 3-slicer Bell 202 demodulatorun
  ekran döngüsünden bağımsız sample-feed/queue hali. Retune/gap reseti,
  kısa pencerede slicer kopyalarını ayıklama, overflow sayacı.
- `App/app/aprs/aprs_log.*`: NOR flash portuyla test edilen ham paket
  journal, checksum, commit marker, döngüsel sektör silme ve reboot/torn
  write recovery. Henüz telsizin PY25Q16 sürücüsüne bağlanmadı.
- `App/app/aprs/aprs_watch.*`: gizli APRS watch penceresi için
  donanımdan bağımsız ENTER/HOLD/LEAVE modeli. Full Watch entegrasyonu yok.
- `tests/aprs/run.py`: host C + ASan/UBSan, mevcut upstream sentetik
  AFSK RF modeli, doğrudan/iGate mesaj, yanlış SSID, bad FCS, position,
  status, ACK/REJ eşleştirme, beacon, flash wrap/recovery ve watchdog
  durumları. Telsizde RF veya ARM build testi yerine geçmez.

Host test:

```sh
# Bu çalışma ortamında ptrace nedeniyle LeakSanitizer kapalı; ASan/UBSan açık.
ASAN_OPTIONS=detect_leaks=0 python3 tests/aprs/run.py
```

Geliştirme önayarı (ARM toolchain gereklidir; flash etmeyin):

```sh
cmake --preset GOGUFW-aprs-baseline --fresh
cmake --build --preset GOGUFW-aprs-baseline
```

## Sonraki çalışma sırası

- [ ] ARM GNU Embedded + CMake/Ninja ile 5.1.0 ve FSK'sız baseline
  build; map üzerinden Flash/RAM farklarını ölç.
- [ ] Gerçek RF arbitration, 9.6 kHz timer/ADC capture, normal squelch/
  audio ve PowerSave/FullWatch/scan/PTT/VOX/overlay/test planı.
- [ ] Resident servis -> doğrulanmış paket -> Inbox veya Log;
  kalıcı APRS profile/store ve auto ACK, retry/backoff; TXLOCK ve frekans
  politikası, kanal meşgul, normal TX restore.
- [ ] Aynı Messenger UI'yi port et: TO, 67 karakter, APRS Log, tek
  ekran, Reply/Resend, Inbox/Sent/Drafts, unread, beep/LED.
- [ ] Ana ayarlar, APRS FILTER, APRS FREQ ve profile editor; eski
  side-key HEARD/Range action koduyla uyumlu ama yeni APRS Log eylemi,
  ayrı APRS Beacon action; CHIRP action ID/storage sürümü kontrolü.
- [ ] Ana ekran orta APRS etiketi ve gerçek watch aktifliği durumu.
- [ ] Cihaz testleri: zayıf sinyal/farklı twist, ses kanallarında
  gecikme, mesajların iki yönlü ACK'si, Beacon, power-save, yeniden
  başlatma, log dolumu ve FSK'sız release yapılabilirliği.

Henüz cihaz firmware'i derlenmedi, yüklenmedi veya GitHub'a push edilmedi.
