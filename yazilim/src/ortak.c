#include "ortak.h"
#include "kullanici.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

ayar_t ayar = {{{KAL_X, KAL_Y, KAL_Z}, 1.0f}, 0, 1};
bool imu_var, kristal;
float pil;

// Bu darbe bizim cihazlardan birinin mi?  Ritmi ve frekansı numara tablosuna uyuyorsa numarasını söyle, yoksa 0.
int kim(const verici_t *v) {
    if (v->darbe < 4 || v->periyot_ms <= 0)
        return 0;
    if (v->sure_ms > 0 && fabsf(v->sure_ms * 1.0066f - TX_ACIK_MS) > 13)
        return 0;  // bizimkiler tam 100 ms basar
    for (int n = 1; n <= CIHAZ_SAY; n++)
        if (fabsf(v->periyot_ms - cihaz_periyot(n)) < 4 && fabsf(v->f_hz - cihaz_frekans(n) - TASIYICI_FARK) < 13)
            return n;
    return 0;
}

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
    if (r < 10)
        return ond(r, 1);
    snprintf(b, sizeof b, "%d", r > 99 ? 99 : (int)(r + 0.5f));
    return b;
}
