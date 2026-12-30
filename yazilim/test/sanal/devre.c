// devre.c — karttaki analog devre. Bağlantılar elektronik/simulasyon/devre.txt'den gelir (çizilmiş karttan çıkarılmış liste),
// taşıyıcı frekansında düğüm denklemleriyle çözülür. Her cihazın parçaları biraz farklıdır (devre_uret).
#include "../kirpma.h"
#include "kart.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define F0  (170e6 / 372)
#define W0  (2 * M_PI * F0)
#define FS  (170e6 / 465)
#define MU0 (4e-7 * M_PI)
#define KB  1.380649e-23

double rst(kart *k) {
    uint64_t a = k->rs[0], b = k->rs[1];
    k->rs[0] = b;
    a ^= a << 23;
    k->rs[1] = a ^ b ^ (a >> 18) ^ (b >> 5);
    return ((k->rs[1] + b) >> 11) * 0x1.0p-53 + 0x1.0p-54;
}

double nrm(kart *k) { return sqrt(-2 * log(rst(k))) * cos(2 * M_PI * rst(k)); }

static double nrmk(kart *k, double s, double n) {
    double x;
    do
        x = nrm(k);
    while (fabs(x) > n);
    return x * s;
}

static double ara(kart *k, double a, double b) { return a + (b - a) * rst(k); }

static double lara(kart *k, double a, double b) { return a * pow(b / a, rst(k)); }

// ---------------------------------------------------------------- bağlantı listesi
// Alternatif akım açısından toprak sayılan ağlar (hepsi büyük kondansatörlerle toprağa bağlı)
static const char *TOPRAK[] = {"GND", "3V3", "AVCC", "AVOP", "VSYS", "VBUS", "BAT+", 0};

static int dugum(devre_t *d, const char *ad) {
    for (int i = 0; TOPRAK[i]; i++)
        if (!strcmp(ad, TOPRAK[i]))
            return 0;
    for (int i = 1; i < d->nd; i++)
        if (!strcmp(d->dugum[i], ad))
            return i;
    snprintf(d->dugum[d->nd], 12, "%s", ad);
    return d->nd++;
}

static double deger(const char *s) {  // "5k1", "2k2", "220R", "1M", "100n", "1n5", "10u", "47p"
    double v = 0, k = 0;
    double carp = 1;
    for (; *s && *s != ' '; s++) {
        if (*s >= '0' && *s <= '9') {
            if (k) {
                v += (*s - '0') * k;
                k *= 0.1;
            } else
                v = v * 10 + *s - '0';
        } else if (*s == '.')
            k = 0.1;
        else {
            carp = *s == 'k' ? 1e3 : *s == 'M' ? 1e6 : *s == 'u' ? 1e-6 : *s == 'n' ? 1e-9 : *s == 'p' ? 1e-12 : 1;
            k = 0.1;
        }
    }
    return v * carp;
}

bool devre_oku(devre_t *d, const char *dosya) {
    FILE *f = fopen(dosya, "r");
    if (!f)
        return false;
    char s[2048];
    memset(d, 0, sizeof *d);
    d->nd = 1;
    strcpy(d->dugum[0], "GND");
    while (fgets(s, sizeof s, f)) {
        if (s[0] == '#')
            continue;
        char ref[16], val[48], *b1 = strstr(s, " | "), *b2 = b1 ? strstr(b1 + 3, " | ") : 0;
        if (!b2)
            continue;
        snprintf(ref, sizeof ref, "%.*s", (int)(b1 - s), s);
        snprintf(val, sizeof val, "%.*s", (int)(b2 - b1 - 3), b1 + 3);
        int bacak[50][2], nb = 0;
        char *t = strtok(b2 + 3, " \n");
        for (; t && nb < 50; t = strtok(0, " \n")) {
            char *e = strchr(t, '=');
            if (!e)
                continue;
            *e = 0;
            bacak[nb][0] = atoi(t);
            bacak[nb++][1] = dugum(d, e + 1);
        }
        int n[60] = {0};
        for (int i = 0; i < nb; i++)
            if (bacak[i][0] < 60)
                n[bacak[i][0]] = bacak[i][1];
        parca *p = &d->p[d->np];
        snprintf(p->ad, sizeof p->ad, "%.6s", ref);
        if (ref[0] == 'R') {
            *p = (parca){.tur = 'R', .n = {n[1], n[2]}, .d = deger(val)};
        } else if (ref[0] == 'C') {
            *p = (parca){.tur = 'C', .n = {n[1], n[2]}, .d = deger(val)};
        } else if (ref[0] == 'Q' && !strncmp(val, "BSS138", 6)) {
            *p = (parca){.tur = 'M', .n = {n[1], n[2], n[3]}};  // kapı, kaynak, savak
        } else if (ref[0] == 'Q' && !strncmp(val, "AO3400", 6)) {
            *p = (parca){.tur = 'N', .n = {n[1], n[2], n[3]}};
        } else if (!strcmp(ref, "D4") || !strcmp(ref, "D5") || !strcmp(ref, "D6")) {
            *p = (parca){.tur = 'B', .n = {n[3]}};
        } else if (!strncmp(val, "OPA2365", 7)) {
            *p = (parca){.tur = 'O', .n = {n[3], n[2], n[1]}};
            snprintf(p->ad, sizeof p->ad, "%.6sA", ref);
            p = &d->p[++d->np];
            *p = (parca){.tur = 'O', .n = {n[5], n[6], n[7]}};
            snprintf(p->ad, sizeof p->ad, "%.6sB", ref);
            d->np++;
            continue;
        } else if (!strncmp(val, "ANTEN", 5)) {
            *p = (parca){.tur = 'A', .n = {n[1], n[2]}, .d = val[6] - 'X'};
        } else if (!strncmp(val, "74AC04", 6)) {
            *p = (parca){.tur = 'S', .n = {n[1], n[2]}};
        } else if (!strncmp(val, "STM32", 5)) {
            for (int i = 1; i < 49; i++)
                d->bacak[i] = n[i];
            continue;
        } else
            continue;
        p->tol = p->tur == 'R' ? .01 : p->tur == 'C' ? (strstr(val, "C0G") || p->d < .95e-9 ? .05 : .10) : 0;
        snprintf(p->ad, sizeof p->ad, "%.6s", ref);
        d->np++;
    }
    fclose(f);
    return d->np > 100;
}

// LQFP48'de A, B, C kapılarının bacak numaraları (DS12589 tablo 12)
static const uint8_t LQ[3][16] = {{8, 9, 10, 11, 12, 13, 14, 15, 30, 31, 32, 33, 34, 37, 38, 39},
                                  {16, 17, 18, 40, 41, 42, 43, 44, 45, 46, 22, 25, 26, 27, 28, 29},
                                  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 3, 4}};

static int ag_seviye(const kart *k, int ag) {  // bu ağı süren işlemci bacağının çıkışı
    for (int p = 0; p < 3; p++)
        for (int n = 0; n < 16; n++)
            if (LQ[p][n] && ag && k->dv.bacak[LQ[p][n]] == ag)
                return pin_cikis(k, p, n);
    return -1;
}

static int ag_bul(const kart *k, const char *ad) {
    for (int i = 1; i < k->dv.nd; i++)
        if (!strcmp(k->dv.dugum[i], ad))
            return i;
    return -1;
}

// ---------------------------------------------------------------- rastgele üretilmiş bir cihaz
// (v) işaretliler ölçülmemiş varsayımdır, aralık bilerek geniş.
void devre_uret(kart *k, double s) {
    analog *a = &k->an;
    static const double L0[3] = {68.5e-6, 199.3e-6, 93.6e-6},
                        A0[3] = {.1206, .1100, .0464};  // simulasyon/anten_bagi.py
    static const double CAP[3][3] = {
        {1, .015, .038}, {.087, 1, .051}, {.185, .141, 1}};  // yakinlik.py: komşu ferrit ve metalin büktüğü alan
    double cub = nrmk(k, .04, 2.5) * s, q = s > 0 ? lara(k, 30, 100) : 60;  // (v) çubuğun kalitesi
    for (int e = 0; e < 3; e++) {
        double sar = 1 + nrmk(k, .012, 2.5) * s, lf = 1 + cub + nrmk(k, .03, 2.5) * s;
        a->L[e] = L0[e] * sar * sar * lf;
        a->Q[e] = q * (1 + nrmk(k, .07, 2) * s);
        for (int j = 0; j < 3; j++)
            a->A[e][j] = A0[e] * sar * sqrt(lf) * (e == j ? 1 : CAP[e][j] * (s > 0 ? (rst(k) < .5 ? -1 : 1) : 0));
        a->isaret[e] = 1;
    }
    for (int i = 0; i < 3; i++)
        a->k[i] = nrmk(k, .006, 2.5) * s;
    a->ron = s > 0 ? lara(k, 2.5, 8) : 4;
    a->coss = (s > 0 ? ara(k, 25, 50) : 38) * 1e-12;  // BSS138: 25 V'ta 13 pF, 0 V'ta 40-50 pF (onsemi şekil 8)
    a->T = 273 + (s > 0 ? ara(k, -20, 30) : 20);
    a->yuk_gur = 4.5e-9 * (s > 0 ? ara(k, 1, 1.6) : 1);  // OPA2365: 4.5 nV/√Hz
    a->adc_gur = .66e-3 * (s > 0 ? ara(k, .8, 2) : 1);
    a->ppm = s * (ara(k, -10, 10) + ara(k, -15, 5));
    a->vdda = 3.3 * (1 + s * ara(k, -.015, .015));
    a->vdd = 3.3 * (1 + s * ara(k, -.015, .015));
    a->vdda0 = a->vdda;
    a->vdd0 = a->vdd;
    a->pil = 4.6;
    a->pil_r = .5;
    for (int i = 0; i < k->dv.np; i++) {
        parca *p = &k->dv.p[i];
        p->g = p->d * (1 + s * ara(k, -p->tol, p->tol));
    }
    for (int e = 0; e < 3; e++)
        for (int j = 0; j < 2; j++)
            a->orta[e][j] = 2048 + s * ara(k, -25, 25);
}

// ---------------------------------------------------------------- düğüm denklemleri
#define NN 110

static double GUC(zd z) { return creal(z) * creal(z) + cimag(z) * cimag(z); }

static int coz(zd *A, zd *B, int n, int m) {  // A x = B, m sağ taraf; yerinde
    for (int c = 0; c < n; c++) {
        int p = c;
        double en = cabs(A[c * n + c]);
        for (int r = c + 1; r < n; r++)
            if (cabs(A[r * n + c]) > en)
                en = cabs(A[r * n + c]), p = r;
        if (en < 1e-30)
            return 0;
        if (p != c) {
            for (int j = c; j < n; j++) {
                zd t = A[c * n + j];
                A[c * n + j] = A[p * n + j];
                A[p * n + j] = t;
            }
            for (int j = 0; j < m; j++) {
                zd t = B[c * m + j];
                B[c * m + j] = B[p * m + j];
                B[p * m + j] = t;
            }
        }
        zd ip = 1 / A[c * n + c];
        for (int r = c + 1; r < n; r++) {
            zd f = A[r * n + c] * ip;
            if (f == 0)
                continue;
            for (int j = c + 1; j < n; j++)
                A[r * n + j] -= f * A[c * n + j];
            for (int j = 0; j < m; j++)
                B[r * m + j] -= f * B[c * m + j];
        }
    }
    for (int c = n - 1; c >= 0; c--)
        for (int j = 0; j < m; j++) {
            zd t = B[c * m + j];
            for (int i = c + 1; i < n; i++)
                t -= A[c * n + i] * B[i * m + j];
            B[c * m + j] = t / A[c * n + c];
        }
    return 1;
}

typedef struct {
    int n, op[8], nop;  // bilinmeyen sayısı, işlemsel yükselteçlerin denklem satırları
    int xn;  // düğüm sayısı
    zd A[NN * NN];
} mat;

// alici: HOLD = 1 (antenin alt ucu toprakta, yükselteçler açık).  ek: X girişine koruma diyotunun yaklaşık iletkenliği (yayında)
// coss_kat: açık anahtarın ucunda gerilim varken (yayında ve hemen sonrasında) savak sığası küçülür
static double coss_kat = 1;

static void kur(const kart *k, mat *m, double f, int kod, bool alici, zd ek) {
    const devre_t *d = &k->dv;
    const analog *a = &k->an;
    double w = 2 * M_PI * f;
    int nd = d->nd - 1, n = nd;
    for (int i = 0; i < d->np; i++)
        n += d->p[i].tur == 'O';
    memset(m->A, 0, sizeof m->A);
    m->n = n;
    m->xn = nd;
    m->nop = 0;
#define EKLE(x, y, v)                                                                                                  \
    do {                                                                                                               \
        zd v_ = (v);                                                                                                   \
        int x_ = (x), y_ = (y);                                                                                        \
        if (x_)                                                                                                        \
            m->A[(x_ - 1) * n + x_ - 1] += v_;                                                                         \
        if (y_)                                                                                                        \
            m->A[(y_ - 1) * n + y_ - 1] += v_;                                                                         \
        if (x_ && y_) {                                                                                                \
            m->A[(x_ - 1) * n + y_ - 1] -= v_;                                                                         \
            m->A[(y_ - 1) * n + x_ - 1] -= v_;                                                                         \
        }                                                                                                              \
    } while (0)
    for (int i = 1; i <= nd; i++)
        m->A[(i - 1) * n + i - 1] += 1e-12;
    int iop = nd;
    for (int i = 0; i < d->np; i++) {
        const parca *p = &d->p[i];
        switch (p->tur) {
            case 'R':
                EKLE(p->n[0], p->n[1], 1 / p->g);
                break;
            case 'C':
                EKLE(p->n[0], p->n[1], I * w * p->g);
                break;
            case 'M':
                if (p->ad[0]) {
                    int bit = (int)p->g;  // devre_hesapla yazdı: hangi bit (-1: ayar anahtarı değil)
                    if (bit >= 0)
                        EKLE(p->n[2], p->n[1], (kod >> bit & 1) ? 1 / a->ron : I * w * a->coss * coss_kat);
                }
                break;
            case 'N':
                if (!strcmp(d->dugum[p->n[2]], "DRV"))
                    EKLE(p->n[2], 0, alici ? 1 / .03 : I * w * 100e-12);
                break;
            case 'S':
                if (alici)
                    EKLE(p->n[1], 0, 1 / 2.5);  // boştaki 74AC04 çıkışı da toprağa çekiyor
                break;
            case 'B':
                EKLE(p->n[0], 0, I * w * 3e-12);
                break;
            case 'A': {
                int e = (int)p->d;
                EKLE(p->n[0], p->n[1], 1 / (w * a->L[e] / a->Q[e] + I * w * a->L[e]));
                EKLE(p->n[1], 0, I * w * 25e-12);  // hatların kaçağı
                break;
            }
            case 'O': {
                m->op[m->nop++] = iop;
                if (p->n[0]) {
                    EKLE(p->n[0], 0, I * w * 6e-12);
                    if (!strcmp(d->dugum[p->n[0]], "IX") && !alici)
                        EKLE(p->n[0], 0, ek);
                }
                if (p->n[1])
                    EKLE(p->n[1], 0, I * w * 5e-12);
                // V_out·(1/A) - V+ + V- = 0,  1/A = jf / GBW
                int o = p->n[2];
                if (o) {
                    m->A[(o - 1) * n + iop] += 1;
                    m->A[iop * n + o - 1] += alici ? I * f / 50e6 : 1;
                    if (alici) {
                        if (p->n[0])
                            m->A[iop * n + p->n[0] - 1] -= 1;
                        if (p->n[1])
                            m->A[iop * n + p->n[1] - 1] += 1;
                    }
                } else
                    m->A[iop * n + iop] = 1;
                iop++;
                break;
            }
        }
    }
    for (int i = 0; i < 8; i++) {  // ADC bacaklarının sığası
        int b = d->bacak[LQ[0][i]];
        EKLE(b, 0, I * w * 6e-12);
    }
}

typedef struct {
    zd hi[8][4];  // [PA0..PA7][kaynak: X, Y, Z anteni, test]
    double gur[8];  // V/√Hz
} alici_satir;

typedef struct {
    zd mx, mon, il;  // sürüşün 1 V'una karşı anten düğümü, izleme bacağı ve bobin akımı
} yayin_satir;

struct tablo {
    alici_satir a[32], y[32];  // y: X anahtarlarında yayından kalma yük varken
    int eksen[8];  // bu bacak hangi antene bakıyor
    int bit[3];  // eksendeki anahtar sayısı
    int anahtar[3][8];  // anahtarın parça numarası
};

#define TAB(k) ((struct tablo *)(k)->an.tablo)

static int anten_dugum(const kart *k, int e, int uc) {
    for (int i = 0; i < k->dv.np; i++)
        if (k->dv.p[i].tur == 'A' && (int)k->dv.p[i].d == e)
            return k->dv.p[i].n[uc];
    return 0;
}

void devre_hesapla(kart *k) {
    devre_t *d = &k->dv;
    struct tablo *t = calloc(1, sizeof *t);
    free(k->an.tablo);
    k->an.tablo = (kazanc *)t;
    // hangi MOSFET hangi antenin hangi biti: savağı bir kondansatörle anten düğümüne bağlı olan
    for (int i = 0; i < d->np; i++)
        if (d->p[i].tur == 'M')
            d->p[i].g = -1;
    for (int e = 0; e < 3; e++) {
        int mx = anten_dugum(k, e, 1), kim[8], n = 0;
        double c[8];
        for (int i = 0; i < d->np; i++) {
            if (d->p[i].tur != 'M')
                continue;
            for (int j = 0; j < d->np; j++) {
                const parca *q = &d->p[j];
                if (q->tur == 'C' &&
                    ((q->n[0] == mx && q->n[1] == d->p[i].n[2]) || (q->n[1] == mx && q->n[0] == d->p[i].n[2])) && mx &&
                    n < 8) {
                    int y = n++;
                    while (y > 0 && c[y - 1] > q->d) {
                        c[y] = c[y - 1];
                        kim[y] = kim[y - 1];
                        y--;
                    }
                    c[y] = q->d;
                    kim[y] = i;
                }
            }
        }
        t->bit[e] = n;
        for (int i = 0; i < n; i++) {
            d->p[kim[i]].g = i;
            t->anahtar[e][i] = kim[i];
        }
    }
    static mat m, m2;
    static zd B[NN * 4], C[NN * 8];
    int test = ag_bul(k, "TEST");
    for (int kod = 0; kod < 32; kod++) {
        kur(k, &m, F0, kod, true, 0);
        int n = m.n;
        memset(B, 0, sizeof B);
        for (int e = 0; e < 3; e++) {  // antende doğan 1 V: seri kaynağın Norton karşılığı
            int a = anten_dugum(k, e, 0), b = anten_dugum(k, e, 1);
            zd y = 1 / (W0 * k->an.L[e] / k->an.Q[e] + I * W0 * k->an.L[e]);
            if (b)
                B[(b - 1) * 4 + e] += y;
            if (a)
                B[(a - 1) * 4 + e] -= y;
        }
        m2 = m;
        m2.A[(test - 1) * n + test - 1] += 1 / 40.0;  // test çıkışının iç direnci
        B[(test - 1) * 4 + 3] = 1 / 40.0;
        coz(m2.A, B, n, 4);
        for (int p = 0; p < 8; p++) {
            int b = d->bacak[LQ[0][p]];
            for (int s = 0; s < 4; s++)
                t->a[kod].hi[p][s] = b ? B[(b - 1) * 4 + s] : 0;
        }
        // gürültü: devrik sistemle her çıkışa her kaynaktan gelen payı topla. Örnekleme yüzünden diğer bantlar da bu banda katlanır.
        for (int kat = 0; kat < 9; kat++) {
            static const double fk[9] = {F0,        .25 * FS,  .75 * FS,  1.75 * FS, 2.25 * FS,
                                         2.75 * FS, 3.25 * FS, 3.75 * FS, 4.25 * FS};
            if (kat && kod % 8)
                break;  // bant dışı pay koddan neredeyse bağımsız
            double w = 2 * M_PI * fk[kat];
            if (kat) {
                kur(k, &m, fk[kat], kod, true, 0);
            }
            static zd D[NN * NN];
            m.A[(test - 1) * n + test - 1] += 1 / 40.0;
            for (int i = 0; i < n; i++)
                for (int j = 0; j < n; j++)
                    D[i * n + j] = m.A[j * n + i];
            memset(C, 0, sizeof C);
            for (int p = 0; p < 8; p++) {
                int b = d->bacak[LQ[0][p]];
                if (b)
                    C[(b - 1) * 8 + p] = 1;
            }
            coz(D, C, n, 8);
            double T4 = 4 * KB * k->an.T;
            for (int p = 0; p < 8; p++) {
                double s2 = 0;
#define Y(x) ((x) ? C[((x) - 1) * 8 + p] : 0)
                int io = 0;
                for (int i = 0; i < d->np; i++) {
                    const parca *q = &d->p[i];
                    if (q->tur == 'R')
                        s2 += T4 / q->g * GUC(Y(q->n[0]) - Y(q->n[1]));
                    if (q->tur == 'A') {
                        int e = (int)q->d;
                        double R = w * k->an.L[e] / k->an.Q[e];
                        s2 += T4 * R / (R * R + w * w * k->an.L[e] * k->an.L[e]) * GUC(Y(q->n[0]) - Y(q->n[1]));
                    }
                    if (q->tur == 'M' && q->g >= 0 && (kod >> (int)q->g & 1))
                        s2 += T4 / k->an.ron * GUC(Y(q->n[2]) - Y(q->n[1]));
                    if (q->tur == 'O')
                        s2 += k->an.yuk_gur * k->an.yuk_gur * GUC(C[m.op[io++] * 8 + p]);
                }
                if (kat)
                    for (int j = kod; j < kod + 8; j++)
                        t->a[j].gur[p] += s2;
                else
                    t->a[kod].gur[p] += s2;
            }
        }
    }
    for (int j = 0; j < 32; j++)
        for (int p = 0; p < 8; p++)
            t->a[j].gur[p] = sqrt(t->a[j].gur[p]);
    memcpy(t->y, t->a, sizeof t->a);
    coss_kat = .35;
    for (int kod = 0; kod < 32; kod++) {
        kur(k, &m, F0, kod, true, 0);
        int n = m.n, a = anten_dugum(k, 0, 0), b = anten_dugum(k, 0, 1);
        zd y = 1 / (W0 * k->an.L[0] / k->an.Q[0] + I * W0 * k->an.L[0]);
        memset(B, 0, sizeof B);
        if (b)
            B[(b - 1) * 2] += y;
        if (a)
            B[(a - 1) * 2] -= y;
        m.A[(test - 1) * n + test - 1] += 1 / 40.0;
        B[(test - 1) * 2 + 1] = 1 / 40.0;
        coz(m.A, B, n, 2);
        for (int p = 0; p < 8; p++) {
            int d0 = d->bacak[LQ[0][p]];
            if (d0) {
                t->y[kod].hi[p][0] = B[(d0 - 1) * 2];
                t->y[kod].hi[p][3] = B[(d0 - 1) * 2 + 1];
            }
        }
    }
    coss_kat = 1;
    for (int p = 0; p < 8; p++) {
        double en = 0;
        t->eksen[p] = -1;
        for (int e = 0; e < 3; e++)
            for (int j = 0; j < 32; j += 5)
                if (cabs(t->a[j].hi[p][e]) > en) {
                    en = cabs(t->a[j].hi[p][e]);
                    t->eksen[p] = e;
                }
        if (en < 1e-3)
            t->eksen[p] = -1;
    }
}

// Yayın: sürüşün temel bileşeni V1 iken anten gerilimi. Koruma diyotu (D4) yüksek gerilimde devreye girer, tekrarlayarak çözülür.
static yayin_satir yayin_coz(kart *k, double V1, int kod) {
    static mat m;
    static zd B[NN];
    yayin_satir y = {0, 0, 0};
    zd ek = 0;
    int drv = ag_bul(k, "DRV"), mx = anten_dugum(k, 0, 1), ix = ag_bul(k, "IX"), mon = k->dv.bacak[LQ[0][3]];
    double c28 = 47e-12, vk = 2.2;
    for (int i = 0; i < k->dv.np; i++)
        if (k->dv.p[i].tur == 'C' && k->dv.p[i].n[0] == mx && k->dv.p[i].n[1] == ix)
            c28 = k->dv.p[i].g;
    for (int tur = 0; tur < 12; tur++) {
        coss_kat = .35;
        kur(k, &m, F0, kod, false, ek);
        coss_kat = 1;
        int n = m.n;
        double ro = 2.5;
        memset(B, 0, sizeof B);
        m.A[(drv - 1) * n + drv - 1] += 1 / ro;
        B[drv - 1] = V1 / ro;
        coz(m.A, B, n, 1);
        zd eski = y.mx;
        y.mx = mx ? B[mx - 1] : 0;
        y.mon = mon ? B[mon - 1] : 0;
        zd zl = W0 * k->an.L[0] / k->an.Q[0] + I * W0 * k->an.L[0];
        y.il = (B[drv - 1] - y.mx) / zl;
        double vix = cabs(ix > 0 ? B[ix - 1] : 0), v = cabs(y.mx);
        if (tur == 0 && vix < vk)
            break;
        // IX'i |vk|'da tutan eşdeğer iletkenlik: kırpılan düğümde temel bileşenin genliği ~ 4/pi·vk'yı geçemez
        double hedef = 4 / M_PI * vk, icap = W0 * c28 * v;
        if (vix > hedef || cabs(ek) > 0)
            ek = .5 * ek + .5 * (icap / hedef > W0 * c28 ? sqrt(icap / hedef * icap / hedef - W0 * W0 * c28 * c28) : 0);
        if (tur > 3 && cabs(y.mx - eski) < 1e-3 * cabs(y.mx))
            break;
    }
    return y;
}

// Yayının manyetik momenti: akım x etkin alan
double momenti(kart *k, int n, const int kod[3], int e) {
    if (n <= 0)
        return 0;
    yayin_satir y = yayin_coz(k, 2 * k->an.vdd / M_PI * sin(M_PI * n / 372.0), kod[0]);
    double v = cabs(y.mx);
    if (v > k->anten_en) {
        k->anten_en = v;
        if (2 * v + 1 >
            50)  // kapalı anahtarın savağı anten geriliminin iki katına çıkar (simulasyon/verici.py), BSS138'in sınırı 50 V
            kart_hata(k, "antende %.0f V: kapali anahtar %.0f V goruyor, sinir 50", v, 2 * v);
    }
    return cabs(y.il) * k->an.A[0][e];
}

// ---------------------------------------------------------------- bir bacak değişti: analog devrenin yeni halini zamanıyla yaz
static uint32_t tim3(const kart *k, int a) { return k->apb1[(0x400 + a) >> 2]; }

static bool af(const kart *k, int p, int n, int f) {
    return (k->ahb2[(p * 0x400) >> 2] >> (2 * n) & 3) == 2 &&
           (k->ahb2[(p * 0x400 + (n < 8 ? 0x20 : 0x24)) >> 2] >> (4 * (n & 7)) & 15) == (uint32_t)f;
}

void devre_degisti(kart *k) {
    if (!k->an.tablo)
        return;
    struct tablo *t = TAB(k);
    int kod[3] = {0, 0, 0};
    for (int e = 0; e < 3; e++)
        for (int i = 0; i < t->bit[e]; i++)
            if (ag_seviye(k, k->dv.p[t->anahtar[e][i]].n[0]) == 1)
                kod[e] |= 1 << i;
    bool tut = ag_seviye(k, ag_bul(k, "HOLD")) == 1;
    uint32_t arr = tim3(k, 0x2C), cr = tim3(k, 0), ccer = tim3(k, 0x20), ccm = tim3(k, 0x1C);
    int c3 = (int)tim3(k, 0x3C), c4 = (int)tim3(k, 0x40);
    bool say = cr & 1;
    bool test = say && (ccer >> 12 & 1) && (ccm >> 12 & 7) == 6 && c4 > 0 && c4 <= (int)arr && af(k, 1, 1, 2);
    // yayın çıkışı 74AC04'ten ters geçer: PWM'in 0 olduğu süre antende 3.3 V
    int n = say && (ccer >> 8 & 1) && (ccm >> 4 & 7) == 6 && af(k, 1, 0, 2) && c3 <= (int)arr ? (int)arr + 1 - c3 : 0;
    double f = yayin_hz(k);
    int g = (k->gecmis_n + 63) & 63;
    if (k->gecmis[g].t && kod[0] == k->kod[0] && kod[1] == k->kod[1] && kod[2] == k->kod[2] && tut == k->tut &&
        test == k->test && n == k->tx_n && fabs(f - k->gecmis[g].f) < .01)
        return;
    memcpy(k->kod, kod, sizeof kod);
    k->tut = tut;
    k->test = test;
    if (n != k->tx_n || (n && fabs(f - k->gecmis[g].f) >= .01)) {
        double m = n && !tut ? momenti(k, n, kod, 0) : 0;
        if (n && tut)
            kart_hata(k, "HOLD acikken yayin: surucu toprağa kisa devre");
        if (k->yayin_n == 4096)
            memmove(k->yayin, k->yayin + 2048, (k->yayin_n = 2048) * sizeof k->yayin[0]);
        k->yayin[k->yayin_n++] = (yayin_olay){k->t, m, f};
    }
    k->tx_n = n;
    if (n && !tut) {  // yayın: açık duran bütün X anahtarlarının ucu yüklenir, 5-60 sn'de kendi sızıntısıyla boşalır
        k->yuklu = 31 & ~kod[0];
        k->yuk_bit = k->t + (uint64_t)(lara(k, 5, 60) * TIK_HZ);
    }
    k->yuklu &= ~kod[0];  // iletime geçen anahtar yükü hemen boşaltır
    g = k->gecmis_n;
    k->gecmis[g].t = k->t;
    memcpy(k->gecmis[g].kod, kod, sizeof kod);
    k->gecmis[g].tut = tut;
    k->gecmis[g].test = test;
    k->gecmis[g].tx_n = n;
    k->gecmis[g].f = f;
    k->gecmis[g].yuklu = k->yuklu;
    k->gecmis_n = (g + 1) & 63;
}

// ---------------------------------------------------------------- ADC örnekleri
static float *GT;  // hazır gauss gürültüsü
#define GN (1 << 22)

static const int ADC_PIN[2][20] = {{-1, 0, 1, 2, 3, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
                                   {-1, 0, 1, 6, 7, -1, -1, -1, -1, -1, -1, -1, -1, 5, -1, -1, -1, 4, -1, -1}};

static double pil_ucu(const kart *k) { return k->an.pil - (k->tx_n ? .045 : .03) * k->an.pil_r; }

// Pil 3.4 V'un altına inince regülatörlerin çıkışı da onunla birlikte iner (AP2112: bu akımda yaklaşık 60 mV pay ister)
void besleme(kart *k) {
    double en = pil_ucu(k) - .06;
    k->an.vdda = k->an.vdda0 < en ? k->an.vdda0 : en;
    k->an.vdd = k->an.vdd0 < en ? k->an.vdd0 : en;
}

double adc_dc(kart *k, int a, int kan) {
    if (a == 0 && kan == 18)  // iç gerilim referansı: ortak ayarda (CCR) açılmış olmalı
        return k->adc[0x308 >> 2] >> 22 & 1 ? k->an.vref / k->an.vdda * 4096 : 0;
    int p = kan < 20 ? ADC_PIN[a][kan] : -1;
    if (p < 0)
        return 2048;
    int b = k->dv.bacak[LQ[0][p]];
    if (b == ag_bul(k, "VBATS")) {
        double r1 = 100e3, r2 = 100e3;
        for (int i = 0; i < k->dv.np; i++) {
            const parca *q = &k->dv.p[i];
            if (q->tur == 'R' && (q->n[0] == b || q->n[1] == b)) {
                int o = q->n[0] == b ? q->n[1] : q->n[0];
                (void)o;
                if (!strcmp(q->ad, "R2"))
                    r1 = q->g;
                else
                    r2 = q->g;
            }
        }
        return pil_ucu(k) * r2 / (r1 + r2) / k->an.vdda * 4096;
    }
    return 2048;
}

void adc_ornekle(kart *k, int a, uint64_t t0, int n, const int *kan, int nk, uint16_t *c) {
    if (!GT) {
        GT = malloc(GN * sizeof *GT);
        kart *z = calloc(1, sizeof *z);  // tablo her çalıştırmada aynı olsun, cihazın zarını harcamasın
        z->rs[0] = 1;
        z->rs[1] = 2;
        for (int i = 0; i < GN; i++)
            GT[i] = (float)nrm(z);
        free(z);
    }
    struct tablo *t = TAB(k);
    const uint64_t adim = 465ull * 24, ic = 100ull * 24;
    static double top[4][4096];
    double lsb = 4096 / k->an.vdda;
    int kay = (int)(-(int64_t)(t0 / 24) - k->an.adc_faz) & 3;
    kaynak q[16];
    int nq = t && k->dis_alan ? k->dis_alan(k, t0, adim, n, q) : 0;
    uint64_t bit = t0 + n * adim;
    // paketin içindeki durum değişiklikleri: her parça kendi ayarıyla üretilir
    int sinir[66], hal[66], ns = 0;
    int son = (k->gecmis_n + 63) & 63, ilk = -1;
    for (int i = 0; i < 64; i++) {
        int g = (k->gecmis_n + i) & 63;
        if (k->gecmis[g].t && k->gecmis[g].t <= t0)
            ilk = g;
    }
    if (ilk < 0)
        ilk = son;
    sinir[0] = 0;
    hal[0] = ilk;
    ns = 1;
    for (int g = (ilk + 1) & 63; ilk != son; g = (g + 1) & 63) {
        if (k->gecmis[g].t >= bit)
            break;
        int s = (int)((k->gecmis[g].t - t0) / adim) + 1;
        if (s > n)
            s = n;
        sinir[ns] = s;
        hal[ns++] = g;
        if (g == son)
            break;
    }
    sinir[ns] = n;
    for (int j = 0; j < nk; j++) {
        int p = kan[j] < 20 ? ADC_PIN[a][kan[j]] : -1, e = t && p >= 0 ? t->eksen[p] : -1;
        double *w = top[j];
        const float *g = GT + (int)(rst(k) * (GN - 4096));
        double orta = e >= 0 ? k->an.orta[e][a] : 2048;
        for (int b = 0; b < ns; b++) {
            const __typeof__(k->gecmis[0]) *h = &k->gecmis[hal[b]];
            int s0 = sinir[b], s1 = sinir[b + 1];
            double sg = k->an.adc_gur * lsb;
            if (e >= 0 && h->tut)
                sg = sqrt(sg * sg + pow(t->a[h->kod[e]].gur[p] * sqrt(FS / 2) * lsb, 2));
            if (p < 0)
                sg = 0;
            for (int i = s0; i < s1; i++)
                w[i] = orta + sg * g[i];
            if (!t || p < 0 || s1 <= s0)
                continue;

            // bu parçadaki tonlar
            struct {
                zd z;
                double f;
                int i0, i1;
            } ton[20];

            int nt = 0;
#define TON(z0, fr, bas, bit)                                                                                          \
    do {                                                                                                               \
        ton[nt].z = (z0) * lsb;                                                                                        \
        ton[nt].f = (fr);                                                                                              \
        ton[nt].i0 = (bas);                                                                                            \
        ton[nt++].i1 = (bit);                                                                                          \
    } while (0)
            if (h->tut && e >= 0) {
                const zd *G = (e == 0 && h->yuklu && t0 < k->yuk_bit ? t->y : t->a)[h->kod[e]].hi[p];
                if (h->test)
                    TON(G[3] * 2 * k->an.vdd / M_PI, F0, s0, s1);
                for (int s = 0; s < nq; s++) {
                    zd v = 0;
                    for (int x = 0; x < 3; x++)
                        v += k->an.A[e][x] * k->an.isaret[e] * q[s].H[x];
                    v *= G[e] * I * W0 * MU0 * cexp(2 * M_PI * I * q[s].faz);
                    int i0 = q[s].bas > s0 ? q[s].bas : s0, i1 = q[s].bit < s1 ? q[s].bit : s1;
                    if (i1 > i0)
                        TON(v, q[s].f, i0, i1);
                }
            }
            if (h->tx_n && !h->tut && p == 3) {
                double V1 = 2 * k->an.vdd / M_PI * sin(M_PI * h->tx_n / 372.0);
                TON(yayin_coz(k, V1, h->kod[0]).mon, h->f, s0, s1);
            }
            double gen = 0, C = (k->an.vdda / 2 - .03) * .7258 * lsb;  // yükselteç bu genlikten sonra kırpar
            for (int m = 0; m < nt; m++)
                gen += cabs(ton[m].z);
            bool kirpar = e >= 0 && h->tut && gen > C;
            static zd zc[4096];
            if (kirpar)
                memset(zc + s0, 0, (s1 - s0) * sizeof *zc);
            for (int m = 0; m < nt; m++) {
                double f = ton[m].f, fz = f / 170e6 / 24;
                uint64_t tb = t0 + ton[m].i0 * adim + j * ic;
                double fa =
                    fmod((double)(tb % (24ull * 170000000ull)) * fz, 1.0) + floor(tb / (24.0 * 170e6)) * fmod(f, 1.0);
                zd d = ton[m].z * cexp(2 * M_PI * I * fmod(fa, 1.0)), st = cexp(2 * M_PI * I * fmod(fz * adim, 1.0)),
                   s4 = st * st * st * st;
                // Ardışık dört örneğin gecikmesi farklı, beşinci yine birincininki: dört döndürücü yan yana
                double x[4], y[4], c = creal(s4), z = cimag(s4);
                int i0 = ton[m].i0, i1 = ton[m].i1, i = i0;
                for (int g = 0; g < 4; g++, d *= st) {
                    zd q = d * cexp(2 * M_PI * I * f * adc_gecikme(kay, i0 + g) / 170e6);
                    x[g] = creal(q);
                    y[g] = cimag(q);
                }
#define DONDUR(is)                                                                                                     \
    for (; i < i1; i += 4) {                                                                                           \
        int kac = i1 - i < 4 ? i1 - i : 4;                                                                             \
        for (int g = 0; g < kac; g++)                                                                                  \
            is;                                                                                                        \
        for (int g = 0; g < 4; g++) {                                                                                  \
            double u = x[g] * c - y[g] * z;                                                                            \
            y[g] = x[g] * z + y[g] * c;                                                                                \
            x[g] = u;                                                                                                  \
        }                                                                                                              \
    }
                if (kirpar) {
                    DONDUR(zc[i + g] += x[g] + I * y[g])
                } else {
                    DONDUR(w[i + g] += x[g])
                }
#undef DONDUR
            }
            if (kirpar)
                for (int i = s0; i < s1; i++) {
                    zd u3, u5, z1 = kirp(zc[i], C, &u3, &u5);
                    w[i] += creal(z1 + u3 + u5);
                }
#undef TON
        }
    }
    for (int i = 0; i < n; i++)
        for (int j = 0; j < nk; j++) {
            double v = top[j][i];
            c[i * nk + j] = v <= 12 ? 12 : v >= 4083 ? 4083 : (uint16_t)(v + .5);
        }
}

// ---------------------------------------------------------------- incelemek için: bir cihazın analog özeti
void devre_ozet(kart *k, ozet_t *o) {
    struct tablo *t = TAB(k);
    memset(o, 0, sizeof *o);
    for (int p = 0; p < 8; p++) {
        int e = t->eksen[p];
        if (e < 0)
            continue;
        int en = 0, n = 1 << t->bit[e];
        for (int j = 0; j < n; j++)
            if (cabs(t->a[j].hi[p][3]) > cabs(t->a[en].hi[p][3]))
                en = j;
        double g = cabs(t->a[en].hi[p][e]) * W0 * MU0 * k->an.A[e][e];  // V (bacak) / (A/m)
        int y = p < 3 ? 0 : 1;
        o->kod[e] = en;
        o->uc[e] = en == 0 || en == n - 1;
        o->hassas[e][y] = g;
        o->gurultu[e][y] = t->a[en].gur[p];
        o->test[e][y] = cabs(t->a[en].hi[p][3]) * 2 * k->an.vdd / M_PI;
    }
}

double devre_anten_v(kart *k, int n, int kod, double *mon, double *akim) {
    yayin_satir y = yayin_coz(k, 2 * k->an.vdd / M_PI * sin(M_PI * n / 372.0), kod);
    if (mon)
        *mon = cabs(y.mon);
    if (akim)
        *akim = cabs(y.il);
    return cabs(y.mx);
}

double devre_test_v(kart *k, int e, int kod) {  // test sinyalinin düşük kazançlı bacaktaki genliği
    for (int p = 4; p < 7; p++)
        if (TAB(k)->eksen[p] == e)
            return cabs(TAB(k)->a[kod].hi[p][3]) * 2 * k->an.vdd / M_PI;
    return 0;
}
