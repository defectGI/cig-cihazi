#include "kalibrasyon.h"
#include "kullanici.h"
#include "ortak.h"
#include <math.h>
#include <stdio.h>

// ------------------------------------------------------------------------------------ OK YÖNÜ TESTİ
// Y anteni ters sarılmış ya da iki teli klemense ters takılmışsa ok sağ yerine solu gösterir. Cihaz bunu aramada kendi de öğrenir
// (arama.c, yonu_ogren); bu test isteyene. Hareket sensörü bozuksa tek yol budur. Tel sökmeye gerek yok:
// yayındaki ikinci cihazı 3 metre sağ öne koy (45 derece, ucu yani kısa kenarı sana baksın). İşaret tersse cihaz bunu hafızasına yazar.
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

static bool tus_bekle(void) {  // false: bir dakika kimse basmadı ya da kol çevrildi
    uint32_t b = ms();
    while (tus() && ms() - b < 3000)
        bekle(10);
    while (!tus() && sw_arama() && ms() - b < 60000)
        bekle(10);
    bool basti = tus();
    while (tus() && ms() - b < 63000)
        bekle(10);
    return basti && sw_arama();
}

static void sonuc(const char *a, const char *b, const char *c, bool iyi) {
    mesaj(a, b, c);
    if (iyi)
        bip(3000, 120);
    else
        bip(800, 400);
    bekle(2000);
}

void ok_yonu_testi(void) {
    float v[3];
    mesaj("OK YÖNÜ", "SAĞ ÖNE KOY, 3 METRE", "UCU SANA BAKSIN - BAS");
    if (!tus_bekle())
        return;
    mesaj("OK YÖNÜ", "BEKLE...", "KIPIRDATMA");
    bekle(1200);
    if (!uc_darbe(v)) {
        sonuc("OLMADI", "SİNYAL YOK", "", false);
        return;
    }
    float x = v[EKSEN_X] / kal.ref[EKSEN_X], y = v[EKSEN_Y] / kal.ref[EKSEN_Y], o = fabsf(x) > 0 ? fabsf(y / x) : 0;
    if (o < 0.35f || o > 2.9f) {  // 20-70 derece dışında: işarete güvenilmez
        sonuc("OLMADI", "TAM SAĞ ÖNE KOY", "45 DERECE", false);
        return;
    }
    kal.y_isaret = ayar.y_isaret = x * y >= 0 ? 1 : -1;  // hedef sağdaysa X ve Y aynı işaretli olmalı
    ayar.yon_var = 1;
    bool ok = ayar_yaz(&ayar);
    sonuc(ok ? "TAMAM" : "HATA", ok ? "KAYDEDİLDİ" : "YAZILAMADI", "", ok);
}
