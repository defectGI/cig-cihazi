# 7. Devreye alma

İlk kart gelince sırayla yapılır. Bir adım tutmazsa sonrakine geçme; sonucu "Ölçülen" sütununa yaz ve [test raporuna](9-test-raporu.md) taşı.

Gerekenler: multimetre, akım sınırlı güç kaynağı, osiloskop (en az 20 MHz, 10× prob), USB-C veri kablosu. 11. adım için bir ticari çığ cihazı.

"± %" sınırları bizim koyduğumuz ilk değerler, standarttan gelmiyor; ölçtükçe düzeltin.

Ölçüm noktaları için [yerleşim çizimini](../elektronik/uretim/yerlesim-cizimi.pdf) aç. Kondansatörlerin GND olmayan ucundan ölç. GND: J2'nin 2. vidası.

| # | Yap | Beklenen | Ölçülen |
| --- | --- | --- | --- |
| 1 | Göz: U1, U5, U9 1. bacakları yerinde mi; BZ1 pedlere oturmuş mu; J1'de köprü var mı | çizimle aynı | |
| 2 | Kart boşken direnç: C2–GND (3V3), C4–GND (AVCC), C1–GND (VSYS) | kısa devre yok | |
| 3 | J2'ye 4,5 V, akım sınırı 100 mA. Mıknatıs uzakta | C1: ≈ 4,5 V, C2 ve C4: 3,3 V ± %2 | |
| 4 | Mıknatısı U10'un önüne getir | C2 ve C4 0'a iner; çekilen akım ≈ 70 µA (tahmin) | |
| 4b | Yükselteç beslemesi: U2'nin 8. bacağı | YAYIN'da < 1 V, ARA'da ≈ 3,3 V | |
| 5 | C21 (VMID) | AVCC / 2 ≈ 1,65 V | |
| 6 | Pili ayır, BOOT'a basılı tutup USB'yi tak, `make -C yazilim yukle` | bilgisayar 0483:df11 aygıtını görür, yükleme biter | |
| 7 | Ekranı tak, aç | AÇILIŞ TESTİ; SENSÖR: OK; antenler `--` (bağlı değil) | |
| 8 | `dsp_pencere()` süresi: işlevin başında ve sonunda `led(true)` / `led(false)`, PB11'den osiloskopla | < 16 ms, tercihen < 10 ms | |
| 9 | Antenleri bağla, aç | X, Y, Z: OK. Arama → menü → AYRINTI'da K kodları uçlarda (0 ya da en büyük) değil | |
| 10 | YAYIN'da MX (J3'ün 2. vidası), 10× prob | ≈ 15 V tepe, 100 ms, periyot 880 + 17·no ms; ekrandaki "ANTEN … V" ile ± %15 aynı | |
| 10b | Aynı anda kapalı bir BSS138'in savağı (AYRINTI'daki koda göre) | < 45 V | |
| 10c | 3V3 yayın sırasında | dalgalanma < 100 mV | |
| 10d | Pilin artı ucuna seri ampermetre: YAYIN'da ekran kapandıktan sonra, ARA'da, OFF'ta | ortalama ≈ 4 mA, ≈ 66 mA, ≈ 70 µA. YAYIN 35 mA'i geçmemeli | |
| 10e | Osiloskopla 20 darbe: ritim | 880 + 17·no ± 1 ms (24 ↔ 170 MHz geçişi ritmi bozmuyor) | |
| 11 | Ticari cihazı aramaya al, 10 m uzakta tut; sonra rolleri değiş | iki yönde de 10 m ± %20 | |
| 12 | İki bizim cihaz, açık alanda: kalibrasyon, sonra 5, 10, 20, 30, 40 m | 35 m'ye kadar bulur | |
| 13 | AYRINTI'daki gürültü, antenler bağlı, açık alanda | ≈ 70 nV (simülasyon) | |
| 14 | Kutu: film altından buzzer sesi, kolun kilidi, tuş | duyulur; kol yandan itilince dönmüyor, eldivenle açılıyor | |
| 15 | Pil kapağı: kalın eldivenle aç, pil değiştir, kapat. Sonra kapağı açık halde alt yüzü suya tut | aletsiz oluyor; kartın olduğu taraf kuru | |
| 16 | Kapalı cihaz, lityum pille, −20 °C derin dondurucuda 72 saat YAYIN | sonunda hâlâ yayında | |

**Bir şey tutmazsa**

| Belirti | Önce bak |
| --- | --- |
| Bilgisayar USB'yi görmüyor | Kol/mıknatıs OFF'ta mı · kablo veri taşıyor mu · BOOT basılıyken R7'nin üst ucu ≈ 3 V mu |
| "24 MHZ KRİSTAL ÇALIŞMIYOR" | Y1'in yönü, C13, C14 |
| Bir anten `--` | klemens vidası, telin ucu soyulmuş mu, bobin direnci ≈ 1 Ω'un altında mı |
| K kodu en büyükte | bobin beklenenden küçük: çubuk çatlak ya da sarım eksik |
| K kodu 0'da | bobin büyük: sarım fazla |
| "ANTENDE GERİLİM YOK" | J3, U9'un yönü, Q2 |
| Kısa menzil | AYRINTI'da GÜRÜLTÜ: 70 nV'tan çok büyükse parazit; ekranı ve USB'yi ayırıp dene |

Her kartın ölçümleri ayrı tutulur: bu dosyayı `belgeler/olcumler/kart-<numara>.md` adıyla kopyala.
