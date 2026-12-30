# 4. Yazılım

Kaynak: `yazilim/src`. C11, ST HAL, işletim sistemi yok. Bütün sayılar `include/ayarlar.h` içinde, yanlarında nereden geldikleri yazıyor.

## Modüller

| Dosya | Görevi | Donanıma dokunur mu |
| --- | --- | --- |
| `main.c` | Açılış testi, sonra yayın ↔ arama döngüsü | hayır |
| `yayin.c` | YAYIN durumu, grup testi, bekleme, cihaz numarası | hayır |
| `arama.c` | ARAMA durumu: hedef seçimi, ok, ekran, tarama, ayrıntı | hayır |
| `anten_ayari.c` | Kendi kendine ayar: kondansatörler, alıcının hassaslığı ve fazı, yayının gücü | hayır |
| `oz_test.c` | KENDİNİ TEST sayfası: antenler, gürültü, ekranın gürültüsü, yayın, sensör, pil | hayır |
| `kalibrasyon.c` | OK YÖNÜ TESTİ: Y anteninin telleri ters mi (cihaz bunu aramada kendi de öğrenir) | hayır |
| `hareket.c` | Kıpırtı ve dönüş | hayır |
| `pil.c` | Pil seviyesi ve uyarıları | hayır |
| `kullanici.c` | Mesaj, ses, tuş, menü | hayır |
| `ortak.c` | Paylaşılan durum (`ayar`, `pil`), cihaz tanıma `kim()` | hayır |
| `dsp.c` | Sinyal işleme: ham sayıdan cihaz listesine | hayır |
| `ekran.c` | SSD1306 sürücüsü ve yazı tipi | sadece I2C |
| `donanim.c` | Saat, zamanlayıcı, ADC, DMA, I2C, flash, DFU | **tek yer** |

Bu ayrım testin temeli: `test/arayuz.c`, `donanim.c`'nin yerine sahtesini koyup geri kalan gerçek kodu bilgisayarda çalıştırır. Donanım çağrısını başka dosyaya yazma.

## Zamanlama

| Kesme | Öncelik | Ne sıklıkta | İş |
| --- | --- | --- | --- |
| SysTick | 0 | 1 ms | saat. Dinlerken kapalı; o sırada saati ADC paketleri ilerletir |
| DMA1 Kanal 2 | 1 | 1 ms | ADC yarı tamponu → I/Q (`paket()`) |
| PendSV | 14 | 16 ms | `dsp_pencere()`: 80 ms'lik pencereyi inceler |
| ana döngü | — | dinlerken 16 ms'de bir, yoksa sürekli | tuş, ekran, ses, hareket |

`dsp_pencere()` 16 ms'den kısa sürmeli. Sanal işlemcide en uzunu 12,2 ms (aynı anda altı verici). İşlemci hesaptan 1,5 kat yavaş çıksa bile paket kaçmıyor (`yavas` senaryosu). Cihaz listesi PendSV'den güncellendiği için ana döngü onu sadece `vericiler()` ile, kesmeler kapalıyken kopyalar.

| Zamanlayıcı | İş |
| --- | --- |
| TIM3 (ARR 371) | CH3 yayın (PB0), CH4 test sinyali (PB1). Yayın frekansını kaydırmak için ARR'ı DMA1 Kanal 3 yazar. Dinlerken durur |
| TIM6 (ARR 464) | iki ADC'yi birlikte tetikler, 365 591 Hz |
| TIM2 | buzzer (PB10) |

ADC1 yüksek kazancı (yayındayken yayın izlemeyi), ADC2 düşük kazancı ölçer. Her biri X, Y, Z'yi sırayla okur.

## Sessiz dinleme

Alıcı, metrede bir nanoamperlik alanı duyar. İşlemci uyurken 8, çalışırken 28 mA çeker; uyuyup uyanması karttaki akım yollarından X antenine bunun kırk katı kadar gürültü verir ([Elektronik](3-elektronik.md), kendi gürültüsü). 0.2.0 bu yüzden ortada kimse yokken cihaz görüyordu. 0.3.0'da dinlerken (`donanim.c`, baştaki açıklama):

1. İşlemci hiç uyumaz, iş yokken hep aynı boş döngüyü döndürür.
2. Bütün işler 16 ms'de bir, tek seferde yapılır. O sırada gelen paketler "kirli" işaretlenir (16'da yaklaşık 6); `dsp.c` zayıf sinyali sadece temiz paketlerde arar.
3. Her pakette aynen tekrarlanan iş, taşıyıcının üstünde hiç değişmeyen bir ton bırakır; `dsp.c` uzun ortalamasını alıp çıkarır.
4. TIM3 ve SysTick durur.

Dinlerken çalışacak yeni bir iş eklersen ana döngüye koy; zamanlayıcı kesmesine koyarsan temiz paketleri bozar. Örneklemeyi durdurup başlatırsan `adc_baslat()` aradaki süreyi `dsp_devam()`'a söyler; cihazlar ritimlerinden tanındığı için saat durmuş gibi davranılamaz.

## Kendi kendine ayar (`anten_ayari.c`)

Cihaz ölçü aleti istemez. PB1'den üç antene de 1 MΩ üzerinden bilinen bir akım (2,1 µA) verir ve ne kadar gerilim doğduğuna bakar:

- **Kondansatörler:** bütün birleşimler denenir, en yüksek gerilimi veren kalır. Üç tur yapılır ve birbirini tutan ikisi alınır; yakındaki birinin darbesi bir turu bozsa bile sonuç doğru çıkar.
- **Mesafe:** hassaslık = µ₀ · (alan / endüktans) · V / I. Ferritin kalitesi alanı ve endüktansı birlikte değiştirdiği için oranları sabittir (`anten_bagi.py`: geçirgenlik 400'den 2000'e çıkınca %1). Geriye sadece sarım sayısı kalır.
- **Faz:** antenler tam rezonansta olmadığı için sinyalleri birbirine göre kayar. Test sinyalinin üç antendeki fazı bu kaymanın kendisidir, `dsp_fazlar()` geri alır. Bu yokken bazı cihazlarda ok 90°'ye kadar yanlıştı.
- **Yayın gücü:** alan, antendeki gerilimle doğru orantılı; hedef her cihazda 14,7 V. Her darbede ölçülüp düzeltilir.

ARA'ya her geçişte ve arama sürerken 3 dakikada bir (`AYAR_TAZELE_DK`) yenilenir. 0,35 saniye sürer, hedefin darbesi bittikten hemen sonra başlar ve sonrakine yetişir.

**Okun sağı solu (`arama.c`, `yonu_ogren`).** Y anteninin iki teli ters takılmışsa ok aynadaki gibi görünür ve bunu test akımıyla anlamanın yolu yok. Cihaz ilk aramada kendisi öğrenir: kişi olduğu yerde 30° sola dönünce verici ona göre 30° sağa kayar; dönüşü sensör ölçer. Ölçülen açı öbür yana kaydıysa işaret terstir. Her belirgin dönüş bir oy, üç oy farkla karar verilir ve hafızaya yazılır. O ana kadar ekranda SAĞA SOLA DÖN yazar. Sanal kartta 8–22 metrede en geç 6 saniyede öğreniyor; daha uzaktaki zayıf sinyalle (`snr` 60'ın altı) oy vermez, o yüzden devreye almada yaptırılır. Menüdeki OK YÖNÜ TESTİ isteyene; sensör bozuksa tek yol odur.

## Güç tasarrufu

`yayin.c`, ekran kapalıyken iki darbe arasında `guc_tasarruf(true)` çağırır: TIM3 durur, ADC/DMA/I2C/TIM2 saatleri kapanır, sistem saati PLL'den 24 MHz kristale iner, gerilim aralığı 2'ye geçer. Bu sırada sadece `ms()`, `tus()` ve `sw_arama()` çalışır; yayın, ADC, ekran ve buzzer **çalışmaz**. Testler bunu denetler. Geçiş milisaniye sınırında yapılır, ritim kaymaz.

## Pil uyarısı (`pil.c`)

| Seviye | 3 pil toplamı | Ses |
| --- | --- | --- |
| Azaldı | < 3,75 V | bir kez, çift bip |
| Bitiyor | < 3,45 V | üç kısa ses, 2 saatte bir |
| Son | < 3,20 V | üç kısa ses, yarım saatte bir |

Gerilim, çipin içindeki sabit referansa göre ölçülür. ADC'nin kendi referansı (AVCC) pil 3,4 V'un altına inince pille birlikte düşer; ona göre ölçülseydi SON hiç görünmezdi.

Her uyarı bir saniyeden kısa sürer ve kendiliğinden susar. Seviye ancak 3 ölçüm (30 sn) üst üste kötüyse iner; aynı seviye bir açılışta bir kez duyurulur. ARA'da pil için ses çıkmaz. Açılış testinde pil zaten azsa orada da öter. Eşikler ilk kartta gerçek pille ayarlanacak: lityum pilin gerilimi sona kadar düz gider, uyarı geç gelebilir.

## Sinyal işleme (`dsp.c`)

Dosyadaki bölüm numaralarıyla:

1. `dsp_iq`, `dsp_ekle`: 368 örnek → eksen başına bir I/Q. Komşu paketler üçgen ağırlıkla birleşir; bandın dışındaki güçlü bir yayının içeri katlanması böylece 200'de birden 40 000'de bire iner.
2. `spektrum`: 80 paketlik pencerede ± 112 Hz, 6,2 Hz adımla arama. `birlestir`: üç ekseni gürültülerine göre ağırlayıp tek sayıya indirir.
3. `tepeleri_bul`: en güçlü sinyali bulur, pencereden çıkarır, kalanda bir daha arar (en çok 3). Güçlü sinyallerde kirli paketler de kullanılır, zayıflarda kullanılmaz.
4. `darbe_bitti`: art arda pencerelerdeki aynı tepeyi tek darbe yapar; başı, sonu, uzunluğu. Yarım saniyeden uzun süren ton cihaz sayılmaz; ama pencerelerin yarısında bile görünmüyorsa bu hüküm geri alınır. Çok güçlü bir darbeyle aynı anda gelen zayıf darbe onun ürünü olabilir (`urunu_mu`: çıkarma artığı, ayna, kırpılma), o zaman sayılmaz.
5. `takip_ekle`: darbeyi frekans, ritim ve şiddetine göre bir cihaza yazar (en çok 8). İşaretli cihazlarda kural çok daha dar: yanlış eşleşme, bulunmamış birini gizler ([K45](kararlar.md)).

Yükselteç, ADC'nin sınırından önce doyar: dalganın tepesi filtreden önce kesilir, ADC bunu 2048'in değil 1460'ın civarında görür. `DOYMA` bu yüzden 1350. Kesik dalganın 3. ve 5. harmonikleri örneklemede kendi bandımıza düşer ve ikinci bir cihaz gibi görünür.

Zayıf sinyal ekrana hemen çıkmaz. Güçlüyse tek darbe yeter; zayıfsa aynı ritimde 3, 4 ya da 5 darbe istenir, periyodu 680–1330 ms olmalı ve darbelerin arası gerçekten sessiz olmalı (`arayi_dinle`: hep süren bir parazit böyle elenir).

## Bellek

| | Kullanım | Sınır |
| --- | --- | --- |
| Flash | 66 KB | 126 KB (son 2 KB ayarlara ayrıldı) |
| RAM | 30 KB, içinde 3 KB yığın ve heap payı | 32 KB |

RAM dar. En büyükler: `halka` 6 KB, `b1` + `b2` 8,6 KB. Sanal kartta yığının hiç dokunulmamış kısmı en az 4112 bayt. Pencereyi ya da tamponu büyütmeden önce `derle/cihaz.map` dosyasına bak.

Kalıcı ayar: 0x0801F800'deki sayfa, `kayit_t` = imza + `ayar_t` + sağlama toplamı. `ayar_t`'nin yapısını değiştirirsen `IMZA`'yı da değiştir, yoksa eski kayıt yanlış okunur.

## Derleme, yükleme, test

```sh
cd yazilim
make              # derle/cihaz.bin  (ilk seferde ST kütüphanelerini indirir)
make hazir        # hazir/ klasörüne koyar
make yukle        # USB'den yazar, kart yükleme modunda olmalı
make test-hizli   # yarım dakika
make test         # yaklaşık 3 dakika
make test-sanal   # derlenmiş dosyayı sanal kartta çalıştırır, iki çekirdekte yaklaşık 50 dakika
```

`test-sanal` en gerçeğe yakın olanı: yüklenecek `cihaz.bin`, işlemci taklidinde (Unicorn), kart çiziminden çıkarılan devreye bağlı çalışır. Test cihaza ancak bir insanın yapabildiğini yapar (kol, tuş, yürümek) ve ancak bir insanın görebildiğini okur (ekran, ses, yayın). Çipin bir kuralı çiğnenirse (saati kapalı birime yazma, ADC çalışırken ayar değiştirme, anahtara 50 V'tan fazla gelmesi...) senaryo kalır. Ayrıntı: `yazilim/test/sanal/kart.h`.

ST kütüphaneleri depoda yok; `kutuphane_indir.sh` sabitlenmiş sürümleri GitHub'dan alır. PlatformIO ayarı da var ama **denenmedi**.

Yükleme modu: kart açıkken BOOT düğmesine basılı tutup USB'yi tak; ya da kapalı kutuda kolu OFF'a al, tuşa basılı tutup YAYIN'a çevir, ekranda USB YÜKLE yazınca bırakıp tekrar bas.

Hata ayıklama: J7'ye 4 bacaklı başlık lehimlenip ST-Link bağlanır. Bacaklar 3V3, SWDIO, SWCLK, GND.

## Ekranlar

Test, cihazın gerçek ekranlarını resim olarak çıkarır (`derle/ekran/`):

![Ekranlar](gorseller/ekranlar.png)

## Sık yapılacak değişiklikler

| Ne | Nerede |
| --- | --- |
| Yayın gücü | `TX_MOMENT` |
| Yakalama eşiği (menzil ↔ yanlış alarm) | `ESIK_ZAYIF`; sonra `make test` |
| Hareketsizlik süresi | `HAREKETSIZ_SN`, `GERI_SAYIM_SN` |
| Pil eşikleri / uyarı sıklığı | `PIL_*_V` / `pil.c` içindeki `dk` |
| "Yayın yapmıyorsun" hatırlatması | `YALNIZ_DK` |
| Kol ters çalışıyorsa | `ANAHTAR_TERS` |
| Menüye satır | `yayin.c` ya da `arama.c` içindeki `m[]` dizisi ve altındaki `switch` |
| Yeni harf | `ekran.c` içindeki yazı tipi tablosu |

## Yazılımda bilinen boşluklar

- Gerçek çipte hiç çalışmadı. Sanal işlemci komutları aynen çalıştırır ama saat döngülerini ve akımları hesapla verir.
- Bekçi (IWDG) bir kere başlayınca durmaz; o yüzden DFU kontrolünden sonra başlar. Yeni bir döngü yazarsan içinde `UYU()` ya da `bekle()` olmalı, yoksa cihaz 8 saniyede bir yeniden açılır.
- Yayını durduran her ekranın bir süresi olmalı. Numara ekranı 10 saniye, GRUP TESTİ kimse gelmezse 45 saniye sonra kapanır; yeni ekran eklersen aynısını yap (`unutulan` senaryosu).
- Üç cihaz aynı anda yayındaysa denemelerin yaklaşık %95'inde üçü de doğru sayılıyor ([test raporu](9-test-raporu.md)). Sayı eksikse tarama ve işaretleme yine çalışır.
- Yarım metreden yakında sayı 0,5–0,6 civarında kalır: yükselteç doymuştur, daha küçüğünü ölçemez. O noktada sondaya geçilir.
- Aynı numarada bırakılmış iki cihazın darbeleri üst üste gelirse ikisi tek cihaz gibi görünür. Ekran, bulunan cihaz hâlâ basıyorsa BULUNANI KAPAT der; kapatılınca öbürü ortaya çıkar.
- 30 metreden uzakta ilk bulma birkaç saniye sürer: zayıf sinyalde 5 darbe bekleniyor. Hayalet cihaz göstermemenin bedeli bu.
