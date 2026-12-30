#include "ortak.h"
#include "kullanici.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

ayar_t ayar = {1.0f, 0, 1, 8};
kalib_t kal = {{KAL_X, KAL_Y, KAL_Z}, 1.0f};
bool imu_var, kristal;
float pil;

// Bu darbe bizim cihazlardan birinin mi?  Ritmi ve frekansı numara tablosuna uyuyorsa numarasını söyle, yoksa 0.
static int numara(const verici_t *v) {
    if (v->darbe < 4 || v->periyot_ms <= 0)
        return 0;
    for (int n = 1; n <= CIHAZ_SAY; n++)
        if (fabsf(v->periyot_ms - cihaz_periyot(n)) < 4 && fabsf(v->f_hz - cihaz_frekans(n) - TASIYICI_FARK) < 13)
            return n;
    return 0;
}

int kim(const verici_t *v) {
    if (v->sure_ms > 0 && fabsf(v->sure_ms * 1.0066f - TX_ACIK_MS) > 13)
        return 0;  // bizimkiler tam 100 ms basar
    return numara(v);
}

// Aynı numarada bırakılmış iki cihazın ritmi de aynıdır. Darbeleri değiyorsa hep değer ve tek uzun darbe gibi görünür: ritim ve frekans
// bizim tablomuza uyuyor ama darbe 100 ms'den uzun. O zaman "başka yok" demek tehlikeli.
bool cift_mi(const verici_t *v) { return v->sure_ms * 1.0066f > TX_ACIK_MS + 18 && numara(v); }

const char *yon_yazi(void) { return !ayar.yon_var ? "ÖĞRENECEK" : ayar.yon_var == 1 ? "DENENDİ" : "ÖĞRENDİ"; }

const char *isim(const verici_t *v) {
    static char b[4][8];
    static int s;
    s = (s + 1) & 3;
    int k = kim(v);
    if (k)
        snprintf(b[s], 8, "%d", k);
    else
        strcpy(b[s], "?");
    return b[s];
}

const char *metre(float r) {
    static char b[8];
    if (r < 9.95f)  // 9.97 "10.0" diye yuvarlanır: dört büyük rakam okun üstüne biner
        return ond(r, 1);
    snprintf(b, sizeof b, "%d", r > 99 ? 99 : (int)(r + 0.5f));
    return b;
}
