# 5. Mekanik

Kaynak: `mekanik/kutu.py` (CadQuery, ölçüler dosyanın başında). Baskıya giden: `mekanik/stl/`. Başka bir CAD programında açmak için: `mekanik/step/montaj.step`.

![Kapağı açık kutu](gorseller/kutu-ic.png)

## Eksenler ve ana ölçüler

x genişlik (sol duvar = yan kol), y arkadan (USB) öne (antenler), z yukarı. Orijin iç hacmin sol-arka-alt köşesi.

| | mm |
| --- | --- |
| Dış, kulaklar ve kulplar dahil | 105 × 149 × 51 (mandalların olduğu yer; ön taraf 43) |
| İç hacim | 79 × 128 × 38 |
| Duvar | 2,0 (yan kolun arkasında 1,6); pil odasının iç duvarları 1,2; kapağın yüzü 1,6 |
| Ağırlık, pille | ASA ile 315 g, PETG ile 340 g (hesap, `agirlik.py`) |
| Kartın alt yüzü | z = 21 |
| Pil odası | 61,2 × 50,2 × 17,6; yatak en çok 61 × 48 × 17 |

## Parçalar

| Parça | İşi | Tutturma |
| --- | --- | --- |
| govde | Kart, pil, antenler | |
| kapak | Film, tuş yuvası, membran yeri | 8 × M3×12, kör deliğe |
| pil-kapagi | Alttan pil değişimi, aletsiz | arkada kanca, önde iki mandal |
| pil-mandali (2) | Kapağı bastırır, 90° döner | mandal-burcu etrafında |
| mandal-burcu (2) | Mandalın mili; vida bunu sıkar, mandalı sıkmaz | M3×12, kör deliğe |
| usb-kapagi | USB ağzını kapatır | 2 × M2,5×6, kör deliğe |
| yan-kol + kol-kapagi | Mıknatısı taşır, üç konum, YAYIN'da kilitli | M3×12 ve bir yay |
| tus-cubugu | Filmden karttaki tuşa basar | kart ile film arasında durur |
| makara-X/Y/Z | Sarımı tutar; boydan boya dolunca sarım sayısı tamam. Adı ve sayısı üstünde | çubuğa geçer |
| yardimci-ferrit-kalibi | Çubuğu ölçmeden 50 ve 30 mm kesmek için | cihaza girmez, ekipte bir tane |
| yardimci-sarma-mili | Makarayı elde ya da matkapta çevirmek için (altıgen uç 1/4 inç) | cihaza girmez, ekipte bir tane |

Vidalar plastiğe doğrudan girer (M3 için 2,6 mm, M2,5 için 2,1 mm delik).

## Su geçirmezlik

![Kesit](gorseller/kutu-kesit.png)

| Yer | Nasıl kapanıyor |
| --- | --- |
| Üç kapak da | Aynı Ø 3 mm silikon **sünger** fitil, 3,3 mm geniş kanalda; 0,9 mm (%30) ezilir |
| Pil odası ile elektronik arası | Gövdeyle tek parça duvar ve tavan; iki kablo deliği silikonla dolu, hava deliğinde ikinci membran |
| Vida delikleri | Fitilin dışında ve kör: delikten giren su içeri ulaşmaz |
| Ekran, tuş, LED, buzzer | Tek parça 0,2 mm PET film, delik yok. Buzzer filmi titreterek duyulur |
| Yan kol | Duvarda delik yok, mıknatıs 1,6 mm duvarın arkasından okunur |
| Basınç | Kapakta 3 küçük delik, içeriden ePTFE membran: hava geçer, su geçmez |

Film düz yüzeye yapışır, çukura değil. Kapak ters basıldığı için dış yüz tablada oluşur ve en pürüzsüz yüzdür.

## Pil odası

![Pil değiştirme](gorseller/kutu-pil.png)

Pil ile elektronik arasında sabit duvar var. Kapak kar altında açılsa ya da contası kaçırsa bile su karta ulaşmaz (denetimin 5. bölümü bunu dener).

- **Açmak:** iki mandalı 90° çevir, kapağı önden kaldır, kancasından çıkar. İp kulağı arka kulpa bağlanır, kapak düşmez.
- **Neden sünger fitil:** içi dolu fitil bu uzunlukta elle ezilemeyecek kadar sert, ana kapakta da vidaların arasını kaldırıyor. Pil kapağı gövdeye değmez, 0,4 mm açıkta fitilin üstünde durur.
- **Mandal:** sırtı çatı gibi eğimli, çevrildikçe kapağı bastırır; sonunda kapaktaki sığ oluğa düşer.
- **Hava:** oda, tavanındaki 3 küçük delik ve membranla içeriye, oradan ana kapaktaki membranla dışarı açılır. Yükseklik değişince kapak zorlanmaz.

## Yan kol

Kolun ekseni U10 ile U11'in tam ortasında, mıknatısın yarıçapı aralarının yarısı; ikisi de karttan hesaplanır. 6 × 3 mm mıknatısın sensördeki alanı (`elektronik/simulasyon/miknatis.py`, N35):

**Kilit.** Yay kolu duvara bastırır. Göbeğin dibindeki tırnak, YAYIN'da kolun yuvasına girer; kol yandan itilince dönmez. Çıkarmak için ucundan yaklaşık 2 mm dışarı çekip çevir. OFF ya da ARA'dan YAYIN'a dönerken çekmek gerekmez: tırnak yokuştan çıkıp yuvaya düşer.

![Yan kol](gorseller/kutu-kol.png)

| Kol | Karşısındaki sensör | Diğeri | Gereken |
| --- | --- | --- | --- |
| OFF ya da ARA | 16 mT (1 mm fazla boşlukla 11) | 0,8 mT | açmak için ≥ 9,5 |
| YAYIN | 2,1 mT | 2,1 mT | bırakmak için ≤ 3 |

Yay: tel 1,0 mm, dış çap 11 mm, boy 10 mm, paslanmaz. Takılıyken 7,4 mm. Mıknatısa yakın olduğu için sensördeki alanı biraz değiştirebilir, ilk kutuda bakılacak.

## Hafiflik

| | g |
| --- | --- |
| Basılan parçalar, ASA | 136 |
| Ferrit çubuklar | 68 |
| 3 lityum AA | 45 |
| Kart, ekran, pil yatağı | 39 |
| Vidalar, tel, fitil, bant ve gerisi | 27 |

Son üç satır tartılmadı. Kutuyu küçültmeyi sınırlayan üç şey: 100 mm'lik X çubuğu (boy), pil + kart + ekran üst üste (yükseklik), Y anteninin karttan uzak durması (boy). Daha fazlası kartı değiştirmeyi ister: alçak klemens ve ekran soketiyle yükseklik 5 mm, ağırlık yalnız 5 g iner.

Kapakların sertliği yüzün kalınlığından değil altındaki derin ince kirişlerden gelir (`KIRIS`). Kiriş eklerken: ekran, klemensler ve Z anteninin arasından geçmeli.

## Yanlış takmayı önleyenler

| Nerede | Ne yapıyor |
| --- | --- |
| Anten yatakları | X yatağına 100 mm, Y yatağına 50 mm çubuk sığar. Makaralar iki çıkıntının arasına oturur; Z'ninki kare tabanlı. Bobin kendiliğinden çubuğun ortasına gelir |
| Harfler | X, Y, Z: makaranın dilinde, kutunun tabanında ve kartın klemensinde aynı |
| Kart ve kapak | Vida düzeni simetrik değil, ters takılamaz |
| Vida ve fitil | M3'lerin hepsi 12 mm; fitilin hepsi Ø 3 mm sünger |
| Kapağın üstü | Vida sırası 1–8; filmin dört köşesi için L çizgiler |
| Fitilin ucu | Gövdenin sol kenarında küçük çentik: iki uç orada, vidadan uzakta buluşur |
| Membranlar | İkisinin de yeri halkayla belli |
| Kol | Ucunda ÇEK yazıyor |

## Baskı

ASA (kapalı kasalı yazıcı ister) ya da PETG, 0,2 mm katman, 4 duvar, %30 dolgu. STL'ler tablaya konacak yönde kayıtlı. Destek gövdede iki yere: yan duvardaki yuvarlak göbeğin altına ve pil odasının tavanına (alttaki açıklıktan sökülür). Geri kalan çıkıntılar 45° ya da en çok 10 mm köprü. Kapak için düz (dokusuz) tabla.

## Kapaktaki yazılar

Logo `mekanik/logo-dost.svg` dosyasından, künye `kutu.py` içindeki `KUNYE` satırından gelir; yeni kutu basınca tarihi orada değiştir. Hepsi 0,4 mm uçla basılacak kalınlıkta. Çap 44 mm'den küçülürse çevre yazısı okunmaz.

Logo kulübün sitesindekinden çıkarıldı. Basılabilsin diye üç şey değişti: çevre yazısının harf arası açıldı, 1989 biraz büyüdü, ince çizgiler kalınlaştı. Renk yok.

## Ölçü değiştirmek

1. `kutu.py` içindeki sayıyı değiştir. Kartla ilgiliyse sayı burada değil KiCad'dedir ([Arayüzler](6-arayuzler.md)).
2. `make -C mekanik`: önce denetler, geçerse STL ve STEP'i yeniler.
3. Film alanını değiştirdiysen `stl/on-film-sablonu.pdf` de kendiliğinden yenilenir.

Denetim şunlara bakar: geçerli katı, 351 parça çiftinin çakışması, kolun üç konumu ve kilidi, mandalların dönüşü, suyun içeri yolu (pil kapağı kapalı ve açık), antenlerin birbirine ve metale uzaklığı, montaj (her şey üstten yerine iniyor mu, yanlış parça yanlış yere girebiliyor mu). **Bakmadıkları:** contanın gerçekten ezilmesi, baskının gözenekleri, kapağın eğilmesi, düşme dayanımı, soğukta plastiğin davranışı.

## En çok değişecek ölçüler

İlk baskıdan sonra bunların ayarlanması beklenir: vida delikleri (yazıcıya göre), makara deliği (10,45 mm, çubuk 10 mm), kol yuvası (8,5 mm, göbek 8 mm), tırnağın yuvadaki boşluğu, pil kapağının açıklığı (`PA`), fitil kanalı derinliği.
