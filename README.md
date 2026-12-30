# 457 kHz çığ alıcı-vericisi

Çığ cihazı: normalde saniyede bir 457 kHz darbe yayar (YAYIN), kol çevrilince gömülü cihazların darbelerini dinleyip mesafe ve yön gösterir (ARA). Her cihaz ikisini de yapar.

![Kutu](belgeler/gorseller/kutu-dis.png)

## Durum

| | Sürüm | Nerede |
| --- | --- | --- |
| Kart | 3 | Çizildi, üretim dosyaları hazır. Sipariş verilmedi |
| Yazılım | 0.3.0 | Çizilmiş kartın devresine bağlı sanal işlemcide uçtan uca denendi. Gerçek çipte çalışmadı |
| Kutu | 3 | Modellendi, baskı dosyaları hazır. Basılmadı |

**Hiçbir parçası henüz fiziksel olarak yapılmadı.** Buradaki bütün sonuçlar hesap ve simülasyon ([test raporu](belgeler/9-test-raporu.md)). Sıradaki iş: kartı sipariş etmek, gelince [devreye alma](belgeler/7-devreye-alma.md) belgesindeki ilk tabloyu yapmak; ölçü aleti gerekmiyor.

Bu üç sürüm birbiri için: kart 3, yazılım 0.3.0, kutu 3. Eskilerini basma. Kart 2'de bazı antenler ayarlanamıyor ve dizgi dosyası beş parçayı dönük diziyor, yazılım 0.2.0 kendi gürültüsünü cihaz sanıyor, kutu 2'de antenler birbirini bozuyor.

## Nereden başlamalı

| Sen kimsin | Önce bunu oku | Sonra |
| --- | --- | --- |
| Projeye yeni katılan herkes | [Mimari](belgeler/2-mimari.md) | [Kararlar](belgeler/kararlar.md), [Açık işler](belgeler/acik-isler.md) |
| Elektronikçi | [Elektronik](belgeler/3-elektronik.md) | `elektronik/kicad/cig-cihazi.kicad_pro` |
| Gömülü yazılımcı | [Yazılım](belgeler/4-yazilim.md) | `yazilim/src/main.c` |
| 3B tasarım / baskı | [Mekanik](belgeler/5-mekanik.md) | `mekanik/kutu.py` |
| Cihazı toplayan | [Resimli montaj rehberi](belgeler/montaj-rehberi.pdf) | [Üretim ve montaj](belgeler/8-uretim-ve-montaj.md), [Bağlantı şeması](elektronik/sema/baglanti-semasi.pdf) |

## Klasörler

```
belgeler/            numaralı belgeler, kararlar.md, acik-isler.md
elektronik/
  kicad/             ASIL KAYNAK: şema ve kart (KiCad 7)
  uretim/            fabrikaya giden dosyalar, şema PDF'i, yerleşim çizimi   (üretilir, elle değiştirme)
  sema/              montaj için resimli bağlantı şeması
  simulasyon/        anten, verici, alıcı, kendi gürültüsü, güç ve mıknatıs hesapları; devre.txt: karttan çıkarılan devre
  araclar/           denetim ve üretim betikleri; dizgici.py: parçaların fabrikadaki çizimi
  ilk-uretec/        kart sürüm 2'yi çizen betikler (arşiv)
yazilim/
  src/ include/      ASIL KAYNAK
  test/              bilgisayarda çalışan testler; test/sanal: sanal kart
  hazir/             yüklenecek dosyalar                                     (üretilir)
mekanik/
  kutu.py            ASIL KAYNAK: bütün parçalar
  kart_konumlari.json  karttan gelen ölçüler                                 (KiCad'den üretilir)
  stl/ step/         baskı dosyaları ve montaj modeli                        (üretilir)
```

## Komutlar

Linux'ta, bu klasörün içinde:

```sh
make denetle     # şema = kart mı, kart = kutu mu, çakışma, kilit ve su testi, kısa yazılım testi (3 dakika)
make test        # yazılımın tam testi (yaklaşık 3 dakika)
make -C yazilim test-sanal   # derlenmiş yazılım sanal kartta, 43 senaryo (iki çekirdekte yaklaşık 50 dakika)
make             # her şeyi yeniden üret: yazılım, fabrika dosyaları, STL'ler
```

Hangi program lazım: Debian/Ubuntu'da `sudo apt install make git gcc gcc-arm-none-eabi libnewlib-arm-none-eabi kicad ngspice poppler-utils dfu-util python3-matplotlib` kutu için `pip install -r mekanik/gereksinimler.txt`, sanal kart için `pip install "unicorn>=2.1.4"`. KiCad 7 ya da daha yenisi gerekir. Denenen sürümler: KiCad 7.0.11, arm-none-eabi-gcc 13.2, Python 3.13, CadQuery 2.8.

## Değişiklik yaparken

1. Sadece ASIL KAYNAK olan dosyaları değiştir, üretilenleri `make` yenilesin.
2. Bir sayı birden çok yerde geçiyorsa [Arayüzler](belgeler/6-arayuzler.md) belgesindeki tabloda yeri vardır, oradan takip et.
3. `make denetle` temiz geçmeden sürüm çıkarma. Yazılımda `dsp.c`'ye dokunduysan `make test`; yazılımda ya da kartta ne değiştiyse `make -C yazilim test-sanal`.
4. Bir şeyi neden değiştirdiğini [kararlar.md](belgeler/kararlar.md) dosyasına, ne değiştiğini [DEGISIKLIKLER.md](DEGISIKLIKLER.md) dosyasına yaz.
5. Ölçülen her gerçek değer (menzil, akım, endüktans) [test raporuna](belgeler/9-test-raporu.md) girer ve hesaplanmış değerin yerini alır.

Dışarıdan katkı pull request ile olur, depo sahibi onaylar: [CONTRIBUTING.md](CONTRIBUTING.md).

## Lisans

Al, kullan, değiştir, üret, sat. Tek şart: değiştirip dağıtırsan ya da ürününü verirsen kendi kaynaklarını da aynı lisansla açık ver. Bağlayıcı olan lisans metinleri, bu özet değil.

| Ne | Lisans |
| --- | --- |
| Yazılım ve bütün betikler: `yazilim/`, bütün `.py`, `.sh` ve `Makefile` dosyaları | GPL-3.0 ya da sonrası, [metin](LICENSE-GPL.txt) |
| Geri kalan her şey: kart, kutu, üretim dosyaları, belgeler | CERN-OHL-S-2.0, [metin](LICENSE-CERN-OHL-S.txt) |

Telif: 2026 defectGI ve katkı verenler. Kaynağın yeri: https://github.com/defectGI/cig-cihazi

Bu iki lisansın dışında kalanlar:

- **Bilkent DOST logosu** (`mekanik/logo-dost.svg` ve kapaktaki kazıma) topluluğundur. Kendi cihazını yapıyorsan kaldır: `kutu.py` içinde logoyu kazan döngüyü sil.
- ST ve Arm kütüphaneleri kendi lisanslarıyla gelir: [yazilim/UCUNCU-TARAF.txt](yazilim/UCUNCU-TARAF.txt).
