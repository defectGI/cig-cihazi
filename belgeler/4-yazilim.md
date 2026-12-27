# 4. Yazılım

Kaynak: `yazilim/src`. C11, ST HAL, işletim sistemi yok. Bütün sayılar `include/ayarlar.h` içinde, yanlarında nereden geldikleri yazıyor.

## Modüller

| Dosya | Görevi | Donanıma dokunur mu |
| --- | --- | --- |
| `main.c` | Açılış testi, sonra yayın ↔ arama döngüsü | hayır |
| `yayin.c` | YAYIN durumu, grup testi, bekleme, cihaz numarası | hayır |
| `arama.c` | ARAMA durumu: hedef seçimi, ok, ekran, tarama, ayrıntı | hayır |
| `kalibrasyon.c` | 5 metrede dört adımlı kalibrasyon | hayır |
| `anten_ayari.c` | Doğru kondansatörleri bulma (alış ve yayın için ayrı) | hayır |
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
| SysTick | 0 | 1 ms | saat |
| DMA1 Kanal 2 | 1 | 1 ms | ADC yarı tamponu → I/Q (`paket()`) |
| PendSV | 14 | 16 ms | `dsp_pencere()`: 80 ms'lik pencereyi inceler |
| ana döngü | — | sürekli | tuş, ekran, ses, hareket |

`dsp_pencere()` 16 ms'den kısa sürmek zorunda. **Süresi hiç ölçülmedi**; ilk kartta ölçülecek ilk şeylerden biri ([Devreye alma](7-devreye-alma.md), adım 8). Cihaz listesi PendSV'den güncellendiği için ana döngü onu sadece `vericiler()` ile, kesmeler kapalıyken kopyalar.

| Zamanlayıcı | İş |
| --- | --- |
| TIM3 (ARR 371) | CH3 yayın (PB0), CH4 test sinyali (PB1). Yayın frekansını kaydırmak için ARR'ı DMA1 Kanal 3 yazar |
| TIM6 (ARR 464) | iki ADC'yi birlikte tetikler, 365 591 Hz |
| TIM2 | buzzer (PB10) |

ADC1 yüksek kazancı (yayındayken yayın izlemeyi), ADC2 düşük kazancı ölçer. Her biri X, Y, Z'yi sırayla okur; aradaki 588 ns'lik gecikmenin faz farkını `dsp_pencere()` geri alır.

## Güç tasarrufu

`yayin.c`, ekran kapalıyken iki darbe arasında `guc_tasarruf(true)` çağırır: TIM3 durur, ADC/DMA/I2C/TIM2 saatleri kapanır, sistem saati PLL'den 24 MHz kristale iner, gerilim aralığı 2'ye geçer. Bu sırada sadece `ms()`, `tus()` ve `sw_arama()` çalışır; yayın, ADC, ekran ve buzzer **çalışmaz**. Test bunu denetler ("yavaşken yanlış iş 0"). Geçiş milisaniye sınırında yapılır, ritim kaymaz.

## Pil uyarısı (`pil.c`)

| Seviye | 3 pil toplamı | Ses |
| --- | --- | --- |
| Azaldı | < 3,75 V | bir kez, çift bip |
| Bitiyor | < 3,45 V | üç kısa ses, 2 saatte bir |
| Son | < 3,20 V | üç kısa ses, yarım saatte bir |

Her uyarı bir saniyeden kısa sürer ve kendiliğinden susar. Seviye ancak 3 ölçüm (30 sn) üst üste kötüyse iner; aynı seviye bir açılışta bir kez duyurulur. ARA'da pil için ses çıkmaz. Açılış testinde pil zaten azsa orada da öter. Eşikler ilk kartta gerçek pille ayarlanacak: lityum pilin gerilimi sona kadar düz gider, uyarı geç gelebilir.

## Sinyal işleme (`dsp.c`)

Dosyadaki bölüm numaralarıyla:

1. `dsp_iq`: 368 örnek → eksen başına bir I/Q.
2. `spektrum`: 80 paketlik pencerede ± 112 Hz, 6,2 Hz adımla arama. `birlestir`: üç ekseni gürültülerine göre ağırlayıp tek sayıya indirir.
3. `tepeleri_bul`: en güçlü sinyali bulur, pencereden çıkarır, kalanda bir daha arar (en çok 3).
4. `darbe_bitti`: art arda pencerelerdeki aynı tepeyi tek darbe yapar; başı, sonu, uzunluğu.
5. `takip_ekle`: darbeyi frekans, ritim ve şiddetine göre bir cihaza yazar (en çok 8).

Zayıf sinyal ekrana hemen çıkmaz: güçlüyse tek darbe, zayıfsa aynı ritimde 3–4 darbe istenir.

## Bellek

| | Kullanım | Sınır |
| --- | --- | --- |
| Flash | 49,9 KB | 126 KB (son 2 KB ayarlara ayrıldı) |
| RAM | 27,4 KB, içinde 3 KB yığın ve heap payı | 32 KB |

RAM dar. En büyükler: `halka` 6 KB, `b1` + `b2` 8,6 KB. Pencereyi ya da tamponu büyütmeden önce `derle/cihaz.map` dosyasına bak.

Kalıcı ayar: 0x0801F800'deki sayfa, `kayit_t` = imza + `ayar_t` + sağlama toplamı. `ayar_t`'nin yapısını değiştirirsen `IMZA`'yı da değiştir, yoksa eski kayıt yanlış okunur.

## Derleme, yükleme, test

```sh
cd yazilim
make              # derle/cihaz.bin  (ilk seferde ST kütüphanelerini indirir)
make hazir        # hazir/ klasörüne koyar
make yukle        # USB'den yazar, kart yükleme modunda olmalı
make test-hizli   # yarım dakika
make test         # yaklaşık 5 dakika
```

ST kütüphaneleri depoda yok; `kutuphane_indir.sh` sabitlenmiş sürümleri GitHub'dan alır. PlatformIO ayarı da var ama **denenmedi**.

Yükleme modu: kart açıkken BOOT düğmesine basılı tutup USB'yi tak; ya da kapalı kutuda kolu OFF'a al, tuşa basılı tutup YAYIN'a çevir, ekranda USB YÜKLEME yazınca bırakıp tekrar bas.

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

- `guc_tasarruf()` ve bekçi zamanlayıcısı bilgisayarda sahte; gerçek halleri sadece kütüphane koduyla karşılaştırıldı, çipte hiç çalışmadı. İlk kartta akım ölçülerek doğrulanacak.
- Bekçi (IWDG) bir kere başlayınca durmaz; o yüzden DFU kontrolünden sonra başlar. Yeni bir döngü yazarsan içinde `UYU()` ya da `bekle()` olmalı, yoksa cihaz 8 saniyede bir yeniden açılır.
- Simülasyonda aramanın ilk saniyelerinde bazen fazladan bir cihaz görünüyor (3 cihazlı sahnede listede 4 satır), sonra kayboluyor.
