# Kararlar

Bir şeyi neden böyle yaptığımız. Yeni karar en alta, sıradaki numarayla eklenir. Vazgeçilen karar silinmez, "yerini K… aldı" diye işaretlenir.

| No | Karar | Neden | Diğer yol |
| --- | --- | --- | --- |
| K1 | STM32G431, Arduino değil | 457 kHz'i üretmek ve aynı anda 6 kanalı saniyede 365 bin kez ölçmek için hızlı zamanlayıcı ve iki eşzamanlı ADC lazım | Arduino (ATmega) |
| K2 | Taşıyıcı 170 MHz / 372, ince ayar DMA ile | Ek osilatör ya da PLL çipi gerekmiyor. Bölücüyü 1 değiştirmek 1228 Hz zıplatır; her M turdan birini değiştirmek ortalamayı istenen yere getirir | 371 ya da 373'e bölmek |
| K3 | 1,25 turda bir örnek | I/Q için karıştırıcı devre gerekmiyor, iki çıkarma yetiyor | Analog karıştırıcı |
| K4 | Yüksek ve düşük kazanç hep birlikte ölçülür | 100 ms'lik darbenin ortasında kazanç değiştirmek ölçümü bozar | Anahtarlı kazanç |
| K5 | Üç alıcı anten, sadece X yayar | Üç eksen, karşı cihazın duruşundan bağımsız mesafe ve yön verir. İkinci yayın anteni ikinci sürücü demek | Gömülünce en iyi anteni seçme |
| K6 | Anten ayarı yazılımla, anahtarlı kondansatörlerle | Ferritler %20 değişiyor; elle ayar her cihaz için el işi ve ölçü aleti ister | Trimer kondansatör |
| K7 | Sürücü olarak 74AC04, güç darbe genişliğiyle | Tek ucuz parça, ayrı besleme gerekmiyor, güç yazılımdan ayarlanıyor | — |
| K8 | Özel kart, fabrikada dizilmiş; antenler ve pil vidalı klemenste | Ekip lehim yapmak ve el işi istemiyor (U1) | Hazır modüller ve delikli plaket |
| K9 | 3 × AA, şarj devresi yok | Sahada bulunur, soğukta lityum AA çalışır (U4). Kullanıcı kararı: tek gömülü batarya olmayacak | Li-ion |
| K10 | Cihaz numarası ritim ve frekans kaymasıyla | Standart darbeyi bozmadan kimlik verir, ticari cihazlar normal duyar | Darbeye veri kodlamak |
| K11 | Güçlü sinyal pencereden çıkarılıp kalanda yeniden aranır | Aynı anda yayın yapan cihazları ayırmanın yolu. Darbenin başı ve sonu bulunmadan çıkarınca hayalet cihaz doğuyordu; önce o iki uç bulunuyor | Sadece en güçlüyü izlemek |
| K12 | Dışarıda mıknatıslı kol, içeride iki Hall sensörü | Su geçirmez kutuda anahtar deliği kalmıyor | Sürgülü anahtar (kartın ilk çiziminde vardı) |
| K13 | Kapakta ePTFE membran | Hava geçirmez kutu 3000 m'de kapatılıp 900 m'ye inerse film tuşa 2,5 N ile basıyor, tuşun kendi kuvveti kadar (`mekanik/basinc.py`) | Tamamen kapalı kutu |
| K14 | Film kapağın düz yüzeyine yapışır | Çukur, ters baskıda köprü olarak basılır ve pürüzlü çıkar; bant sızdırır | Film için 0,5 mm yuva |
| K15 | OFF donanımda (regülatör EN), YAYIN mıknatıssız hal | Kapatma yazılıma bağlı değil. Mıknatıs düşerse ya da sensör bozulursa cihaz yayında kalır | Yazılımla kapatma |
| K16 | Takılı tuş 2,5 saniye sonra yok sayılır, USB yükleme iki adımlı | Kar ya da çanta tuşu basılı tutarsa yayın durmasın, cihaz yükleme modunda açılmasın | — |
| K17 | Kutu kodla çizildi (CadQuery), kart konumlarını KiCad'den okur | Çakışma ve su testi her değişiklikte kendiliğinden çalışır; kart değişince kutu da değişir | — |
| K18 | Elektroniğin asıl kaynağı KiCad dosyaları | İlk kart betiklerle çizildi. Bir elektronikçi KiCad'le devam eder; iki kaynak ayrı düşer, o yüzden betikler arşiv | Betikleri asıl kaynak tutmak |
| K19 | Donanıma dokunan kod sadece `donanim.c` ve `ekran.c` içinde | Geri kalan kod kart olmadan, gerçek haliyle test edilebiliyor | — |
| K20 | Yükselteçler yayında beslemesiz, HOLD ile birlikte açılır | Akımın %60'ı oradaydı. HOLD zaten sadece aramada 1; işlemcide yeni bacak ve yeni parça çeşidi gerekmedi | Daha az akım çeken yükselteç (gürültüsü yüksek) |
| K21 | Darbeler arasında 24 MHz'te uyku, STOP modu değil | Ritmi kristal tutuyor; cihaz numarası ritimden okunduğu için STOP'un kaba saati işe yaramaz. Kalan 1,4 mA hedef için yeterince az | STOP + LSI |
| K22 | Pil kendi odasında, elektronikten duvarla ayrı | Kapağın dağda açılması isteniyor (U6). Tek contaya güvenmek yerine iki engel | Pili evde takıp hiç açmamak |
| K23 | Pil kapağında iki döner mandal ve sünger fitil | Eldivenle açılıyor, kaybolacak vida yok. Sert fitil bu uzunlukta elle ezilemez | Dört vida (kutu 1), dişli yuvarlak kapak (kutuyu 1 cm kalınlaştırıyordu) |
| K24 | Yan kolda "dışarı çek ve çevir" kilidi, çelik yayla | Çanta ve beden kolu içeri bastırır, bu kilidi daha çok oturtur. YAYIN'a dönüş kilitsiz, çünkü aceleyle yapılan hareket o | "Bastır ve çevir", ayrı kilit düğmesi, plastik yay (soğukta kırılgan) |
| K25 | Pil uyarısı kısa, seyrek, tuş istemez | Kullanıcı isteği: yedek pil yanında olmayabilir, sürekli öten cihaz kapatılır | Tuşla susturma |
| K26 | Y anteni X'in tam ortasında, Z Y'nin tam ortasında | Üçü de aynı frekansa ayarlı; simetrik durmazlarsa birbirlerini bozarlar. Kutu 2'de X–Y bağı 0,10'du, yön bilgisi karışıyordu (`yakinlik.py`) | Y'yi eğik koymak (60°'ye yakın eğim gerekiyor), yazılımla ayıklamak |
| K27 | Hafifletme duvardan ve şekilden, ferritten değil | Ferrit 68 g ile en ağır parça ama menzili o veriyor. Duvar 2,0 mm + kaburga, boş kalan alt kenarlar kesik, kapaklar ince yüz + derin kiriş | 8 mm çubuk (−25 g, sinyal %3–8 az), 1,8 mm duvar (aynı yükte gerilme eskisinden %35 fazla) |
| K28 | Önerilen malzeme ASA | PETG'den %16 hafif, güneşe ve soğuğa dayanıklı. Kapalı kasalı yazıcı ister; yoksa PETG ile cihaz 26 g ağır | PETG, naylon (PA12) |
| K29 | Üç kapakta da aynı Ø 3 mm sünger fitil, bütün M3 vidalar 12 mm | Karıştırılacak şey kalmıyor. Yumuşak fitil kapağın kenarını vidalar arasında daha az kaldırıyor: 0,9 mm ezilmenin en çok 0,2 mm'si gidiyor, eskiden 0,4'ün 0,28'i | İçi dolu Ø 2 mm fitil (kutu 1–2), kısa vidayla 3 g kazanmak |
| K30 | Yanlış montaj denetimle engellenir | "Dikkat et" yazmak yerine parça yanlış yere girmesin; `denetle.py` bölüm 7 yanlış takmayı deneyip girmediğine bakar | Sadece belgede uyarmak |
| K31 | Yazılım GPL-3.0 ya da sonrası, kart, kutu ve belgeler CERN-OHL-S-2.0 | Ekip değiştirenin de paylaşmasını istedi. GPL 3, ST ve Arm'ın Apache-2.0 dosyalarıyla uyumlu; GPL 2 değil | MIT + CERN-OHL-P (değiştiren paylaşmak zorunda kalmaz) |
