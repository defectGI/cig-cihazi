// ayarlar.h  —  Cihazın bütün sayıları burada. Bir şeyi değiştirmek istersen önce buraya bak.
#pragma once

// Yazılım sürümü: açılış ekranında görünür. Her dağıtımda artır, DEGISIKLIKLER.md'ye yaz.
#define SURUM "0.3.0"

// ---------------------------------------------------------------- 457 kHz nereden çıkıyor?
// İşlemci saati 170 MHz. Bir zamanlayıcı (timer) her 372 saat darbesinde bir tur atarsa:
//     170 000 000 / 372 = 456 989 Hz      (hedef 457 000, fark sadece 11 Hz)
#define SAAT_HZ        170000000.0f
#define TASIYICI_BOLEN 372
#define TASIYICI_HZ    (SAAT_HZ / TASIYICI_BOLEN)

// ---------------------------------------------------------------- Örnekleme
// ADC her 465 saat darbesinde bir ölçüm alır: 170 MHz / 465 = 365 591 örnek/s.
// 465 / 372 = 1.25  ->  iki örnek arasında sinyal tam 1.25 tur döner.
// Tam turu göremeyiz, geriye 0.25 tur = 90 derece kalır. Yani ardışık 4 örnek bize
// sinüsün 0°, 90°, 180°, 270° noktalarını verir. I/Q işte bu kadar basit (bkz. dsp.c).
#define ORNEK_BOLEN 465
#define ORNEK_HZ    (SAAT_HZ / ORNEK_BOLEN)

#define BLOK_ORNEK 368  // 368 örnek ≈ 1 ms'lik bir paket (4'ün katı olmalı)
#define BLOK_HZ    (ORNEK_HZ / BLOK_ORNEK)  // ≈ 993 paket/s

// Bir ADC üç ekseni sırayla ölçer. Her ölçüm 25 ADC saati sürer, ADC saati = 170/4 = 42.5 MHz.
//     25 / 42.5 MHz = 588 ns gecikme.  Bu gecikmenin yarattığı faz farkını dsp.c geri alır.
#define SIRA_GECIKME_S (25.0f * 4.0f / SAAT_HZ)

// ---------------------------------------------------------------- Yayın (TX)
#define TX_ACIK_MS 100  // darbe uzunluğu (standart: en az 70 ms)
// ---- Cihaz numarası (1..12, menüden seçilir, kutunun üstüne de yazın)
// Aynı anda birkaç cihaz yayındayken ayırt edilebilsinler diye her numaranın kendi ritmi ve kendi frekansı var.
// Alıcı ikisini de ölçüyor, böylece ekranda "NO 3" yazabiliyor. Başka marka cihazlar "?" görünür.
//   ritim   : 880 + 17·no ms          no = 3  ->  931 ms          (standart: 1000 ± 300 ms)
//   frekans : 457 000 + (-60..+60) Hz  no = 3  ->  456 960 Hz      (standart: ± 80 Hz)
#define CIHAZ_SAY 12

static inline int cihaz_periyot(int no) { return 880 + 17 * no; }

static inline int cihaz_frekans(int no) { return -60 + 10 * ((no * 5) % 13); }

#define TASIYICI_FARK 11  // 457 000 - 456 989: bölücüden gelen sabit fark

// Hedef manyetik moment. 10 metredeki alan: H = m / (2·pi·r³)
//     m = 0.009  ->  0.009 / (6.283 · 1000) = 1.43 µA/m      (standart aralığı 0.5 – 2.23 µA/m)
#define TX_MOMENT 0.009f  // A·m²

// ---------------------------------------------------------------- Antenler
// Etkin alan / endüktans (m² başına henry). Cihaz kendini bu üç sayıyla ayarlıyor: hem "kaç volt kaç metre eder" hem yayın gücü.
// Neden bu oran? Ferritin kalitesi çubuktan çubuğa değişir ama alanı ve endüktansı BİRLİKTE değiştirir, oranları kaymaz
// (geçirgenlik 400'den 2000'e çıkınca bile %1). Geriye sadece elle saydığımız sarım kalıyor. Hesap: simulasyon/anten_bagi.py
#define AL_X 1760.0f  // 25 sarım, 100 mm çubuk
#define AL_Y 552.0f  // 62 sarım, 50 mm çubuk
#define AL_Z 496.0f  // 52 sarım, 30 mm çubuk
// Yayında antende olması gereken gerilim:  m = V · (alan / endüktans) / (2·pi·f)   ->   V = 0.009 · 2.871e6 / 1760 = 14.7 V
#define TX_GERILIM (TX_MOMENT * 6.2831853f * TASIYICI_HZ / AL_X)

// Test sinyali: işlemcinin 3.3 V'luk kare dalgası 1 MΩ üzerinden antene akar.  Temel bileşeni 2·3.3/pi = 2.1 V  ->  2.1 µA
#define TEST_AKIMI (2.0f * 3.3f / 3.1415927f / 1e6f)

// Ayar kondansatörü seçenekleri (karttaki anahtar sayısı)
#define X_KOD   32  // 5 anahtar -> 2^5 = 32 seçenek
#define Y_KOD   32
#define Z_KOD   16  // 4 anahtar -> 16 seçenek

// ---------------------------------------------------------------- Yükselteç kazançları (457 kHz'te)
// Sondaki 0.725: ADC girişindeki 1k + 330 pF filtre 457 kHz'i biraz zayıflatıyor (kesim ≈ 480 kHz).
#define KAZANC_LO (10.95f * 0.725f)  // 1. kat:  1 + 2200/220 = 11
#define KAZANC_HI (10.95f * 22.5f * 0.725f)  // 1. kat x 2. kat:  2. kat = 1 + 2200/100 = 23
#define ADC_VOLT  (3.3f / 4096.0f)
// Yükselteç doydu mu?  Çıkışı en çok 1,62 V salınabilir, ama ADC onu filtreden sonra görür: 1,62 · 0,725 = 1,17 V = 1458 sayı.
// Yani ADC'nin sınırına (2048) daha çok varken yükselteç kırpmaya başlamıştır. Biraz öncesinde düşük kazanca geçiyoruz.
#define DOYMA 1350

// ---------------------------------------------------------------- Mesafe
// "5 metrede, anten tam karşıya bakarken girişte kaç volt görürüm?"  Cihaz bunu her açılışta test sinyaliyle kendisi ölçer
// (anten_ayari.c). Buradakiler beklenen değerler: test sinyali çalışmazsa ve bilgisayardaki testlerde kullanılır.
#define KAL_MESAFE 5.0f
#define KAL_X      226e-6f
#define KAL_Y      250e-6f
#define KAL_Z      75e-6f

// ---------------------------------------------------------------- Davranış
// Sinyal gücü gürültünün kaç katıysa "gerçek" sayılsın?  Zayıf olanı hemen göstermeyiz, aynı ritimde 3-5 kez gelirse inanırız.
#ifndef ESIK_ZAYIF
#define ESIK_ZAYIF 11.0f
#endif
#define ESIK_KESIN    30.0f  // bu kadar güçlüyse tek darbe yeter
#define HAREKETSIZ_SN 120  // ARAMA ya da BEKLEME'de bu kadar kıpırdamazsan...
#define GERI_SAYIM_SN 15  // ...bu kadar öter, sonra kendiliğinden YAYIN'a döner
#define ISARET_MESAFE 6.0f  // bir cihazı işaretlemek için en fazla bu kadar uzak olmalısın (metre)
#define INCE_MESAFE   3.0f  // bundan yakında ok kapanır, en küçük sayı aranır
#define AYAR_TAZELE_DK 3  // ARAMA sürerken antenler bu kadar dakikada bir yeniden ayarlanır (soğuyunca kayıyorlar)
#define YALNIZ_DK     5  // ARAMA'da bu kadar süre hiç cihaz duyulmazsa "yayında değilsin" diye hatırlat

// ---------------------------------------------------------------- Pil: 3 pilin toplamı, volt (yayında, darbeler arasında ölçülür)
// Kart 3.0 V'a kadar yayını sürdürebilir (pil başına 1.0 V). Uyarı sıklığı: pil.c
#define PIL_AZALDI_V  3.75f  // pil başına 1.25 V
#define PIL_BITIYOR_V 3.45f  // 1.15 V
#define PIL_SON_V     3.20f  // 1.07 V
#define ANAHTAR_TERS  0  // YAYIN ve ARA ters çalışıyorsa 1 yap
