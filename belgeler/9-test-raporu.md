# 9. Test raporu

Kart 2, yazılım 0.2.0, kutu 3. Tarih: 2026-12-27.

**Hepsi bilgisayarda.** Gerçek ölçüm yok. Ölçüm geldikçe ilgili satırın yanına yazılır, simülasyon değeri silinmez: ikisinin farkı modelin ne kadar doğru olduğunu gösterir.

Ham çıktılar: `yazilim/test/sonuclar/0.2.0-*.txt` (öncekiler `0.1.0-*`). Yeniden üretmek için komutlar her başlığın yanında.

## Alma (`make test`, `test/sim.c`)

10 saniye dinleyince bulma oranı, uzaklık başına 100 deneme, rastgele frekans ve ritim:

| Uzaklık | Antenler karşılıklı | Verici yan yatık |
| --- | --- | --- |
| 20–25 m | %100 | %100 |
| 30 m | %100 | %98 |
| 35 m | %100 | %17 |
| 40 m | %85 | %0 |
| 45 m | %6 | %0 |

| | |
| --- | --- |
| Boş havada yanlış alarm | 30 dakikada 0 |
| Fazladan görünen cihaz | tek vericili 1800 denemede 3 |
| Mesafe hatası (ortalama) | 25 m'ye kadar %1–3, 40 m'de %7 |
| Yön hatası, 10 m | 1°'nin altında |

Modelde olmayanlar: gerçek kentsel/elektronik parazit, kar ve beden etkisi, komşu telefon, ferritin gerçek Q'su. Gürültü ngspice'tan alındı.

## Birden çok cihaz (`test/sim.c`)

20 saniye dinleme, 3–25 m arası, 200 rastgele sahne. Tablo: cihaz sayısını doğru bulma oranı.

| Gömülü | Frekanslar farklı | Frekanslar 5 Hz içinde |
| --- | --- | --- |
| 2 | %98 | %92 |
| 3 | %93 | %71 |
| 4 | %81 | %21 |

İşaretlenen cihazın 60 saniye işaretli kalması: 100 sahnede 93.

## Sanal arama (`test/arayuz.c`)

Cihazın gerçek kodu; 60 × 60 m alan, 1 m civarı derinlik, arayan oku takip ediyor, sahne başına 10 dakika.

| Gömülü | Bulunan | Hepsi bulunan sahne | Sonuncuyu bulma (ortalama) |
| --- | --- | --- | --- |
| 1 | 20 / 20 | 20 / 20 | 105 sn |
| 2 | 39 / 40 | 19 / 20 | 211 sn |
| 3 | 59 / 60 | 19 / 20 | 335 sn |
| 4 | 73 / 80 | 13 / 20 | 478 sn |

Boş yere işaretleme: sırayla 1, 0, 3, 6 kere. 0.1.0 ile fark arama kodundan değil, testin başka rastgele sayılarla koşmasından. Süreler sanal arayanın yürüyüşüne ait, insanla karşılaştırma için değil; iki yazılım sürümünü karşılaştırmak için kullan.

Bizim cihazların numarası: 393 eşleşmede 381 doğru, 0 yanlış, 12 `?`. Yabancı cihaza yanlışlıkla numara verme: 197'de 5.

## Takılı tuş (`test/arayuz.c`)

| Durum | Sonuç |
| --- | --- |
| Yayındayken tuş basılı kaldı | en uzun ara 6,6 sn, sonra yayın sürüyor |
| Tuş basılı açıldı, bırakılmadı | normal açılıyor, yayında |
| Aramada hareketsiz + tuş basılı | süre dolunca yayına dönüyor |
| Basılı aç, bırak, tekrar bas | USB yükleme modu |

## Güç ve pil (`test/arayuz.c`)

| | |
| --- | --- |
| Yayında, ekran kapalıyken 24 MHz'te geçen süre | %90 |
| ADC açık / yükselteç açık | %5 / %0 |
| İşlemci yavaşken yayın, ekran, ses ya da ADC kullanıldı mı | 0 kere |
| Pil 40 saatte biterken uyarı sayısı (düzgün düşüş) | azaldı 1, bitiyor 5, son 11 |
| Gerilim sınırda gidip gelirken (soğuk) | azaldı 1, bitiyor 5, son 16 |
| En sık uyarı / en uzunu | 30 dakikada bir / 1 saniyeden kısa |
| Kol yanlışlıkla ARA'da, yürüyor, cihaz yok | 21 dakikada 4 hatırlatma |

Pil ömrü hesabı: belge 3, "Güç bütçesi".

## Verici (`make -C elektronik simulasyon`, ngspice)

| Darbe genişliği | Anten | Akım | 10 m'de alan |
| --- | --- | --- | --- |
| 8 | 4,5 V | 30 mA | 0,44 µA/m |
| 14 | 7,7 V | 51 mA | 0,75 µA/m |
| **27 (hedef)** | **14,9 V** | **99 mA** | **1,45 µA/m** |
| 40 (en çok) | 21,9 V | 145 mA | 2,14 µA/m |

En büyük ayarda bile 2,23 µA/m sınırının altında. Q = 80 varsayıldı; gerçek çubukta farklı çıkarsa bütün tablo kayar.

## Kart (`make -C elektronik denetle`)

147 parça ve 94 ağ, şema ile kart bacak bacak aynı. Bağlanmamış uç 0, açıklık hatası 0.

## Kutu (`make -C mekanik denetle`)

351 parça çiftinde çakışma yok.

| | |
| --- | --- |
| Kol YAYIN'da kilitli | 12° ve 20° çevirince tırnak karşı koyuyor |
| Kolu dışarı çekince | 1,9 mm'de baştan sona serbest |
| YAYIN'a dönerken | kol kendiliğinden en çok 1,6 mm kalkıyor, sonunda yuvaya düşüyor |
| Mandallar | kapalıyken oturuyor, kapağa 0,4 mm bastırınca dönüyor, gövdeye çarpmıyor |
| Su, her şey kapalı | içerisi ve pil odası kuru |
| Su, **pil kapağı açık** | pil odası doluyor, elektronik kuru |
| Film, USB kapağı, kapak ya da oda membranı, kablo silikonu eksikken | sızıyor, yani test sızıntıyı yakalıyor |

| Antenlerin birbirine bağı (sınır 0,006) | X–Y 0,000, X–Z 0,001, Y–Z 0,001 |
| Kart, X, Y, Z antenleri | üstten düz inip yerine oturuyor |
| Yanlış takma: X çubuğu Y'ye, Y ya da Z makarası başka yere, kart ve kapak ters | hiçbiri girmiyor |
| M3 × 12, üç ayrı yerde | deliğin dibine dayanmıyor |

Su testi geometrik (0,4 mm küpler). Contanın gerçekten ezilmesi, baskının gözenekleri ve mandalın dayanımı hesapta yok. Antenlerin bağı hesap, ±%20.

## Dayanım (`make -C mekanik dayanim`, sonlu elemanlar)

Aynı yük, aynı malzeme (E = 2000 MPa), Ø 28–40 mm'ye yayılmış 300 N. Gerilme, en zorlanan 20 mm³'te.

| | Kutu 2 | Kutu 3 |
| --- | --- | --- |
| Kapağın ortası | 1,76 mm, 15 MPa | 1,09 mm, 25 MPa |
| Kapak, 1 m su | 0,17 mm | 0,15 mm |
| Gövde yanlardan (önde / arkada) | 1,17 / 0,90 mm, 29 / 25 MPa | 1,27 / 1,30 mm, 30 / 28 MPa |
| Tabanın önü | 1,72 mm, 25 MPa | 2,05 mm, 30 MPa |
| Önden | 0,18 mm, 16 MPa | 0,18 mm, 17 MPa |

Basılmış ASA ve PETG katman boyunca kabaca 40 MPa'ya dayanır, katmanlar arasında daha az. Düşme ve soğuk hesapta yok.

## Denenmeyenler

Gerçek kart, gerçek kutu, ticari cihazla uyum, akım ve pil ömrü, soğuk, eldivenle kullanım, saat geçişi ve bekçi zamanlayıcısı, düşme, PlatformIO ile derleme, KiCad ERC'si, `make yukle`.
