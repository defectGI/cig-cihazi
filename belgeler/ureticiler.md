# Kart üreticileri

Fiyatlara 27 Aralık 2026'da firmaların kendi sitelerinden bakıldı. Dosya yüklenmedi, üye olunmadı, teklif istenmedi. Kur: 1 USD = 51,62 TL. Sipariş: 5 kart, 63 × 66 mm, 4 katman, tek yüz dizgi, 146 parça, 43 çeşit (kart 2; kart 3'te 42).

## Sonuç

**Önce SpiFab.** Kart, parça ve dizgi tek siparişte; parça kodları bizim listemizle aynı (LCSC). Fiyatı görmek için `elektronik/uretim/` klasöründeki üç dosyayı teklif ekranına yüklemek yetiyor.

| Firma | Ne yapıyor | Fiyat | Süre | Not |
| --- | --- | --- | --- | --- |
| [SpiFab](https://spifab.com/pcb-dizgi) | Kart + parça + dizgi | Boş 5 kart 24,99 USD + KDV (HASL kaplama). Dizgi bedeli ancak dosya yükleyince görünüyor | Boş kart 2–3 hafta; dizgili için siparişe göre | Çin'de üretip Türkiye'ye getiriyor; gümrük dahil, TL fatura |
| [Utronix](https://u-tronix.com/hizmetler/pcb-dizgi) | Kart + parça + dizgi | Dosya yükleyince | Dizgili 5 numune 9–13 iş günü | LCSC uyumlu liste istiyor; İstanbul'dan kargo |
| [dizgiistiyorum](https://dizgiistiyorum.com) | Kart + dizgi (Ataşehir) | HASL 484 USD, ENIG 504 USD. İçinde: dizgi 59, kart 240–261, elek 210, sonra %5 indirim. **Parçalar hariç** | 15 gün | KDV'nin dahil olup olmadığı yazmıyor |
| [PCBWay Türkiye](https://pcbwaytr.com) | Kart + parça + dizgi | Boş 10 kart 103 USD; dizgi teklifle | — | TL fatura |
| [Elektromall](https://www.elektromall.com.tr/pcb-uretimi) | Kart + dizgi | Formdan; KDV ve gümrük dahil | 10–20 gün | Dizgi teklifle |
| [dizgihizmeti](https://dizgihizmeti.com) | Kart + parça + dizgi (İzmir) | Teklifle | 3–6 hafta | |
| [Robotistan](https://www.robotistan.com/pcb-servisi) | Kart + dizgi | Dosya yükleyince | — | En az 5 kart |

dizgiistiyorum'da hesaba birebir kılıfı listede olmayan 5 parça için en yakını seçildi (buzzer, tuş, USB-C, kristal, hareket sensörü).

## 5 kart için tahmin (SpiFab)

| Kalem | TL | Nereden |
| --- | --- | --- |
| Boş kart | 1.500 – 4.000 | Kampanya 24,99 USD + KDV; ENIG'de standart fiyat uygulanıyor, tutarı sitede yok |
| Parçalar | 5.500 – 7.000 | SpiFab'ın liste fiyatları: kart başına ≈ 750 TL + KDV. Küçük adette ve en az alım adetleri yüzünden biraz artar |
| Dizgi | 4.000 – 11.000 | **Tahmin.** JLCPCB'nin açık ücret listesinden (kurulum ≈ 10 USD, az bulunan her çeşit için ≈ 3 USD) ≈ 75 USD; aracı payı için 1–2,5 kat |
| **Toplam** | **11.000 – 22.000** | kart başına 2.200 – 4.400 |

dizgiistiyorum'da aynı iş yaklaşık 30.000 – 38.000 TL tutar (kart ve dizgi 25.000–26.000, üstüne parça ve belki KDV).

En pahalı parçalar: STM32G431 272 TL, OPA2365 66 TL (3 tane), LSM6DS3TR-C 75 TL, DRV5032 18 TL (2 tane).

## Stok

Aynı gün bakılan 23 çeşitten 3'ü stokta yoktu (180, 330 ve 680 pF'lık Murata). Yerlerine aynı değer ve kılıfta, stokta olan Samsung C0G ±%5 kondu; `2-BOM.csv` güncel. Kalan 20 çeşit sıradan direnç, kondansatör ve diyot; stoklarına tek tek bakılmadı.

30 Aralık'ta LCSC ve JLCPCB'de yeniden bakıldı: işlemci 6.778, yükselteç 7.266, regülatör 20.070, yan kol sensörü 3.311, BSS138 22.119, 74AC04 11.265, klemens 72.255. **Az olan kristal:** C700764'ten LCSC'de 110 adet kalmış (en az 10 satılıyor). Biterse aynı değerde olanı: C7471847 (24 MHz, 8 pF, ±10 ppm, 3225). 12 pF'lık kristal alınırsa C13 ve C14 de değişmeli, bu yüzden 8 pF olsun.

## Yurt dışından doğrudan almak

6 Şubat 2026'dan beri 30 avroluk muafiyet yok, her paket gümrük işlemi görüyor. Gümrüğü üstlenen yerli firma bu yüzden daha pratik.
