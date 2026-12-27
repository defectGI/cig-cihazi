# Kart sürüm 2'yi çizen betikler (arşiv)

Asıl kaynak artık `../kicad`. Bu betikler sürüm 2'nin nasıl çıktığını gösterir. **Çıktılarını `../kicad` üstüne yazma**, elle yapılan değişiklikler gider.

| Sıra | Dosya | İş |
| --- | --- | --- |
| 1 | `design.py` | Devre: her parça, her bacağın ağı |
| 2 | `build.py` | Parçaların yeri, kart çizgisi, güç katmanları |
| 3 | `fanout.py` | Güç bacaklarından iç katmanlara delikler, `kart.dsn` |
| 4 | freerouting | `java -jar freerouting.jar -de kart.dsn -do kart.ses -mp 100 -mt 0` (30.10.2023 derlemesi, sha256 `9084a488…e3102`) |
| 5 | `finish.py` | Yolları karta işler, GND dökümü, yazılar, DRC |
| 6 | `sema_uret.py` | `design.py`'den KiCad şeması |
| 7 | `baglan.py` | Karttaki parçaları şemaya bağlar, başlık bloğunu yazar |

`yonlendirme.ses` sürüm 2'nin yönlendirme sonucu. 4. adım yerine `cp yonlendirme.ses kart.ses` ile aynı kart çıkar.

Öğrenilenler:

- AVOP dış katmanda yol olarak çekilince bir ağ açıkta kalıyordu; iç katmanda kendi bölgesi verilince hepsi bağlandı.
- Yönlendirici `-mt 0` ile (çok iş parçacığı kapalı) çalıştırıldı.
- VBUS geniş sınıftayken kenar açıklığı tutmadı; 0,3 mm'ye indirildi.
- Yönlendirme sınırı sol, üst ve altta 0,2 mm içeride. Sağda da içeri alınınca TXPWM yolu kapanıyor.
- U5'in yeri değişince IZ ağı bağlanamıyordu; birkaç yer denenip (47,5; 43,4; 270°) seçildi.
