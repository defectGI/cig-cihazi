# 7. Devreye alma

İki yol var. Ölçü aleti yoksa birinci tablo yeter: cihaz antenlerini, yayınını, gürültüsünü ve sensörünü kendisi ölçer. Elinde osiloskop ve multimetre olan biri varsa ikinci tablo simülasyonun ne kadar tuttuğunu gösterir.

## Ölçü aleti olmadan

Kapağı kapatmadan önce yap. Masada bilgisayar, telefon şarjı ve metal olmasın; en iyisi balkon ya da bahçe.

| # | Yap | Olması gereken |
| --- | --- | --- |
| 1 | Kart, ekran ve üç anten takılı. Kol YAYIN'da, pilleri tak | Ekranda AÇILIŞ TESTİ: ANTEN X, Y, Z ve SENSÖR'ün hepsi OK. Sonra YAYIN, "YAYIN TAMAM" ve üç bip |
| 2 | Tuşa uzun bas → KENDİNİ TEST. Cihazı masaya bırak, 10 saniye dokunma | İki sayfa (tuşla geçilir). Sonunda HER ŞEY TAMAM. Tutmayan satır ters renkte yazılır. OK YÖNÜ: ÖĞRENECEK satırı 3. adıma kadar ters durur, sorun değil |
| 3 | İkinci cihazı YAYIN'da 8–10 metre öteye koy. Kendi cihazını ARA'ya al, elinde düz tutup olduğun yerde sağa sola dön | SAĞA SOLA DÖN yazısı birkaç saniyede kalkar, ok karşı cihaza bakar. Cihaz anten tellerinin yönünü böyle öğrenir; kolu YAYIN'a alınca hafızaya yazar, bir daha gerekmez. **Bunu atlama:** uzaktaki zayıf sinyalle öğrenemeyebilir, o zaman ok ilk gerçek aramada yanlış yönü gösterebilir ([test raporu](9-test-raporu.md)) |
| 4 | Açık alanda iki cihaz arası 10 adım. Biri YAYIN'da, öbürü ARA'da, sonra değiş | Mesafe gerçeğin ± %20'si, ok karşı cihaza bakıyor. İki yönde de aynı |
| 5 | Tanıdığın bir ticari çığ cihazı varsa 4'ü onunla tekrarla | İkisi de birbirini buluyor |

KENDİNİ TEST'te ya da açılışta bir satır tutmuyorsa:

| Ekranda | Ne yap |
| --- | --- |
| `TEL KOPUK / KISA`, açılışta `--` | O harfin klemens vidasını sık, telin ucunda vernik/plastik kalmış mı bak |
| `1 SARIM SÖK` / `1 SARIM EKLE` | Yazanı yap, testi tekrarla. Bobin ayar aralığının ucunda demektir |
| `KALİTE DÜŞÜK` | Antenin yanında metal var mı; ferrit çatlak mı. Çubuk Mn-Zn değilse böyle çıkar |
| `YAYIN` satırı ters, `YAYIN ZAYIF` | X anteninin klemensi (J3) |
| `ANTENDE GERİLİM YOK` | X anteni bağlı değil |
| `MENZİL` 25 metrenin altında | Yakında bilgisayar, şarj aleti, telefon var. Başka yerde dene |
| `EKRAN PARAZİTİ` ters | Cihaz en sessiz ekran saatini seçti ama yine gürültülü. Başka bir ekran modülü dene |
| `SENSÖR YOK` | Ok dönerken kendiliğinden düzelmez ve sağını solunu öğrenemez: menüden OK YÖNÜ TESTİ'ni yap. ARA'da iki dakikada bir tuşa basman gerekir, yoksa cihaz yayına döner. Gerisi çalışır |
| `24 MHZ KRİSTAL ÇALIŞMIYOR` | Cihaz 10 saniyede bir yeniden dener. Hep böyle açılıyorsa kart değişmeli; frekans standardın dışına çıkar |

## Ölçü aletiyle

Gerekenler: multimetre, akım sınırlı güç kaynağı, osiloskop (en az 20 MHz, 10× prob), USB-C veri kablosu.

"± %" sınırları bizim koyduğumuz ilk değerler, standarttan gelmiyor; ölçtükçe düzeltin. Ölçüm noktaları için [yerleşim çizimini](../elektronik/uretim/yerlesim-cizimi.pdf) aç. Kondansatörlerin GND olmayan ucundan ölç. GND: J2'nin 2. vidası. Sonuçları [test raporuna](9-test-raporu.md) taşı.

| # | Yap | Beklenen | Ölçülen |
| --- | --- | --- | --- |
| 1 | Göz: U1, U5, U9 1. bacakları yerinde mi; BZ1 pedlere oturmuş mu; J1'de köprü var mı | çizimle aynı | |
| 2 | Kart boşken direnç: C2–GND (3V3), C4–GND (AVCC), C1–GND (VSYS) | kısa devre yok | |
| 3 | J2'ye 4,5 V, akım sınırı 100 mA. Mıknatıs uzakta | C1: ≈ 4,5 V, C2 ve C4: 3,3 V ± %2 | |
| 4 | Mıknatısı U10'un önüne getir | C2 ve C4 0'a iner; çekilen akım ≈ 70 µA (tahmin) | |
| 5 | Yükselteç beslemesi: U2'nin 8. bacağı | YAYIN'da < 1 V, ARA'da ≈ 3,3 V | |
| 6 | C21 (VMID) | AVCC / 2 ≈ 1,65 V | |
| 7 | Pili ayır, BOOT'a basılı tutup USB'yi tak, `make -C yazilim yukle` | bilgisayar 0483:df11 aygıtını görür, yükleme biter | |
| 8 | YAYIN'da MX (J3'ün 2. vidası), 10× prob | 14,7 V tepe ± %10, 100 ms, periyot 880 + 17·no ms; ekrandaki "ANTEN … V" aynı | |
| 9 | Aynı anda kapalı bir BSS138'in savağı (AYRINTI'daki koda göre) | ≈ 29 V, hiçbir zaman 50 V değil | |
| 10 | 3V3 yayın sırasında | dalgalanma < 100 mV | |
| 11 | Pilin artı ucuna seri ampermetre: YAYIN'da ekran kapandıktan sonra, ARA'da, OFF'ta | ortalama ≈ 4 mA, ≈ 71 mA, ≈ 70 µA. YAYIN 35 mA'i geçmemeli | |
| 12 | Osiloskopla 20 darbe: ritim | 880 + 17·no ± 1 ms (24 ↔ 170 MHz geçişi ritmi bozmuyor) | |
| 13 | Açık alanda iki cihaz: 5, 10, 20, 30 m | mesafe ± %20; 30 m'de 10 saniye içinde bulur | |
| 14 | KENDİNİ TEST'teki menzil ve gürültü, açık alanda | sanal kartta 33–46 m, 8–17 nA/m | |
| 15 | Kutu: film altından buzzer sesi, kolun kilidi, tuş | duyulur; kol yandan itilince dönmüyor, eldivenle açılıyor | |
| 16 | Pil kapağı: kalın eldivenle aç, pil değiştir, kapat. Sonra kapağı açık halde alt yüzü suya tut | aletsiz oluyor; kartın olduğu taraf kuru | |
| 17 | Kapalı cihaz, lityum pille, −20 °C derin dondurucuda 72 saat YAYIN | sonunda hâlâ yayında | |

**Bilgisayar USB'yi görmüyorsa:** kol/mıknatıs OFF'ta mı · kablo veri taşıyor mu · BOOT basılıyken R7'nin üst ucu ≈ 3 V mu.

Her kartın ölçümleri ayrı tutulur: bu dosyayı `belgeler/olcumler/kart-<numara>.md` adıyla kopyala.
