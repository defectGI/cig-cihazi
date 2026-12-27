# 5. Mekanik

Kaynak: `mekanik/kutu.py` (CadQuery, ölçüler dosyanın başında). Baskıya giden: `mekanik/stl/`. Başka bir CAD programında açmak için: `mekanik/step/montaj.step`.

![Kapağı açık kutu](gorseller/kutu-ic.png)

## Eksenler ve ana ölçüler

x genişlik (sol duvar = yan kol), y arkadan (USB) öne (antenler), z yukarı. Orijin iç hacmin sol-arka-alt köşesi.

| | mm |
| --- | --- |
| Dış, kulaklar ve kulplar dahil | 101 × 147 × 53 (mandalların olduğu yer; geri kalanı 48) |
| İç hacim | 79 × 125 × 38 |
| Duvar | 2,4 (yan kolun arkasında 0,8) |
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
| yan-kol + kol-kapagi | Mıknatısı taşır, üç konum, YAYIN'da kilitli | M3×8 ve bir yay |
| tus-cubugu | Filmden karttaki tuşa basar | kart ile film arasında durur |
| makara-X/Y/Z | Sarımı tutar; boydan boya dolunca sarım sayısı tamam | çubuğa geçer |

Vidalar plastiğe doğrudan girer (M3 için 2,6 mm, M2,5 için 2,1 mm delik).

## Su geçirmezlik

![Kesit](gorseller/kutu-kesit.png)

| Yer | Nasıl kapanıyor |
| --- | --- |
| Ana kapak ve USB kapağı | Ø 2 mm silikon fitil, 2,2 × 1,6 mm kanalda; 0,4 mm (%20) ezilir |
| Pil kapağı | Ø 3 mm silikon **sünger** fitil, 3,4 × 1,7 mm kanalda; 0,9 mm (%30) ezilir |
| Pil odası ile elektronik arası | Gövdeyle tek parça duvar ve tavan; iki kablo deliği silikonla dolu, hava deliğinde ikinci membran |
| Vida delikleri | Fitilin dışında ve kör: delikten giren su içeri ulaşmaz |
| Ekran, tuş, LED, buzzer | Tek parça 0,2 mm PET film, delik yok. Buzzer filmi titreterek duyulur |
| Yan kol | Duvarda delik yok, mıknatıs 0,8 mm duvarın arkasından okunur |
| Basınç | Kapakta 3 küçük delik, içeriden ePTFE membran: hava geçer, su geçmez |

Film düz yüzeye yapışır, çukura değil. Kapak ters basıldığı için dış yüz tablada oluşur ve en pürüzsüz yüzdür.

## Pil odası

![Pil değiştirme](gorseller/kutu-pil.png)

Pil ile elektronik arasında sabit duvar var. Kapak kar altında açılsa ya da contası kaçırsa bile su karta ulaşmaz (denetimin 5. bölümü bunu dener).

- **Açmak:** iki mandalı 90° çevir, kapağı önden kaldır, kancasından çıkar. İp kulağı arka kulpa bağlanır, kapak düşmez.
- **Neden sünger fitil:** içi dolu fitil bu uzunlukta elle ezilemeyecek kadar sert. Kapak gövdeye değmez, 0,4 mm açıkta fitilin üstünde durur.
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

## Baskı

PETG ya da ASA, 0,2 mm katman, 4 duvar, %30 dolgu. STL'ler tablaya konacak yönde kayıtlı. Destek gövdede iki yere: yan duvardaki yuvarlak göbeğin altına ve pil odasının tavanına (alttaki açıklıktan sökülür). Geri kalan çıkıntılar 45° ya da en çok 10 mm köprü. Kapak için düz (dokusuz) tabla.

## Ölçü değiştirmek

1. `kutu.py` içindeki sayıyı değiştir. Kartla ilgiliyse sayı burada değil KiCad'dedir ([Arayüzler](6-arayuzler.md)).
2. `make -C mekanik`: önce denetler, geçerse STL ve STEP'i yeniler.
3. Film alanını değiştirdiysen `stl/on-film-sablonu.pdf` de kendiliğinden yenilenir.

Denetim şunlara bakar: geçerli katı, 351 parça çiftinin çakışması, kolun üç konumu ve kilidi, mandalların dönüşü, suyun içeri yolu (pil kapağı kapalı ve açık). **Bakmadıkları:** contanın gerçekten ezilmesi, baskının gözenekleri, kapağın eğilmesi, düşme dayanımı, soğukta plastiğin davranışı.

## En çok değişecek ölçüler

İlk baskıdan sonra bunların ayarlanması beklenir: vida delikleri (yazıcıya göre), makara deliği (10,45 mm, çubuk 10 mm), kol yuvası (8,5 mm, göbek 8 mm), tırnağın yuvadaki boşluğu, pil kapağının açıklığı (`PA`), fitil kanalı derinliği.
