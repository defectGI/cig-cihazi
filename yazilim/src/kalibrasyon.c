#include "kalibrasyon.h"
#include "kullanici.h"
#include "ortak.h"
#include <math.h>
#include <stdio.h>

// ------------------------------------------------------------------------------------ KALİBRASYON
// Yayındaki ikinci cihazı 5 m uzağa, X anteni (uzun kenarı) sana bakacak şekilde koy.
static bool uc_darbe(float ort[3]) {  // en güçlü cihazın 3 darbesinin ortalaması
    float s[3] = {0, 0, 0};
    int n = 0;
    int32_t son = 0;
    uint32_t t = ms();
    listeyi_unut();
    while (n < 3) {
        verici_t l[EN_COK_VERICI];
        if (vericiler(l) && l[0].t != son && !l[0].cakisma) {
            son = l[0].t;
            bip(2200, 30);
            int en = 0;
            for (int e = 1; e < 3; e++)
                if (fabsf(l[0].v[e]) > fabsf(l[0].v[en]))
                    en = e;
            float y = l[0].v[en] < 0 ? -1 : 1;
            for (int e = 0; e < 3; e++)
                s[e] += y * l[0].v[e];
            n++;
        }
        if (ms() - t > 12000 || !sw_arama())
            return false;
        bekle(5);
    }
    for (int e = 0; e < 3; e++)
        ort[e] = s[e] / 3;
    return true;
}

static void tus_bekle(void) {
    while (tus())
        bekle(10);
    while (!tus() && sw_arama())
        bekle(10);
    while (tus())
        bekle(10);
}

void kalibrasyon(void) {
    static const char *ad[4] = {"ÖN YÜZÜ HEDEFE", "SAĞ YANI HEDEFE", "KAPAĞI HEDEFE", "HEDEF SAĞ ÖNDE 45"};
    kalib_t y = {{0, 0, 0}, 1};
    float v[3];
    char s[24];
    for (int a = 0; a < 4; a++) {
        snprintf(s, sizeof s, "ADIM %d/4", a + 1);
        mesaj(s, ad[a], "5 METRE - TUŞA BAS");
        tus_bekle();
        if (!sw_arama())
            return;
        mesaj(s, "BEKLE...", "KIPIRDATMA");
        bekle(1200);
        if (!uc_darbe(v)) {
            mesaj("OLMADI", "SİNYAL YOK", "");
            bip(800, 400);
            bekle(1500);
            return;
        }
        if (a < 3)
            y.ref[a] = fabsf(v[a]);
        else
            y.y_isaret = v[0] * v[1] >= 0 ? 1 : -1;  // hedef sağdaysa X ve Y aynı işaretli olmalı
        bip(3000, 120);
    }
    for (int e = 0; e < 3; e++)
        if (y.ref[e] < 2e-6f) {
            mesaj("OLMADI", "EKSEN ÇOK ZAYIF", "");
            bip(800, 400);
            bekle(1500);
            return;
        }
    kal = y;
    ayar.kal_var = 1;
    bool ok = ayar_yaz(&ayar);
    mesaj(ok ? "TAMAM" : "HATA", ok ? "KAYDEDİLDİ" : "YAZILAMADI", "");
    bekle(1500);
}
