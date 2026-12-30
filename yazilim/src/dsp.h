// dsp.h — sinyal işleme. Donanıma hiç dokunmaz, o yüzden bilgisayarda da test edilebilir (test/sim.c).
#pragma once
#include <stdint.h>
#include <stdbool.h>

enum { EKSEN_X, EKSEN_Y, EKSEN_Z };

#define EN_COK_VERICI 8

// Duyduğumuz her cihaz için bir satır. dsp.c bunları kendisi doldurur ve günceller.
typedef struct {
    uint8_t no;  // sıra numarası (0 = satır boş)
    bool dogru;  // true: gerçek bir cihaz olduğundan eminiz (yeterince güçlü ya da 3 düzenli darbe geldi)
    bool isaret;  // kullanıcı "bunu buldum" dedi
    bool cakisma;  // son darbesi başka bir cihazınkiyle üst üste geldi
    float v[3];  // X, Y, Z eksenlerindeki işaretli gerilim (volt, yükselteç girişinde)
    float snr;  // sinyal gücü / gürültü gücü
    float f_hz;  // frekansının bizimkinden farkı
    float periyot_ms;  // iki darbe arası (0 = henüz bilinmiyor)
    float sure_ms;  // darbe uzunluğu
    int darbe;  // kaç darbesini duyduk
    int32_t t;  // son darbesinin ortası (paket/16)
    int32_t ilk_t;  // ritmin ölçüldüğü ilk darbe
    bool ilk_kesin;  // onun zamanı ±2 ms biliniyor muydu
    uint8_t uymaz;  // arka arkaya kaç darbe bu ritme uymadı
    int32_t saat_t;  // hassas saat (dsp.c, saat_kur): son darbenin süzülmüş anı, periyot (ms), kaç darbeden ölçüldü
    float saat_T;
    uint8_t saat_n, saat_uymaz;
    float yas_ms;  // o andan bu yana geçen süre (dsp_vericiler doldurur)
    float
        ara;  // darbeleri arasında kendi frekansında duyulan güç / darbesinin gücü. Gerçek bir cihazda 0'a, sürekli bir parazitte 1'e yakın
    int ara_say;
} verici_t;

// 5 m'deki gerilimler ve Y ekseninin işareti (bobin sarım yönüne göre +1 / -1)
typedef struct {
    float ref[3];
    float y_isaret;
} kalib_t;

void dsp_hazirla(void);
void dsp_sifirla(void);  // her şeyi unut (işaretler dahil)
void dsp_gurultu_yenile(void);  // gürültüyü baştan ölç, listeye dokunma
// Örnekleme durup yeniden başladı: tamponu boşalt, cihaz listesini koru.  ara: arada kaç paketlik süre geçti. Cihazları ritimlerinden
// tanıdığımız için saatimiz durmuş gibi davranamayız.
void dsp_devam(float ara);

// 1 ms'lik paketin özeti, her eksen için I ve Q
typedef struct {
    int32_t t[3][2];  // düz toplam
    int32_t r[3][2];  // rampalı toplam: örneklerin ağırlığı paketin başında 0, sonunda 1 (neden: dsp_ekle)
} paket_t;

// Ham ADC paketini I/Q'ya çevirir. ham: x,y,z,x,y,z,... (3·BLOK_ORNEK sayı).  Dönüş: tepe sapma (doyma kontrolü)
int dsp_iq(const uint16_t *ham, paket_t *p);
// Bir paketin (hi: yüksek kazanç, lo: düşük kazanç) sonucunu ekler. 16 pakette bir true döner -> dsp_pencere çağır.
// kirli: bu sırada cihazın kendi ekranı ya da buzzer'ı çalışıyordu, zayıf sinyal ararken sayma
bool dsp_ekle(const paket_t *hi, const paket_t *lo, bool doydu, bool kirli);
void dsp_pencere(void);  // son 80 ms'yi inceler, cihaz listesini günceller

int dsp_vericiler(verici_t l[EN_COK_VERICI]);  // listeyi kopyalar, dönüş: dolu satır sayısı (en yakın en başta)
void dsp_isaretle(int no, bool isaret);
float dsp_gurultu(
    const kalib_t *k);  // duyulan gürültü, alan olarak (nA/m) — ayrıntı sayfası ve ekran paraziti denetimi için
float dsp_anlik(void);  // şu anki sinyal / gürültü — analog ses için

// 1 paketin toplamı -> volt (ADC bacağında).  I ve Q 92 dörtlüden geliyor, her biri 2A veriyor: toplam = 184·A
#define IQ_VOLT (ADC_VOLT / (2.0f * (BLOK_ORNEK / 4)))
float dsp_genlik(const int32_t iq[2]);  // I/Q -> volt (ADC bacağında)
void dsp_fazlar(const float v[3][2]);  // üç antenin faz farkı (anten_ayari.c ölçer): bundan sonra bu fark geri alınır
void dsp_duyarlik(
    const float ref[3]);  // antenlerin 5 metredeki gerilimi: listeyi en yakından uzağa dizerken kullanılır
float dsp_mesafe(const float v[3], const kalib_t *k);  // metre
float dsp_aci(const float v[3], const kalib_t *k);  // derece: 0 = tam karşı, + = sağ, - = sol
float dsp_menzil(const kalib_t *k);  // şu anki gürültüde bir cihaz en fazla kaç metreden duyulur
