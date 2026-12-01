# PS2 Robot Araç — Sorunlar ve Çözümler

Bu dosya, PS2 Wifi.elf'de daha önce yaşanan sorunların tek kaydıdır. Amaç, aynı
sorunun yeniden ortaya çıkmamasıdır. Kurallar:

1. **Her yeni sorun buraya eklenir.** Belirtisi, kök nedeni, çözümü, kuralı ve
   kontrolü yazılır.
2. **Her sürümde şu komutlar geçmeden konsola yükleme yapılmaz:**
   - `tools/release_gate.py static`
   - `tools/release_gate.py emulator`
3. **Yüklemeyi `tools/deploy_release.py` yapar.** Önce konsolu kontrol eder
   (`pre`), yükleyip yeniden başlatır, sonra gamepad, TV çizimi, Wi-Fi, USB ve
   günlüğü denetler (`post`). `post` geçmezse önceki ELF otomatik olarak geri
   yüklenir.
4. Kontrolü otomatik yapılamayan maddeler (⚠) sürüm notunda elle doğrulanır.

Kaynak: ismail'in veritabanındaki mesajları, sürüm belgeleri (`docs/en/WIFI_04xx.md`)
ve kendi bulgularımız. Son güncelleme: 14.11.2026.

| No | Sorun | Kural | Otomatik kontrol |
|---|---|---|---|
| P-001 | Arka plan iş parçacığından modül (IRX) yükleme → donma, gamepad/ekran/Wi-Fi kaybı | IRX yalnız ana döngüden ve gerektiğinde yüklenir | `static`: iş parçacıklarından modül yükleyiciye çağrı yolu yok; `emulator`: kamera açılışta yüklenmiyor |
| P-002 | Emülatör testi röle hatasında durdu, gamepad testi hiç çalışmadı | Bilinen emülatör hatası testi durdurmaz; gamepad/video testleri zorunlu | `emulator` |
| P-003 | MC0 doldu (test dosyaları + ELF güncellemesi) | Teste MC0'a dosya yazılmaz; yükleme öncesi boş alan ≥ ELF + 16 KB; `.part` kalmaz | `pre`, `post` |
| P-004 | Sürüm yüklendi ama gamepad ve TV kontrol edilmedi | Her yüklemeden sonra gamepad + TV + Wi-Fi + USB kontrolü; başarısızsa geri al | `post` |
| P-005 | Hafıza kartı katmanı (libmc) iş parçacığı güvenli değil | Kart/USB yazma yalnız ana döngüde | `static` |
| P-006 | DMA ile önbellek tutarsızlığı (sıfırlanmış yığın tamponuna mcRead) | DMA tamponları hizalı; okumadan önce SyncDCache/InvalidDCache veya UNCACHED | ⚠ kod incelemesi |
| P-007 | Wi-Fi adaptörü takılıyken flaş bellek görünmedi | Açılışta USB listesi kontrol edilir | `post` (USB portları) |
| P-008 | Emülatörde röle kurtarma testi FAIL 3 | Bilinen emülatör kusuru; gerçek cihazla karıştırılmaz | `emulator` notu |
| P-009 | Sürüm numarası yanlış klasöre yazıldı (0.4.38 etiketi) | Mutlak yol; VERSION = wifi_version.h = Surum.txt | `static` |
| P-010 | Komut satırı kaçış hatası (`\n`, `\r\n` gerçek satır sonu oldu) | Kod yamaları betik dosyasıyla yapılır | ⚠ süreç |
| P-011 | Kamera USB 1.1 hattını aştı (bölücü 0x1f) | Varsayılan sensör saati 0x3f; aşılırsa otomatik yavaşlar | ⚠ canlı ölçüm |
| P-012 | IOP belleği küçük ve paylaşılıyor (kamera 160 KB ayırıyordu) | Kamera IRX'i yığın ayırmaz, 4 KB'tan büyük tampon tutmaz (tek istisna: mikrofon halkası 8 KB, 0.4.74; 1.272 KB boş ölçüldü) | `static`; `/camera/status` → `iopFreeKb` |
| P-013 | Gamepad bazen fiziksel çıkar-tak isteyebiliyor | DMA ilerlemesi izlenir, port yeniden açılır | `post` (`padTicks`, `padInitStage`) |
| P-014 | İki kaynak ağacı ayrıştı; 1 Kasım'daki dosya aktarım arayüzü 0.4.40'ta kayboldu | Her sürüm iki ağacın özelliklerini içerir | `static` |
| P-017 | Kamera PS2 açıkken sonradan takılınca Wi-Fi RPC zaman aşımı, gamepad yok, kart yazılamıyor (0.4.42) | İnceleniyor | ⚠ çıkar/tak testi |
| P-018 | Uzaktan yükleme sonrası yeniden başlatmada PS2 ağa dönmedi (0.4.44) | Uzaktan yüklemeden önce mevcut sürümün yeniden başlatmadan döndüğü doğrulanır; Release'te her zaman son sürüm (#3846) | ⚠ elle (gate eklenecek) |
| P-019 | 0.4.46: Wi-Fi yazılımı başlamayınca 3 sn sonra sürücü yeniden bağlandı → 5-10 sn sonra donma | Bekleyen USB kontrol isteği varken sürücü kapatılıp açılmaz; erken yeniden bağlama kaldırıldı (0.4.47) | ⚠ kod incelemesi |
| P-020 | usbd çıkarma düzeltmesiyle (0.4.45, 0.4.47) Wi-Fi başlamadı / şifre doğrulamada kaldı | Wi-Fi yolunu değiştiren düzeltme gerçek cihazda A/B denenmeden sürüme girmez | ⚠ fiziksel A/B |
| P-021 | Açılışta gamepad rastgele hiç açılmıyor (0.4.39-41, 0.4.48): TV siyah, L2+R2 çalışmıyor | Gamepad/video iş parçacıkları bütün açılış IOP modülleri yüklendikten sonra başlar; TV açılıştan itibaren açık | `static` |
| P-022 | Çeviri eksikken çeviri başlığı sessizce eski kaldı (node derleme yolunda yok) | Kapı, web/çeviri üretimini çalıştırır; eksik WIFI_TR metni FAIL | `static` |
| P-023 | Wi-Fi adaptörü "bekleniyor"da kaldı, ekranda neden yazmadı | USB durumu, kod ve görülen aygıtlar TV ve günlükte yazılır | ⚠ fiziksel |
| P-024 | Röle kartı takılı değilken röle sürücüsü her ~6 sn USB sürücü listesini yeniden kuruyordu → rastgele IOP donması (Wi-Fi bağlanınca) | Aygıt yoksa otomatik kurtarma yok; yalnız tanınmış röle kartı için port kurtarma | `static` + röle host testleri |
| P-025 | Wi-Fi firmware aşama 7 kod -6 (reg 0080=00030000): checksum bayrağı bekleme zaman aşımı | İndirme kapatılırken MCUFWDL bit 2 (W1C) geri yazılmaz | `static` (bringup modeli: geç + erken checksum) |
| P-026 | USB aygıtı çıkarılınca IOP çöküyor (donma, gamepad yok, kart yazılamıyor); 0.4.48 geri alması bunu geri getirdi | usbd emeklilik zamanlayıcısı serbest bırakılmış aygıtı okumaz; çağrı orijinaldeki gibi koşulsuz | `static` (usbd_endpoint_retire, eski kod segfault) |
| P-015 | Derleme yanlış yere teslim edildi | Teslim yeri her zaman `rtl8192cu-test\Release\Wifi.elf`; her sürüm `Derlemeler\Wifi-0-4-NN.elf` | `static` |

---

## P-001 — Arka planda modül yükleme: donma, gamepad / ekran / Wi-Fi kaybı

> **Düzeltme notu (14.11.2026):** 0.4.40 ve 0.4.41 bu kuralla yapıldı ama gerçek
> cihazda yine açılmadı. 0.4.39'un açılış sorununun kanıtlanmış nedeni P-016'dır
> (12 MiB statik tampon). P-001 bir güvenlik kuralı olarak kalır: 7.11'deki
> ps2-youtube donmasında kanıtlanmıştı. 0.4.39'da ayrıca etkisi olup olmadığı
> ölçülmedi.

- **Belirti:** 14.11.2026, 0.4.39 (#3815): açılışta TV'ye görüntü gelmiyor, gamepad
  algılanmıyor, PS2 ağa bağlanmıyor. Aynı kodun bir önceki derlemesi bir kez sorunsuz
  açılmıştı; yani belirti zamanlamaya bağlı. Daha önce 7.11.2026'da ps2-youtube
  projesinde de PS2 dondu ve gamepad tepki vermedi (#3274, #3283).
- **Kök neden:** `SifExecModuleBuffer` ile IRX yüklemesi bir arka plan iş
  parçacığından, açılış sırasında yapılıyordu. Aynı anda ana iş parçacığı Wi-Fi
  RPC'leri, pad iş parçacığı da `padInit`/`padPortOpen` yapıyordu. Modül yükleyici
  (loadfile + IOP heap RPC) birden çok iş parçacığından aynı anda kullanılmaya
  uygun değil. 0.4.39'da kamera iş parçacığı açılışta tam bunu yapıyordu.
- **Çözüm (0.4.40):**
  - Kamera açılışta hiç çalışmıyor.
  - İlk `/camera` isteğinde **ana döngü** (`cam_service`) IRX'i yüklüyor, RPC'ye
    beklemeden bağlanıyor ve ancak ondan sonra kamera iş parçacığını başlatıyor.
  - ps2-youtube'da çözüm modül kilidi ve arka plan günlüğünün kapatılmasıydı.
- **Kural:** IRX/modül yüklemesi (`SifExecModuleBuffer`, `SifLoadModule`,
  `SifIopReset`) yalnız ana iş parçacığında yapılır. Hiçbir iş parçacığı giriş
  fonksiyonundan (`control_thread`, `video_thread`, `pad_service_thread`,
  `cam_thread`, `job_worker`) bu çağrılara bir yol olamaz.
- **Kontrol:**
  - `release_gate.py static`, çağrı grafiğiyle bunu denetler. 0.4.39'daki hata
    geri konunca kontrolün FAIL verdiği denendi.
  - `emulator` ise `NATIVE_CAMERA_LOAD_TEST`'i çalıştırır: açılışta yükleme yok,
    ana döngüden yükleme var, gamepad çalışmaya devam ediyor.

## P-002 — Emülatör testi gamepad'i hiç denetlememiş

- **Belirti:** 0.4.38 ve 0.4.39'da `NATIVE_RELAY_RECOVERY_TEST FAIL 3` görüldü ve
  test orada durdu. Gamepad, video ve USB kurtarma testleri hiç çalışmadı; bu
  yüzden 0.4.39 hatası emülatörde yakalanmadı.
- **Kök neden:** Play! emülatörünün USBD taklidi 5 numaralı fonksiyonu
  (`sceUsbdUnregisterLdd`) uygulamıyor (ayrıntı `docs/en/WIFI_0438.md`). Bu bilinen
  emülatör kusuru testi durduruyordu.
- **Çözüm:** `tools/test-native-headless.cjs` artık `RTL_NATIVE_CONTINUE_AFTER_RELAY`
  ile derliyor. Röle hatası not olarak yazılıyor; sonraki testlerin hepsinin PASS
  vermesi zorunlu.
- **Kontrol:** `release_gate.py emulator`.

## P-003 — Hafıza kartı doldu

- **Belirti:** 14.11.2026'da kamera testi MC0'a fotoğraf ve video yazdı. Kart 0 KB
  boş kaldı ve ELF güncellemesi "507 Insufficient Storage" ile reddedildi. Ayrıca
  yarım kalan `WIFI.ELF.part` yeni yüklemeyi engelledi. ismail #3813:
  "PS2'nin hafıza kartını doldurmayın."
- **Kural:**
  - Testlerde MC0'a dosya yazılmaz; test çıktıları bilgisayara indirilir.
  - Yükleme öncesi MC0 boş alanı ≥ yeni ELF + 16 KB olmalı. Pay küçük tutuldu, çünkü
    yükleme sırasında kart dolarsa sunucu yüklemeyi iptal edip eski ELF'i korur
    (14.11.2026'da görüldü). Eski kural +64 KB idi.
  - `.part` dosyası kalmamalı.
  - `wifi.log` sınırı 568 KB'tır.
- **Kontrol:** `pre`; `post` (günlük yazma hatası yok).

## P-004 — Yüklemeden sonra gamepad ve ekran kontrol edilmedi

- **Belirti:** 0.4.39 yalnız "sürüm ağda cevap veriyor mu" diye bekleniyordu
  (#3815: "her yeni sürümde iş bittikten sonra gamepad ve ekran akışını kontrol
  edin").
- **Çözüm:** `release_gate.py post` şunları denetler:
  - **Gamepad:** iş parçacığı çalışıyor, port açık (`padInitStage` 4), bağlı,
    `padTicks` ilerliyor, en büyük boşluk 100 ms'nin altında.
  - **TV:** video iş parçacığı çalışıyor; `/?display=1` sonrası çizim sayacı
    (`videoDraws`) artıyor. Ekran kapalıysa test sonunda yeniden kapatılır.
  - **Ağ:** Wi-Fi bağlı.
  - **USB:** Wi-Fi adaptörü listede; bağlı her port tanımlanmış.
  - **Kart:** günlük yazımı ve MC0 boş alanı.

  Başarısızsa `deploy_release.py` önceki ELF'i geri yükler. Konsol ağa hiç
  dönmezse ismail'e TV'ye bakması ve yedek dosyanın yeri bildirilir.
- **Not:** `post` için gamepad takılı olmalı.

## P-005 — Kart erişimi iş parçacığı güvenli değil

- **Kural:** `wifi_files_native.c` paylaşılan statik tampon ve libmc'nin tek istek
  modelini kullanır. Kart/USB yazma (kamera kayıtları dahil) yalnız ana döngüde
  (`cam_tick`, dosya servisi) yapılır.
- **Kontrol:** `static` (`cam_thread` dosya işlemi yapmıyor).

## P-006 — DMA / önbellek tutarlılığı

- **Belirti:** 7.11.2026, ps2-youtube: anahtar dosyası sıfırlanmış bir yığın
  tamponuna `mcRead` ile okunuyordu; önbellekte kalan eski satırlar okunan veriyi
  bozabilirdi (#3370).
- **Kural:**
  - DMA alan tamponları 64 bayt hizalıdır.
  - Okumadan önce `SyncDCache`/`InvalidDCache` yapılır ya da `UNCACHED_SEG` kullanılır.
  - Kamera RPC alımlarından sonra `InvalidDCache` çağrılır.

## P-007 — USB aygıtları birbirini etkileyebilir

- **Belirti:** 7.11.2026 (#3338): Wi-Fi adaptörü takılıyken uLaunchELF flaş belleği
  görmedi; adaptör çıkarılınca gördü.
- **Kural:** Her sürümden sonra USB listesi ve kök port durumları okunur. Yeni bir USB
  aygıtı (kamera, röle kartı, flaş) eklendiğinde Wi-Fi'nin bağlı kaldığı denetlenir.
- **Kontrol:** `post`.

## P-008 — Emülatörde röle kurtarma testi (bilinen)

- `NATIVE_RELAY_RECOVERY_TEST FAIL 3` Play! taklidindeki eksik 5 numaralı fonksiyondan
  gelir, sürücüden değil. Gerçek cihazda röle kurtarması ayrıca denenmelidir (⚠).

## P-009 — Sürüm numarası karışıklığı

- **Belirti:** 14.11.2026'da `VERSION` dosyası PowerShell'de göreli yolla yazıldı ve
  `C:\Projeler\Ortak_Veritabani` klasörüne düştü. Kamera sürümü bu yüzden "0.4.38"
  etiketiyle derlendi.
- **Kural:** Dosyalar mutlak yolla yazılır. `VERSION`, `include/wifi_version.h` ve
  `Release/Surum.txt` aynı olmalı.
- **Kontrol:** `static`.

## P-010 — Komut satırında kaçış hataları

- **Belirti:** Bash heredoc ve satır içi Python içinde `\n`, `\r\n` gerçek satır
  sonuna dönüştü; C kaynağı bozuldu (birkaç kez).
- **Kural:** Kaynak kod yamaları ayrı bir `.py` betik dosyasıyla, ham dizgilerle
  yapılır; sonra `git diff --stat` ile yalnız beklenen satırların değiştiği
  denetlenir.

## P-011 — Kamera USB 1.1 hattını aşıyor

- **Belirti:** Sensör saati 0x1f'de (yaklaşık 4,7 kare/sn ham) kareler eksik geldi;
  0x3f'de (yaklaşık 2,3 kare/sn) temiz.
- **Kural:** Varsayılan değer 0x3f. Kısa kareler art arda gelirse bölücü otomatik
  büyür. `/camera/divider` ile denenebilir.

## P-012 — IOP belleği

> **Ölçüm (14.11.2026, gerçek PS2, 0.4.42):** Kamera sürücüsü yüklüyken IOP'ta
> 1.272 KB boş bellek var. Bu yüzden 0.4.39'daki 160 KB'lık ayırma açılış
> sorununun nedeni değildi. Kural yine de geçerli: IOP belleği paylaşılıyor.

- **Belirti:** 0.4.39 kamera IRX'i açılışta 160 KB IOP belleği ayırıyordu. Gerçek
  konsolda IOP 2 MB'tır ve Wi-Fi, pad, röle, kart ve USB modülleriyle paylaşılır;
  emülatör ROM modüllerini taklit ettiği için ölçüm gerçeği göstermez.
- **Çözüm (0.4.40):** Kamera IRX'i yalnız 2 KB'lık bir aktarma tamponu tutar; kare
  EE'de birleştirilir (`src/cam_frame.c`).
- **Kontrol:**
  - `static`.
  - Gerçek cihazda `/camera/status` → `iopFreeKb` ile ölçülür (⚠ 0.4.40 cihazda
    henüz ölçülmedi).

## P-013 — Gamepad DMA akışı durabiliyor

- **Belirti:** Geliştirme sırasında gamepad'in fiziksel olarak çıkarılıp takılması
  gerekti (`docs/en/WIFI_VALIDATION.md`).
- **Çözüm:** DMA ilerlemesi izlenir; 3 sn akış yoksa port kapatılıp yeniden açılır.
- **Kontrol:** `post` (`padTicks`, `padInitStage`, `padConnected`).

## P-014 — İki kaynak ağacı birbirinden ayrıldı

- **Belirti:** 14.11.2026: kamera çalışması `C:\ps2dev\projeler\role\wifi`
  (0.4.37 + röle 0.4.38) üzerinde yapıldı. `C:\ps2dev\projeler\rtl8192cu-test`'teki
  0.4.38 (1 Kasım) ise 0.4.37'ye dosya aktarım ilerleme arayüzünü (`web/files.js`)
  eklemişti. Bu arayüz 0.4.40'ta yoktu.
- **Çözüm (0.4.41):** 1 Kasım değişiklikleri ortak taban 0.4.37'ye göre üç yönlü
  birleştirildi. Röle sürücüsündeki farklar yalnız satır sonuydu.
- **Kural:** Yeni bir sürüme başlamadan önce iki ağaç ortak tabana göre karşılaştırılır
  (`diff --strip-trailing-cr`). Eksik özellik varsa önce birleştirilir.
- **Kontrol:** `static` (dosya arayüzü ve kamera sayfası mevcut).

## P-015 — Teslim yeri ve sürüm arşivi

- **Kural (ismail #3819, #3821):**
  - Kullanıcıya teslim edilen derleme her zaman
    `C:\ps2dev\projeler\rtl8192cu-test\Release\Wifi.elf` dosyasıdır; `Surum.txt` ve
    `SHA256SUMS` de güncellenir.
  - Her sürüm ayrıca `C:\ps2dev\projeler\rtl8192cu-test\Derlemeler\Wifi-0-4-NN.elf`
    olarak saklanır.

  `role\wifi\build.ps1` bunu her derlemede kendiliğinden yapar. `Release`
  içindeki özel dosyalara (`Wifi.seed`, `bilinenaglar.csv`) dokunulmaz.
- **Kontrol:** `static`.

## P-016 — Kamera video tamponu açılış bellek alanını büyüttü

- **Belirti:** 0.4.41 gerçek PS2 üzerinde gamepad, TV ve ağ vermeden kaldı.
- **Bulgu:** ELF yükleme segmenti 0.4.37'de yaklaşık 1,50 MiB iken 0.4.41'de
  14,05 MiB. 12 MiB AVI tamponu kayıt olmasa da statik olarak ayrılıyordu.
- **Düzeltme (0.4.42):** AVI tamponu yalnız kayıt komutu kabul edildiğinde,
  hizalı olarak ayrılır. Bellek yetersizse kayıt isteği hata verir.
  Başlangıç segmenti yaklaşık 2,05 MiB.
- **Fiziksel doğrulama (14.11.2026 13:40, Claude):** 0.4.42 gerçek PS2'de açıldı.
  - `release_gate.py post` 13/13 geçti: gamepad, TV çizimi, Wi-Fi, iki USB aygıtı,
    günlük ve kart alanı.
  - Kamera önceden takılıyken canlı görüntü yaklaşık 2,4 kare/sn geldi; gamepad
    ve Wi-Fi bu sırada çalışmaya devam etti.
  - 0.4.39–0.4.41 açılış sorununun kanıtlanan nedeni bu maddedir (P-016).
- **Kontrol:** `static`, toplam ELF yükleme segmentini 4 MiB sürüm
  sınırıyla denetler. Sınır bir PS2 donanım limiti değildir.

## P-017 — Kamerayı sonradan takınca donma (İNCELENİYOR)

- **0.4.45 adayı:** USB sürücüsü uç noktayı ayırırken `m_correspDevice`
  alanını temizliyordu. Ertelenmiş temizlik bu NULL işaretçiyi hız bilgisi
  için okuyordu. Artık zamanlayıcı OHCI uç noktasındaki hız bitini kullanıyor
  ve bant genişliği hesabını yalnız interrupt uç noktalarına uyguluyor.
  `tests/usbd_endpoint_retire.c` gerçek ayırma ve zamanlayıcı kodunu çağırır.
  Konsolda kamera ve Wi-Fi adaptörü ayrı ayrı takılıp çıkarılarak doğrulanacak.
- **Belirti:** 14.11.2026, 0.4.42 (#3828, #3834, `rtl8192cu-test\hata.jpg`).
  Kamera sayfası açıkken kamera PS2'ye takıldı. TV'de şunlar yazdı: "Wi-Fi RPC zaman
  aşımı cmd=7", "GAMEPAD YOK", hafıza kartına yazılamıyor. Sonra hiçbir tuş yanıt
  vermedi.
- **Bilinen:**
  - Aynı sürümde kamera açılıştan önce takılıysa her şey çalışıyor
    (`post` 13/13, canlı görüntü).
  - Belirtiler hem USB'de (Wi-Fi) hem SIO2'de (gamepad, hafıza kartı) görülüyor.
    Yani IOP genel olarak durmuş ya da güç düşmüş olabilir.
- **Olası nedenler (ölçülecek):**
  - PS3 Eye 500 mA çekiyor. Sıcak takmada ani akım USB hattında gerilim düşüşü
    yapıp Wi-Fi adaptörünü sıfırlıyor olabilir.
  - Kamera sürücüsünün bağlanma (connect/config) yolunda IOP kilitleniyor olabilir.
- **Ölçüm yöntemi:** `tools/health_monitor.py IP SANİYE çıktı.csv` her saniye
  gamepad, Wi-Fi, USB portları ve kamera durumunu kaydeder. Çıkar/tak anı bu
  kayıtta görülür.

## P-018 — Uzaktan yüklemeden sonra PS2 ağa geri dönmedi (İNCELENİYOR)

- **Belirti:** 14.11.2026 13:55. 0.4.44 (0.4.43 tak-çıkar takibi + dikey çevirme)
  tüm kontrollerden geçti: static 16/16, emulator 9/9, pre 4/4. Karta CRC ile
  doğrulanarak yazıldı. Uzaktan yeniden başlatmadan sonra PS2 ağa dönmedi (MAC ARP'ta
  da yok). Otomatik geri alma ağ olmadığı için yapılamadı.
- **Bilinen:**
  - 0.4.42 ile 0.4.44'ün yükleme segmenti aynı (2,06 MiB), yani P-016 tekrar etmedi.
  - 0.4.42'yi ismail elle (USB/uLaunchELF) başlatmıştı. Yeniden başlatmanın ve
    Free McBoot otomatik açılışının o sırada çalıştığı doğrulanmamıştı.
- **Kural:**
  1. Uzaktan yüklemeden önce mevcut sürüm bir kez uzaktan yeniden başlatılır ve
     ağa döndüğü görülür. Böylece açılış yolu ile yeni sürüm ayrı ayrı sınanır.
  2. ~~Doğrulanmamış sürüm Release'e konmaz~~ — ismail #3846 ile kaldırıldı:
     `Release\Wifi.elf`'te HER ZAMAN son sürüm durur. Fiziksel doğrulama durumu
     sürüm raporunda yazılır; çalıştığı bilinen sürümler `Derlemeler`'de saklanır.

## P-019 — Wi-Fi yazılımı başlamayınca erken yeniden bağlama donduruyor

- **Belirti:** 14.11.2026 19:34, 0.4.46 (#3854). Açılışta TV geliyor, 5-10 sn sonra
  gamepad ve ağ dahil her şey donuyor.
- **Neden:** 0.4.46, Wi-Fi yazılımı (firmware) başlamazsa 3 sn sonra USB Wi-Fi
  sürücüsünü kapatıp yeniden bağlıyordu.
  - Varsayılan kontrol ucunun ClosePipe çağrısı sürücüde hiçbir şey yapmıyor ve
    UnregisterLdd bu ucu yerinde bırakıyor.
  - Bu yüzden süresi dolmuş bir kontrol isteği hâlâ bekliyorken tampon serbest
    kalıyor ve IOP bozuluyor.
  - Bulgu ChatGPT'nin; Claude kodda doğruladı.
- **Düzeltme (0.4.47):** Erken yeniden bağlama kaldırıldı. Firmware hata ayrıntısı
  (aşama, kod, register) TV'de ve günlükte kalıyor. Kurtarma 0.4.42'deki normal
  30 sn yolunda.
- **İkili karşılaştırma** (`tools/elf_compare.py`):
  - 0.4.42 → 0.4.44 arasında yalnız kamera IRX'i değişti.
  - 0.4.44 → 0.4.45 arasında yalnız usbd IRX'i değişti.
  - 0.4.45 → 0.4.46 arasında yalnız EE kodu (bu yeniden bağlama) değişti.
  - Wi-Fi IRX'i bütün sürümlerde aynı.
  - 0.4.47, 0.4.42'den yalnız kamera IRX'i ve usbd çıkarma düzeltmesiyle ayrılıyor.
  - `Derlemeler\Wifi-0-4-47-eski-usbd.elf` ise 0.4.42'den yalnız kamera IRX'iyle
    ayrılıyor (karşılaştırma için).
- **Açık soru:** 0.4.44 ve 0.4.45'teki "Wi-Fi algılanmadı / başlatılamadı"
  durumları. 0.4.44'te USB değişikliği yoktu; çöküşten sonra güç kesilmeden yeniden
  başlatmanın adaptörü takılı bırakmış olması olası. Fiziksel test ile ayrılacak.

## P-020 — usbd düzeltmesi ile Wi-Fi başlamadı (geri alındı)

- **Gözlem (14.11.2026):**
  - 0.4.42 ve 0.4.44'te eski usbd vardı; Wi-Fi bağlandı.
  - 0.4.45'te yeni usbd vardı; Wi-Fi yazılımı her seferinde başlamadı.
  - 0.4.47'de yeni usbd vardı; "Ağ şifresi doğrulanıyor"da kaldı, gamepad ve TV
    çalıştı.
  - Kod okumasında yeni usbd'nin Wi-Fi'yi neden bozduğu bulunamadı. Fark, kontrol ve
    bulk uçlarında `removeEndpointFromQueue`'nun artık çağrılmaması ve hız bayrağının
    ED'den okunması. Ama gözlem 4'te 4 tutarlı.
- **Karar (0.4.48):** usbd, 0.4.42 ile bayt bayt aynı hale getirildi. 0.4.48'in
  0.4.42'den tek modül farkı kamera IRX'idir.
  - Bunun bedeli: aygıt çıkarılınca oluşan IOP çökmesi geri geldi.
  - Önlem: kamera PS2 açılmadan önce takılır, çalışırken hiçbir USB aygıtı
    çıkarılmaz.
- **Sonraki adım:**
  - Eski davranışı birebir koruyan bir düzeltme yapılacak: hız bayrağı uç açılırken
    saklanır, `removeEndpointFromQueue` koşulsuz çağrılır.
  - Gerçek PS2'de A/B denenecek: Wi-Fi bağlanıyor mu, tak-çıkar çöküyor mu?
  - Eski düzeltme `scratchpad endpoint.0445fix.c` ve `tests/usbd_endpoint_retire.c`
    içinde duruyor.

## P-021 — Açılışta gamepad rastgele açılmıyor

- **Belirti:**
  - 0.4.39, 0.4.40, 0.4.41 ve 0.4.48'de TV görüntüsü yok ve gamepad tepkisiz;
    0.4.48'de ağ da yok.
  - Aynı kod ailesinden 0.4.42, 0.4.44 ve 0.4.47'de gamepad çalıştı.
  - 0.4.47 → 0.4.48 farkı yalnız usbd; 0.4.42 → 0.4.48 farkı yalnız kamera
    modülü. Yani belirti tek bir değişikliğe bağlı değil, zamanlamaya bağlı.
- **Kod bulgusu:**
  - `control_start()`, gamepad iş parçacığını açılışta erkenden başlatıyordu.
  - Bu iş parçacığı `padInit`/`padPortOpen` RPC'lerini çalıştırırken ana iş
    parçacığı aynı anda XMCMAN/XMCSERV yüklüyor, `mcInit` yapıyor, röle IRX'ini
    ve gerekirse USB depolama modüllerini yüklüyordu.
  - Gamepad ve hafıza kartı aynı SIO2 sürücüsünü paylaşıyor.
  - Bu, 7.11'deki ps2-youtube donmasıyla aynı sınıf bir sorun (P-001):
    eşzamanlı modül yükleme ile başka iş parçacığındaki RPC.
- **Düzeltme (0.4.49):**
  - Bütün açılış modülleri yüklenip kart hazırlandıktan sonra gamepad/video
    iş parçacıkları başlıyor.
  - TV çıkışı açılıştan itibaren hep açık; kapatma şimdilik devre dışı
    (ismail #3869). Böylece gamepad çalışmasa da ekranda durum görülür.
- **Kontrol:** `static` sırayı ve TV'nin açık başladığını denetler. ⚠ Gerçek cihazda
  birden fazla açılışla doğrulanacak.

## P-022 — Eksik çeviri, çeviri başlığını sessizce eski bıraktı

- **Belirti:** 0.4.46'daki iki firmware mesajının çevirisi yoktu.
  `build-web-assets.cjs` hata verdi; `make` içinde `node` bulunmadığı için
  `wifi_i18n.h` yeniden üretilmedi ve derleme eski başlıkla devam etti (0.4.46–0.4.49).
- **Kural:** `release_gate.py static`, üreticiyi doğrudan çalıştırır; hata
  verirse kapı FAIL verir.

## P-023 — Wi-Fi adaptörü "bekleniyor"da kalıyor (İNCELENİYOR)

- **Belirti:** 0.4.49 (#3875): sürücü yüklendi ama adaptör bulunamadı. Çıkar-tak,
  yeniden başlatma ve USB hub denendi, sonuç değişmedi.
- **Bilinen:** 0.4.48–0.4.50'nin Wi-Fi ve usbd modülleri, bağlanan 0.4.42 ile bayt
  bayt aynı.
- **0.4.50:** TV ve günlükte artık şunlar yazıyor: bekleniyor + görülen USB
  aygıtları (VID:PID), hiç aygıt yanıt vermedi, yapılandırılıyor (kod) ve kurulum
  başarısız (durum, kod, tanımlayıcı).
- **Ayırma:**
  - Aynı adaptörle 0.4.37 de bulamıyorsa, ya da adaptör PC'de görünmüyorsa:
    donanım.
  - 0.4.37 buluyorsa: EE açılış farkı.

## P-024 — Röle kartı yokken her 6 saniyede USB sürücü yeniden bağlama

- **Kanıt:** ismail'in hafıza kartından aldığı `wifi.log`.
  - 0.4.37'den beri her açılışta "Relay port recovery attempt: board=none" satırı
    ~6 sn'de bir artıyor. Bir oturumda 475 kez görüldü.
  - Son açılışlar 13. saniyede, yani ikinci denemeden hemen sonra kesiliyor.
    Bu ismail'in "ağa bağlandıktan hemen sonra donuyor" gözlemiyle örtüşüyor.
  - 0.4.37 öncesi açılışlarda bu satır hiç yok.
- **Neden:**
  - `seda_relay_irx.c` GET_STATUS içinde röle hazır değilse 20 sorguda bir
    RECOVER yapılıyordu.
  - Aygıt hiç yoksa (`dev_id<0`) port sıfırlama atlanıp doğrudan
    `sceUsbdUnregisterLdd` + 1 sn + `sceUsbdRegisterLdd` çalışıyordu.
  - Bu, USBD sürücü listesini Wi-Fi sürücüsü veri taşırken değiştiriyor ve IOP'ta
    rastgele bir yarış oluşturuyor.
  - Play! emülatörü Unregister'ı (export 5) uygulamadığı için emülatörde
    görülemiyor (P-008).
  - Bu ayrıca 31.10 kuralına aykırıydı: "yalnız kimliği doğrulanan röle yaprağı
    için kurtarma".
- **Düzeltme (0.4.51):** Röle aygıtı yoksa otomatik kurtarma yapılmaz. Sonradan
  takılan röleyi USBD zaten kendisi tanıtır. El ile kurtarma (`/relay/recover`)
  duruyor.
- **Kontrol:** `static`, korumayı arar ve `relay_lifecycle` ile `relay_dct` host
  testlerini çalıştırır. Lifecycle testi eski davranışı (300 sorguda 15 yeniden
  bağlama) bekliyordu; artık 0 bekliyor.
- **Not:** Bugünkü "rastgele" donmaların (sürümden bağımsız) en güçlü açıklaması
  budur. ⚠ Gerçek cihazda uzun süre çalıştırarak doğrulanacak.

## P-025 — Firmware checksum bayrağı indirme kapatılırken siliniyordu

- **Belirti:** 14.11.2026 21:34 (#3892), 0.4.51. Yedi denemenin hepsi
  "firmware çalışıyor"da durdu: aşama 7, kod -6, reg 0080, değer 00030000.
- **Neden (ChatGPT buldu, Claude doğruladı):**
  - MCUFWDL bit 2 (checksum raporu) bire yazılınca silinen (W1C) bir bit. İndirme
    başında aynı yolla temizliyoruz (`modify(0x0080,0,4)`).
  - Yonga checksum'u son firmware baytıyla birlikte hazırlarsa, indirmeyi kapatan
    oku-değiştir-yaz işlemi o 1'i geri yazıp bayrağı siliyor ve bekleme zaman
    aşımına düşüyor.
  - Zamanlamaya bağlı olduğu için bugün bazen çalıştı, bazen çalışmadı.
- **Düzeltme (0.4.52):** `src/rtl_bringup.c`'de indirme kapatılırken bit 2'ye 0
  yazılır. Bu, her iki donanım davranışında da güvenli.
- **Test:** `tests/bringup.c` artık iki modeli de sınar: geç checksum (eski) ve son
  baytta checksum (yeni). Eski kod yeni modelde 69. satırda FAIL veriyor, yeni kod
  ikisini de geçiyor (1.428.113 kontrol). `release_gate.py static`,
  `tests/bringup.cjs`'i (IOP boot yaşam döngüsü dahil) çalıştırır.

## P-026 — USB çıkarınca IOP çökmesi (P-020'deki geri almanın düzeltilmesi)

- **Belirti:** 0.4.53 (#3907): donma, "günlük hafıza kartına yazılamıyor" ve
  gamepad yok. hata.jpg'deki tabloyla aynı.
  - ismail firmware hatasından sonra Wi-Fi adaptörünü her seferinde çıkarıp takıyor.
  - 0.4.48'de usbd düzeltmesi geri alınmıştı (P-020), bu yüzden her çıkarma IOP'u
    çökertebiliyordu.
- **P-020'nin düzeltilmesi:**
  - Firmware aşama 7 hatası eski usbd ile de oldu (0.4.51/0.4.52), Wi-Fi kodu
    GitHub 0.4.37 ile aynı. Yani "usbd düzeltmesi Wi-Fi'yi bozuyor" bağlantısı
    çürüdü.
  - Geri alma yanlıştı; gerçek kazanç olan çökme düzeltmesini kaybettirdi.
- **Düzeltme (0.4.54):**
  - Orijinal PS2SDK davranışı korunuyor: `removeEndpointFromQueue` her tür için
    koşulsuz çağrılıyor. Bulk ve kontrol uçları eski interrupt alanlarını taşıyabiliyor;
    0.4.37 de böyle çalışıyordu.
  - Tek fark: hız bayrağı, serbest bırakılmış olabilecek aygıttan değil, ucun
    kendi OHCI tanımlayıcısından okunuyor.
- **Kontrol:** `tests/usbd_endpoint_retire.c` gate'te. Orijinal kod segfault veriyor,
  düzeltilmiş kod geçiyor.

## P-027 — Canlı görüntü FPS düşük: web sunucusu dur-bekle TCP (0.4.56)

- **Belirti (#3917):** Canlı görüntü yaklaşık 2 kare/sn. 11 KB kare 0,53–0,68 sn'de
  iniyordu (yaklaşık 17–20 KB/sn).
- **Neden:** `rtl_http.c` her veri paketinden sonra ACK bekliyordu (pencere 1).
- **Düzeltme (0.4.56):**
  - Yanıt verisi go-back-N kayan pencereyle gidiyor; havada en çok
    `RTL_HTTP_WINDOW_SEGMENTS`=6 paket var.
  - Yığılmalı ACK kabul ediliyor.
  - Zaman aşımı 300 ms × 2^n; 6 denemeden sonra bağlantı kapanıyor.
  - Diğer TCP durumları eski yolu kullanmaya devam ediyor.
- **Kontrol:** Gate'te P-027 kuralı. `tests/http.c` + `tests/http_host.c` şunları
  denetliyor: pencere sınırı, kayıp paket kurtarma, sayfanın birebir aynı gelmesi,
  ACK'yi geciktiren istemci.
- **Durum:** ismail 15.11.2026'da gerçek PS2'de doğruladı (#3933/#3943): 3,5–4,5 kare/sn.

## P-028 — deploy_release.py uzaktan yeniden başlatmadan sonra PS2 ağa dönmüyor

- **Belirti:** 0.4.56 (14:40) ve 0.4.57 (15:20) yüklemelerinin ikisinde de
  dosya doğrulandı ve `systemAction: restart` kabul edildi. Ama PS2 ağa
  dönmedi; ping yok. 0.4.56 ancak ismail elle müdahale edince çalıştı.
- **Neden:** Henüz bilinmiyor. Olasılıklar: yeniden başlatma yolu (ELF yeniden
  yükleme) USB/Wi-Fi aygıtını temiz bırakmıyor olabilir, ya da firmware aşama 7
  sorunu tekrarlıyor olabilir.
- **Yapılacak:** TV'deki ekran ve `mc0:/Wifi` günlüğü okunacak. Sorun çözülene
  kadar her uzaktan yüklemeden sonra ismail'den kapat-aç istenecek.

## P-029 — Ses aktarımı görüntüyü ve röleyi yavaşlatmamalı (0.4.60, ismail #3960)

- **İstek:** Kalite önemli değil. Ses web panelinden açılıp kapanabilmeli.
  Kapalıyken USB, Wi-Fi ve video hiç etkilenmemeli.
- **Tasarım:**
  - Mikrofon yalnız "Ses" butonuna basılınca açılıyor. IOP USB arayüz 2/alt 1'i
    seçiyor, izokron 0x84 ucunda 2×8 kare kuyruğa alıyor.
  - IOP 16 kHz'i 8 kHz'e indirip mu-law'a çeviriyor (8 KB/sn). Tampon 4 KB
    (P-012 sınırı).
  - EE 100 ms'de bir okuyor. Tarayıcı 250 ms'de bir `/camera/audio.raw` çekiyor.
  - Tarayıcı 5 sn çekmezse EE mikrofonu kapatıyor. EE 5 sn sormazsa IOP da
    kapatıyor; arayüz alt 0'a dönüyor.
  - Kamera çıkarılınca uç ve kuyruk düşüyor (eye_disconnect).
- **0.4.60 hatası:** Ses açılınca veri gelmedi ve kamera dondu.
  - Neden: Tanımlayıcı 40 bayt diyor ama kamera daha büyük paket yolluyor. Bütün
    paketler CC=8 (veri taşması) ile döndü.
  - Boş dönen istekler usbd geri çağırma iş parçacığını meşgul edip kameranın
    USB tamamlamalarını geciktirdi.
- **Düzeltme:**
  - 0.4.61: 32 boş istekten sonra ses kendini kapatır (hata -3); SET_CUR kaldırıldı.
  - 0.4.62: Uç 256 bayt paketle açılıyor.
  - Gerçek paket 64 bayt, CC=9 (kısa paket, normal).
  - Kanallar karıştırılıp 8 kHz mu-law'a çevriliyor.
- **Kontrol:**
  - Gate'te P-029 kuralı var.
  - `tools/audio_probe.py` gerçek PS2'de PASS verdi (0.4.62, ChatGPT #3979):
    25.400 paket, 0 bozuk.
  - Ses açıkken kamera kareleri ilerledi. Kapatınca 3/3 yeni kare geldi.
- **Not:** TV'deki cızırtı ses kapalıyken de var (ismail #3974). Bu sesle ilgili
  değil.

## P-030 — Kamera adres almadan sürücüsü yüklenince donma (0.4.65)

- **Belirti:**
  - 0.4.58 (#3954) ve 0.4.64'te (#3987/#3988) ilk `/camera/...` isteğinden hemen
    sonra konsol ağdan düştü.
  - TV'de "Günlük hafıza kartına yazılamıyor" çıktı (kart RPC'si yanıt vermiyor).
  - O sırada kamera doğrudan PS2 port 2'deydi ve adres alamamıştı (aşama 2, kod 5,
    SET_ADDRESS yanıtsız).
- **Neden (olası, kanıtlanmadı):** `/camera/status` bile `cam_wanted=1` yapıyordu.
  `cam_service()` sürücüyü, kamera USB'de hazır olmadan senkron yüklüyordu.
- **Düzeltme (ChatGPT önerisi, #3992):**
  - IRX yalnız önbellekli USB envanterinde (5 sn'de bir yenileniyor) 1415:2000
    tam numaralandırılmış görünürse yükleniyor.
  - Kamera sonradan takılırsa en geç 5 sn içinde yükleniyor, yani tak-çalıştır
    korunuyor.
  - Web, kamera yokken "PS3 Eye kamerasını takın" gösteriyor (`usbSeen`).
- **Kontrol:**
  - Gate P-030 kuralı.
  - Emülatörde `NATIVE_CAMERA_GATE_TEST`: kamera yokken yükleme yok.
  - Sahte envanterle `NATIVE_CAMERA_LOAD_TEST` yine geçiyor.
- **Açık:** Kameranın doğrudan portta adres alamaması büyük ihtimalle güç
  yetersizliği. Günlük dosyasıyla doğrulanacak.

## P-031 — Video kaydında ses yok; kayıt FPS'i canlıdan düşük görünüyor (0.4.67, ismail #4005)

- **Ses:**
  - Kayıt artık ikinci akış taşıyor: 8 kHz mono mu-law (WAVE_FORMAT_MULAW).
  - Her kareden sonra o ana kadar biriken ses '01wb' parçası olarak yazılıyor.
  - Kayıt sürerken mikrofon, paneldeki ses butonundan bağımsız açık kalıyor.
  - Duraklatılan sürenin sesi atılıyor.
  - Başlık 224'ten 328 bayta çıktı (CAM_AVI_HEADER).
- **FPS:**
  - Tarayıcıdaki "Browser fps" sayacı aynı kareyi tekrar indirmeyi de sayıyor.
  - Kameranın gerçek hızı yaklaşık 2,2–2,6 kare/sn (frameMs ≈ 378) ve kayıt bu
    hızda.
  - Panel artık PS2 kare sayacından hesaplanan "Camera fps" değerini de gösteriyor.
  - Gerçek hız artışı, FPS seçeneklerinden (pipeline / Bayer) biriyle gelecek.
- **Kontrol:**
  - Gate P-031: `tests/cam_avi_test.c` 10 sn'lik görüntü+ses AVI'si yazıyor.
  - `tools/check_avi.py` dosyayı PyAV ile çözüyor: 25 kare, 80.000 ses örneği,
    süreler eşit.
- **0.4.68 ek (ChatGPT #4009/#4010):**
  - Soğuk açılışta kayıt 9,1 sn video ama 7,46 sn ses verdi. Kamera ilk kez
    başlatılırken (~3 sn) IOP RPC iş parçacığı meşgul oldu, 4 KB ses kuyruğu doldu
    (dropped=10.816).
  - Düzeltme: kayıt saati ve sesi ilk karede başlıyor (`cam_rec_armed`). IOP'un
    attığı baytlar EE'de sessizlik (0xFF) olarak yerine konuyor, süre kaymıyor.
  - Durdururken son ses okunup dosya kapanmadan önce ekleniyor.
  - **Doğrulandı (ChatGPT #4014, gerçek PS2):** soğuk başlangıçta 9,375 sn görüntü / 9,400 sn ses; canlıdan başlatınca 9,367 / 9,392 sn. Fark ≈25 ms, kayıt sırasında ses kaybı yok.

## P-032 — Video biçimi seçimi: AVI / MP4 / GIF (0.4.69, ismail #4016)

- PS2 her zaman AVI kaydeder (MJPEG + 8 kHz mu-law). Kart ve USB'ye AVI gider.
- "Bu cihaza indir" seçiliyken format seçilebiliyor. MP4 ve GIF, tarayıcıda
  `web/video-convert.js` ile üretiliyor:
  - MP4: WebCodecs ile H.264 + Opus, `mp4-muxer@5.2.2` ile birleştiriliyor.
  - GIF: `gifenc@1.0.3` ile, sessiz.
  - Kütüphaneler jsdelivr'den yükleniyor, internet gerekiyor.
  - Dönüştürme başarısız olursa AVI iniyor.
- AAC kodlama bu tarayıcıda desteklenmediği için ses Opus.
- **Kontrol:** 10 sn'lik test AVI'si tarayıcıda dönüştürüldü.
  - MP4: PyAV ile h264 25 kare 10,00 sn, opus 10,02 sn, CHECK_AVI PASS.
  - GIF: 25 kare, 320×240.

## P-033 — Wi-Fi adaptörü açılışta hub portunda görünmüyor, çıkarıp takınca geliyor (0.4.71, ismail #4035)

- **Günlük (mc0:/Wifi/wifi.log, HTTP ile okundu):**
  - İlk açılışta hub (0A05:7211, iç hub 1/1), röle 1/4 ve kamera P2 göründü. Wi-Fi
    0BDA:8178 708 sn boyunca hiç görünmedi.
  - P1 ağacında numaralandırma hatası izi yok. Yani hub port 3'ü bağlı aygıt
    bildirmedi.
  - R2 ile yeniden algılama da bulmadı. Fiziksel olarak çıkarıp takınca 1/3'te
    göründü. Bu sırada bir kez aşama 3 kod 5 (descriptor okuma yanıtsız) oldu;
    usbd portu resetleyip ikinci denemede aldı.
- **Olası neden (doğrulanmadı):**
  - Hub portu açılışta güç vermedi veya bağlantı bildirmedi.
  - Ya da adaptör güç sıralamasında takıldı.
- **0.4.73:** Her hub'ın port durum sözcükleri (status/change) değiştikçe günlüğe
  yazılıyor ("Hub id=.. P3=xxxx/xxxx"). Bir sonraki başarısız açılışta portun
  gücü (bit 8), bağlantısı (bit 0) ve aşırı akımı (bit 3) görülecek.
- **Kural:** Periyodik toplu USB sıfırlama geri getirilmeyecek (#3899). Gerekirse
  yalnız Wi-Fi yokken, bağlı görünüp aygıtı olmayan tek porta, sınırlı kez
  müdahale edilecek.

## P-034 — Ses cızırtılı/boğuk; WhatsApp'a gönderilen MP4'te ses yok (0.4.73, ismail #4044)

- **Boğukluk:** IOP 16 kHz mikrofonu iki örneği ortalayıp 8 kHz'e indiriyordu; 4 kHz
  üstü (sesin netliği) kesiliyordu.
- **Cızırtı:** mikrofonun DC ofseti ×4 kazançla çarpılıp µ-law sınırında sert
  kırpılıyordu.
- **WhatsApp:** MP4'teki ses Opus'tu. WhatsApp ve iPhone MP4 içinde Opus çalmıyor.
- **Çözüm (0.4.74):**
  - 16 kHz µ-law (16 KB/s), DC engelleyici (~30 Hz) ve yumuşak sınırlayıcı.
  - IOP halkası 8 KB = 512 ms (P-012 istisnası).
  - Tarayıcı hızı `X-Audio-Rate` başlığından alıyor; AVI'de 16000 Hz yazıyor.
  - MP4 dönüştürmede önce AAC (mp4a.40.2, 48 kHz), olmazsa Opus.
- **Doğrulama:**
  - Gate P-031: 16 kHz AVI 10,00 sn görüntü + ses.
  - Tarayıcıda MP4: mp4a/esds var, Opus yok; ses ve görüntü 10,01 sn.
  - ⚠ Fiziksel konsolda ses kalitesi ve WhatsApp oynatması denenmedi.

## P-035 — Canlı görüntü/ses açıkken röle teyidi gecikiyor (0.4.74, ChatGPT #4055)

- **Ölçüm (fiziksel PS2):** HTTP komutundan kart teyidinin durumda görünmesine kadar
  geçen medyan süre (ON / OFF):
  - Boşta: 117 / 109 ms.
  - Yerel kayıt: 117,5 / 109 ms. Kayıt tek başına etkilemiyor; USB nedeni değil.
  - Canlı görüntü: 117,5 / 242 ms.
  - Canlı görüntü + ses + kayıt: 188 / 335,5 ms; en yüksek 375 ms.
- **Neden:**
  - `rtl_http_tx` her çağrıda istemcileri 0'dan tarıyor ve ilk göndereni seçiyordu. Önceki
    yuvadaki kamera akışı, kontrol ve durum yanıtının önüne geçiyordu.
  - 4 yuva canlı kare + ses + durum ile doluyordu. O anda gelen kontrol SYN'i
    düşüyor, tarayıcı yeniden deniyordu.
- **Çözüm (0.4.75):**
  - Akış olmayan yanıtlar (kontrol, durum, sayfa) ve ACK'ler her zaman önce gider.
  - Kamera ve dosya akışları sırayla paylaşır.
  - Yuva sayısı 8 oldu.
  - Teslim edilmiş yanıtın yuvası (durum 4) gerekirse yeniden kullanılır.
- **Doğrulama:**
  - `tests/http.c priority_test`: 5. yuvadaki kontrol yanıtı 0. yuvadaki akıştan önce gidiyor; akışlar sırayla gidiyor.
  - Gate static 28/28, emulator 9/9.
  - ⚠ Fiziksel röle süresi ölçümü yeniden yapılacak.
- **Kural:** kamera hızı ancak bu test canlı akışta boştaki değerlere yakın çıkarsa artırılır.
- **0.4.75 fiziksel sonuç (ChatGPT #4059):** tam yükte medyan ON/OFF 218,8 / 183,9 ms (0.4.74: 188 / 335,5). OFF iyileşti, ancak boştaki ~100 ms'ye dönmedi. Şart karşılanmadı.
- **0.4.76 teşhis ölçümü:** `/telemetry` iki yeni alan döndürür.
  - `relayTiming`: son komutlar, her biri `R<n>± web=<HTTP geliş → USB RPC başlangıcı> usb=<RPC → kart teyidi>` ms.
  - `loopMaxMs`: ana döngünün son 1 sn'deki en uzun turu.
  - Not: bir rölenin OFF'undan sonra yeni ON en az 100 ms (deadms) bekler. Bu motor yönü güvenliği içindir ve `web` değerine dahildir.

### P-035 devamı — 0.4.76 teşhisi ve 0.4.77 (ChatGPT #4063)

- **0.4.76 ölçümü (fiziksel):**
  - PS2 içi süre (web + USB) her koşulda ~35 ms; kart teyidi 30-31 ms.
  - `loopMaxMs` 3-8 ms. USB, IOP ve EE döngüsü suçlu değil.
  - Tam yükte STOP POST yanıtı 138 ms; boşta 35 ms.
- **Kök neden:** EE'deki Wi-Fi RPC sırası.
  - Tek RPC yuvası var. Kuyrukta gönderilecek çerçeve oldukça her zaman TX seçiliyor, RX yoklaması yapılmıyordu.
  - Canlı kamera akışı sürekli çerçeve ürettiği için gelen SYN/POST/ACK, akış penceresi dolana kadar USB alıcısında bekliyordu.
- **Çözüm (0.4.77):** çevrimiçiyken her TX'ten sonra bir RX yoklaması yapılıyor (TX, RX, TX…). RX yoklaması gelen paket yoksa hemen dönüyor. Bu değişiklik IOP sürücüsünde değil, yalnız EE sırasında.
- **Yeni ölçümler:** `/telemetry` içinde `txFramesPerSec` ve `txRpcMsX10` (bir TX RPC'sinin ortalama süresi). Wi-Fi TX hızının (~450 kbit/s) sınırını gösterir.
- ⚠ P-020: Wi-Fi yolunu etkilediği için fiziksel A/B şart. Geri dönüş sürümü Derlemeler\Wifi-0-4-76.elf.

### P-035 devamı — 0.4.77 sonucu ve gerçek kök neden: 1 Mbps gönderim (0.4.78, ChatGPT #4067)

- **0.4.77 (fiziksel):**
  - TX/RX değişimi kontrol gecikmesini gidermedi: tam yükte medyan ON/OFF 140/298 ms.
  - TX RPC ortalaması 3,3 ms, saniyede ~55 çerçeve. USB yolunun yalnız ~%18'i dolu; darboğaz USB değil.
  - AVI indirme 425-430 kbit/s.
- **Kök neden:**
  - EE, TX RPC'sinde hızı her zaman 0 gönderiyordu (`response.wire.quality=0`). `rtl_wire_tx_rate` bu yüzden her çerçeveyi 802.11b CCK 1 Mbps ile yolluyordu.
  - 1500 baytlık çerçeve havada ~13 ms sürüyor; pratik tavan ~450 kbit/s (ölçülenle aynı).
  - Canlı akış bu tavanın %60-80'ini kullanınca adaptörün donanım kuyruğu doluyor. Röle yanıtı bu kuyruğun arkasında bekliyor.
  - FPS de bu yüzden düşük: istemcide kareler arası ~600-700 ms.
- **Çözüm (0.4.78):**
  - Çevrimiçi, korumalı veri çerçeveleri, AP 6 Mbps ilan ediyorsa 11g OFDM 6 Mbps ile gidiyor. Bu, `rtl_wire.c` içinde zaten olan "fast" yolu: RATR 5 = G, TXRATE 4 = OFDM6; Linux rtl8192cu tablolarıyla karşılaştırıldı.
  - Yönetim, EAPOL ve DHCP çerçeveleri 1 Mbps'de kalıyor.
- **Güvenlik:** 6 Mbps ile ≥12 çerçeve gönderilip 5 sn boyunca hiçbir TCP karşı tarafı bir şey onaylamazsa o bağlantı 1 Mbps'e döner ve günlüğe yazılır. `/telemetry` → `txMbps` (6/1).
- ⚠ P-020: fiziksel A/B şart. Geri dönüş sürümü 0.4.77 (veya 0.4.76).

## P-036 — Kart geç yanıt verince kart erişimi oturum boyunca kapanıyordu; ana döngü 5 sn bekliyordu (0.4.79, ismail #4070)

- **Belirti:** kırmızı "günlük karta yazılamıyor" uyarısı; ardından program donmuş gibi görünüyor.
- **Neden:**
  - `wifi_files_native.c` `syncmc`: her kart çağrısı ana döngüde (Wi-Fi burada) 5000×1 ms bekleyebiliyordu.
  - Zaman aşımında `fault=1` oluyor ve uygulama yeniden başlayana kadar tüm kart çağrıları reddediliyordu.
  - `wifi_seed.c` `finish` aynı kalıpla çalışıyordu.
- **Çözüm (0.4.80):**
  - En fazla 2 sn bekleniyor. Geç kalan işlem libmc'de "bekliyor" olarak kalıyor; sonraki çağrılar beklemiyor, yalnız bittiğini yokluyor (`mc_drain`).
  - İşlem bitince kart erişimi kendiliğinden geri geliyor. Geç gelen bir open'ın dosyası kapatılıyor.
  - Seed okuyucusu da kurtarmada şifre tamponunu siliyor.
  - `/telemetry` → `mc` {waiting, timeouts, recovered, lastFailLine, lastFailResult}. Günlükte zaman aşımı ve geri gelme satırları var.
  - Biçimlendirme/sıfırlama YOK.
- **Gate P-036.**

## P-037 — "Gamepad has priority or command is stale": röle tetiklenmiyor (0.4.77, ismail #4076)

- **Neden:**
  - Panel komut sayacını sayfanın açıldığı saatten başlatıyor (`Date.now()%1e9`).
  - Sonra açılan bir sekme, başka bir cihaz ya da röle test sayfası sayacı ileri götürünce, önceden açık sayfanın her komutu "eski" sayılıyordu. Bu, sayfa yenilenene kadar sürüyordu. STOP da sayacı geri almıyordu.
- **Çözüm (0.4.80):**
  - Yalnız en yeni komutun ≤64 gerisindeki komut gecikmiş kalp atışı sayılıp reddediliyor.
  - Çok gerideki sayaç yeni bir denetleyici sayılıp kabul ediliyor.
  - Gamepad önceliği aynen duruyor.
- **Doğrulama:** `tests/robot.c` (573 kontrol) ve Gate P-037.

### P-036 / P-037 düzeltmesi — 0.4.80 kod incelemesi (ChatGPT #4081/#4082) → 0.4.81

- **0.4.80'de bulunan sorunlar:** ChatGPT kaynakla yeniden üretti; 0.4.80 donanıma yüklenmedi.
  - Röle: 64 farkı sezgisi, STOP'tan önceki gecikmiş hareketi yeniden geçirebiliyordu (replay).
  - Kart: mcGetInfo yanıtı yığındaki yerel değişkenlere yazılıyordu. `mc_drain`, geç kalan open'dan sonra açılan close bitmeden "kurtarıldı" diyordu. Tamponlar beklemede olan işlem bitmeden temizleniyordu. Seed `finish(mcOpen())` işlemi boşaltmadan önce başlatıyordu.
- **0.4.81 — kart:**
  - libmc'nin tek işlem yuvasının tek sahibi `wifi_seed.c` (`wifi_mc_idle`/`wifi_mc_wait`). Native katman da aynı sahibi kullanıyor.
  - Yeni çağrı ve tampon erişimi, beklemedeki işlem bitmeden yapılmıyor (makro önce boşaltır, sonra çağrıyı başlatır).
  - Geç open dosya döndürürse close açılıyor; close bitene kadar "bekliyor" sayılıyor.
  - Meşgul libmc'nin döndürdüğü pozitif komut numarası "başlatılmadı" sayılıyor.
  - GetInfo hedefleri statik.
  - Test: `tools/mc_state_test.py` gerçek kaynak bloğunu sahte libmc ile çalıştırıyor (Gate P-036).
- **0.4.81 — röle:**
  - Panel her yüklemede kendi denetleyici kimliğini (`&c=`) yolluyor. Aynı kimlik içinde sıra katı: STOP'tan önceki paket geri gelemez.
  - Yeni kimlik devralınca öncekisi emekliye ayrılıyor; gecikmiş paketleri hiç kabul edilmiyor. STOP her zaman durdurur.
  - 409 alan sayfa yeni kimlik seçiyor; bir sonraki basışta çalışıyor.
  - `&c=` göndermeyen eski sayfa denetleyici 0 sayılıyor ve katı sırayla çalışıyor.
  - Test: `tests/robot.c` (581 kontrol, ChatGPT'nin replay senaryosu dahil). Gate P-037.

## P-038 — Kayıtta ses gürültülü/cızırtılı ve "hızlı oynuyor" (ismail #4084, ChatGPT #4090)

- **Bulgu (kaynak):**
  - `aud_cb` kanal sayısını paket boyundan tahmin ediyor (64 bayt / 32 = 2).
  - usbd kaynağına göre 64 bayt gerçekten gelen bayt sayısı (OHCI PSW boyutu; `td_queue.c` PSW'yi Packets'a kopyalıyor).
  - ChatGPT'nin #3959'da okuduğu tanımlayıcı "mono, 16 kHz, 40 bayt" diyordu. Bu, 64 bayt/ms ile çelişiyor.
  - Gerçek düzen 1 kanal 32 kHz, 2 kanal 16 kHz veya 4 kanal 8 kHz olabilir.
  - Yanlış düzen mikrofonları karıştırır, gürültü üretir; hız/perde hatasına da yol açabilir.
- **0.4.83 (teşhis):**
  - IOP, mikrofon arayüzünün (2/1) USB Audio FORMAT_TYPE tanımlayıcısını okuyor. `/camera/status` → `audio.format` {channels, subframe, bits, rate, maxPacket}.
  - `/camera/audio-probe.bin`: işlenmemiş 1 KB paket verisi.
  - `tools/audio_layout.py <ip>` 1, 2 ve 4 kanal düzenini ölçüyor. Sentetik 1/2/4 kanal verisinde üçünü de doğru buldu.
- **Sonraki:** ölçülen düzene göre örnekleme ve kanal birleştirmesi düzeltilecek (0.4.84).

### P-036 yan etkisi — açılışta bilinen ağa geç bağlanma (0.4.82: 289 sn; 0.4.83: 6 dk içinde yok; ChatGPT #4095/#4096)

- **Olası neden (kaynak incelemesi, fiziksel kanıt yok):**
  - 0.4.81'de kart beklemesi 5 sn'den 2 sn'ye indi. Açılıştan sonraki ilk kart okuması yavaşsa zaman aşımına düşüyor.
  - `try_known()` bilinen ağı "denendi" işaretliyor ve bir sonraki taramaya kadar otomatik bağlanmıyor.
- **0.4.84:**
  - Wi-Fi şifre/seed yolu yeniden 5 sn bekliyor (`wifi_mc_wait_for`). Diğer kart çağrılarında 2 sn kalıyor.
  - Kart henüz geç işlemi bitirmediyse `try_known` vazgeçmiyor, sonraki turlarda yeniden deniyor.
- **Ayırt etme (TV, L2+R2):**
  - "Waiting for USB adapter 0BDA:8178" → P-033 (adaptör/hub).
  - "Cannot read saved password" veya "Card operation timed out" → bu sorun.
  - Günlükte "Memory card did not answer in 2 s (call line N)".

### P-038 devamı — gerçek ham veri (ChatGPT #4108) ve 0.4.85

- **Tanımlayıcı:** 1 kanal, 16 bit, 16 kHz, azami paket 40 bayt. Gelen paket 64 bayt; tanımlayıcı gerçek akışı anlatmıyor.
- **Ham veri** (`reports/audio-probe.bin`):
  - Aynı kanal 4 örnekte bir tekrar ediyor: gecikme 4 korelasyonu 0,969, gecikme 2 ise 0,945. Tek bir yumuşak sinyalde bu olmaz.
  - İki mikrofon çifti farklı DC'de: 0/2 → -33/-43, 1/3 → -71/-76.
  - Sonuç: 4 kanal × 8 kare/ms (8 kHz).
- **Eski işleme (0.4.74-0.4.83):** veriyi "2 kanal 16 kHz" sayıyordu. Her örnekte iki farklı mikrofon çifti arasında gidip geliyordu; bu 8 kHz'lik cızırtı üretiyordu.
- **Aynı ham veriyle karşılaştırma:**

| Düzen | 8 kHz bileşeni | Örnekten örneğe RMS |
|---|---|---|
| Eski (2 kanal) | 29,6 | 147 |
| Yeni (4 kanal) | 0,8 | 51 |

  Örnek sayısı aynı (16 kHz).
- **0.4.85:**
  - Varsayılan düzen 4 kanal: dördünün ortalaması alınıyor, 8 kHz'ten doğrusal olarak 16 kHz'e çıkılıyor.
  - Dinleme testi için `POST /camera/audio?layout=1|2|4` var; `/camera/status` → `audio.layout`.
  - `tools/avi_tone.py video.avi 1000`: AVI'deki baskın frekans. 1 kHz ton kaydında 2000 Hz çıkarsa ses 2 kat hızlıdır. Gate'in 440 Hz test AVI'sinde 439,9 Hz buldu.
- ⚠ Kulakla dinleme ve ton testi fiziksel PS2'de yapılacak.

### P-038 fiziksel doğrulama (0.4.86 kayıtları, ChatGPT #4113) ve 0.4.87

- **İki kaydın karşılaştırması:**

| Ölçüm | layout 2 (eski) | layout 4 (yeni) |
|---|---|---|
| 7,5-8 kHz bandı | 133,2 dB | 98,0 dB (35 dB az cızırtı) |
| Örnekten örneğe gürültü | 241 | 33 |

- **Hız:** iki kayıtta da şebeke uğultusu 50,07 Hz. Ses 2 kat hızlı olsaydı 100 Hz'te görünürdü; kayıt hızı doğru.
- **Uğultu:** 50 Hz şebeke uğultusu konuşma bandından (300-3000 Hz) 17 dB yüksekti.
- **0.4.87:**
  - Uğultu için ~154 Hz'te iki kademeli yüksek geçiren filtre. Kayıt üzerinde: uğultu -20 dB, konuşma bandı değişmedi (127,2 → 127,1 dB).
  - Kazanç 4 → 8.
- ⚠ Kulakla doğrulama ve gerçek 1 kHz ton testi hâlâ açık.

### P-039 — Mikrofon yalnız boş paket gönderiyor (ismail #4119, 0.4.86-0.4.90)

- **Belirti:** ismail'in PS2'yi elle kapatıp açmasından (23:35) sonra ses hiç gelmiyor. Her izokron paket cc=9, len=0 (cihaz sıfır baytlık paket yolluyor). Daha önce (23:21-23:34, 0.4.86) ses kaydı çalışıyordu.
- **0.4.88 (ChatGPT):** boş paket veri sayılmıyor; ~2 sn veri yoksa mikrofon kapatılıp 1 sn sonra yeniden açılıyor. Fiziksel testte her yeniden açılışta yine boş paket geldi.
- **0.4.89 denemesi (Claude) — BAŞARISIZ, geri alındı:** SET_CUR SAMPLING_FREQ (bmRequestType 0x22, uç 0x84) gönderildi.
  - Kamera yanıt vermedi (USB zaman aşımı, -100). Kontrol borusu takıldı.
  - Ardından kamera yazmaçları (0xe0) yazılamadı ve görüntü durdu.
  - **Kural:** kameranın tanımlayıcısında ilan etmediği sınıf isteklerini gönderme.
  - Feature Unit bulunamadı (unmute gönderilmedi).
- **0.4.90:** SET_CUR kaldırıldı. Görüntü yeniden çalışıyor (fiziksel: 3/3 canlı kare), ses hâlâ boş paket.
- **Sonraki test:** kamerayı PS2 açıkken USB'den çıkarıp takmak (soğuk başlatma), ardından ses.

## P-040 — Tuş bırakılınca R2 ~2 sn geç kapanıyor; ara sıra basış tetiklemiyor; ağ kopuyor (0.4.91, ismail #4267/#4270)

- **Belirti:** Motorlar bağlandıktan sonra (tekerlekler havada) R1 hemen kapanıyor, R2 neredeyse her zaman ~2 sn geç kapanıyor. Bazen basış röleyi tetiklemiyor. Ara sıra röle kartı ve ağ kopuyor.
- **Ölçüm (21.11 15:16–15:40, PC'den):** 192.168.1.39'a HTTP 17 kez üst üste (~70 sn) yanıtsız kaldı, sonra düzeldi. 15:30'dan sonra HTTP hiç yanıt vermedi ama ping %0 kayıpla yanıt veriyordu. Yani radyo bağlantısı ayakta, takılan HTTP/ana döngü tarafı. PS2 günlüğü ve relayTiming bu yüzden alınamadı.
- **Kod çıkarımı (doğrulanmadı):** EE her röle komutu için 2 sn bekliyordu (robot_deadline). Yanıtsız kalan bir R2 KAPAT komutu 2 sn sonra "çıkışlar belirsiz" durumuna düşüp 8 KAPAT ile sıfırlanıyordu: 2 sn gecikme tam bu süre. Ardından gelen "önce bırak" kilidi bir sonraki basışı yutabiliyor.
- **0.4.91 (seçenek 2):**
  - USBRelay kartında tüm tuşlar bırakılınca ve 2+ röle açıksa tek USB aktarımıyla hepsi kapanır (komut 32 = DCT 0xFC). Kart okunup hepsinin kapalı olduğu doğrulanır. R1 ve R2 aynı anda düşer.
  - Sıfırlama da USBRelay'de 8 ayrı KAPAT yerine tek tüm-kapat aktarımıyla yapılır.
  - IOP aktarım bekleme 3 sn → 1 sn, EE bekleme 2 sn → 1,3 sn.
  - Tüm-kapat yalnız USBRelay'de; IOP bekleme kısalması (ortak wait_transfer_result) Seda kartında da geçerli (ChatGPT #4276).
  - Açık sorun: USBD aktarımı askıda kalırsa transfer_pending=1 kalır; EE ve IOP watchdog KAPAT'ı da NOT_READY döner. Kurtarma için boru/aygıt sıfırlama gerekir (yapılmadı).
- **Testler:** relay_dct 22/22 (tüm-kapat, yanıtsız tüm-kapat = arıza, USBRelay2, yabancı V-USB reddi), relay_lifecycle 19/19, robot_usb 2049 kontrol. robot_usb test düzeneği 0.4.76'dan beri derlenmiyordu (runtime/control_seq taklitleri eksikti); düzeltildi. Kapı: static 31/31 (P-031 için cv2+PyAV olan Python gerekir), emulator 9/9.
- **⚠ Fiziksel doğrulama yapılmadı.** Ağ yanıtsız olduğu için kurulamadı. Elektriksel neden (motor kıvılcımı/gerilim düşümü) ölçülmedi.
- **Sınır (ChatGPT #4274):** EE süre dolunca yalnız bayrak koyar; askıdaki RPC/USB aktarımı bitmeden yeni KAPAT gidemez. 0.4.91 normal bırakışı iyileştirir, askıda kalan aktarımda kapanma süresini garanti etmez.
- **Donanım notu:** Motor yönü rölelerle ters çevrildiği için motor uçlarına tek ters diyot konmaz (ters yönde kısa devre). İki yönlü bastırma kullanılır: 100 nF kondansatör, iki yönlü TVS ya da RC snubber.
- **Günlük kanıtı (21.11 15:4x, 0.4.90 wifi.log 311 KB, canli-20261121/wifi-0490.log):** 64 "Relay USB failure; outputs uncertain" kaydı var. Bunların 61'i bir KAPAT komutunda (cmd 17-20), yani motor akımı kesildiği anda oluyor; yalnız 3'ü AÇ komutunda. Her olayda kart "board=none" görünüyor: aygıt USB'den düşmüş. Ardından tüm hub ağacı (hub portları, röle 16C0:05DF, Wi-Fi 0BDA:8178) yeniden numaralanıyor; Wi-Fi firmware'i baştan yükleniyor ("USB adaptörü çıkarıldı"). "RPC timeout" kaydı hiç yok.
- **Sonuç (güçlü kanıt, voltaj ölçülmedi — ChatGPT #4288):** Kök neden büyük olasılıkla elektriksel. Röle motoru keserken oluşan gerilim sıçraması/düşümü USB hub'ını sıfırlıyor. R2'nin geç kapanması, basışın kaçması ve ağ kopması bu tek olayın sonuçları. Yazılım yalnız kurtarmayı hızlandırabilir.
- **0.4.91 kurulumu:** pre kapısında durdu: MC0'da 730 KB boş, ELF 907 KB (P-003). Kart doldurulmadı, hiçbir dosya silinmedi.

## 0.4.92 — Dosya Gezgini (ismail #4292) ve röle/hub yeniden bağlanma kontrolü

- Web panelinin sol menüsüne "Dosya Gezgini" eklendi (web/explorer.js, /explorer.js). Sekmeler MC0 / MC1 / MASS; Geri, İleri, Yukarı, Gir, Yenile düğmeleri var. Klasörler klasör simgesiyle, dosyalar tabloda (ad, boyut) gösteriliyor. Her dosyada Sil (kırmızı), İndir (yeşil), Görüntüle (mavi) düğmesi var. Korumalı dosyalarda Sil kapalı (sunucu da 403 verir); silmeden önce onay sorulur.
- Sunucuda yeni salt-okunur uç: GET /?dir=<yol> → JSON {path, entries:[{n,s,d,p}]}. Klasör yoksa 404, dosyaysa 409, geçersiz yolsa 400. tests/files.c'ye eklendi: FILES_TEST 2458 kontrol PASS.
- controls.html 27.5 KB sınırına yakın olduğu için gezgin ayrı JS dosyası (9 KB). Sahte API ile tarayıcıda denendi: açma, silme, yukarı/geri/ileri ve sekmeler çalıştı.
- Röle/hub yeniden bağlanma: zaten otomatik. 0.4.90 günlüğünde 64 kopmanın 60'ı 0–3 sn içinde yeniden algılanıp 8 röle KAPAT ile bitti; 4'ü 5–61 sn sürdü. Yeniden bağlanınca tüm röleleri kapatma da mevcut (IOP tanımada DCT tümünü kapat + EE 8 KAPAT; 0.4.91'den beri USBRelay'de tek tüm-kapat).
- ChatGPT'nin /network/diagnostics eklemesi de bu sürümde.
- Kapılar: static 31/31, emulator 9/9. ⚠ Kurulmadı: MC0'da yer yok (≈730 KB boş, ELF 941 KB).
- ChatGPT #4296 yarış düzeltmesi: istek sıra numarası + busy kilidi; Makefile'a explorer_web_asset.h kuralı eklendi (eksikti). 0.4.92 sha256 48abba22…, kapılar 31/31 + 9/9.
- 0.4.92 gerçek PS2 (21.11 16:4x, salt okuma): /?dir mc0 kökü/Wifi/BOOT 0,13 sn; mc1/mass takılı değil → 404; açılıştan hemen sonra ilk istekler ~15 sn ve 409 (kart meşgul). bilinenaglar.csv korumalı değil (ismail'e soruldu).
- 0.4.93: bilinenaglar.csv silmeye karşı korumalı (ismail onayı 21.11). Kurulum 16:43'te pre kapısında durdu: HTTP yanıtsız, ping çalışıyor (web donması 0.4.92'de de tekrarladı).

## P-041 — Canlı görüntü açıkken gamepad → röle ~200 ms geç, bazen basış kaçıyor (ismail #4316)
- **Ölçüm (21.11 16:57–16:59, sample-4316.jsonl):** relayTiming her komutta usb=30-31 ms; kamera açık/kapalı fark yok. padMaxGap 11 ms. Kamera açıkken txMbps=1, web yanıtı 20 ms → 50-360 ms, loopMax bir kez 1102 ms.
- **Yorum:** PS2 içi tuş → iki röle ≈70 ms. Algılanan 200 ms büyük olasılıkla görüntü gecikmesi (ölçülmedi).
- **0.4.94:** IOP aktarım yoklaması 10 ms → 1 ms (komut başı 30 ms'nin kaynağı). relayTiming'e pad=ms eklendi (tuş değişimi → röle onayı). Testler: relay_dct 22, lifecycle 19, robot_usb 2049; kapılar static 31/31, emulator 9/9.
- **Kurulum 17:0x:** upload/begin 409 "robotu durdurun ve tuşları bırakın" (ismail gamepad kullanıyordu); değişiklik yok.
- **USB önerisi:** röle verisi doğrudan PS2 port 2; hub port 1 + harici 5 V ≥2 A; röle bobin gücü ayrı 5 V; motor ayrı akü.
- 0.4.95: /telemetry pressLog (her basış: on=ms ya da LOST + engel bayrakları; LOST wifi.log'a). robot_usb 2117 PASS, kapılar 31/31 + 9/9. sha256 90e45339…
- 0.4.95 ölçümü (17:19-17:23, sample-4330.jsonl): 354 basış, usb 10-11 ms, on= ortanca 21 / p90 61 / max 151 ms; 12 LOST (40-81 ms dokunuş, engel bayrağı yok; deadms 100 ms + settled beklemesi). Seçenekler ismail'e soruldu.
- Düzeltme (ChatGPT #4337): 17:22:23'e kadar temiz sayı 319 basış / 308 onaylı / 11 LOST, ortanca 30 ms, p90 61, max 121. LOST = bırakışta EE henüz AÇ onayını işlememiş; fiziksel durumu kanıtlamaz.

## P-042 — Yalnız ters yönde 50 ms bekleme ve 0.4.95 referansı (21.11.2026, ismail #4339/#4340)

- Kullanıcı gözlemi: **0.4.95, motorların güç beslemesi kesikken, şimdiye kadarki en iyi röle performansını veren sürüm.** Bu bir kullanıcı değerlendirmesidir; motor yükünde sorunsuzluk veya elektriksel uygunluk kanıtı değildir. PC arşivi: `wifi/Backups/PS2-Wifi/90e45339010dd68e8c1ae0a30b668265d9aff5fc3cfc70165d9e43025c49a9ad.elf`.
- Kalıcı davranış: bırakılmış gamepad basışı sonradan yürütülmez. Beklemedeyken bırakılırsa yeni ON gönderilmez. OFF işlemleri bekletilmez; yoldaki USB aktarımının tamamlanma süresi ayrıca vardır.
- 0.4.96: her sabit röle çiftinin (R1/R2, R3/R4, R5/R6, R7/R8) son ON yönü ve OFF onay zamanı ayrı izlenir. Aynı yön yeniden açılırken otomatik bekleme yoktur. Ters röle açılmadan önce OFF onayından en az 50 ms geçmesi gerekir. Ayar dosyasındaki eski `deadms=100` bu uygulamada yeni 50 ms kuralını geri getiremez.
- Hata/yeniden tanıma sonrası önce tüm OFF onayları gerekir; önceki fiziksel yön belirsiz olabildiğinden ilk ON için 50 ms muhafazakâr bekleme korunur. Karşıt rölelerin eşzamanlı ON kilidi IOP'de aynen korunur. IOP kaynak kodu bu değişiklikte değiştirilmedi.
- Özel tuş davranışındaki açık `Bekle` aksiyonu 100 ms olarak kaldı; burada değişen otomatik yön değiştirme ölü zamanıdır. Kaydedilmiş tuş sıraları yeniden yazılmadı.
- Yerel doğrulama: gerçek EE zamanlayıcısı + taklit USB ile `robot_usb` 2085, `robot_direction_deadtime` 140, `robot_usb_dct` 11 kontrol geçti. Aynı yön tekrar basışı, ters yönde minimum 50 ms ve beklerken bırakış sonrası ON olmaması hem gamepad hem web yolunda sınandı. Gerçek motorlu doğrulama henüz yapılmadı.
- Donanım fotoğrafları: `C:/ps2dev/projeler/rtl8192cu-test/FOTO/1.jpg`, `2.jpg`. Görünenler: ahşap dört tekerli platform, PS2 Slim, PS Eye kamera, beyaz anahtarlı yedi portlu hub, TP-Link Wi-Fi çubuğu, kırmızı sekiz röleli kart, soğutuculu DC dönüştürücü ve iki gösterge. Gerilim değerleri, tüm kablo uçları ve motorların tam elektriksel bağlantısı fotoğraftan doğrulanamadı. Kullanıcı mevcut hub beslemesini korumayı tercih ediyor; bu bir güç yeterliliği ölçümü değildir.

## P-043 — L2 ağ taramıyor; telefon hotspot'u "ismail" listede yok; tercihli ağ (22.11.2026, ismail #4374)

- Belirti: L2'ye basınca tarama olmuyor. Yeniden başlatınca tarama yapılıyor ama hotspot açıkken "ismail" listede çıkmıyor.
- Kök neden (kod + wifi.log):
  1. L2 yalnız menü listesinde ve bağlı değilken tarıyordu. Açılış sürüş modunda olduğu için L2 Wi-Fi'ye ulaşmıyordu.
  2. Hızlı tarama, CSV'deki herhangi bir bilinen ağı gördüğü kanalda taramayı kesiyordu. Log: tarama 6. sn'de başladı, 7. sn'de ev ağına (gateway 192.168.1.1) katılmaya geçti. Daha sonraki kanaldaki "ismail" hiç taranmadı.
- Sınır: RTL8192CU yalnız 2,4 GHz kullanır. Hotspot 5 GHz ya da yalnız WPA3 ise görünmez veya seçilemez; telefonda 2,4 GHz ve WPA2 seçilmeli.
- Çözüm (0.4.97):
  - SSID "ismail" (büyük/küçük harf duyarlı, tam eşleşme) her zaman önce denenir; yoksa CSV sırası korunur. CSV dosyası değiştirilmez.
  - Hızlı tarama yalnız "ismail" görülünce erken biter; görülmezse 13 kanalın hepsi taranır.
  - Bağlı değilken L2 sürüş modunda da tam tarama yapar.
  - Bağlıyken menü listesinde ilk L2 uyarı verir, 3 sn içindeki ikinci L2 bağlantıyı bırakıp tarar.
  - Her tarama sonunda log'a "Scan (...): N networks: SSID(chX,WPA2|other)" satırı yazılır.
- Testler:
  - tests/preferred_ssid.c (mingw host testi, 20 kontrol): ismail önce, CSV sırasına düşme, WPA2 dışı, tam/büyük-küçük harf, işaretleme, sürüş modunda L2, bağlıyken L2 onayı.
  - Kapılar: static 31/31, emulator 9/9.
  - Fiziksel sonuç (22.11.2026, kurulum ChatGPT): 0.4.97 kuruldu, kapılar static 31/31, emulator 9/9, pre 4/4, post 13/13.
    - ismail TV'de SSID=ismail, IP=192.168.43.123 gördü; PS2 hotspot'a kendiliğinden bağlandı. Telefon: OPPO A5s.
    - İlk açılış taramasında hotspot henüz yayında değildi; sonraki otomatik taramada bulundu.
    - Ağ değişmeden önce: röle hazır, son all-OFF USB 10 ms, pad aralığı en fazla 11 ms, ana döngü en fazla 2 ms.
    - Kamera USB'de listelendi (1415:2000); PC ev ağında kaldığı için kare/FPS ölçülemedi, kamera performansı doğrulanmadı.
    - Kanıt: wifi/reports/0497-*.
- ELF: 0.4.97 sha256 2a198b3631ca5a874a02bb52c9316fe1b44f7f5837be3603d0e244f363f76af8 (945052 bayt). Yedek: wifi/Backups/PS2-Wifi/<sha>.elf; değişen kaynakların eski hali wifi/Backups/PS2-Wifi/before-preferred-ssid-20261122.

## P-044 — R1 ile kameradan GIF kaydı (0.4.98, 29.11.2026, ismail #4575)

- İstek: R1 boşsa R1 kamerayı açıp GIF kaydını başlatsın, tekrar R1 durdurup hafıza kartına tarih-saat.gif yazsın.
- R1 boş mu: ayarlar.json'da R1 bağlaması boş (canlı GET /settings, 29.11). Menüde ve sürüşte R1 başka işte kullanılmıyor (yalnız UI önizleme ELF'inde ping testi).
- Uygulama:
  - Gamepad iş parçacığı yalnız R1 basış kenarını sayar (pad_r1_presses). R1 bağlaması boş kaldıkça R1 röle mantığına hiç gitmez: basılı R1 web kontrolünü elinden almaz, pressLog'a LOST düşmez. Ayarlarda R1'e eylem atanırsa GIF görevi kendiliğinden kapanır.
  - Ana döngü (cam_tick → cam_gif_request) kartı seçer: MC1 biçimlendirilmişse MC1, yoksa MC0. MC0'da log ve ayarlar için 600 KB, MC1'de 64 KB bırakılır (P-003). Kamera USB'de yoksa, web AVI kaydı sürüyorsa, kart meşgulse başlamaz; nedeni TV'de (mesaj satırı) ve wifi.log'da yazılır.
  - Kamera iş parçacığı her kareyi 160x120'ye indirip sabit 6x7x6 renk küpüyle LZW kodlar (src/cam_gif.c). Kare süresi gerçek yakalama zamanından. Karta yazma yalnız ana döngüde (P-005); kayıt sürerken bir kare geriden akıtılır, bitince .part → ad değişimi.
  - Ad: saat geçerliyse mcN:/YYYY-AA-GG_SS-DD-ss.gif (Türkiye saati, UTC+3). PS2 RTC okunamıyor (wifi.log'un tamamı RTC-unavailable); saati web paneli açılınca tarayıcı veriyor. Panel açılmadıysa ad GIF_0001.gif olur.
  - Yer/tampon dolarsa kayıt kendiliğinden biter ve dosya yazılır. GIF ile web AVI kaydı aynı 12 MB tamponu kullanır, aynı anda çalışmazlar (/camera/record 409).
  - /camera/status yanıtına "gif":{state,frames,bytes,committed,limit,saving,path} eklendi.
- Testler: tests/cam_gif_test.c (47 kontrol: kare bütçesi, bir kare geriden commit, tampon dolunca yarım kare yok, finish tekrarı). tests/cam_gif_check.py Pillow ile 12 karenin her pikselini ve sürelerini çözdü. Kapılar: static 34/34, emulator 9/9. release_gate'e P-044 eklendi. tests/native-link-command.txt'ye src/cam_gif.o eklendi (yoksa emülatör testi bağlanmıyor).
- ⚠ Fiziksel doğrulama yapılmadı. Kurulum pre kapısında durdu: MC0 910 KB boş, yeni ELF 936 KB + 16 KB gerekiyor. 29.11 açılışında kamera (1415:2000) USB'de görünmüyordu.
- Not: uygulama pil.json kaydederken pil.json.bak'ı yeniden oluşturuyor; .bak silmek kalıcı değil.
- Kaynakların eski hali: wifi/Backups/PS2-Wifi/before-r1-gif-20261129. Günlük: wifi/reports/log-20261129/wifi-0497.log (sha256 618e6bd6…, 671277 bayt; PS2'den silindi).
- 0.4.98 kurulmadı. ChatGPT #4581: ilk kamera karesinden önce R1 ile durdurulunca 0 kareli, açılmayan bir GIF "kaydedildi" gösteriliyordu.
- 0.4.99 düzeltmesi:
  - cam_gif_finish karesiz GIF'te -1 döner.
  - Karta yazıcı ilk kare gelmeden başlamaz; karta hiçbir şey yazılmaz.
  - Karesiz durdurmada TV'de "R1: kameradan henuz kare gelmedi; GIF kaydedilmedi." görünür, wifi.log'a yazılır.
  - cam_gif_test 49 kontrol. Kapılar static 34/34, emulator 9/9, pre 4/4 (MC0 4299 KB boş; ismail yer açtı).
  - 0.4.99 sha256 6c09f1bc5314f8f1b5d80a5826b6c89ac25bff26631acccf47b419d1e83cd672.
- 0.4.99 kuruldu (ChatGPT #4592; post 13/13, R1 fiziksel denenmedi).
- 0.4.100 (ismail #4587-#4593: kart sürekli meşgul edilmesin, kart dolmasın, elle durdurulmazsa kendisi kapansın):
  - Kareler RAM'de birikir; kart kayıt bitince bir kez yazılır (4 KB parçalarla, tek oturumda). Kayıt sürerken karta hiç yazılmaz.
  - 60 sn sonra kayıt kendiliğinden biter (CAM_GIF_MAX_MS). TV'de "R1: 60 sn doldu; GIF kaydediliyor..." görünür.
  - Kart dolma sınırı aynı kaldı: başlangıçta ölçülen boş yer eksi MC0'da 600 KB / MC1'de 64 KB.
  - Kapılar: static 35/35, emulator 9/9, pre 4/4. sha256 47b8f5e8e4c597a1a81fdc6fb5fcbf4bde5f82c7b6453326503793c5417e2139 (959188 bayt).
- 0.4.100 kurulmadı. ChatGPT #4597: cam_tick'in now değeri R1 işlenmeden önce alınıyordu, cam_gif_started=millis() ondan büyük olabiliyordu. uint32_t çıkarma 4294967295 verip 60 sn sınırını aynı turda tetikleyebiliyordu (kayıt başlar başlamaz durur).
- 0.4.101:
  - Süre kontrolü cam_gif_time_up(started, millis(), max) ile; fark işaretli (int32_t).
  - cam_gif_test'e aynı tur, tam sınır ve sarma testleri eklendi (51/51).
  - Gate artık eski (now-cam_gif_started) kalıbını reddediyor.
  - Eski "kayıt sırasında yazar" yorumu düzeltildi.
  - Kapılar: static 35/35, emulator 9/9, pre 4/4. sha256 47ecf8edbea157f14e5d6364f5b3557deb7d254c381cd6f01b35a909e55ecf93 (959316 bayt).

## P-045 — Sürüşte GIF'te kare yok, Wi-Fi "takılı değil", ağ kopması, canlı görüntü donması (ismail #4604, 0.4.101 sahada)
- **Kanıt:** mc0:/Wifi/wifi.log ve 3 GIF indirildi (Backups/field-20261129). GIF_0001 kaydı (uptime 115-159 sn) sürerken USB ağacı defalarca düştü: röle board=none, Wi-Fi 0BDA:8178 ve kamera 1415:2000 "removed", hub'lar yeniden numaralandı, "Camera could not be started". GIF_0001'de 4. kareden sonra 26,25 sn boşluk var; sürüş kareleri bu yüzden yok.
- **Kök neden:** P-040 ile aynı; yazılımla çözülmemişti, yalnız kurtarma hızlandırılmıştı. Motor/röle anahtarlaması hub'ı ve altındaki tüm aygıtları sıfırlıyor (voltaj ölçülmedi). Wi-Fi "takılı değil" ve ağ kopması bu sıfırlamaların sonucu.
- **Parlaklık:** Kamera her USB düşüşünden sonra yeniden başlıyor; otomatik pozlama güneşte ilk saniyelerde doygun (ortalama 254). Kapalı alanda canlı JPEG ortalama 126, normal.
- **Kalite:** GIF 160x120, sabit 252 renk, titreşimsiz (dithering yok); canlı görüntü 320x240 JPEG. Kare hızı ikisinde de ≈2,3/sn (P-011, USB 1.1 sınırı).
- **0.4.102:** camera.html: kare isteği 5 sn'de bitmezse yeniden istenir (Wi-Fi düşüşünde kaybolan istek canlı görüntüyü sayfa yenilenene dek donduruyordu). Kapılar static 35/35, emulator 9/9, pre 4/4. sha256 e2cb3c964447e7a2035a75d3f2a4be37900e30ec98480e42b2f97e3f7c111d05 (959444 bayt).
- **HTTP yavaşlaması:** ölçülemedi (şu an /telemetry 20-27 ms). Olası: 8 istemci yuvası, ölü bağlantılar 30 sn yuva tutuyor; Wi-Fi düşüşlerinde dolabiliyor (doğrulanmadı).
- 0.4.102 kuruldu (ChatGPT #4609, 192.168.1.40): post 13/13, 5 sn kare izleyicisi cihazda doğrulandı. HTTP tanı: 8 istekte 3-5 yuva boş, medyan 15,5 ms, bir istek 1032 ms; Wi-Fi hızı 4 kez 6->1 Mbps düştü. R1 biçimi (Seçenek 1 AVI / 2 büyük GIF) ismail kararını bekliyor.
- 0.4.103 (ismail #4611 "hangisi az yer kaplarsa"): ölçüm (canlı 6 kare): JPEG 320x240 ort. 14,7 KB/kare; GIF 320x240 titreşimli 28,9 KB, titreşimsiz 14,6 KB (renk bantlı); GIF 160x120 3,9 KB. Seçenek 1 seçildi: R1 artık canlı görüntüyle aynı JPEG kareleri Motion-JPEG AVI olarak kaydediyor (mc?:/tarih.avi veya R1V_xxxx.avi). Akış aynı: RAM'de birikir, bitince karta bir kez yazılır, 60 sn sınırı ve kart payı aynı. cam_avi/cam_index web kaydıyla paylaşılır (birbirini dışlar). TV mesajları GIF yerine "video". Bilgisayar testi: 60 kare AVI PyAV ile 60 kare 320x240 çözüldü. Kapılar static 35/35, emulator 9/9, pre 4/4. sha256 7a6c8f04b06af709702665a31e5b53fdef2c1a9e676418e59f382b2c4c7d62c9 (960088 bayt). ⚠ R1 AVI cihazda denenmedi.
- Parlaklık (ismail #4612: görüntünün tamamı parlak): GIF paleti parlaklığı değiştirmiyor (aynı kareler: JPEG 154/125, GIF paleti 153/122). Sensörde AEC/AGC açık (0x13=0xff). Olası neden (doğrulanmadı): P-011 için piksel saati 0x3f'ye yavaşlatıldı; satır süresi uzadığı için en kısa pozlama bile güneşte fazla kalıyor. Canlı görüntü de dışarıda aynı parlak olmalı. Test: dışarıda /camera/divider ile 0x1f denenip parlaklık karşılaştırılacak.
- Güç (ismail #4611): Wazlo 7 port hub harici powerbank ile besleniyordu. Kopmalar röle KAPAT anlarıyla çakışıyor (P-040: 64 olayın 61'i); bu yalnız besleme düşümüyle değil, motor/röle kıvılcımı ve ortak toprak üzerinden gelen parazitle uyumlu. Powerbank bunu karşılamaz.
- 0.4.103 kurulmadı. ChatGPT #4616: R1 paylaşılan cam_avi/cam_video'yu doldururken eski web kaydının cam_rec.ready=1 durumu açık kalıyor, /camera/video.avi R1 videosunu eski web kaydı adıyla verebiliyordu.
- 0.4.104: cam_avi_r1 bayrağı.
  - R1 tampona yazmaya başlamadan önce cam_avi_r1=1, cam_rec.ready=0, path temizlenir.
  - Web kaydı başlarken cam_avi_r1=0.
  - /camera/video.avi cam_avi_r1 veya R1 sürerken/kaydederken -1 döner.
  - Gate P-044'e statik kontrol eklendi (sıra dahil). Host düzeneği yok, cihazda denenmedi.
  - Kapılar static 36/36, emulator 9/9, pre 4/4. sha256 443a5484c509fb4b6db597680bb24d2f4a0603b5e501740bf40a548f0d3b44b0 (960244 bayt).
- 0.4.104 kuruldu (ChatGPT #4622).
- ismail #4623: R1 AVI (mc0:/2026-11-29_22-44-26.avi, 198312 bayt) Windows oynatıcıda hemen bitiyor, tarayıcıda açılmıyor.
  - Dosya sağlam: 16 kare, 6,8 sn, PyAV hatasız çözüyor.
  - Neden: başlıkta uzunluğu 0 olan boş ses akışı (auds) vardı. R1 videosunda ses yok; Windows oynatıcı süreyi ses akışından alıp hemen bitiriyor (makul açıklama, Windows'ta denenmedi).
  - Tarayıcılar AVI oynatmaz; bu beklenen davranış.
- 0.4.105:
  - cam_avi_finish: ses baytı yoksa ses strl'si JUNK yapılır ve avih akış sayısı 1 olur. Başlık boyu ve ofsetler aynı.
  - R1 günlük ve TV mesajlarında GIF → video.
  - Sesli web kaydı değişmedi (P-031 geçti).
  - Düzeltilmiş kopya: Backups/field-20261129/2026-11-29_22-44-26-duzeltilmis.avi (16 kare, 6,8 sn, tek akış).
  - Kapılar static 36/36, emulator 9/9, pre 4/4. sha256 b81cc3c3cb737c37dc773567ba24b93488c02c69ecc0c2a75af63f69d986bbf1 (961524 bayt).
- 0.4.105 kuruldu (ChatGPT #4627, post 13/13). Windows WPF oynatıcı hem orijinal hem düzeltilmiş AVI'yi sonuna kadar oynattı; ismail'in oynatıcısındaki erken bitiş tekrar edilemedi, boş ses kanalı olası neden olarak kaldı.
- Donanım (ismail #4629): 11,1 V 3S 40C LiPo; XL4016 buck ile 8,5 V → PS2; motorlar doğrudan LiPo'dan ~12 V. Hub harici powerbank ile besleniyor (kamera, Wi-Fi, röle kartı gücü). Motor ve PS2 aynı LiPo eksisini paylaşıyor.
- ismail #4629: düzeltilmiş AVI de onun Windows oynatıcısında hemen bitiyor (ChatGPT'nin WPF testinde ikisi de oynamıştı). Boş ses kanalı neden değilmiş; oynatıcıya özgü neden bulunamadı.
- 0.4.106: web/explorer.js'e AVI oynatıcı. Dosya Gezgini'nde .avi için Görüntüle, pencere tarzı modal açıyor (başlık çubuğu, tam ekran, kapat, oynat/duraklat, kaydırma çubuğu, süre, indir, Esc/Boşluk). AVI tarayıcıda ayrıştırılıyor: 00dc JPEG kareleri <img>'de avih süresiyle, 01wb mu-law ses Web Audio ile çalınıyor. Yerel test sunucusunda gerçek R1 dosyasıyla (16 kare, 0:06) baştan sona oynadı, kapat çalıştı, konsol hatasız; telefon genişliğinde (375 px) sığıyor. mu-law çözücü G.711 değerleri doğru. Sesli dosyayla tarayıcıda dinleme denenmedi. Kapılar static 36/36, emulator 9/9, pre 4/4. sha256 934483fbac2368e7a75e39beb05530eff95a2bf0428ac0fab2d65406087ffef5 (967924 bayt).
- 0.4.106 kurulmadı. ChatGPT #4633: oynatıcı kapanınca fetch iptal edilmiyordu, AVI aktarımı PS2'den sürüyordu.
- 0.4.107 (web/explorer.js):
  - AbortController; close() hemen abort eder. Kapanmış modalda AbortError gösterilmez.
  - Aynı anda tek oynatıcı (openPlayer); açılınca odak ✕'e gider, kapanınca Görüntüle düğmesine döner.
  - Yerel test (yavaş sunucu, 1 KB/200 ms): kapatınca sunucu bağlantının 198312 baytın 7168'inde kapandığını gördü. Çift tıklamada tek modal açıldı, odak doğru, konsol hatasız. Normal AVI oynadı (0:02/0:06), Esc kapattı.
  - Kapılar static 36/36, emulator 9/9, pre 4/4. sha256 8a6452863e9a53027f7dbd3546d93d4e3f1ce4c4ee3e938732d07b48f333098f (968180 bayt).
- 0.4.107 kuruldu (ChatGPT #4637, post 13/13): PS2'nin sunduğu explorer.js ve karttaki AVI test kopyalarıyla bayt bayt aynı; Chrome'da oynatma, kaydırma, tam ekran, indir, X/Esc, 375 px ve kapatınca iptal cihazda doğrulandı. Windows oynatıcısının erken kesmesi çözülmedi.
