# 8. Üretim ve montaj

Toplarken elinin altında dursun: [resimli montaj rehberi](montaj-rehberi.pdf). Burada aynı adımların ayrıntısı var.

## Alınacaklar (bir cihaz için)

| Parça | Adet | Dikkat edilecek | Nereden |
| --- | --- | --- | --- |
| Dizilmiş kart (PCBA), sürüm 3 | 1 | 42 çeşit, 146 parça; `elektronik/uretim/2-BOM.csv` | [Üreticiler](ureticiler.md) |
| Ferrit çubuk 10 × 100 mm, Mn-Zn | 2 | Biri bütün kalır; diğeri 50 mm ve 30 mm olarak kesilir. Kalitesi fark ederse cihaz kendini ona göre ayarlar | [AliExpress](https://www.aliexpress.us/item/3256813090333499.html); Türkiye'de satan yer bulunamadı |
| 30 AWG sarma teli | 6–8 m | Dış çapı 0,5 mm olsun; 250 m makara bütün ekibe yeter | [Direnc.net](https://www.direnc.net/montaj-kablosu-zil-teli), 250 m 199 TL |
| 0,96" I2C OLED, SSD1306 | 1 | Bacak sırası GND-VCC-SCL-SDA, kart 27 × 27 mm, bacakları lehimli gelsin | [Robotistan](https://www.robotistan.com/096-inch-i2c-oled-ekran-ssd1306), 169 TL |
| 3'lü AA pil yatağı, kablolu | 1 | Yan yana dizili, kapaksız; en fazla 61 × **48** × 17 mm | Elektronikçi |
| AA lityum pil (1,5 V) | 3 | Lityum demir disülfür (Energizer L91 gibi). Alkalin de çalışır ama −20 °C'de kapasitesinin çoğunu veremez | Market |
| Silikon **sünger** fitil, Ø 3 mm, kapalı gözenekli | 80 cm | Üç kapağın da contası. İçi dolu olanı alma, çok sert | Contacı / kauçukçu |
| Basma yay, paslanmaz: tel 1,0, dış çap 11, boy 10 mm | 1 | Yan kolun kilidi | Yaycı, AliExpress |
| İp, 2 mm | 15 cm | Pil kapağı düşmesin | |
| Köpük bant, çift taraflı, 1 mm | 4 parça | Pil yatağını odanın tavanına tutturur, Z anteninin üstüne yastık olur | Kırtasiye |
| Neodimyum mıknatıs Ø 6 × 3 mm | 1 | Yan kolun içine; N35 ya da güçlüsü | [Cimri](https://www.cimri.com/yuvarlak-miknatis), 50 adet 319 TL |
| ePTFE havalandırma membranı, yapışkanlı, Ø 12,5 mm | 2 | Gore VE7 ya da benzeri, IP67 yazsın | [RS](https://uk.rs-online.com/web/p/enclosure-ventilation/2842971?gb=s), AliExpress |
| Şeffaf PET film, 0,2 mm | 72 × 36 mm | Ekranın, tuşun ve buzzer'ın üstünü tek parça kapatır | Kırtasiye |
| Çift taraflı ince bant, 0,1–0,2 mm | 72 × 36 mm | Tek parça levha ya da geniş rulo, eklemesiz | Kırtasiye |
| RTV silikon | 1 küçük tüp | Fitilin birleşim yerlerine, membranların kenarına ve pil kablosunun çanağına | Hırdavatçı |
| Vida M3 × 12, paslanmaz, silindir başlı | 11 | 8'i kapak, 2'si pil mandalları, 1'i yan kol. Başka boy yok | Hırdavatçı |
| Vida M2,5 × 6 | 6 | 4'ü kart, 2'si USB kapağı | Hırdavatçı |
| Kablo bağı, 2,5 mm | 5 | 4'ü çubuklara, 1'i kablolara | Hırdavatçı |
| USB-C veri kablosu | 1 | Sadece şarj eden kablo olmaz | |
| 20 mm kayış | 1 | Askı kulpları için | Outdoor / terzi malzemesi |

Fiyatlar Aralık 2026'daki arama sonuçlarından. Kartın fiyatı ve üretici seçimi: [ureticiler.md](ureticiler.md).

## Kartı sipariş et

Firmaya `elektronik/uretim/` klasöründen üç dosya gider: `1-gerber.zip`, `2-BOM.csv`, `3-CPL.csv`. Kartın üstünde "Rev 3" yazmalı; 2 yazan dosyayı gönderme.

| Ayar | Değer |
| --- | --- |
| Boyut, katman, kalınlık | 63 × 66 mm, 4 katman, 1,6 mm |
| Dizgi | sadece üst yüz |
| Yüzey kaplama | karar verilmedi. U5 (LGA) ve U1 (0,5 mm aralık) için ENIG daha düz yüzey verir |
| Empedans kontrolü | yok |

Onaydan önce firmanın önizlemesini `elektronik/uretim/yerlesim-cizimi.pdf` ile yan yana koy. En sık hata, bir parçanın dönük dizilmesidir:

1. Entegrelerin ve transistörlerin 1. bacağı, çizimdeki kırmızı pedle aynı köşede mi? Önce U1, U6, U7, U9, U2–U4.
2. D1, D2, D3'ün çizgili ucu çizimdeki kırmızı tarafta mı?
3. USB'nin ağzı kartın kenarına bakıyor mu? J3, J4, J5'in tel ağızları kartın kenarına, J2'ninki kartın içine (çizimdeki yeşil oklar).
4. BZ1 (MLT-8530) dört pede ortalı oturuyor mu? 90° dönük durması sorun değil, çapraz pedler aynı tele bağlı.

`3-CPL.csv` açıları JLCPCB/LCSC kütüphanesine göre. Başka kütüphane kullanan firma ham KiCad açısı isterse `3-CPL-duzeltmesiz.csv`. Bir parça stokta yoksa ve firma başkasını önerirse aynı değer, aynı kılıf ve aynı bacak sırası olmalı; açısı da değişebilir.

İlk sipariş küçük olsun (5 kart): bir hata çıkarsa ikinci sürüm basılır.

## Kutuyu bas

ASA (kapalı kasalı yazıcıyla) ya da PETG, 0,2 mm katman, 4 duvar, %30 dolgu. Destek gövdede iki yere: yan duvardaki yuvarlak göbeğin altına ve pil odasının tavanına. Dosyalar tablaya konacak yönde kayıtlı.

| Dosya | Tabladaki yüz |
| --- | --- |
| `govde.stl` | taban |
| `kapak.stl` | yazılı yüz; düz (dokusuz) tabla kullan, film bu yüze yapışacak |
| `pil-kapagi.stl`, `usb-kapagi.stl` | düz dış yüz |
| `yan-kol.stl`, `kol-kapagi.stl` | dış yüz |
| `pil-mandali-2adet.stl`, `mandal-burcu-2adet.stl` | düz dış yüz; ikişer tane bas |
| `tus-cubugu.stl` | geniş ucu aşağı |
| `makara-*.stl` | dik |
| `yardimci-ferrit-kalibi.stl`, `yardimci-sarma-mili.stl` | oldukları gibi; ekipte birer tane |

## Önce boş kutuyu kapat ve suya sok

1. Mıknatısı yan kolun yuvasına yapıştır (hangi yüzü baktığı fark etmez). Kolu gövdedeki göbeğe geçir, yayı kolun yuvasına koy, kapakçığı M3 × 12 ile vidala. Kol YAYIN'da yandan itilince dönmemeli; ucundan dışarı çekince dönmeli.
2. Kapağın içindeki halkanın ortasına ve pil odasının tavanının **üstüne** (kart tarafına, üç küçük deliğin üstüne) birer membran yapıştır, kenarlarına ince bir tur silikon çek. İkisinin de yeri halkayla belli. Ortalarına silikon değmesin.
3. `mekanik/stl/on-film-sablonu.pdf` dosyasını %100 ölçekle yazdır, filmi ve bandı ona göre kes. Kapağın dışını alkolle sil, filmi dört köşedeki L çizgilerin içine yapıştır, kenarlarına bastır.
4. Tuş çubuğunun geniş ucuna küçük bir bant parçası koy, kapağın içinden filme yapıştır. Kapağı çevirince düşmez.
5. Pil yatağının iki kablosunu odanın içinden sağ duvardaki iki deliğe geçir, 15 cm bırak, dıştaki çanağı silikonla doldur, bir gece kurut. Yatağı köpük bantla odanın tavanına yapıştır.
6. Fitili üç parça kes: gövdenin üst oluğuna 426 mm, pil kapağının oluğuna 242 mm, USB yuvasının oluğuna 57 mm. Uçları dik kes, çekiştirmeden yerleştir. Gövdedekinin iki ucu sol kenardaki küçük çentiğin hizasında buluşsun; ötekilerde düz kenarda. Birleşime bir damla silikon sür ve kurumasını bekle.
7. Mandalları burçlarıyla tak: burç mandalın içine, M3 × 12 burcun içine. Vida sıkılınca mandal serbest dönmeli. Kapağın ipini arka kulpa bağla.
8. İçine ve pil odasına birer kâğıt peçete koy. Kapağı 8 adet M3 × 12, USB kapağını 2 adet M2,5 × 6 ile, pil kapağını mandallarla kapat. Kapağın vidalarını üstünde yazan sırayla sık (1'den 8'e), kapak gövdeye değince dur.
9. Üstüne ağırlık koyup 30 dakika suyun altında tut, kurula, aç. İki peçete de kuruysa tamam. Islaksa hangi köşeden ıslandığı sızdıran yeri gösterir.

## Sonra elektroniği tak

1. İkinci ferrit çubuğu kesme kalıbına koy, arkaya daya. "Y 50" yarığından eğeyle çepeçevre çiz, bükerek kır. Kalan parçayı "Z 30" yarığında aynı şekilde kes.
2. Makaraları çubuklara geçir: X 100 mm'lik, Y 50 mm'lik, Z 30 mm'lik çubuğa.
3. Teli önceden kes: X 1,3 m, Y 2,8 m, Z 2,4 m. Makarayı sarma miline tak, tek kat, yan yana, hep aynı yönde sar: X 25, Y 62, Z 52 sarım (sayı makarada yazıyor). İki ucunda 15 cm bırak, sonunu bantla sabitle. Makara boydan boya dolunca sayı tutmuş demektir.
4. Kartı 4 adet M2,5 × 6 vida ile tak.
5. Pil yatağının kablosunu PIL yazan klemense (J2) vidala. Kırmızı + tarafına. Kablo inceyse soyulan ucu ikiye katla. Kablo kartın sağından, arka köşeden yukarı çıkar; klemensin ağzı kartın içine bakar.
6. Anten tellerinin ucunu 4 cm soy, üç kere ikiye katla: 5 mm'lik kalın bir uç olur (tek kat 30 AWG tel klemens için ince, zamanla çıkar). Kartta aynı harf yazan klemense vidala, sonra teli hafifçe çekip dene: X → J3, Y → J4, Z → J5. İki ucun yeri fark etmez. Antenler yerine girmeden yap, sonra klemensin önü daralır.
7. Antenleri üstten yerlerine bırak: Y tabana, X sağdaki iki konsola, Z dört köşeli yuvaya. Zorlama; girmiyorsa yanlış yerdedir. X ve Y'yi ikişer kablo bağıyla sık (bağ çubuğun altındaki köprünün altından geçer). Fazla teli toplayıp kısalt.
8. Z çubuğunun üstüne bir parça köpük bant yapıştır; kapak onu yerinde tutar.
9. Ekranı OLED yazan sokete (J6) düz tak. Kartın yazısındaki sırayla ekranın bacak sırası aynı olmalı.
10. Yazılımı yükle, sonra [devreye alma](7-devreye-alma.md) belgesindeki ilk tabloyu yap: açılışta üç anten OK, KENDİNİ TEST'te HER ŞEY TAMAM. Cihaz bir antende `1 SARIM SÖK` ya da `1 SARIM EKLE` derse yazanı yapıp testi tekrarla. Hepsi tamamsa kapağı kapat.

Resimli hali: `elektronik/sema/baglanti-semasi.pdf`, 1. sayfa.

## Yazılımı yükle

1. Bilgisayara ST'nin ücretsiz STM32CubeProgrammer programını kur.
2. Yan kolu YAYIN'a al (OFF'ta kart USB'den de beslenmez). Karttaki BOOT düğmesine basılı tutup USB'yi tak, sonra bırak.
3. Programda bağlantı olarak USB'yi seç, Connect'e bas.
4. `yazilim/hazir/cihaz.bin` dosyasını aç, adres `0x08000000`, Download'a bas.
5. USB'yi çıkar, pilleri tak. Kol YAYIN'daysa cihaz hemen açılır.

Kutu kapandıktan sonra: USB kapağını sök, kabloyu tak. Kolu OFF'a al, tuşa basılı tutarak YAYIN'a çevir, ekranda USB YÜKLE yazınca bırakıp tekrar bas.

## Numara ver ve oku öğret

Numara: YAYIN'da uzun bas → CİHAZ NO. Herkese ayrı numara (1–12), kutunun üstüne de yazın. Bunu atlamayın: aynı numarada kalan iki cihaz gömülürse biri öbürünü örtebilir.

Mesafe için kalibrasyon yok; cihaz kendini her açılışta ayarlar. Baştan bilemediği tek şey anten tellerinin klemense hangi sırayla girdiği; ters takılıysa ok aynadaki gibi görünür. Bunu da ilk aramada öğrenir. Dağa çıkmadan bir kere yapmak iyi olur:

1. İkinci bir cihazı YAYIN'da 8–10 metre öteye koy.
2. Kendi cihazını düz tut, ARA'ya al. SAĞA SOLA DÖN yazarken olduğun yerde sağa sola dön; yazı birkaç saniyede kalkar.
3. Kolu YAYIN'a al: öğrendiğini saklar, pil çıkınca silinmez. Açılışta OK YÖNÜ: ÖĞRENDİ yazar.

Hareket sensörü bozuksa öğrenemez. O zaman ikinci cihazı 3 metre sağ önüne (45°, kısa kenarı sana bakacak) koyup menüden OK YÖNÜ TESTİ'ni seç.

## Kullan

Kısa basış o anki işi yapar, uzun basış (0,7 sn) menüyü açar. Menüde kısa basış ilerletir, uzun basış seçer.

| Ne | Nasıl |
| --- | --- |
| Aç / kapat | Yan kol OFF'ta kapalı, diğer iki konumda açık |
| Kolu YAYIN'dan çıkar | Ucundan dışarı çek ve çevir. YAYIN'a dönerken çekmek gerekmez |
| Mıknatıs | Mıknatıslı kılıf, cüzdan ya da tutucu, kolun olduğu kenara 5 cm'den yakın durmasın: kol OFF'taymış gibi cihazı kapatabilir |
| Pil değiştir | Alttaki iki mandalı çevir, kapağı kaldır. Kol YAYIN'daysa yeni pil takılınca cihaz kendiliğinden yayına başlar |
| Pil uyarısı | Azalınca bir kez öter. Bitmeye yakın 2 saatte bir, son saatlerde yarım saatte bir. Tuşa basmak gerekmez |
| Yayın | Kol ortada, aşağı bakar. Yayın gerçekten çıkıyorsa üç bip duyulur; duymadıysan ekrana bak |
| Grup testi | Açılıştan sonraki ilk 5 saniyede tuşa bas ya da menüden seç. Herkes 1 metreden geçer |
| Arama | Kol öne. Mesafe, ok, altta duyulan cihazların listesi |
| Ok ters gösteriyorsa | Ok, hattın hangi ucunda olduğunu bilemez. Uzaklaşıyorsan GERİ DÖN yazar ve oku çevirir |
| Sinyal kesildi | SİNYAL YOK ekranındaki oku izle: önce en olası yönü, orada ses çıkmazsa öbür yönü gösterir |
| İşaretle | 6 metreden yakındayken kısa bas, BULDUN MU? sorusunda basılı tut; cihaz sıradakine geçer. Yanlış işaretlediysen BAŞKA YOK ekranında kısa bas |
| BULUNANI KAPAT | Bulduğun cihaz hâlâ basıyor: kapat. Kapattığın halde yazı kalkmıyorsa aynı numarada biri daha var, aramayı sürdür |
| Arama menüsü | Sonraki cihaz, tarama, işaretleri kaldır, analog ses, bekleme, ayrıntı, ok yönü testi |
| Kendini test | YAYIN menüsünde. Sezon başında ve cihaz düştüyse yap |
| Bekleme | Kazan ekip için, yayın kapalı |
| Otomatik dönüş | Arama ya da beklemede 2 dakika kıpırdamazsa 15 saniye öter, sonra yayına döner. Sensör bozuksa son tuştan 2 dakika sonra |
