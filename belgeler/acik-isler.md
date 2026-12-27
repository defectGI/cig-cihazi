# Açık işler

Öncelik: **1** kart sipariş edilmeden, **2** ilk kartta, **3** sonra. Biten iş silinir, [DEGISIKLIKLER.md](../DEGISIKLIKLER.md) dosyasına geçer.

| # | Öncelik | Alan | İş | Bitti sayılır |
| --- | --- | --- | --- | --- |
| 1 | 1 | Elektronik | Şemayı KiCad 8+ ile açıp ERC çalıştır. U9'un paralel çıkışları beklenen uyarı | geri kalan uyarı açıklandı |
| 2 | 1 | Elektronik | Kartı ikinci bir göz incelesin: anten yolları, AVCC bölgesi, U9'un yolu | not düşüldü |
| 3 | 1 | Elektronik | BZ1 (MLT-8530) bacak ölçüsünü veri sayfasıyla karşılaştır; kartta CUI CMT-8504 ayak izi var | uyuyor ya da ayak izi değişti |
| 4 | 1 | Elektronik | Üç dosyayı SpiFab'ın teklif ekranına yükle, yüzey kaplamayı seç (öneri ENIG) ([ureticiler.md](ureticiler.md)) | sipariş verildi |
| 5 | 1 | Mekanik | Kutuyu bir kere bas: boş su testi, eldivenle pil kapağı, kolun kilidi, antenler yerine oturuyor mu; tart | iki peçete kuru, ikisi de eldivenle açılıyor |
| 6 | 2 | Hepsi | [Devreye alma](7-devreye-alma.md) adımları | tablo dolu |
| 7 | 2 | Yazılım | `dsp_pencere()` süresini ölç; 16 ms'yi geçerse frekans taramasını daralt | < 10 ms |
| 8 | 2 | Elektronik | Kapalı BSS138'lerin savak gerilimi, yayında | < 45 V |
| 9 | 2 | Elektronik | Gerçek çubuklarda, **kutunun içinde piller takılıyken** L ve Q ölç; `anten.py`, `yakinlik.py` ve `ayarlar.h` tahminlerini düzelt. İkinci bir işaret üreteciyle bir antene sinyal verip ötekinde ne çıktığına bak | K kodları ortalarda, komşu antende en çok %30 |
| 10 | 2 | Hepsi | Ticari bir cihazla iki yönlü deneme | 10 m'de iki yön de çalışıyor |
| 11 | 2 | Elektronik | Yayın, arama ve OFF akımını ölç, `guc.py` tahminlerini düzelt; −20 °C'de 72 saat dene | belge 3'teki tabloda ölçülen değer |
| 12 | 2 | Mekanik | Buzzer film altından yeterince duyuluyor mu | duyuluyor ya da delik/film değişti |
| 13 | 2 | Yazılım | Bekçiyi gerçek kartta dene: `for(;;);` koyup bekle. Pil eşiklerini lityum ve alkalinle ayarla | 10 sn içinde yayına dönüyor; "son" uyarısı en az birkaç saat önce geliyor |
| 14 | 3 | Yazılım | Aramanın ilk saniyelerinde fazladan görünen cihaz | `make test`te ve ekran resimlerinde yok |
| 15 | 3 | Elektronik | R7: 450 kHz engelleme; R8: ekran modülü ile buzzer'ın alt sıcaklık sınırı | belge 1'de durum güncel |
| 16 | 3 | Yazılım | PlatformIO ile derlemeyi dene ya da `platformio.ini`'yi sil | biri yapıldı |
| 17 | 3 | Hepsi | Lisans seç | `LICENSE` dosyası var |

## Bilinen riskler

- **Ferrit çubuklar.** Malzemesi belirsiz ucuz çubukların Q'su düşük olabilir; menzil Q ile doğru orantılı gerilim kaybeder. En erken öğrenilecek şey bu: kart gelmeden de bir LCR metreyle ölçülebilir.
- **Ekran modülü.** Aynı görünen OLED'lerin bacak sırası değişebiliyor. J6 GND-VCC-SCL-SDA ister.
- **Ekranın ve USB'nin gürültüsü.** Alıcının yanında duruyorlar, simülasyonda yoklar.
