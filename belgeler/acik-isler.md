# Açık işler

Öncelik: **1** kart sipariş edilirken, **2** ilk kart gelince, **3** sonra. Biten iş silinir, [DEGISIKLIKLER.md](../DEGISIKLIKLER.md) dosyasına geçer.

| # | Öncelik | Alan | İş | Bitti sayılır |
| --- | --- | --- | --- | --- |
| 1 | 1 | Elektronik | Kart 3'ün üç dosyasını SpiFab'ın teklif ekranına yükle, yüzey kaplamayı seç (öneri ENIG) ([ureticiler.md](ureticiler.md)). Önizlemeyi yerleşim çizimiyle karşılaştır ([dört madde](8-uretim-ve-montaj.md#kartı-sipariş-et)). 5 taneden fazla alma | sipariş verildi |
| 2 | 1 | Mekanik | Kutuyu bir kere bas: boş su testi, eldivenle pil kapağı, kolun kilidi, antenler yerine oturuyor mu; tart | iki peçete kuru, ikisi de eldivenle açılıyor |
| 3 | 2 | Hepsi | [Devreye alma](7-devreye-alma.md), ölçü aleti istemeyen tablo | beş satır da tutuyor |
| 4 | 2 | Hepsi | Ticari bir cihazla iki yönlü deneme | 10 m'de iki yön de çalışıyor |
| 5 | 2 | Mekanik | Buzzer film altından yeterince duyuluyor mu | duyuluyor ya da delik/film değişti |
| 6 | 2 | Elektronik | Osiloskobu ve multimetresi olan birini bulursak devreye almanın ikinci tablosu: yayın gerilimi, akımlar, kapalı anahtarın gerilimi | test raporunda ölçülen sütunu dolu |
| 7 | 2 | Yazılım | Pil eşiklerini lityum ve alkalinle ayarla; −20 °C'de 72 saat dene | "son" uyarısı en az birkaç saat önce geliyor |
| 8 | 3 | Elektronik | Ekran modülünün alt sıcaklık sınırı; BZ1'in veri sayfasındaki ped ölçüsü | belge 3 güncel |
| 9 | 3 | Yazılım | Frekansları 5 Hz'ten yakın üç ve daha çok yabancı cihazı saymak | `sim` bölüm 5'te 3 cihaz ≥ %80 |
| 10 | 3 | Yazılım | PlatformIO ile derlemeyi dene ya da `platformio.ini`'yi sil | biri yapıldı |

## Bilinen riskler

- **Kendi gürültüsü hesaptan.** İşlemcinin akımı veri sayfasından, antene ulaşan payı kart çiziminden. Gerçeği üç kat fazlaysa da testler geçiyor; daha da fazlaysa menzil düşer. KENDİNİ TEST'teki `MENZİL` ve `NA/M` bunu gösterir.
- **Ferrit çubuklar.** Malzemesi belirsiz ucuz çubukların kalitesi düşük olabilir. Cihaz ölçüp söyler (`Q`); 20'nin altında uyarır. 30 ile 100 arası testlerde denendi.
- **Ekran modülü.** Aynı görünen OLED'lerin bacak sırası değişebiliyor. J6 GND-VCC-SCL-SDA ister. SH1106 sürücülü olan da çalışır, görüntü 2 nokta kayar.
- **Dizgi hatası.** Simülasyonda aranmaz. İlk sipariş bu yüzden 5 kart.
