// cevre.c — I2C hattındaki ekran ve hareket sensörünün davranışı, ekranda yazanı okuyan yardımcılar.
#include "kart.h"
#include <math.h>
#include <string.h>
#ifndef BILGISAYAR
#define BILGISAYAR
#endif
#include "../../src/ekran.c"  // harfler ve çizim fonksiyonları (ekranda aranan yazıyı aynı harflerle çizmek için)

// ---------------------------------------------------------------- SSD1306 / SH1106
static void o_basla(aygit *a, bool okuma) {
    oled *o = (oled *)a;
    o->ilk = true;
}

static int o_arg(const oled *o, uint8_t c) {  // komutun kaç ek baytı var
    if (c == 0x81 || c == 0xA8 || c == 0xD3 || c == 0xD5 || c == 0xD9 || c == 0xDA || c == 0xDB)
        return 1;
    if (o->tur == 1)
        return c == 0xAD ? 1 : 0;
    if (c == 0x20 || c == 0x8D)
        return 1;
    if (c == 0x21 || c == 0x22 || c == 0xA3)
        return 2;
    return c == 0x26 || c == 0x27 ? 6 : c == 0x29 || c == 0x2A ? 5 : 0;
}

static void o_uygula(oled *o) {
    uint8_t c = o->komut;
    const int *a = o->arg;
    o->komutlar++;
    if (c < 0x10)
        o->sut = (o->sut & 0xF0) | c;
    else if (c < 0x20)
        o->sut = (o->sut & 0x0F) | (c & 15) << 4;
    else if (c >= 0xB0 && c <= 0xB7)
        o->say = c & 7;
    else if (c == 0xAE || c == 0xAF)
        o->acik = c & 1;
    else if (c == 0xD5)
        o->saat = a[0];
    else if (o->tur == 1) {
        if (c == 0xAD)
            o->pompa = a[0] & 1;
    } else if (c == 0x20)
        o->kip = a[0] & 3;
    else if (c == 0x21) {
        o->sut = o->sut0 = a[0] & 127;
        o->sut1 = a[1] & 127;
    } else if (c == 0x22) {
        o->say = o->say0 = a[0] & 7;
        o->say1 = a[1] & 7;
    } else if (c == 0x8D)
        o->pompa = a[0] >> 2 & 1;
}

static void o_yaz(aygit *a, uint8_t v) {
    oled *o = (oled *)a;
    if (o->ilk) {
        o->ilk = false;
        o->veri = v & 0x40;
        o->kalan = 0;
        return;
    }
    if (!o->veri) {
        if (o->kalan) {
            o->arg[o->narg++] = v;
            if (!--o->kalan)
                o_uygula(o);
            return;
        }
        o->komut = v;
        o->narg = 0;
        o->kalan = o_arg(o, v);
        if (!o->kalan)
            o_uygula(o);
        return;
    }
    o->veriler++;
    int gen = o->tur ? 132 : 128;
    if (o->sut < gen)
        o->ram[o->say][o->sut] = v;
    if (o->tur == 1 || o->kip == 2) {  // sayfa kipi: sütun ilerler, sayfa değişmez
        if (o->tur == 1)
            o->sut = o->sut < 131 ? o->sut + 1 : 131;
        else
            o->sut = (o->sut + 1) & 127;
        return;
    }
    if (o->kip == 0) {
        if (o->sut++ >= o->sut1) {
            o->sut = o->sut0;
            o->say = o->say >= o->say1 ? o->say0 : o->say + 1;
        }
    } else if (o->say++ >= o->say1) {
        o->say = o->say0;
        o->sut = o->sut >= o->sut1 ? o->sut0 : o->sut + 1;
    }
}

static uint8_t o_oku(aygit *a) { return ((oled *)a)->acik ? 0x00 : 0x40; }

// ---------------------------------------------------------------- LSM6DS3TR-C
static void i_basla(aygit *a, bool okuma) {
    if (!okuma)
        ((imu *)a)->adr_geldi = false;
}

static void i_yaz(aygit *a, uint8_t v) {
    imu *s = (imu *)a;
    if (!s->adr_geldi) {
        s->adr = v & 127;
        s->adr_geldi = true;
        return;
    }
    s->reg[s->adr] = v;
    if (s->reg[0x12] & 4)
        s->adr = (s->adr + 1) & 127;
}

static int16_t kirp16(double x) { return (int16_t)(x > 32767 ? 32767 : x < -32768 ? -32768 : lround(x)); }

static uint8_t i_oku(aygit *a) {
    imu *s = (imu *)a;
    double t = a->k->t / TIK_HZ;
    static const double hiz[11] = {0, 12.5, 26, 52, 104, 208, 416, 833, 1660, 3330, 6660};
    int oa = s->reg[0x10] >> 4, og = s->reg[0x11] >> 4;
    double f = oa < 11 ? hiz[oa] : 0;
    if (f > 0 && t - s->son >= 1 / f) {
        s->son = t;
        static const double fsa[4] = {0.061e-3, 0.488e-3, 0.122e-3, 0.244e-3},
                            fsg[4] = {8.75e-3, 17.5e-3, 35e-3, 70e-3};
        double la = fsa[s->reg[0x10] >> 2 & 3], lg = fsg[s->reg[0x11] >> 2 & 3];
        for (int i = 0; i < 3; i++) {
            s->cikis[i] = og ? kirp16((s->donus[i] + s->sapma[i] + s->gurultu * 0.07 * nrm(a->k)) / lg) : 0;
            s->cikis[3 + i] = kirp16((s->ivme[i] + s->gurultu * 1.8e-3 * nrm(a->k)) / la);
        }
    }
    uint8_t v;
    if (s->adr == 0x0F)
        v = 0x6A;
    else if (s->adr >= 0x22 && s->adr < 0x2E)
        v = ((uint8_t *)s->cikis)[s->adr - 0x22];
    else
        v = s->reg[s->adr];
    if (s->reg[0x12] & 4)
        s->adr = (s->adr + 1) & 127;
    return v;
}

void cevre_kur(kart *k) {
    oled *o = &k->ekran;
    o->a = (aygit){0x3C, false, o_basla, o_yaz, o_oku, k};
    o->sut1 = 127;
    o->say1 = 7;
    o->kip = 2;
    for (int i = 0; i < 8; i++)
        for (int j = 0; j < 132; j++)
            o->ram[i][j] = (uint8_t)(rst(k) * 256);  // açılışta ekran belleği karlıdır
    imu *s = &k->sensor;
    s->a = (aygit){0x6A, false, i_basla, i_yaz, i_oku, k};
    s->reg[0x12] = 4;
    s->ivme[2] = 1;
    s->gurultu = 1;
    for (int i = 0; i < 3; i++)
        s->sapma[i] = 2 * nrm(k);
    k->aygitlar[0] = &o->a;
    k->aygitlar[1] = &s->a;
}

// ---------------------------------------------------------------- ekranda ne yazıyor
static bool pik(const kart *k, int x, int y) { return k->ekran.ram[y >> 3][x + (k->ekran.tur ? 2 : 0)] >> (y & 7) & 1; }

bool ekranda(const kart *k, const char *s) {
    if (!k->ekran.acik || (!k->ekran.pompa && !k->ekran.tur))  // SH1106'nın gerilim yükselteci kendiliğinden açık
        return false;
    for (int o = 1; o <= 4; o++) {
        int g = yazi_genislik(o, s), y1 = 7 * o;
        if (g > 128)
            break;
        ekran_sil();
        yazi(0, 0, o, s);
        for (int ty = 0; ty + y1 <= 64; ty++)
            for (int tx = 0; tx + g <= 128; tx++)
                for (int ters = 0; ters < 2; ters++) {
                    bool ok = true;
                    for (int x = 0; ok && x < g; x++)
                        for (int y = 0; y < y1; y++)
                            if (pik(k, tx + x, ty + y) != ((ekran_bellek[x + (y >> 3) * 128] >> (y & 7) & 1) ^ ters)) {
                                ok = false;
                                break;
                            }
                    if (ok)
                        return true;
                }
    }
    return false;
}

int ekran_sayi(const kart *k, int x, int y, int o, char *c, int n) {
    int m = 0;
    for (; x + 5 * o <= 128 && m < n - 1; x += 6 * o) {
        int bulunan = -1;
        for (int h = 1; h <= 'Z' - ' ' && bulunan < 0; h++) {
            bool ok = true;
            for (int i = 0; ok && i < 5; i++)
                for (int j = 0; ok && j < 7; j++)
                    if (pik(k, x + i * o, y + j * o) != (F[h][i] >> j & 1))
                        ok = false;
            if (ok)
                bulunan = h;
        }
        if (bulunan < 0)
            break;
        c[m++] = ' ' + bulunan;
    }
    c[m] = 0;
    return m;
}

void ekran_yaz(const kart *k, FILE *f) {
    if (!k->ekran.acik) {
        fprintf(f, "   (ekran kapali)\n");
        return;
    }
    for (int y = 0; y < 64; y += 2) {
        fputc('|', f);
        for (int x = 0; x < 128; x++) {
            int a = pik(k, x, y), b = pik(k, x, y + 1);
            fputs(a && b ? "\u2588" : a ? "\u2580" : b ? "\u2584" : " ", f);
        }
        fputs("|\n", f);
    }
}

bool ekran_pbm(const kart *k, const char *dosya) {
    FILE *f = fopen(dosya, "w");
    if (!f)
        return false;
    fprintf(f, "P1\n128 64\n");
    for (int y = 0; y < 64; y++) {
        for (int x = 0; x < 128; x++)
            fputs(k->ekran.acik && pik(k, x, y) ? "0 " : "1 ", f);
        fputc('\n', f);
    }
    fclose(f);
    return true;
}

// Ekrandaki ok kaç dereceyi gösteriyor (0 = ileri, + = sağ). Ok yoksa 999
double ekran_oku_acisi(const kart *k) {
    static uint8_t sab[360][16 * 5];  // x 90..120, y 8..43 (altında uyarı şeridi olabilir)
    static const uint8_t maske[5] = {255, 255, 255, 255, 15};
    static bool hazir;
    if (!hazir) {
        for (int a = 0; a < 360; a++) {
            ekran_sil();
            ok_ciz(106, 28, 16, (float)(a - 180));
            for (int x = 0; x < 16; x++)
                for (int s = 0; s < 5; s++)
                    sab[a][x * 5 + s] = ekran_bellek[90 + x * 2 + (s + 1) * 128] & maske[s];
        }
        hazir = true;
    }
    if (!k->ekran.acik)
        return 999;
    int en = 1 << 30, kac = 0, dolu = 0;
    double top_s = 0, top_c = 0;
    for (int x = 0; x < 16; x++)
        for (int s = 0; s < 5; s++)
            dolu += __builtin_popcount(k->ekran.ram[s + 1][90 + x * 2 + (k->ekran.tur ? 2 : 0)] & maske[s]);
    if (dolu < 20)
        return 999;
    for (int a = 0; a < 360; a++) {
        int f = 0;
        for (int x = 0; x < 16; x++)
            for (int s = 0; s < 5; s++)
                f += __builtin_popcount(sab[a][x * 5 + s] ^
                                        (k->ekran.ram[s + 1][90 + x * 2 + (k->ekran.tur ? 2 : 0)] & maske[s]));
        if (f < en) {
            en = f;
            kac = 0;
            top_s = top_c = 0;
        }
        if (f == en) {
            kac++;
            top_s += sin((a - 180) * M_PI / 180);
            top_c += cos((a - 180) * M_PI / 180);
        }
    }
    return en < 12 && kac ? atan2(top_s, top_c) * 180 / M_PI : 999;
}
