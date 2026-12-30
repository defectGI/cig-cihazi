# 6. Arayüzler

Elektronik, yazılım ve mekaniğin birbirine verdiği sözler. Bir taraf burada yazan bir şeyi değiştirirse diğer tarafa da dokunması gerekir.

## İşlemci bacakları

| Bacak | Ağ | İş | Yazılımda |
| --- | --- | --- | --- |
| PA0, PA1, PA2 | XHI, YHI, ZHI | yüksek kazanç | ADC1 kanal 1, 2, 3 |
| PA4, PA5, PA6 | XLO, YLO, ZLO | düşük kazanç | ADC2 kanal 17, 13, 3 |
| PA3 | TXMON | yayın gerilimi (10/117) | ADC1 kanal 4 |
| PA7 | VBATS | pilin yarısı | ADC2 kanal 4 |
| PB0 | TXPWM | yayın; 74AC04 **ters çevirir** | TIM3 CH3 |
| PB1 | TEST | 1 MΩ üzerinden zayıf 457 kHz | TIM3 CH4 |
| PB2 | HOLD | 1 = X bobininin alt ucu GND'de **ve** yükselteçler beslemeli (ARA) | GPIO |
| PB5, 6, 7, 8, 9 | TX0–TX4 | X: 47, 100, 180, 330, 680 pF | GPIO; PB8 aynı zamanda BOOT0 |
| PC13, 14, 15, PB4, PB3 | TY0–TY4 | Y: 15, 33, 47, 100, 180 pF | GPIO |
| PB12–PB15 | TZ0–TZ3 | Z: 47, 100, 180, 330 pF | GPIO |
| PA8, PA9 | SDA, SCL | ekran 0x3C, hareket sensörü 0x6A | I2C2, ≈ 400 kHz |
| PA10 | MODE | 0 = kol ARA'da | giriş, dahili çekme |
| PA15 | BTN | 0 = tuş basılı | giriş, dahili çekme |
| PB10 | BUZ | buzzer | TIM2 CH3 |
| PB11 | LED | 1 = yanar | GPIO |
| PA11, PA12 | USB_DM, USB_DP | sadece DFU | çipin kendi programı |
| PF0, PF1 | OSC1, OSC2 | 24 MHz kristal | HSE |
| PA13, PA14 | SWDIO, SWCLK | J7 | |

EN ağı (U10 → U6) işlemciye gelmez: yazılım OFF konumunu göremez. U7'nin EN bacağı 3V3'tedir; 3V3 düşünce AVCC da düşer.

## Konnektörler

| | Bağlanan | Bacaklar |
| --- | --- | --- |
| J1 | USB-C | besleme + DFU |
| J2 | Pil yatağı | 1: +, 2: − |
| J3 | X anteni | 1: DRV, 2: MX. Yön fark etmez |
| J4, J5 | Y, Z antenleri | 1: GND, 2: sinyal. Yön fark etmez |
| J6 | OLED | GND, VCC, SCL, SDA |
| J7 | SWD (takılmaz) | 3V3, SWDIO, SWCLK, GND |

Anten uçları ters bağlanırsa sinyalin işareti döner. Ok için sadece X ile Y'nin birbirine göre işareti önemli; cihaz onu ilk aramada kişi sağa sola dönerken öğrenir ve saklar (istenirse OK YÖNÜ TESTİ).

## Kart ↔ kutu

Kart konumları `mekanik/kart_konumlari.json` ile **kendiliğinden** geçer: kart boyutu, H1–H4, J1, J2–J5, J6, SW3, BZ1, D3, U10, U11. `make denetle` dosyanın eskiyip eskimediğine bakar.

Kendiliğinden geçmeyen, elle bakılacak yükseklikler:

| | mm | Kutuda |
| --- | --- | --- |
| Kart üstünde serbest yükseklik | 15,4 | `IH − PT` |
| Kart altında serbest yükseklik (pil odasının tavanına) | 2,2 | `PZ − BT − OD` |
| Klemens | 10,0 | `D["klemens"]`; kapağın kirişleri 7,2 mm iner ve klemenslerin arasından geçer (`KIRIS`) |
| Ekran camının üstü, kart üstünden | 13,9 | `D["ekran"]` |
| Tuşun üstü, kart üstünden | 1,5 | `CB` |
| Sensörün ortası, kart üstünden | 0,6 | `DZ` |

## Bu sayı değişirse nereye dokunulur

| Sayı | Şu an | Dokunulacak yerler |
| --- | --- | --- |
| Sarım sayısı ya da tel çapı | X 25, Y 62, Z 52; 0,5 mm | `kutu.py` `SAR` ve dosya adları · `anten_bagi.py`, `anten.py` · `ayarlar.h` `AL_*` (mesafe ve yayın gücü bunlardan çıkar), `KAL_*` · belge 8 |
| Antenlerin yeri | Y, X'in ortasında; Z, Y'nin ortasında | `kutu.py` `XC…ZZ` · sonra `make -C mekanik denetle` (bölüm 6) |
| Ferrit çubuğun boyu ya da çapı | 10 × 100 / 50 / 30 mm | `kutu.py` yataklar, kesme kalıbı · `yakinlik.py` · `anten_bagi.py`, `anten.py` · `ayarlar.h` `AL_*` · ayar kondansatörleri (belge 3). Malzemesi (geçirgenliği) değişirse dokunmaya gerek yok |
| Ayar kondansatörü | şemada | `ayarlar.h` `X/Y/Z_KOD` · `anten_ayari.c` `C0`, `CB` (sadece ekrandaki Q için) · `verici.py` `SABIT`, `AYAR` · sonra `make -C yazilim test-sanal` |
| Yükselteç kazancı | 2k2 / 220 / 100 | `ayarlar.h` `KAZANC_LO`, `KAZANC_HI` · `alici.py` |
| Yayın izleme bölücüsü | 10p / 100p | `anten_ayari.h` `MON_ORAN` (yayın gücünün ölçüsü bu) · `verici.py` |
| Test sinyali direnci | R18, R26, R34: 1 MΩ | `ayarlar.h` `TEST_AKIMI` (mesafenin ölçüsü bu) |
| Pil bölücüsü | 100k / 100k | `donanim.c` `pil_volt()` (2 ile çarpar) |
| Karttaki herhangi bir parça | şema | `make -C elektronik devre` (sanal kart devreyi `simulasyon/devre.txt`ten okur) |
| Kristal | 24 MHz | `donanim.c` `saat_kur()` · `Makefile` ve `platformio.ini` `HSE_VALUE` |
| Taşıyıcı bölücüsü | 372 ve 465 | `ayarlar.h`; oranları 1,25 olmak zorunda |
| Mıknatıs | Ø 6 × 3 mm, N35+ | `kutu.py` yan kol · `miknatis.py` |
| Kilit yayı | tel 1,0, dış çap 11, boy 10 mm | `kutu.py` `YAY`, yay yuvası |
| Yükselteç beslemesinin açılma süresi | 20 ms beklenir | `anten_alici(true)` çağrılan yerler: `anten_ayari.c`, `arama.c` |
| Cihaz numarası tablosu | 880 + 17·no | `ayarlar.h`. **Bütün cihazlar aynı sürümde olmalı**, yoksa birbirlerini `?` görürler |
