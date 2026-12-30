# Değişiklikler

Üç parça ayrı ayrı numaralanır. Kart ve kutu: tam sayı (üretime giden her yeni çizim bir artar). Yazılım: `büyük.küçük.düzeltme`; ilk gerçek kartta çalışana kadar 0.x kalır, numara `yazilim/include/ayarlar.h` içindeki `SURUM`.

## 2026-12-30

Kart yapılmadan önce son tur: derlenmiş yazılım, çizilmiş kartın devresine bağlı bir sanal işlemcide uçtan uca çalıştırıldı. Aşağıdaki hataların hepsi böyle bulundu.

**Kart 3** (sipariş verilmedi, kart 2'yi basma)
- Ayar kondansatörleri kaydırıldı (C22 1,5 nF → 1 nF, C34 470 → 330 pF). Kart 2'de kapalı anahtarların sığası hesaba katılmamıştı; Y anteni birçok kartta ayarlanamayacaktı.
- C6, C7, C8 100 nF → 10 µF: işlemcinin akım dalgası antene daha az ulaşıyor.
- U7'nin EN bacağı 3V3'e taşındı: besleme sırası ST'nin kuralına uyuyor.
- C17, U9'un besleme bacağının dibine geldi.
- **Dizgi dosyası:** beş parça yanlış açıdaydı (iki regülatör ve USB koruması 90°, USB soketi 180°, ekran soketi 90°). Fabrika fark etmeseydi kart hiç açılmazdı. Açılar artık her parçanın fabrikadaki çizimi karta oturtularak hesaplanıyor.
- **Klemens** WJ500V değil KF301-5.0-2P: eskisi 2,5 mm daha derindi, iki transistörün üstüne biniyordu; ağzı da ters bakıyor, pil kablosuna kutuda yer kalmıyordu.
- R1 100k → 5,1k: ılık havada D1'in sızıntısı pil anahtarını kısıp pilin son bölümünü kullanılmaz yapabilirdi.
- Buzzer'ın kendi ayak izi var; 90° dönük dizilse de çalışır.
- Ekran soketinin yanında bacak adları yazıyor.
- 42 çeşit, 146 parça.

**Yazılım 0.3.0** (gerçek çipte denenmedi)
- **Hayalet cihaz:** 0.2.0 kendi işlemcisinin gürültüsünü 16–30 metrede bir cihaz sanıyordu. Dinlerken işlemci artık uyumuyor, işler toplu yapılıyor, gürültülü paketler atlanıyor.
- **Gizlenen kişi:** ilk cihaz bulunup işaretlenince, aynı numarada (ya da aynı markadan) ikinci bir cihaz duyulursa o da "bulundu" sayılıp listeden saklanıyordu. Artık işaret ancak frekans, ritim ve darbenin geldiği an birlikte tutarsa geri verilir.
  Aynı sonuca götüren üç yol daha kapandı: arama başlarken yanımızda biri basıyorsa gömülü kişi "parazit" sayılabiliyordu; bir metredeki cihaz basarken birkaç metre ötedeki ikincisi görünmeyebiliyordu; BEKLEME'den dönünce işaretler kayboluyordu. Bulunan cihaz basmayı sürdürüyorsa ekran BULUNANI KAPAT diyor.
- **Yakındaki hayalet:** yükselteç ADC'den önce doyduğu için 2 metreden yakındaki tek cihaz birden çok cihaz gibi görünebiliyor, ilk mesafe yanlış çıkabiliyordu.
- **Ok:** üç anten tam ayarda olmadığında sinyalleri birbirine göre kayıyordu, bazı cihazlarda ok 90°'ye kadar yanlıştı. Kayma ölçülüp geri alınıyor.
- **Okun sağı solu:** anten tellerinin yönünü cihaz ilk aramada, kişi sağa sola dönerken kendisi öğreniyor. OK YÖNÜ TESTİ artık isteğe bağlı; ama öğrenmeyi [devreye almada](belgeler/7-devreye-alma.md) 8–10 metrede yaptır, uzaktaki zayıf sinyalle olmayabiliyor.
- **Mesafe:** kalibrasyon kalktı. Cihaz hassaslığını kendisi ölçer; eskiden kalibre edilmeyen cihaz %18 yakın gösteriyordu.
- **Yayın gücü** antendeki gerilimden ayarlanıyor, ilk darbe tam güçte. Eskiden 8 saniyede tırmanıyor, bazen üç onay bipi hiç gelmiyordu. Ayar sırasında kapalı anahtarlara 50 V'tan fazla gelmesi de önlendi.
- Antenler aramada 3 dakikada bir yeniden ayarlanır (soğuyunca kayıyorlar). Yakında biri yayındayken yapılan ayar da doğru çıkar.
- Bitişik ya da üst üste binen darbeler daha iyi ayrılıyor, cihazların ritmi 0,1 ms'ye kadar ölçülüyor: frekansı aynı üç ve dört cihazı doğru sayma %71 ve %21'den %79 ve %49'a çıktı.
- Eldivenle hızlı dokunuş kaçmıyor (50 ms'lik basış, ekran çizilirken bile).
- **Sessiz kalan cihaz:** açık unutulan CİHAZ NO ekranında yayın sonsuza kadar duruyordu; AYRINTI sayfasında ve sensör bozukken hareketsizlikten yayına dönüş çalışmıyordu. Üçü de düzeldi. Sensör susarsa 3 saniyede bir yeniden deneniyor.
- Pil uyarısı SON artık gerçekten geliyor (ölçüm pille birlikte düşen gerilime göre yapılıyordu).
- Ayar kaydedilirken pil çıkarsa cihaz bir daha açılmayabilirdi; bozuk kaydı artık atlıyor. Kristal geç başlarsa yeniden deniyor. USB yükleyiciye geçerken kesme tablosu da devrediliyor.
- Banttan 7 kHz uzaktaki güçlü yayın artık içeri katlanmıyor.
- Yeni: KENDİNİ TEST sayfası (sarım sök/ekle önerisiyle), sinyal kesilince GERİ DÖN, ekran için sessiz saat seçimi, ekran hattı takılırsa kurtarma.
- İşaretlemeden önce BULDUN MU? sorar; BAŞKA YOK ekranında tuş işareti geri alır.

**Testler**
- `make -C yazilim test-sanal`: 43 senaryo. Rastgele üretilmiş cihazlar, arızalar, parazit, soğuma, zayıf pil, iki tam cihaz birlikte, oku izleyerek yürüyüş.
- `test/saskin.c`: kafası karışmış kullanıcı.
- Yeni hesaplar: `anten_bagi.py`, `parazit.py`; `verici.py` gerçek anahtarlarla yeniden yazıldı.

## 2026-12-27, ikinci tur

**Kutu 3** (basılmadı). Kart ve yazılım değişmedi.
- **Antenlerin yeri değişti.** Kutu 2'de Y anteni X'in ucunda duruyordu; ikisi birbirine 0,10 bağlıydı ve ayarlanınca birbirini bozuyordu (hesap: X girişi kendi yönündeki sinyalin üçte birini alıyor, üstüne Y'ninki karışıyordu). Şimdi Y, X'in tam ortasında; bağ 0,002'nin altında. X pillerden yukarı ve öne alındı.
- **Hafifledi:** plastik 191 g'dan (PETG) 136 g'a (ASA). Cihaz pille yaklaşık 370 g'dan 315 g'a. Duvar 2,0 mm, alt ön ve sağ kenar kesik, kapaklar kirişli.
- Dayanım (hesap): kapak aynı yükte %40 daha az esniyor ama kirişlerin dibinde gerilme 15'ten 25 MPa'a çıktı; gövdede en çok %20 arttı. Hepsi malzemenin sınırının altında ([test raporu](belgeler/9-test-raporu.md)).
- **Tek tip vida ve fitil:** bütün M3'ler 12 mm, üç kapakta da Ø 3 mm sünger fitil. İçi dolu Ø 2 mm fitil vidaların arasında kapağın kenarını 0,28 mm kaldırıyordu (ezilmesi 0,4 mm).
- **Yanlış takılamaz:** her anten ve makara sadece kendi yerine oturur; harfler makarada, tabanda ve kartta aynı. Vida sırası kapakta yazar, filmin köşeleri çizili, membranların yeri halkalı.
- Kapağa Bilkent DOST logosu ve künye (PROTOTİP, ARALIK 2026, TEST AMAÇLI) geldi; ok ve 457 kHz yazısı sağa kaydı.
- Yeni yardımcılar: ferrit kesme kalıbı, sarma mili. Yeni belge: resimli montaj rehberi.
- Denetime iki bölüm eklendi: antenlerin uzaklığı ve montaj.

**Depo**
- Herkese açıldı. `main` dalına pull request ve depo sahibinin onayıyla girilir ([CONTRIBUTING.md](CONTRIBUTING.md)).
- Lisans seçildi: yazılım GPL-3.0 ya da sonrası, geri kalanı CERN-OHL-S-2.0.

## 2026-12-27

**Kart 2** (sipariş verilmedi)
- Yükselteçlerin beslemesine anahtar geldi (Q24, Q25, R42): yayında kapalılar. Yayın akımı hesapta 45,8 mA'den 4,0 mA'e indi.
- VMID bölücüsü 10k'dan 100k'ya, C21 10 µF'tan 1 µF'a.
- Stokta olmayan üç kondansatörün yerine aynı değerde, ±%5 C0G olanlar kondu (180, 330, 680 pF).
- 147 parça yeri, 146'sı dizilir, 43 çeşit.

**Yazılım 0.2.0** (çipte denenmedi)
- Darbeler arasında işlemci 24 MHz'e iner, ADC durur (`guc_tasarruf`).
- Pil uyarısı yeniden yazıldı (`pil.c`): kısa, seyrek, tuş istemez. Eskisi 30 saniyede bir ötüyordu.
- ARA'da 5 dakika hiç cihaz duyulmazsa "yayın yapmıyorsun" hatırlatması.
- Bekçi zamanlayıcısı: program 8 saniye takılırsa cihaz kendini yeniden başlatır.
- Yayın anteni yarım saatte bir yeniden ayarlanır (odada açılıp soğuğa çıkınca kayma için).
- BEKLEME'de yükselteçler kapanır.

**Kutu 2** (basılmadı)
- Pil kendi odasında: duvarları ve tavanı var, kapağı açıkken bile karta su geçmiyor.
- Pil kapağı aletsiz: arkada kanca, önde eldivenle çevrilen iki mandal, yumuşak sünger fitil, ip kulağı.
- Yan kola kilit: ucundan dışarı çekilmeden YAYIN'dan çıkmıyor. YAYIN'a dönerken çekmek gerekmez.

**Kart 1** (yerini kart 2 aldı, üretilmedi)
- İlk sürüm. 63 × 66 mm, 4 katman, 144 parça yeri (143'ü dizilir, SWD konnektörü boş).
- Sürgülü anahtarlar çıkarıldı; yerlerine kutunun dışındaki mıknatısı okuyan U10 ve U11 geldi. Regülatörlerin EN bacağı U10'a bağlandı.
- Netlist'ten yerel KiCad şeması çıkarıldı, kartla bacak bacak karşılaştırıldı.

**Yazılım 0.1.0** (çipte denenmedi)
- Yayın, arama, çoklu cihaz ayırma ve işaretleme, tarama, grup testi, bekleme, kalibrasyon, analog ses, hareketsizlikten yayına dönüş.
- Tuş takılı kalınca yayının durması ve yayına dönüşün iptal olması düzeltildi.
- USB yükleme moduna geçiş iki adımlı oldu: basılı aç, bırak, tekrar bas.
- `main.c` modüllere bölündü. Bölmeden önceki ve sonraki test çıktısı aynı.
- Sürüm numarası açılış ekranında.

**Kutu 1** (basılmadı)
- Üç kapak silikon fitilli, vida delikleri fitilin dışında. Ekran, tuş, LED ve buzzer tek parça filmin altında.
- Dışarıdan mıknatıslı yan kol; duvarda delik yok.
- Basınç dengeleyen membran yeri eklendi.
