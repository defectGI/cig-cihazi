# 9. Test raporu

Kart 3, yazılım 0.3.0, kutu 3. Tarih: 2026-12-30. Önceki sürümün raporu git geçmişinde.

**Hepsi bilgisayarda.** Gerçek ölçüm yok. Ölçüm geldikçe ilgili satırın yanına yazılır, simülasyon değeri silinmez: ikisinin farkı modelin ne kadar doğru olduğunu gösterir.

Ham çıktılar: `yazilim/test/sonuclar/0.3.0-*.txt`.

## Nasıl test edildi

**Sanal kart** (`make -C yazilim test-sanal`). Yüklenecek dosyanın kendisi (`cihaz.bin`) işlemci taklidinde çalışır. Devre elle yazılmaz, çizilmiş karttan çıkarılır (`make -C elektronik devre`): bir bacak yanlış bağlıysa sanal cihaz da çalışmaz. Test cihaza ancak bir insanın yapabildiğini yapar (kol, tuş, yürümek) ve ancak bir insanın görebildiğini okur (ekran, buzzer, antenden çıkan yayın).

Her sanal cihaz farklı üretilir: kondansatör ve dirençler kendi toleransı içinde, bobinler hesaptan %15'e kadar uzakta, antenlerin Q'su 30–100, kapalı anahtarların sığası 25–50 pF, sıcaklık −20…+30 °C, kristal −25…+15 ppm, anten tellerinin klemense giriş sırası; yükselteç ve ADC gürültüsü, besleme ve antenlerin birbirine bağı da değişir. Yükseltecin doyması ve ADC'nin örnekleme anındaki 1°'lik hata da hesaba katılır (`test/kirpma.h`). İşlemcinin, buzzer'ın ve ekran hattının akımı antenlere kart çiziminden hesaplanan kadar gürültü verir.

**Çipin kuralları da denetlenir.** Saati kapalı birime yazma, ADC çalışırken ayar değiştirme, silinmemiş flash'a yazma, HOLD açıkken yayın, anahtara 50 V'tan fazla gelmesi, veri kaçırma, kilitlenme: biri olursa senaryo kalır.

**Yazan ile denetleyen ayrı.** Kart ve yazılım bittikten sonra, onları yazmamış ayrı bir denetim ikisini baştan okudu ve sanal kartta kendi denemelerini yaptı. Bulduğu hatalar düzeltildi, her biri için bir senaryo eklendi (`arkadas`, `yanyana`, `bitisik`, `bekleme`, `tek_yakin`, `sensor_kaybi`, `unutulan`, `bozuk_ayar`, `ok_ogren`).

**Modelde olmayanlar:** lehim hatası, ekran modülünün kendi gürültüsü, şehirdeki gerçek parazit, telefon, kar ve beden. İşlemcinin akımı veri sayfasından; gerçeği fazlaysa menzil düşer (3 katıyla da denendi).

## Rastgele üretilmiş cihazlar

`sanal cihaz.bin devre.txt uret N tohum`, özet: `test/sanal/ozet.py`. Her cihaz bir kere yayın, bir kere arama sınavına girer. "En az" sütunu %95 güven alt sınırı.

| Sınav | 0.2.0 + kart 2, 100 cihaz | 0.3.0 + kart 3, 100 cihaz | en az |
| --- | --- | --- | --- |
| üç anteni de açılışta kendisi ayarladı | 100 / 100 | 99 / 100 | %95 |
| ilk 7,5 saniyedeki bütün darbeler standarda uygun | 0 / 100 | 99 / 100 | %95 |
| 10 m'deki alan, hedef 1,43'ten sapma | ortanca %84,8, %90'ı %88,7, en çok %89,8 | ortanca %4,3, %90'ı %11,3, en çok %18,3 |  |
| verici yokken 10 saniyede hiç cihaz göstermedi | 0 / 21 | 15 / 15 | %80 |
| 0-20 m'dekini 10 saniyede gösterdi | 41 / 41 | 48 / 48 | %93 |
| 20-25 m'dekini 10 saniyede gösterdi | 16 / 16 | 11 / 11 | %74 |
| 25-30 m'dekini 10 saniyede gösterdi | 15 / 15 | 16 / 16 | %81 |
| 30-40 m'dekini 10 saniyede gösterdi | 7 / 7 | 8 / 10 | %49 |
| tek verici varken ikinci bir cihaz göstermedi | — | 84 / 85 | %94 |
| bulma süresi | ortanca 0,1 s, %90'ı 0,1 s, en çok 0,7 s | ortanca 0,1 s, %90'ı 0,1 s, en çok 7,8 s |  |
| mesafe hatası | ortanca %11,3, %90'ı %28,8, en çok %376,2 | ortanca %1,5, %90'ı %5,2, en çok %9,0 |  |
| ok hatası, 3 m'den uzakta | ortanca 18,0°, %90'ı 75,9°, en çok 89,7° | ortanca 4,6°, %90'ı 20,2°, en çok 77,2° |  |
| ok hatası 20°'den az | 43 / 79 | 74 / 83 | %81 |
| çipin kurallarına aykırı iş, sıfırlanma ya da kaçan paket yok | 100 / 100 | 100 / 100 | %96 |

0.3.0'da geçmeyenler: bir cihazın Z bobini hesaptan %16 küçük çıktı; açılışta `Z 1 SARIM EKLE` yazdığı için yayına 2,5 yerine 9. saniyede başladı, sonra düzgün sürdürdü. 30 metreden uzaktaki on vericiden ikisi 10 saniyede görünmedi. Oku 20°'den fazla sapan dokuz cihazın hepsinde verici 24 metreden uzaktaydı. Bir cihaz bir saniyeye yakın fazladan bir cihaz gösterdi.

0.2.0 sütunu sanal kartın birkaç saat önceki, biraz daha iyimser haliyle alındı (yükselteç doyması ve anten tellerinin ters takılması yoktu); gerçeği daha kötü olabilir. O sürüm verici yokken de cihaz gösterdiği için "gösterdi" satırları onun lehine okunmamalı.

## Oku izleyerek yürüyüş

Verici 20–28 metre ötede, yarım-bir buçuk metre gömülü, rastgele yönde. Arayan ne yana baktığını bilmeden başlar, ekrandaki okla döner ve yürür; 4 dakikası var. Aynı 30 yürüyüş iki kere yapıldı (`sanal … yuru N tohum [kurulmus]`).

| Cihaz | 2 metre yakınına varan | Süre |
| --- | --- | --- |
| Devreye almada ok yönünü öğrenmiş | 30 / 30 | ortanca 29, en uzunu 162 saniye |
| Yeni toplanmış, 3. adım yapılmamış | 28 / 30 | ortanca 36, en uzunu 183 saniye |

Varamayan ikisi, 3. adım yapılınca vardı (29 ve 162 saniye). Adım adım izlenen birinde ok baştan ters taraftaydı, cihaz bunu düzeltemeden menzilden çıktı. Bu yüzden [devreye almanın](7-devreye-alma.md) 3. adımı atlanmamalı. 162 saniye süren yürüyüşte arayan menzilin ucunda önce ters yöne yürüdü, GERİ DÖN yazısıyla döndü.

## Senaryolar

`make -C yazilim test-sanal`: 43 senaryo, 223 kontrol, 0 kalan. Hiçbir cihazda çip kuralı ihlali, beklenmeyen sıfırlanma ya da kaçan paket yok.

| Konu | Sonuç |
| --- | --- |
| Verici yokken 40 saniye yürümek, kendi gürültüsü hesabın 1 ve 3 katı | 12 cihazın hiçbiri hayalet göstermedi |
| Tek verici 0,3–5 metrede | 30 cihazın 30'u tek cihaz gösterdi, ilk mesafe 30'unda doğru |
| Güçlü sabit parazit, altı ayrı ton | hayalet yok, yakındaki cihaz her seferinde bulundu |
| Standardın duyarlılık sınavı (80 nA/m), yanında 450 kHz'te güçlü yayın varken de | 8 cihazın 8'i duydu |
| Arkadaş yayındayken aramaya başlamak | sonradan uzaktaki 8 kişinin 8'i göründü |
| Bulunan cihaz 1 metrede basarken ikinci kişi | 6 durumun 6'sında göründü |
| Aynı numaralı iki kişi, darbeleri değiyor | 8'de 8: ya hemen ayrıldı ya da BULUNANI KAPAT yazdı |
| BEKLEME'den dönünce | bulunan kişi 3'te 3 bulunmuş kaldı |
| Arama sürerken antenin soğuması | hata %21'e çıkıyor, yeniden ayardan sonra %5 |
| Pil 3,9 V'tan 3,05 V'a | yayın her adımda standardın içinde, uyarılar sırasıyla geldi |
| Kol ve tuşla rastgele oynamak | 4 cihazın 4'ü sonunda doğru yayında |

## Bir şey bozulursa cihaz ne yapıyor

Her satır sanal kartta o arıza yaratılarak denendi.

| Arıza | Yayın | Arama | Kullanıcı nereden anlar |
| --- | --- | --- | --- |
| Ekran takılı değil ya da bozuk | sürüyor | sesle bildiriyor | ekran boş; sonradan takılırsa kendiliğinden açılır |
| Ekran/sensör hattı kısa devre | sürüyor | sesle bildiriyor | ekran boş; kısa devre kalkınca 1 saniyede geri gelir |
| Hareket sensörü bozuk | sürüyor | çalışıyor; ok dönerken kendiliğinden düzelmez, iki dakikada bir tuşa basmak gerekir | açılışta SENSÖR: YOK |
| Hareket sensörü bir an sustu | sürüyor | 3 saniye içinde geri gelir | — |
| X anteni kopuk ya da kısa devre | **yok** | kalan iki antenle bulur, mesafe kabalaşır | TEL KOPUK / KISA, sürekli alarm |
| Y ya da Z anteni kopuk ya da kısa devre | sürüyor | kalan iki antenle bulur | TEL KOPUK / KISA |
| Bobin bir sarım fazla ya da eksik | sürüyor | menzil kısalır | 1 SARIM SÖK / 1 SARIM EKLE |
| Anten telleri ters | sürüyor | ok aynadaki gibi; kişi sağa sola dönünce 6 saniye içinde kendini düzeltir ve saklar | SAĞA SOLA DÖN |
| 24 MHz kristal çalışmıyor | **yok**, bilerek: yanlış frekansta yaymaz | yok | ekranda yazar, öter, 10 saniyede bir yeniden dener |
| Ayar kaydedilirken pil çıktı | sürüyor | sürüyor | numara ve ok yönü ilk haline döner |
| Pil 3,05 V'a düştü (tanesi 1,02 V) | sürüyor, standardın içinde | sürüyor | AZALDI, BİTİYOR, SON yazar ve seyrek öter |
| Tuş takılı kaldı | sürüyor | sürüyor | — |
| Menü, numara ya da grup testi ekranı açık unutuldu | 7, 10 ve 45 saniyede geri döner | — | — |
| Bulunan cihaz kapatılmadı, aynı numarada biri daha var | — | ikincisi ya hemen görünür ya da ilki kapatılınca | BULUNANI KAPAT |
| ARA'da 2 dakika kıpırdamadı | kendiliğinden başlar | biter | önce 15 saniye öter |
| Örnekleme donanımı durdu | — | bekçi 8 saniyede yeniden başlatır, arama geri gelir | kısa kesinti |
| İşlemci %50 yavaş, altı verici | — | veri kaçmıyor | — |
| Ekranın saati 457 kHz'e denk geliyor | sürüyor | menzil yarıya iner | KENDİNİ TEST bulur, sessiz saati seçip saklar |

## Hızlı bilgisayar testleri (`make test`)

30 kontrolün 30'u geçti.

### Alma (`test/sim.c`)

10 saniye dinleyince bulma oranı, uzaklık başına 100 deneme, rastgele frekans ve ritim:

| Uzaklık | Antenler karşılıklı | Verici yan yatık |
| --- | --- | --- |
| 25 m | %100 | %100 |
| 30 m | %100 | %100 |
| 35 m | %100 | %73 |
| 40 m | %100 | %3 |
| 45 m | %89 | %0 |
| 50 m | %17 | %0 |

Boş havada yanlış alarm: 30 dakikada 0 saniye. Mesafe hatası ortalama 25 m'ye kadar %2, 40 m'de %5. Yön hatası 10 m'de 1°'nin altında.

### Birden çok cihaz (`test/sim.c`)

20 saniye dinleme, 3–25 m arası, 200 rastgele sahne. Cihaz sayısını doğru bulma oranı, parantezde 0.2.0:

| | 2 cihaz | 3 cihaz | 4 cihaz |
| --- | --- | --- | --- |
| Frekansları farklı | %99 (%98) | %97 (%93) | %92 (%81) |
| Frekansları 5 Hz içinde aynı | %91 (%92) | %79 (%71) | %49 (%21) |

İşaretlenen cihazın 60 saniye işaretli kalması: 100 sahnede 99 (0.2.0: 93).

### Sanal arama (`test/arayuz.c`)

60 × 60 m alan, 1 m civarı derinlik, sahne başına 10 dakika. Parantezde 0.2.0.

| Gömülü cihaz | 10 dakikada bulunan |
| --- | --- |
| 1 | 20/20 (20/20) |
| 2 | 40/40 (39/40) |
| 3 | 60/60 (59/60) |
| 4 | 80/80 (73/80) |

Süreler sanal arayanın yürüyüşüne ait, insanla karşılaştırma için değil. Bizim cihazların numarası: 387 doğru, 0 yanlış, 11 kere ? yazdı; yabancı cihaza 197'de 5 kere numara verdi.

### Kafası karışmış kullanıcı (`test/saskin.c`)

Tek gömülü cihaz, en çok 10 dakika. 0.2.0 kişi başına 100, 0.3.0 kişi başına 40 sahne; birkaç puanlık farklar şans olabilir. Kişilerin hata sıklıkları "hiç kullanmamış" dışında tahmin: insanı değil, iki sürümü karşılaştırır.

| Arayan | Bulan, 0.2.0 | Bulan, 0.3.0 | Hayalet görülen süre, 0.2.0 → 0.3.0 |
| --- | --- | --- | --- |
| Eğitimli | %100 | %100 | %16 → %0 |
| Hiç kullanmamış | %91 | %95 | %14 → %0 |
| Panikle koşan | %36 | %47 | %23 → %1 |
| Ekrana az bakan | %43 | %55 | %11 → %0 |
| Cihazı eğri tutan | %97 | %92 | %15 → %0 |
| Yanlışlıkla tuşa basan | %47 | %87 | %15 → %0 |
| Donup kalan | %70 | %80 | %9 → %0 |
| Sağa sola koşan | %45 | %70 | %17 → %0 |
| Arkadaşı yayında kalmış | %88 | %87 | %7 → %0 |
| Hepsi birden | %11 | %40 | %7 → %0 |

### Güç ve pil (`test/arayuz.c`)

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

## Verici (`elektronik/simulasyon/verici.py`, ngspice)

| Antenin Q'su | Darbe genişliği | Anten | 10 m'de alan | Alıcı girişi | Kapalı anahtar (sınır 50 V) |
| --- | --- | --- | --- | --- | --- |
| 40 | 36 / 372 | 14,7 V, 78 mA | 1,49 µA/m | −0,62 … 3,92 V | 28 V |
| 60 | 30 / 372 | 15,2 V, 80 mA | 1,53 µA/m | aynı | 29 V |
| 90 | 25 / 372 | 14,9 V, 78 mA | 1,50 µA/m | aynı | 28 V |

Standart 0,50–2,23 µA/m ister. Q ne olursa olsun yazılım aynı gerilime getiriyor. Güç ayarlanırken sanal kartta görülen en yüksek anten gerilimi 16,4 V.

## Kart (`make -C elektronik denetle`, KiCad 9 ERC/DRC)

147 parça ve 94 ağ, şema ile kart bacak bacak aynı. Bağlanmamış uç 0, açıklık hatası 0. ERC'nin 6 hatası beklenen ([Elektronik](3-elektronik.md)).

**Dizgi dosyası.** Yönü olan 46 parça, fabrikanın kendi çizimine göre karta geri kondu; 43'ünün her bacağı doğru pede geliyor, kalan üçünün (iki tuş, buzzer) yönü fark etmiyor. Aynı deneme eski dosyada 5 parçayı yanlış buldu: U6, U7, U8, J1, J6.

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

Gerçek kart, gerçek kutu, ticari cihazla uyum, akım ve pil ömrü, soğukta pil, eldivenle kullanım, düşme, ekran modülünün gürültüsü, PlatformIO ile derleme, `make yukle`.
