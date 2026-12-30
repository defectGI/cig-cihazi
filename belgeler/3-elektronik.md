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

**Güç seçimi (Q1, D1, R1).** USB takılınca VBUS Q1'in kapısını yükseltir, pil ayrılır, kart D1 üzerinden USB'den beslenir. Pil hiçbir zaman şarj edilmez. R1 (5,1k) USB yokken kapıyı 0'da tutar. Kart 2'de 100k idi: D1 pilden VBUS'a doğru biraz sızdırır (veri sayfası 4 V'ta en çok 50 µA, ısındıkça artar) ve bu akım 100k üstünde kapıyı yükseltip Q1'i kısabilirdi. O zaman pil Q1'in içindeki diyottan geçer, 0,6 V kaybolur ve cihaz ılık havada pilin son dörtte birini kullanamazdı.

**İki regülatör (U6, U7).** AVCC yükselteçleri ve ADC'yi, 3V3 geri kalan her şeyi besler. Aynı VSYS'ten ayrılırlar; amaç işlemci ve ekran gürültüsünü alıcıdan uzak tutmak. U7'nin EN bacağı 3V3'e bağlı, yani AVCC ancak 3V3 yükseldikten sonra açılır. ST'nin kuralı bu: 3V3 1 V'un altındayken AVCC onu 0,3 V'tan fazla geçemez. Kart 2'de ikisi aynı anda açılıyordu ve 3V3'ün kondansatörleri daha büyük olduğu için sıra ters oluyordu.

**İşlemcinin kondansatörleri (C6–C9).** Dördü de 10 µF. Görevleri işlemcinin akım değişimini kendi bacağının dibinde tutmak; karta yayılan kısım X anteninde duyuluyor ([kendi gürültüsü](#cihazın-kendi-gürültüsü)).

**Verici (U9).** Altı kapı paralel, toplam çıkış direnci yaklaşık 2 Ω (simülasyondaki değer). Bobin ve kondansatör seri rezonansta: 3,3 V'luk kısa darbeler antende 15 V'a çıkar. Güç, darbe genişliğiyle ayarlanır: yazılım anteni ölçer ve 14,7 V'ta tutar (Q 40–90 arasında 25–36 saat darbesi, `simulasyon/verici.py`). U9'un çıkışları bilerek birbirine bağlı; KiCad ERC'si bunu "çıkış çıkışa bağlı" diye bildirir, normaldir.

**Alıcı anahtarı (Q2).** Aramada bobinin alt ucunu GND'ye bağlar. Sürücü bu sırada zaten 0 V'tadır.

**Yükselteç beslemesi (Q24, Q25, R42).** Üç OPA2365 birlikte 27,6 mA çeker ve yayında işe yaramaz. HOLD 1 olunca (arama) Q25 iletir, Q24 açılır, AVOP = AVCC. HOLD 0'da (yayın) yükselteçler beslemesizdir. Yayın sırasında X girişinden OPA2365'in koruma diyotlarına en çok yaklaşık 2 mA geçebilir (47 pF bunu sınırlar; parçanın sınırı 10 mA).

**Ayar kondansatörleri (Q10–Q23).** Ferrit çubuklar ve sarımlar birbirini tutmaz; sabit kondansatörle rezonans tutmaz. Yazılım bütün birleşimleri dener. Hepsi C0G: X7R sıcaklıkla ve gerilimle kayar.

| Anten | Bobin (hesap) | Rezonans için | Kartın aralığı | Bobin hesaptan bu kadar sapabilir |
| --- | --- | --- | --- | --- |
| X | 68,5 µH | 1770 pF | 1120–2457 pF, 32 adım | −%25 … +%44 |
| Y | 199 µH | 609 pF | 440–815 pF, 32 adım | −%17 … +%24 |
| Z | 93,6 µH | 1296 pF | 920–1577 pF, 16 adım | −%14 … +%30 |

Son sütun `make -C yazilim test-sanal`daki devreden (`sanal … kapsama`), kapalı BSS138'in sığası en kötü değerdeyken (50 pF). Kart 2'de Y'nin payı −%31 … −%4'e kadar daralıyordu: bobin hesaptaki değerde çıkarsa bile ayarlanamıyordu. Kart 3'te C22 1 nF, C34 330 pF oldu.

Kapalı duran anahtarın savağı 0 ile anten geriliminin iki katı arasında salınır: yayında en çok 29 V, sınırı 50 V (`verici.py`, zaman simülasyonu). Güç yanlış ayarlanmış gibi gerilim iki katına çıkarsa 57 V olur; yazılım o darbenin ortasında gücü kısar.

Basamaklar kaba olduğu için anten tam rezonansa gelmeyebilir. Bu, sinyali biraz küçültür ama asıl etkisi fazda: üç antenin sinyali birbirine göre 60°'ye kadar kayar. Yazılım iki etkiyi de test sinyaliyle ölçüp geri alır ([Yazılım](4-yazilim.md), kendi kendine ayar).

**Giriş (C28/C40/C51, BAV99, R17/R25/R33).** X'te kuplaj 47 pF, Y ve Z'de 1 nF. X küçük, çünkü yayın sırasında MX 15 V'a çıkar ve bu akımı sınırlamak gerekir. BAV99 kalan kısmı 3,3 V ve GND'ye kırpar; simülasyonda giriş en çok 3,94 V, en az −0,63 V.

**Yükselteç (U2–U4, OPA2365).** 11 × 23 kat. Çıkıştaki 1k + 330 pF 480 kHz'de keser: örnekleme 365,6 kHz olduğu için üst frekanslardaki gürültü katlanıp sinyalin üstüne düşer. Girişe indirgenmiş gürültü (ngspice, katlanma dahil): X 13,8, Y 20,7, Z 17,8 nV/√Hz. Yükseltecin çıkışı en çok 1,62 V salınır; filtreden sonra bu ADC'de 1,17 V'tur, yani ADC'nin sınırına varmadan dalga kırpılır. Yüksek kazanç X'te yaklaşık 1,6 metrede, düşük kazanç yarım metrede doyar; yazılım birinciden ikinciye 1350 sayıda geçer (`DOYMA`).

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
| Parçalar | hepsi üst yüzde; 42 çeşit, 146 parça + takılmayan J7 |

Yerleşim kuralları: anten girişleri işlemciden uzak kenarda; yükselteçler AVOP bölgesinin üstünde; U10, U11 ve SW3 sol kenarda, yerleri kutuya bağlı ([Arayüzler](6-arayuzler.md)).

**Bilerek kabul edilen DRC notları** (`araclar/denetle.py` içindeki `KABUL`): 3 yazı çakışması, 2 yazının kenara yakınlığı, 2 boşta GND deliği. Hiçbiri elektriği etkilemez. `lib_footprint_issues` kütüphane tablosu kurulu olmayan makinede çıkar.

**ERC** (KiCad 9.0.8) 6 hata sayar, hepsi beklenen: beşi U9'un bilerek paralel bağlanan çıkışları, biri AVOP'un kaynağının bir transistör (Q24) olması. DRC'nin şema karşılaştırması 13 not verir: bilerek boş bırakılan bacaklar, vida delikleri ve takılmayan J7.

**Klemensler (J2–J5).** KF301-5.0-2P: 10 × 7,6 mm, 10 mm yüksek, tel ağzı pimlerden 3,6 mm önde. Kart 2'nin listesindeki WJ500V 10 mm derin; aynı deliklere girer ama gövdesi Q1 ile Q2'nin üstüne biner ve dizgicinin çiziminde ağzı ters tarafa bakar. J2'ninki kutunun arka duvarına 0,4 mm kala açılır, pil kablosu takılamazdı. J3–J5'in ağzı antenlere, J2'ninki kartın içine bakar.

**Dizgi açıları.** Dizgici her parçayı kendi kütüphanesindeki çizime göre döndürür; aynı kılıftaki iki parçanın çizimi farklı durabilir. Bu yüzden her LCSC numarasının çizimindeki bacak yerleri `araclar/dizgici.py`'de yazılı; açılar bunları karttaki pedlere oturtarak hesaplanır, oturmayan ya da yazılmamış parçada dosya üretimi durur. Kart 2'nin listesinde beş parça yanlış açıdaydı: iki regülatör ve USB koruması 90°, USB soketi 180°, ekran soketi 90°.

**Buzzer (BZ1).** Ayak izi kartın kendi kütüphanesinde (`kicad/cig.pretty`): dört pedin çapraz olanları aynı tele bağlı. Parça 90° dönük dizilse bile bobin sürülür. Ped yerleri LCSC'nin MLT-8530 ayak izinden; veri sayfasının ölçü sayfasına ulaşılamadı. Flux'taki parça kaydında 1 ve 2 numaralı pedler bobin, 3 ve 4 boş; bağlantı bununla uyumlu.

## Güç bütçesi

`simulasyon/guc.py`. Akımlar veri sayfalarının tipik değerleri, süre oranları yazılım simülasyonundan, verici akımı ngspice'tan. **Ölçülmedi**; ADC ve çevre birimleri tahmin.

| mA | YAYIN, kart 1 | YAYIN, kart 2 ve 3 | ARA |
| --- | --- | --- | --- |
| İşlemci | 13,9 | 2,8 | 28,0 |
| Yükselteçler | 27,6 | 0 | 27,6 |
| ADC | 3,0 | 0,15 | 3,0 |
| Verici (ortalama) | 0,8 | 0,8 | 0 |
| Ekran | 0 | 0 | 12 |
| Geri kalan | 0,5 | 0,3 | 0,6 |
| **Toplam** | **45,8** | **4,0** | **71** |

| 3 × AA | Kapasite kabulü | YAYIN, kart 1 | YAYIN, kart 2 ve 3 | ARA |
| --- | --- | --- | --- | --- |
| Lityum, +20 °C | 3000 mAh | 65 saat | 748 saat | 42 saat |
| Lityum, −20 °C | 2500 mAh | 55 saat | **623 saat** | 35 saat |
| Alkalin, +20 °C | 2000 mAh | 44 saat | 499 saat | 28 saat |
| Alkalin, −20 °C | 250 mAh | 5 saat | 62 saat | 4 saat |

ARA'da işlemci 0.3.0'dan beri hiç uyumuyor; uyuyup uyanması alıcıyı bozuyordu.

İstenen −20 °C'de 72 saat. Lityumla bunun için akım 35 mA'in altında kalmalı; hesap yaklaşık 9 kat altında, yani tahminler epey yanılsa da hedef tutar. Alkalinin soğuk kapasitesi kabaca bir kabuldür. Kol OFF'tayken yaklaşık 70 µA (R41 45 µA, pil bölücüsü 22 µA, U10 birkaç µA).

## Soğuk

| Parça | Alt sınır |
| --- | --- |
| STM32G431CBT6, LSM6DS3TR-C, AP2112K, DRV5032AJ, OPA2365, kristal | −40 °C |
| Kondansatörler | C0G kaymaz; X5R/X7R −55 °C |
| Lityum AA (Energizer L91) | −40 °C |
| Silikon fitil | sertleşmeden −50 °C civarı |
| Buzzer (MLT-8530) | −20 °C (LCSC sayfası). Daha soğukta sesi kısılabilir; yayını etkilemez |
| Ekran modülü | **satıcı belgesinden bakılacak** |

Odada açılıp soğuğa çıkan cihazda antenin ayarı biraz kayar. Yayın ayarı yarım saatte bir, arama ayarı ARA'ya her geçişte ve arama sürerken 3 dakikada bir yenilenir. Bobinler %3 kayınca mesafe %21, ok 10° yanılıyor; yeni ayardan sonra %5 ve 2° (`test-sanal`, `soguma`).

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
- Çubuğun kendi Q'su 80 ise X'te toplam 43 çıkar, 180 ise 60. Menzil Q'ya zayıf bağlı (1/6 kuvveti). Sanal kart testinde her cihazın Q'su 30–100 arasında rastgele seçilir. Cihaz kendi Q'sunu ölçüp KENDİNİ TEST sayfasında gösterir; 20'nin altını hata sayar.
- **İnce çubuk:** 8 mm'lik çubuklar 25 g hafifletir, sinyali antene göre %3–8 azaltır (menzilde %1–3). Alınmadı; istenirse `kutu.py`de yatak ve makara çapı, `anten.py`de `CAP` değişir.

## Cihazın kendi gürültüsü

Alıcı 40 metreden gelen yaklaşık 20 nA/m'yi duymak zorunda. Karttaki akımların 457 kHz'e düşen kısmı da antenlerde alan yaratır ve bunlar 5–10 cm ötede. `simulasyon/parazit.py` kart çizimindeki akım yollarından, 1 amperin her antende yarattığı alanı hesaplar (A/m):

| Kaynak | X | Y | Z |
| --- | --- | --- | --- |
| İşlemcinin beslemesi, kart 3 | 4,65·10⁻³ | 1,15·10⁻³ | 2,5·10⁻⁶ |
| aynısı, C6–C8 100 nF iken (kart 2) | 7,30·10⁻³ | 1,66·10⁻³ | 3,3·10⁻⁶ |
| Buzzer | 4,69·10⁻³ | 1,85·10⁻³ | 4,3·10⁻⁵ |
| Ekran hattı | 3,22·10⁻³ | 1,98·10⁻³ | 4,78·10⁻³ |

İşlemci uyurken yaklaşık 8 mA, çalışırken 28 mA çeker (veri sayfası). 0.2.0'da uyuyup uyanması X'te 45 nA/m'ye denk geliyordu: sanal kartta, ortada hiç verici yokken 12 denemenin 12'sinde ekrana 16–30 metrede bir cihaz geldi. Kart 3 ile 0.3.0'da aynı hesap 1,0 nA/m veriyor (nasıl: [Yazılım](4-yazilim.md), sessiz dinleme).

**Bu akımlar ölçülmedi.** Yazılım yanılma payı bıraksın diye testler 3 kat fazlasıyla da koşuluyor. Ekran modülünün kendi iç devresi hesapta yok; cihaz onu KENDİNİ TEST'te ölçer ve gerekirse ekranın saatini kaydırır.

## Çalışma düzeni

- Devreyi değiştir: KiCad'de şemayı düzenle → "Update PCB from Schematic" → yerleştir, yolla → `make -C elektronik denetle`.
- Yeni parçaya şemada **MPN** ve **LCSC** alanlarını yaz; malzeme listesi bunlardan çıkar. MPN boşsa parça dizilmez.
- Bir parça kutuyu ilgilendiriyorsa (USB, tuş, sensör, delik, ekran, buzzer): `make -C elektronik konum && make -C mekanik`.
- Fabrika dosyaları: `make -C elektronik uretim`. Yönü olan yeni bir parça koyduysan ya da LCSC numarasını değiştirdiysen önce `dizgici.py`'ye çizimini yaz; yazmazsan betik durup söyler.
- Kart sürümü: şema ve kart başlık bloğundaki "Rev" ile kart üstündeki yazı birlikte artar.

`elektronik/ilk-uretec/` sürüm 2'yi çizen betikler. Aynı kartı bugün de üretiyor, ama KiCad'de elle bir şey değiştirildiği anda geride kalır. Çalıştırırsan elle yapılan işi ezer.

## Elektrikte bilinen boşluklar

- Hiçbir şey gerçek kartta ölçülmedi. Test, çizilmiş karttan çıkarılan devreyi ve derlenmiş yazılımı birlikte çalıştırıyor ([test raporu](9-test-raporu.md)), ama devrenin parça değerleri veri sayfasından.
- Ekran modülünün ve USB'nin gürültüsü bilinmiyor. İlki için cihazda ölçüm var; ikincisi aramada takılı değil.
- Dizgi hatası (soğuk lehim, ters parça) simülasyonda aranmaz. Cihaz açılışta antenleri, sensörü, ekranı, kristali ve yayını kendisi dener; hangi arızada ne yaptığı test raporundaki tabloda.
