# 1. Gereksinimler

Her satırın bir numarası var; kararlar ve testler bu numaralarla anılır. "Doğrulama" sütunu bugünkü en iyi kanıtı söyler.

Durum: **S** simülasyonda ya da hesapta tutuyor, **T** tasarımda var ama denenmedi, **Ö** gerçek kartta ölçülmedi. "Sanal kart": derlenmiş yazılım + çizilmiş devre, `make -C yazilim test-sanal`.

## Radyo

Sınırlar ETSI EN 300 718-1 V2.2.1 (2021-06) belgesinden. Bunlar tasarım hedefi; uygunluk testi yapılmadı.

| No | Gereksinim | Sınır | Bizde | Doğrulama | Durum |
| --- | --- | --- | --- | --- | --- |
| R1 | Taşıyıcı frekansı | 457 kHz ± 80 Hz (4.2.2.3) | 457 000 − 60 … + 60 Hz, cihaz numarasına göre. Kristal 10 ppm = ± 4,6 Hz | Sanal kart, 16 rastgele cihaz: en çok 65 Hz | S, Ö |
| R2 | Darbe açık süresi | ≥ 70 ms (4.2.1.3) | 100 ms | Sanal kart, `yayin` | S, Ö |
| R3 | Kapalı süre | ≥ 400 ms | ≥ 797 ms | `cihaz_periyot()` | S, Ö |
| R4 | Periyot | 1000 ± 300 ms | 897–1084 ms | `cihaz_periyot()` | S, Ö |
| R5 | 10 metrede alan | 0,5–2,23 µA/m (4.2.3.3) | Hedef 1,43 µA/m; cihaz kendi ayarlar | Sanal kart: 1,33–1,58 µA/m | S, Ö |
| R6 | Alıcı duyarlılığı | 80 nA/m (4.3.1.3) | 80 nA/m'de 8 rastgele cihazın 8'i, en geç 1,3 saniyede | Sanal kart, `engelleme` | S, Ö |
| R7 | Engelleme (blocking) | 450 kHz'de 25 dBµA/m (4.3.2.3) | 450 kHz'de bu yayın varken 80 nA/m'yi 8 cihazın 8'i duyuyor | Sanal kart, `engelleme` | S, Ö |
| R8 | Çalışma sıcaklığı | −20 … +45 °C (5.1.4.1) | Yarı iletkenler ve kristal −40 °C'ye kadar (veri sayfası). Buzzer −20 °C. Ekran modülününki bilinmiyor | belge 3, "Soğuk" | S, Ö |

## Davranış

| No | Gereksinim | Nerede | Durum |
| --- | --- | --- | --- |
| D1 | Her cihaz hem verici hem alıcı | `yayin.c`, `arama.c` | S |
| D2 | Ticari cihazları duysun, onlar da bunu duysun | R1–R6 | S; ticari cihazla **denenmedi** |
| D3 | Aynı anda birden çok cihazı ayırsın, bulunan işaretlensin | `dsp.c` bölüm 3–5 | S |
| D4 | Arayan hareketsiz kalırsa cihaz kendiliğinden yayına dönsün | `hareket.c`, 120 + 15 sn; sensör bozuksa son tuştan sayılır. Yayını durduran ekranlar da kendiliğinden kapanır (`unutulan`) | S |
| D5 | Yola çıkmadan grup testi | `yayin.c`, `grup()` | S |
| D6 | Dönerken ok canlı düzelsin, yanlış yöne giden geri çevrilsin | `arama.c`, `ok_acisi()`, `ters_yonde()` | S |
| D7 | Tuş takılı kalsa da yayın sürsün | `kullanici.c`, `tus_birak()` | S |
| D8 | −20 °C'de kesintisiz yayın: hedef 3 gün, en az 2 gün | Lityum AA ile hesap 26 gün (`simulasyon/guc.py`) | S, Ö |
| D9 | Yayından kazayla çıkılmasın (ETSI EN 300 718-2, 4.3.2) | Yan kolun kilidi | S (geometrik), Ö |
| D10 | Pil uyarısı rahatsız etmesin, tuş istemesin | `pil.c` | S |
| D11 | Program takılırsa cihaz kendini toparlasın | `nobetci_baslat()`, 8 sn; sanal kart, `bekci` | S |
| D12 | Olmayan cihazı göstermesin | Sanal kart, `hayalet`, `dis_parazit`, `tek_yakin` | S, Ö |
| D13 | Bulunmamış birini gizlemesin | Sanal kart, `ayni_no`, `arkadas`, `yanyana`, `bitisik`, `coklu` | S |
| D14 | Ölçü aleti olmadan ayarlansın ve sağlam mı söylesin | `anten_ayari.c`, `oz_test.c`, `arama.c` (`yonu_ogren`) | S, Ö |

## Üretim ve gövde

| No | Gereksinim | Nerede | Durum |
| --- | --- | --- | --- |
| U1 | Toplayan kişi lehim yapmayacak, el işi az olacak | Kart dizilmiş gelir; 8 kablo ucu vidalanır, 3 anten sarılır, 2 kablo deliği silikonlanır | T |
| U2 | Kutu 3B yazıcıda basılacak | `mekanik/stl` | T |
| U3 | Kutu su geçirmeyecek | Conta, film, membran, deliksiz yan kol | S (geometrik), Ö |
| U4 | Pil sahada bulunabilsin | 3 × AA | T |
| U6 | Pil dağda, eldivenle, aletsiz değişsin; o sırada karta su girmesin | Pil odası, iki mandal | S (geometrik), Ö |
| U7 | Taşınacak kadar hafif olsun; menzil, pil ömrü, su geçirmezlik ve eldivenle kullanım pahasına değil | Kutu 3: ASA ile yaklaşık 315 g (`mekanik/agirlik.py`) | S, Ö |
| U8 | Toplayan kişi parçayı yanlış yere takamasın | Denetimin 7. bölümü, [montaj rehberi](montaj-rehberi.pdf) | S (geometrik), Ö |
| U5 | Yazılım ek donanım olmadan yüklensin | USB-C, çipin kendi DFU modu | T |

## Kapsam dışı bırakılanlar

Titreşim, sesli yönlendirme, Bluetooth, nabız algılama, gömülünce en iyi anteni seçme (ikinci yayın devresi ister).
