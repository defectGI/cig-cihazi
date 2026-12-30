# 2. Mimari

## Büyük resim

```
                        YAYIN yolu
  STM32 PB0 ──PWM──> 74AC04 ──DRV──> X bobini ──MX──> ayar kondansatörleri
  (456 989 Hz)       (6 kapı paralel)  25 sarım          (5 anahtar, 32 seçenek)
       ^                                  |
       └──── PA3 <── 10p/100p bölücü <────┤   yayın gerilimi ölçülür, güç kendini ayarlar
                                          |
                        ARAMA yolu        |   (Q2 bobinin alt ucunu GND'ye bağlar, X alıcı olur)
  X anteni ───────────────────────────────┤
  Y anteni ── ayar kondansatörleri ───────┤──> x11 ──┬─────────────> düşük kazanç  ──> ADC2
  Z anteni ── ayar kondansatörleri ───────┘          └──> x23 ─────> yüksek kazanç ──> ADC1
                                                                          |
     ADC 365 591 örnek/sn ─> 1 ms'lik I/Q ─> 80 ms pencere ─> tepeler ─> darbeler ─> cihaz listesi
                             dsp_iq()        dsp_pencere()                                 |
                                                                    mesafe, ok, ses, ekran <┘
```

Kart tek işlemcili: STM32G431CBT6, 170 MHz, 128 KB flash, 32 KB RAM. İşletim sistemi yok.

## Neden böyle çalışıyor

**457 kHz.** 170 MHz / 372 = 456 989 Hz. Bölücü tam sayı olduğu için ince ayar, DMA ile her M turdan birini bir saat darbesi kısa ya da uzun yaparak sağlanır (`tx_frekans()`).

**Örnekleme.** ADC her 465 saat darbesinde ölçer. 465 / 372 = 1,25, yani iki örnek arasında sinyal 1,25 tur döner. Ardışık dört örnek sinüsün 0°, 90°, 180°, 270° noktalarıdır; I ve Q iki çıkarmayla bulunur, karıştırıcı devresi gerekmez.

**İki kazanç.** 0,5 m ile 40 m arasında sinyal 500 000 kat değişir. Yüksek ve düşük kazanç hep birlikte ölçülür, yüksek kazanç doyunca o pencere düşük kazançtan okunur.

**Mesafe.** Alan mesafenin küpüyle azalır: `r = 5 m · (1/h)^(1/3)`, h = ölçülen alanın 5 metredekine oranı. Kaç voltun ne kadar alan ettiğini cihaz her açılışta bilinen bir test akımıyla kendisi ölçer; kalibrasyon yok. Karşı cihaz yan yatınca aynı mesafede alan yarıya iner, okunan mesafe yaklaşık %26 büyür (2^(1/3) = 1,26). Bu hata bütün tek noktadan ölçen cihazlarda vardır, düzeltilmiyor.

**Yön.** X öne, Y yana bakar; ikisinin oranı açıyı verir. "İleri mi geri mi" tek ölçümle bilinemez; mesafe büyümeye başlarsa ya da sinyal kesilirse ok ters çevrilir (GERİ DÖN).

**Kim o?** Her cihaz numarasının (1–12) kendi ritmi ve frekans kayması var. Alıcı ikisini de ölçer, bizim cihazları numarasıyla, diğerlerini `?` ile gösterir.

| Numara | Periyot | Frekans kayması |
| --- | --- | --- |
| no | 880 + 17·no ms | −60 + 10·((5·no) mod 13) Hz |
| örnek: 3 | 931 ms | −40 Hz |

## Durumlar

```
             açılış testi
                  |
                  v         kol ARA'da
   ┌────────── YAYIN ─────────────────────> ARAMA ──────────┐
   |  menü:       ^                           |  menü: tarama, analog ses,
   |  grup testi  |                           |  ayrıntı, ok yönü testi, ...
   |  bekleme     ├──── kol ARA'dan ayrıldı ──┤             |
   |  cihaz no    |                           |             |
   |  kendini test|                           |             |
   v              |     120 sn hareketsiz     v             v
 BEKLEME ─────────┴──── + 15 sn uyarı ────────┴───────── BEKLEME
```

Kolun OFF konumu yazılımın işi değil: U10 iki regülatörü de donanımdan kapatır.

Yayında zamanın %90'ı bekleyerek geçer. O sırada yükselteçler beslemesiz, ADC durmuş, işlemci 24 MHz'te uykudadır; pil ömrünü bu belirler ([Elektronik](3-elektronik.md), güç bütçesi).

## Güç

```
3 x AA ──> Q1 ──> VSYS ──┬──> U6 (AP2112K) ──> 3V3   işlemci, ekran, verici sürücüsü, buzzer
            ^            ├──> U7 (AP2112K) ──> AVCC ──┬──> ADC referansı, VMID
            |            |      ^                     └──> Q24 ──> AVOP  yükselteçler, sadece aramada (HOLD = 1)
USB 5 V ──> D1 ──────────┘      └── EN: 3V3 (önce 3V3, sonra AVCC)
   (USB takılınca Q1 pili ayırır)     U6'nın EN'i: yan kol OFF'ta 0
```

## Kutu ile kartın ilişkisi

Kutudaki USB ağzı, tuş, ekran penceresi, buzzer deliği, vida direkleri ve yan kolun merkezi karttaki parçaların yerinden hesaplanır. Yol: KiCad → `mekanik/kart_konumlari.json` → `mekanik/kutu.py`. Elle taşınan sayı yok.
