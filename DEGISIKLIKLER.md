# Değişiklikler

Üç parça ayrı ayrı numaralanır. Kart ve kutu: tam sayı (üretime giden her yeni çizim bir artar). Yazılım: `büyük.küçük.düzeltme`; ilk gerçek kartta çalışana kadar 0.x kalır, numara `yazilim/include/ayarlar.h` içindeki `SURUM`.

## 2026-12-27

**Kart 2** (sipariş verilmedi)
- Yükselteçlerin beslemesine anahtar geldi (Q24, Q25, R42): yayında kapalılar. Yayın akımı hesapta 45,8 mA'den 4,0 mA'e indi.
- VMID bölücüsü 10k'dan 100k'ya, C21 10 µF'tan 1 µF'a.
- Stokta olmayan üç kondansatörün yerine aynı değerde, ±%5 C0G olanlar kondu (180, 330, 680 pF).
- 147 parça yeri, 146'sı dizilir, 43 çeşit.

**Yazılım 0.2.0** (çipte denenmedi)
- Darbeler arasında işlemci 24 MHz'e iner, ADC durur (`guc_tasarruf`).
- Pil uyarısı yeniden yazıldı (`pil.c`): kısa, seyrek, tuş istemez. Eskisi 30 saniyede bir ötüyordu.
- ARA'da 5 dakika hiç cihaz duyulmazsa "yayın yapmıyorsun" hatırlatması.
- Bekçi zamanlayıcısı: program 8 saniye takılırsa cihaz kendini yeniden başlatır.
- Yayın anteni yarım saatte bir yeniden ayarlanır (odada açılıp soğuğa çıkınca kayma için).
- BEKLEME'de yükselteçler kapanır.

**Kutu 2** (basılmadı)
- Pil kendi odasında: duvarları ve tavanı var, kapağı açıkken bile karta su geçmiyor.
- Pil kapağı aletsiz: arkada kanca, önde eldivenle çevrilen iki mandal, yumuşak sünger fitil, ip kulağı.
- Yan kola kilit: ucundan dışarı çekilmeden YAYIN'dan çıkmıyor. YAYIN'a dönerken çekmek gerekmez.

**Kart 1** (yerini kart 2 aldı, üretilmedi)
- İlk sürüm. 63 × 66 mm, 4 katman, 144 parça yeri (143'ü dizilir, SWD konnektörü boş).
- Sürgülü anahtarlar çıkarıldı; yerlerine kutunun dışındaki mıknatısı okuyan U10 ve U11 geldi. Regülatörlerin EN bacağı U10'a bağlandı.
- Netlist'ten yerel KiCad şeması çıkarıldı, kartla bacak bacak karşılaştırıldı.

**Yazılım 0.1.0** (çipte denenmedi)
- Yayın, arama, çoklu cihaz ayırma ve işaretleme, tarama, grup testi, bekleme, kalibrasyon, analog ses, hareketsizlikten yayına dönüş.
- Tuş takılı kalınca yayının durması ve yayına dönüşün iptal olması düzeltildi.
- USB yükleme moduna geçiş iki adımlı oldu: basılı aç, bırak, tekrar bas.
- `main.c` modüllere bölündü. Bölmeden önceki ve sonraki test çıktısı aynı.
- Sürüm numarası açılış ekranında.

**Kutu 1** (basılmadı)
- Üç kapak silikon fitilli, vida delikleri fitilin dışında. Ekran, tuş, LED ve buzzer tek parça filmin altında.
- Dışarıdan mıknatıslı yan kol; duvarda delik yok.
- Basınç dengeleyen membran yeri eklendi.
