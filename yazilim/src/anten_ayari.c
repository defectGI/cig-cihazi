#include "anten_ayari.h"
#include "ayarlar.h"
#include "donanim.h"

int rx_x, rx_y, rx_z, tx_x;  // bulunan kondansatör kodları
float ayar_v[3];  // ayar sırasında görülen gerilimler (0'a yakınsa anten bağlı değildir)

// ---------------------------------------------------------------------------------------------
// ANTEN AYARI (ARAMA için).  Bobin + kondansatör bir salıncak gibidir: tam 457 kHz'te sallanırsa
// sinyal en büyük olur. Antenlere çok zayıf test sinyali verip bütün kondansatör
// kombinasyonlarını deneriz, en yüksek gerilimi veren kod kazanır. Elle ayar yok.
// ---------------------------------------------------------------------------------------------
void ayar_arama(void) {
    float en[3] = {0, 0, 0}, v[3];
    int kod[3] = {0, 0, 0};
    tx_guc(0);
    anten_alici(true);
    test_sinyali(true);
    adc_baslat(ADC_YAYIN);
    bekle(20);  // yükselteçlerin beslemesi yeni açıldı, otursun
    for (int k = 0; k < 32; k++) {
        kod_yaz(k, k, k & 15);
        bekle(1);
        adc_ortala(3, v, 0);
        for (int e = 0; e < 3; e++)
            if (v[e] > en[e] && (e < 2 || k < Z_KOD)) {
                en[e] = v[e];
                kod[e] = k;
            }
    }
    test_sinyali(false);
    adc_durdur();
    rx_x = kod[0];
    rx_y = kod[1];
    rx_z = kod[2];
    for (int e = 0; e < 3; e++)
        ayar_v[e] = en[e];
    kod_yaz(rx_x, rx_y, rx_z);
}

// ---------------------------------------------------------------------------------------------
// YAYIN AYARI.  Yayında X anteninin gerilimi 10-20 V'a çıkar, giriş koruması devreye girer ve
// kondansatör değeri biraz değişir. O yüzden yayın için ayrıca, gerçek akımla tarıyoruz.
// ---------------------------------------------------------------------------------------------
static float cx_pf(int k) {
    static const int b[5] = CX_BIT;
    float c = CX_TABAN;
    for (int i = 0; i < 5; i++)
        if (k >> i & 1)
            c += b[i];
    return c;
}

// İstenen moment için antende kaç volt olmalı?   I = m/(N·A·mu)   ve   V = I/(2·pi·f·C)
//   örnek: 0.009/0.0926 = 97 mA,  C = 2250 pF  ->  0.097/(2.87e6 · 2.25e-9) = 15 V
float tx_hedef(void) { return TX_MOMENT / NAMU_X / (6.2832f * TASIYICI_HZ * cx_pf(tx_x) * 1e-12f); }

int tx_n = 4;  // PWM darbe genişliği, yayın sırasında kendini düzeltir

void ayar_yayin(void) {
    float en = 0, v[3], m;
    anten_alici(false);
    test_sinyali(false);
    adc_baslat(ADC_YAYIN);
    tx_x = rx_x;
    for (int k = 0; k < X_KOD; k++) {
        kod_yaz(k, 0, 0);
        tx_guc(3);
        bekle(1);
        adc_ortala(2, v, &m);
        tx_guc(0);
        float i = m * cx_pf(k);  // akımla orantılı
        if (i > en) {
            en = i;
            tx_x = k;
        }
    }
    kod_yaz(tx_x, 0, 0);
    tx_n = 4;
}
