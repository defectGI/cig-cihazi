#include "hareket.h"
#include "ayarlar.h"
#include "kullanici.h"
#include "ortak.h"
#include <math.h>
#include <stdio.h>

// ---------------------------------------------------------------------------------------------
// HAREKET SENSÖRÜ.  İki işe yarıyor:
//   1) "Kıpırdıyor muyum?"  -> 2 dakika hareketsizlik = sen de gömüldün say, yayına dön
//   2) "Ne kadar döndüm?"   -> darbeler saniyede bir geliyor. Arada sen dönersen ok eski yönde kalır.
//      Gyro dönüşünü ölçüp oku her an düzeltiyoruz.
// Dönüş açısı: gyro'nun yer çekimi doğrultusundaki bileşeni  (w · a)/|a|.  Sensörün karta hangi yönde dizildiği böylece fark etmiyor.
// ---------------------------------------------------------------------------------------------
float donus;  // toplam dönüş, derece (+ = sola)
static float donus_gecmis[64];
static int dg_i;  // son 64 x 20 ms: "darbe geldiği anda neredeydim?"
float yatik;  // cihaz yataydan kaç derece eğik
uint32_t hareket;  // en son ne zaman kıpırdadık

void hareket_oku(void) {
    static uint32_t t;
    static float e[3], sapma, sakin;
    uint32_t s = ms();
    if (!imu_var || s - t < 20)
        return;
    float dt = (s - t) * 0.001f;
    t = s;
    if (dt > 0.2f)
        dt = 0.02f;
    imu_t o;
    if (!imu_oku(&o))
        return;
    float g = sqrtf(o.a[0] * o.a[0] + o.a[1] * o.a[1] + o.a[2] * o.a[2]);
    if (g < 0.3f)
        g = 0.3f;
    float w = (o.w[0] * o.a[0] + o.w[1] * o.a[1] + o.w[2] * o.a[2]) / g, fark = 0;
    for (int i = 0; i < 3; i++) {
        fark += fabsf(o.a[i] - e[i]);
        e[i] += 0.2f * (o.a[i] - e[i]);
    }
    if (fark > 0.06f) {
        hareket = s;
        sakin = 0;
    } else
        sakin += dt;
    if (sakin > 1 && fabsf(w) < 5)
        sapma += 0.02f * (w - sapma);  // duruyorken gyro'nun gösterdiği şey hatasıdır: öğren ve çıkar
    donus += (w - sapma) * dt;
    donus_gecmis[dg_i = (dg_i + 1) & 63] = donus;
    float c = fabsf(o.a[2]) / g;
    yatik = acosf(c > 1 ? 1 : c) * 57.3f;
}

float donus_o_an(float once_ms) {
    int k = (int)(once_ms / 20);
    return donus_gecmis[(dg_i - (k > 63 ? 63 : k)) & 63];
}

// Hareketsizlik nöbetçisi. true: süre doldu, YAYIN'a dön.
bool hareketsiz_mi(void) {
    if (!imu_var || ms() - hareket < HAREKETSIZ_SN * 1000u)
        return false;
    uint32_t b = ms(), son = 0;
    while (ms() - b < GERI_SAYIM_SN * 1000u) {
        hareket_oku();
        if (hareket >= b || tus_olay()) {
            hareket = ms();
            tus_birak();
            buzzer(0);
            return false;
        }
        if (ms() - son > 500) {
            son = ms();
            char s[24];
            snprintf(s, sizeof s, "%d SN SONRA", GERI_SAYIM_SN - (int)((ms() - b) / 1000));
            mesaj("HAREKET?", s, "YAYINA DÖNÜYOR");
            bip(3200, 120);
        }
        UYU();
    }
    return true;
}
