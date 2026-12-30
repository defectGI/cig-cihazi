#include "anten_ayari.h"
#include "ayarlar.h"
#include "donanim.h"
#include "ortak.h"
#include <math.h>

anten_t anten[3];
int tx_x, tx_n = 4;

// ---------------------------------------------------------------------------------------------
// ANTEN AYARI (ARAMA için).  Bobin + kondansatör bir salıncak gibidir: tam 457 kHz'te sallanırsa
// sinyal en büyük olur. Antenlere çok zayıf test sinyali verip bütün kondansatör
// kombinasyonlarını deneriz, en yüksek gerilimi veren kod kazanır. Elle ayar yok.
//
// Aynı ölçüm MESAFE AYARINI da veriyor. Test akımını biliyoruz (I = 2.1 µA). Rezonansta antende V gerilimi görüyorsak:
//     test sinyali   V_test = I · R                       (R: devrenin rezonanstaki direnci)
//     gerçek sinyal  V      = µ0 · H · R · (alan / endüktans)
// R'yi yok edince:   V / H  = µ0 · (alan / endüktans) · V_test / I
// Yani "5 metrede kaç volt" sorusunun cevabı, karda 5 metre ölçmeden, her açılışta kendiliğinden bulunuyor.
//     örnek X: 4e-7·pi · 1760 · 18.6 mV / 2.1 µA = 19.6 V/(A/m).  5 m'deki alan 11.5 µA/m  ->  224 µV
// ---------------------------------------------------------------------------------------------
static void degerlendir(int e) {
    static const float AL[3] = {AL_X, AL_Y, AL_Z}, C0[3] = {1120, 440, 920}, KUP[3] = {0.84f, 0.99f, 0.99f};
    static const int CB[3][5] = {{47, 100, 180, 330, 680}, {15, 33, 47, 100, 180}, {47, 100, 180, 330, 0}};
    anten_t *a = &anten[e];
    float c = C0[e];
    for (int i = 0; i < 5; i++)
        if (a->kod >> i & 1)
            c += CB[e][i];
    a->q = a->v / KUP[e] / TEST_AKIMI * 6.2831853f * TASIYICI_HZ * c * 1e-12f;  // R / (2·pi·f·L) = R · 2·pi·f·C
    int son = (e < 2 ? X_KOD : Z_KOD) - 1;
    a->hal = a->v < 3e-3f    ? ANTEN_YOK
             : a->kod == 0   ? ANTEN_SARIM_COK
             : a->kod == son ? ANTEN_SARIM_AZ
             : a->q < 20     ? ANTEN_KALITE
                             : ANTEN_IYI;
    float H5 =
        TX_MOMENT / (6.2831853f * KAL_MESAFE * KAL_MESAFE * KAL_MESAFE);  // 5 metrede karşılıklı duran cihazın alanı
    if (a->hal != ANTEN_YOK)
        kal.ref[e] = 1.2566e-6f * AL[e] * a->v / TEST_AKIMI * H5;
}

typedef struct {
    int kod;
    float v[2], g;  // I/Q ve genlik
} tur_t;

// O sırada bir metre ötedeki cihaz yayın yaparsa test sinyalimiz kadar güçlü duyulur ve ölçümü bozar. Bir darbe 100 ms sürer, iki
// darbe arası en az 700 ms. Bütün kodları 105 ms arayla üç kere deniyoruz: darbe en çok birine denk gelir, birbirini tutan ikisi
// doğrudur.
void ayar_arama(void) {
    tur_t o[3][3] = {0};  // [tur][eksen]
    float v[3][2];
    adc_durdur();  // dinlerken test sinyalini üreten zamanlayıcı duruyor, önce onu geri aç
    tx_guc(0);
    anten_alici(true);
    test_sinyali(true);
    adc_baslat(ADC_YAYIN);
    // Yayından sonra açık duran anahtarların ucunda 20-30 V'luk yük kalır; o yük boşaldıkça anahtarın sığası büyür ve ayar saniyeler
    // içinde kayardı. Bütün anahtarları kapatıp yükü hemen boşalt. Bu sırada yükselteçlerin beslemesi de oturuyor.
    for (int tur = 0; tur < 3; tur++) {
        kod_yaz(31, 31, 15);
        bekle(tur ? 8 : 20);
        for (int k = 0; k < 32; k++) {
            kod_yaz(k, k, k & 15);
            adc_ortala(2, v, 0);
            for (int e = 0; e < 3; e++) {
                float g = sqrtf(v[e][0] * v[e][0] + v[e][1] * v[e][1]);
                if (g > o[tur][e].g && (e < 2 || k < Z_KOD))
                    o[tur][e] = (tur_t){k, {v[e][0], v[e][1]}, g};
            }
        }
    }
    for (int e = 0; e < 3; e++) {
        const tur_t *en = 0;
        float fark = 1e9f;
        for (int i = 0; i < 3; i++) {  // birbirine en çok benzeyen iki tur
            const tur_t *a = &o[i][e], *b = &o[(i + 1) % 3][e];
            float d = hypotf(a->v[0] - b->v[0], a->v[1] - b->v[1]) + (a->kod != b->kod ? 1 : 0);
            if (d < fark) {
                fark = d;
                en = a;
            }
        }
        anten[e].kod = en->kod;
        anten[e].v = en->g;
        v[e][0] = en->v[0];
        v[e][1] = en->v[1];
        degerlendir(e);
    }
    kod_yaz(anten[0].kod, anten[1].kod, anten[2].kod);
    test_sinyali(false);
    adc_durdur();
    dsp_fazlar(v);
    dsp_duyarlik(kal.ref);
}

// ---------------------------------------------------------------------------------------------
// YAYIN AYARI.  Manyetik moment, bobindeki gerilimle doğru orantılı:  m = V · (alan / endüktans) / (2·pi·f)
// Yani hedef hep aynı gerilim (14.7 V); kondansatörün ya da ferritin kaç olduğunu bilmek gerekmiyor.
// Bu gerilimde giriş koruması devreye girip ayarı biraz kaydırıyor, o yüzden kodu bir de güçlü yayında deniyoruz. Tam güçte değil,
// onda altısında: daha iyi bir kod bulunca gerilim yarı yarıya artabiliyor, kapalı anahtarlar da bunun iki katını görüyor (sınırları 50 V).
// ---------------------------------------------------------------------------------------------
bool guc_ayarla(float volt) {
    float o = volt > 0.3f ? TX_GERILIM / volt : 2.0f;
    if (o > 0.94f && o < 1.06f)
        return true;
    o = o > 2.0f ? 2.0f : o < 0.5f ? 0.5f : o;
    int y = (int)(tx_n * o + 0.5f), ust = volt > 2.0f ? 80 : 40;  // ölçüm çalışmıyorsa körlemesine güç verme
    if (y == tx_n)
        y += o > 1 ? 1 : -1;
    tx_n = y < 1 ? 1 : y > ust ? ust : y;
    return false;
}

static float anten_volt(int kod, int n) {  // kısa bir darbe ver, antendeki gerilimi ölç
    float m;
    kod_yaz(kod, 0, 0);
    tx_guc(n);
    adc_ortala(2, 0, &m);
    tx_guc(0);
    return m / MON_ORAN;
}

void ayar_yayin(void) {
    float en = 0;
    adc_durdur();
    anten_alici(false);
    test_sinyali(false);
    adc_baslat(ADC_YAYIN);
    tx_x = anten[0].kod;
    for (int k = 0; k < X_KOD; k++) {
        float v = anten_volt(k, 3);
        if (v > en) {
            en = v;
            tx_x = k;
        }
    }
    tx_n = 4;
    for (int i = 0; i < 8 && !guc_ayarla(anten_volt(tx_x, tx_n)); i++)
        ;
    int orta = tx_x;
    tx_n = tx_n * 6 / 10 + 1;
    en = 0;
    for (int k = orta - 3; k <= orta + 3; k++)
        if (k >= 0 && k < X_KOD) {
            float v = anten_volt(k, tx_n);
            if (v > en) {
                en = v;
                tx_x = k;
            }
        }
    for (int i = 0; i < 6 && !guc_ayarla(anten_volt(tx_x, tx_n)); i++)
        ;
    adc_durdur();
}
