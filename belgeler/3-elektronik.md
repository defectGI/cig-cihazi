# 3. Elektronik

Kaynak: `elektronik/kicad/`. Hızlı bakmak için: [şema (PDF)](../elektronik/uretim/sema.pdf), [yerleşim çizimi](../elektronik/uretim/yerlesim-cizimi.pdf), [resimli bağlantı](../elektronik/sema/baglanti-semasi.pdf). Kartın üstünde parça numarası yazmaz (yer yok), hata ararken yerleşim çizimini aç.

## Şema sayfaları

| Sayfa | İçinde |
| --- | --- |
| `guc-usb` | Pil girişi, USB/pil seçimi, iki regülatör, pil ölçümü, USB-C |
| `islemci` | STM32G431, kristal, BOOT düğmesi, SWD |
| `arayuz` | Yan kol sensörleri, ekran, hareket sensörü, tuş, LED, buzzer |
| `verici` | Sürücü, alıcı anahtarı, yayın izleme, orta gerilim, yükselteç beslemesi anahtarı |
| `alici-x`, `-y`, `-z` | Anten girişi, ayar kondansatörleri, iki kademeli yükselteç. Üçü de aynı devre, değerler farklı |

Sayfalar arası bağlantı genel etiketle: aynı ad aynı tel.

## Bloklar ve neden böyle oldukları

**Güç seçimi (Q1, D1, R1).** USB takılınca VBUS Q1'in kapısını yükseltir, pil ayrılır, kart D1 üzerinden USB'den beslenir. Pil hiçbir zaman şarj edilmez.

**İki regülatör (U6, U7).** AVCC yükselteçleri ve ADC'yi, 3V3 geri kalan her şeyi besler. Aynı VSYS'ten ayrılırlar; amaç işlemci ve ekran gürültüsünü alıcıdan uzak tutmak.

**Verici (U9).** Altı kapı paralel, toplam çıkış direnci yaklaşık 2 Ω (simülasyondaki değer). Bobin ve kondansatör seri rezonansta: 3,3 V'luk kısa darbeler antende 15 V'a çıkar. Güç, darbe genişliğiyle ayarlanır (1–40 saat darbesi, hedef ≈ 27). U9'un çıkışları bilerek birbirine bağlı; KiCad ERC'si bunu "çıkış çıkışa bağlı" diye bildirir, normaldir.

**Alıcı anahtarı (Q2).** Aramada bobinin alt ucunu GND'ye bağlar. Sürücü bu sırada zaten 0 V'tadır.

**Yükselteç beslemesi (Q24, Q25, R42).** Üç OPA2365 birlikte 27,6 mA çeker ve yayında işe yaramaz. HOLD 1 olunca (arama) Q25 iletir, Q24 açılır, AVOP = AVCC. HOLD 0'da (yayın) yükselteçler beslemesizdir. Yayın sırasında X girişinden OPA2365'in koruma diyotlarına en çok yaklaşık 2 mA geçebilir (47 pF bunu sınırlar; parçanın sınırı 10 mA).

**Ayar kondansatörleri (Q10–Q23).** Ferrit çubuklar %20 değişken; sabit kondansatörle rezonans tutmaz. Yazılım açılışta bütün birleşimleri dener. Hepsi C0G: X7R sıcaklıkla ve gerilimle kayar.

| Anten | Bobin (hesap) | Rezonans için | Kartın aralığı | Karşıladığı bobin |
| --- | --- | --- | --- | --- |
| X | 54 µH | 2240 pF | 1540–2877 pF, 32 adım | 42–79 µH |
| Y | 173 µH | 692 pF | 510–885 pF, 32 adım | 137–238 µH |
| Z | 111 µH | 1083 pF | 860–1517 pF, 16 adım | 80–141 µH |

Çubuk ya da sarım değişirse bobin son sütunun dışına çıkmamalı.

**Giriş (C28/C40/C51, BAV99, R17/R25/R33).** X'te kuplaj 47 pF, Y ve Z'de 1 nF. X küçük, çünkü yayın sırasında MX 15 V'a çıkar ve bu akımı sınırlamak gerekir. BAV99 kalan kısmı 3,3 V ve GND'ye kırpar; simülasyonda giriş en çok 3,94 V, en az −0,63 V.

**Yükselteç (U2–U4, OPA2365).** 11 × 23 kat. Çıkıştaki 1k + 330 pF 480 kHz'de keser: örnekleme 365,6 kHz olduğu için üst frekanslardaki gürültü katlanıp sinyalin üstüne düşer. Girişe indirgenmiş gürültü (ngspice, katlanma dahil): X 13,8, Y 20,7, Z 17,8 nV/√Hz.

**Yayın izleme (C19, C20, R14).** MX'i 10/117'ye böler. Yazılım yayının gerçekten çıktığını buradan anlar.

**Yan kol (U10, U11).** DRV5032AJ, mıknatıs yaklaşınca çıkışı GND'ye çeker. U10 regülatörlerin EN'ini (kart kapanır), U11 PA10'u (ARA) çeker. Mıknatıs yoksa YAYIN. Yani sensör ya da mıknatıs düşerse cihaz yayında kalır.

**PB8 iki iş yapar.** Açılışta BOOT0, çalışırken X anteninin 330 pF anahtarı. R7 açılışta 0'da tutar.

## Kart

| | |
| --- | --- |
| Boyut | 63 × 66 mm, köşe yarıçapı 2 mm, 1,6 mm, 4 katman |
| Katmanlar | 1: sinyal + GND, 2: GND, 3: 3V3, AVCC ve AVOP bölgeleri, 4: sinyal + GND |
| En ince | iz 0,2 mm, aralık 0,15 mm, delik 0,3 mm / halka 0,6 mm |
| Ağ sınıfları | Guc (BAT+, VSYS, DRV) 0,45 mm; Anten (MX, MY, MZ) 0,3 mm ve 0,2 mm aralık |
| Parçalar | hepsi üst yüzde; 43 çeşit, 146 parça + takılmayan J7 |

Yerleşim kuralları: anten girişleri işlemciden uzak kenarda; yükselteçler AVOP bölgesinin üstünde; U10, U11 ve SW3 sol kenarda, yerleri kutuya bağlı ([Arayüzler](6-arayuzler.md)).

**Bilerek kabul edilen DRC notları** (`araclar/denetle.py` içindeki `KABUL`): 3 yazı çakışması, 2 yazının kenara yakınlığı, 2 boşta GND deliği. Hiçbiri elektriği etkilemez. `lib_footprint_issues` kütüphane tablosu kurulu olmayan makinede çıkar.

## Güç bütçesi

`simulasyon/guc.py`. Akımlar veri sayfalarının tipik değerleri, süre oranları yazılım simülasyonundan, verici akımı ngspice'tan. **Ölçülmedi**; ADC ve çevre birimleri tahmin.

| mA | YAYIN, kart 1 | YAYIN, kart 2 | ARA |
| --- | --- | --- | --- |
| İşlemci | 13,9 | 2,8 | 22,7 |
| Yükselteçler | 27,6 | 0 | 27,6 |
| ADC | 3,0 | 0,15 | 3,0 |
| Verici (ortalama) | 0,8 | 0,8 | 0 |
| Ekran | 0 | 0 | 12 |
| Geri kalan | 0,5 | 0,3 | 0,6 |
| **Toplam** | **45,8** | **4,0** | **66** |

| 3 × AA | Kapasite kabulü | YAYIN, kart 1 | YAYIN, kart 2 | ARA |
| --- | --- | --- | --- | --- |
| Lityum, +20 °C | 3000 mAh | 66 saat | 754 saat | 45 saat |
| Lityum, −20 °C | 2500 mAh | 55 saat | **628 saat** | 38 saat |
| Alkalin, +20 °C | 2000 mAh | 44 saat | 503 saat | 30 saat |
| Alkalin, −20 °C | 250 mAh | 5 saat | 63 saat | 4 saat |

İstenen −20 °C'de 72 saat. Lityumla bunun için akım 35 mA'in altında kalmalı; hesap yaklaşık 9 kat altında, yani tahminler epey yanılsa da hedef tutar. Alkalinin soğuk kapasitesi kabaca bir kabuldür. Kol OFF'tayken yaklaşık 70 µA (R41 45 µA, pil bölücüsü 22 µA, U10 birkaç µA).

## Soğuk

| Parça | Alt sınır |
| --- | --- |
| STM32G431CBT6, LSM6DS3TR-C, AP2112K, DRV5032AJ, OPA2365, kristal | −40 °C |
| Kondansatörler | C0G kaymaz; X5R/X7R −55 °C |
| Lityum AA (Energizer L91) | −40 °C |
| Silikon fitil | sertleşmeden −50 °C civarı |
| Ekran modülü, buzzer | **satıcı belgesinden bakılacak** |

Odada açılıp soğuğa çıkan cihazda antenin ayarı biraz kayar. Yayın ayarı yarım saatte bir, arama ayarı ARA'ya her geçişte yenilenir.

## Antenler birbirini ve metali nasıl etkiliyor

Üç anten de 457 kHz'e ayarlı. Yan yana duran ayarlı iki devre birbirine enerji geçirir; aradaki bağ `k`, antenin Q'suyla çarpılınca 0,5'i geçerse ikisinin de ayarı bozulur ve yön bilgisi karışır. `simulasyon/yakinlik.py` bunu ve metalin yaptığı kaybı kutudaki gerçek yerlerden hesaplar.

| | Kutu 2 | Kutu 3 |
| --- | --- | --- |
| X–Y bağı | 0,103 | 0,000 |
| X–Z, Y–Z bağı | 0,005 / 0,001 | 0,001 / 0,001 |
| X girişi: kendi yönü / yandan karışan | 4,0 / 5,5 µV | 13,2 / 0,5 µV |
| Metalin izin verdiği Q (X, Y, Z) | 68, 2570, 1190 | 91, 180, 3740 |

- **Kural:** Y, X'in tam ortasının hizasında; Z, Y'nin tam ortasının hizasında. Simetri yüzünden etkiler birbirini götürür. X 1 mm kayarsa bağ 0,005 olur, hâlâ sınırın altında.
- X'in Q'sunu en çok pil kovanları düşürüyor, sonra buzzer ile J3. Pilin yanına bakır folyo yapıştırmak denendi (hesapta), işe yaramıyor.
- Alıcı simülasyonu Q = 60 varsayıyor. Çubuğun kendi Q'su 80 ise X'te toplam 43 çıkar, 180 ise 60. Menzil Q'ya zayıf bağlı (1/6 kuvveti): 43'te 35 m yerine yaklaşık 33 m. Gerçek değer ölçülecek ([açık iş 9](acik-isler.md)).
- **İnce çubuk:** 8 mm'lik çubuklar 25 g hafifletir, sinyali antene göre %3–8 azaltır (menzilde %1–3). Alınmadı; istenirse `kutu.py`de yatak ve makara çapı, `anten.py`de `CAP` değişir.

## Çalışma düzeni

- Devreyi değiştir: KiCad'de şemayı düzenle → "Update PCB from Schematic" → yerleştir, yolla → `make -C elektronik denetle`.
- Yeni parçaya şemada **MPN** ve **LCSC** alanlarını yaz; malzeme listesi bunlardan çıkar. MPN boşsa parça dizilmez.
- Bir parça kutuyu ilgilendiriyorsa (USB, tuş, sensör, delik, ekran, buzzer): `make -C elektronik konum && make -C mekanik`.
- Fabrika dosyaları: `make -C elektronik uretim`. Yeni bir kılıf eklediysen `uretim_dosyalari.py` içindeki `JLC_ACI` tablosuna bak.
- Kart sürümü: şema ve kart başlık bloğundaki "Rev" ile kart üstündeki yazı birlikte artar.

`elektronik/ilk-uretec/` sürüm 2'yi çizen betikler. Aynı kartı bugün de üretiyor, ama KiCad'de elle bir şey değiştirildiği anda geride kalır. Çalıştırırsan elle yapılan işi ezer.

## Elektrikte bilinen boşluklar

- KiCad ERC'si çalıştırılmadı: komut satırından çalıştırma KiCad 8 ile geliyor, burada 7 vardı. Şema ile kart karşılaştırması yapıldı, o ERC'nin yerini tutmaz.
- Yayında kapalı duran BSS138'lerin savağı, gövde diyotu yüzünden anten geriliminin yaklaşık iki katına kadar çıkabilir (15 V'ta ≈ 30 V, sınır 50 V). Simüle edilmedi, ölçülecek.
