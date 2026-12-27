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
    float yas_ms;  // o andan bu yana geçen süre (dsp_vericiler doldurur)
} verici_t;

// Kalibrasyon: 5 m'deki gerilimler ve Y ekseninin işareti (bobin sarım yönüne göre +1 / -1)
typedef struct {
    float ref[3];
    float y_isaret;
} kalib_t;

void dsp_hazirla(void);
void dsp_sifirla(void);  // her şeyi unut (işaretler dahil)
void dsp_devam(void);  // örnekleme durup yeniden başladı: tamponu boşalt, cihaz listesini koru
// Ham ADC paketini I/Q'ya çevirir. ham: x,y,z,x,y,z,... (3·BLOK_ORNEK sayı).  Dönüş: tepe sapma (doyma kontrolü)
int dsp_iq(const uint16_t *ham, int32_t iq[3][2]);
// Bir paketin (hi: yüksek kazanç, lo: düşük kazanç) sonucunu ekler. 16 pakette bir true döner -> dsp_pencere çağır.
bool dsp_ekle(int32_t hi[3][2], int32_t lo[3][2], bool doydu);
void dsp_pencere(void);  // son 80 ms'yi inceler, cihaz listesini günceller

int dsp_vericiler(verici_t l[EN_COK_VERICI]);  // listeyi kopyalar, dönüş: dolu satır sayısı (en yakın en başta)
void dsp_isaretle(int no, bool isaret);
float dsp_gurultu(void);  // X ekseninin gürültüsü (V) — ayrıntı sayfası ve şerit genişliği için
float dsp_anlik(void);  // şu anki sinyal / gürültü — analog ses için

float dsp_genlik(const int32_t iq[2]);  // I/Q -> volt (ADC bacağında)
float dsp_mesafe(const float v[3], const kalib_t *k);  // metre
float dsp_aci(const float v[3], const kalib_t *k);  // derece: 0 = tam karşı, + = sağ, - = sol
float dsp_menzil(const kalib_t *k);  // şu anki gürültüde bir cihaz en fazla kaç metreden duyulur
