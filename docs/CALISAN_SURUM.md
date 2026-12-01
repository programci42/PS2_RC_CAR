# Gerçek PS2'de doğrulanmış çalışan sürüm

Bu dosya, gerçek PS2 Slim (SCPH-70004) üzerinde baştan sona doğrulanmış son
sürümü kaydeder. Bir sonraki sürüm sorun çıkarırsa geri dönülecek yer burasıdır.

## 0.4.56 — 15.11.2026, 15:09 (ismail #3943: hepsi çalışıyor)

| | |
|---|---|
| Dosya | `C:\ps2dev\projeler\rtl8192cu-test\Derlemeler\Wifi-0-4-56.elf` |
| SHA-256 | `e571339d5ee9a70d4081a3e2cca00feeee5dc2bf4d89b386ff326445b58e8ad9` (yedek: `role\wifi\Backups\PS2-Wifi\`) |
| Kaynak | `C:\ps2dev\projeler\role\wifi` (VERSION 0.4.56) |
| USB düzeni | Wazlo 7 portlu hub. Arkasında PS3 Eye 1415:2000, Wi-Fi 0BDA:8178 ve yeni röle kartı USBRelay8 16C0:05DF (hub yolu 1/4). |

ismail'in onayladıkları:

- Kamera: canlı görüntü 3,5–4,5 kare/sn. 0.4.55'te yaklaşık 2,2 idi; artış TCP
  kayan pencereden (P-027).
- Wi-Fi bağlı.
- USB hub çalışıyor.
- Yeni röle kartı: 8 rölenin hepsi tıkladı. Claude web üzerinden her röleyi
  1,5 sn açtı; kart her seferinde doğru biti geri bildirdi ve stop sonrası maske 0
  oldu.

Statik ve emülatör kapıları: static 25/25 (P-027 dahil), emulator 9/9, pre 4/4.

Not: Çok kısa açma-kapama darbelerinde (ChatGPT testi) röle mekanik olarak
çekmiyor. Kart geri bildirimi doğru olsa bile ses gelmiyor. Röle testinde her
röleyi en az yaklaşık 0,5 sn açık tutun.

## Önceki doğrulanmış: 0.4.54 — 14.11.2026, 22:24 ve sonrası

| | |
|---|---|
| Dosya | `C:\ps2dev\projeler\rtl8192cu-test\Derlemeler\Wifi-0-4-54.elf` |
| Yedek (SHA-256 adlı) | `C:\ps2dev\projeler\role\wifi\Backups\PS2-Wifi\` |
| Kaynak | `C:\ps2dev\projeler\role\wifi` (VERSION 0.4.54) |
| Konsol | 192.168.1.36, kart MC0 `mc0:/Wifi/WIFI.ELF` |
| USB düzeni | Wazlo 7 portlu hub (iki iç hub 0A05:7211) arkasında PS3 Eye 1415:2000 ve Wi-Fi 0BDA:8178 |

Ölçülen durum:

- **`release_gate.py post`: 13/13.**
  - Gamepad bağlı ve tepki veriyor; en uzun boşluk 11 ms.
  - TV çizimi çalışıyor, Wi-Fi bağlı.
  - USB ağacı hatasız, günlük yazılıyor, MC0'da 1084 KB boş.
- **Kamera testi (`tools/camera_live_test.py`): 14/14.**
  - Canlı görüntü yaklaşık 2,2–2,4 kare/sn.
  - Fotoğraf indirme çalışıyor.
  - Kayıt başlat, duraklat, devam ve bitir çalışıyor; AVI 24/24 kare, süre doğru.
  - MC1 boşken hata mesajı veriyor.
- **IOP boş bellek:** 1272 KB.
- **Uzun süreli çalışma:** ismail #3917'de onayladı. Claude'un sağlık izleme kaydı
  da tuttu (`tools/health_monitor.py`).

0.4.54'ün içerdiği düzeltmeler (ayrıntılar `SORUNLAR_VE_COZUMLER.md`'de):

- P-016: Kamera video tamponu yalnız kayıt başlayınca ayrılır.
- P-021: Gamepad/video iş parçacıkları açılış modülleri yüklendikten sonra
  başlar; TV çıkışı hep açık.
- P-024: Röle kartı yokken USB sürücüsünü 6 sn'de bir yeniden bağlama
  kaldırıldı.
- P-025: Wi-Fi firmware checksum bayrağı korunur.
- P-026: USB aygıtı çıkarınca IOP çökmesi giderildi.
- Ayrıntılı günlük (ChatGPT, 0.4.53): tarih/saat, sürüm, INFO/ERROR, aygıtlar ve
  ağ adımları.

## Sonraki sürüm: 0.4.55 (henüz fiziksel PS2'de doğrulanmadı)

0.4.54'e ek olarak:

- Görüntü varsayılanı 180° döndürme (ismail #3917).
- Yazılımsal beyaz dengesi. Gerçek kamera karesinde beyaz alanlar Cb 104,6'dan
  125,6'ya geldi (nötr 128), sarılık gitti.
