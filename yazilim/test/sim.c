// sim.c — bilgisayarda sanal çığ cihazı. Kartsız test:   make -C yazilim test
// Uzakta vericiler varmış gibi sinyal üretir, dsp.c'nin bulduğunu gerçeğiyle karşılaştırır.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "kirpma.h"
#include "dsp.h"
#include "ayarlar.h"
#define PI2 6.283185307179586

static double rnd(void) {
    double u = (rand() + 1.0) / (RAND_MAX + 2.0), v = (rand() + 1.0) / (RAND_MAX + 2.0);
    return sqrt(-2 * log(u)) * cos(PI2 * v);
}

static double ara(double a, double b) { return a + (b - a) * rand() / (double)RAND_MAX; }

static uint16_t hi[3 * BLOK_ORNEK], lo[3 * BLOK_ORNEK];

// Gerçek kartta her 16 paketin 4-5'i sırasında işlemci iş yapıyor; o paketler "kirli" işaretlenir ve gürültüleri daha yüksektir.
#define KIRLI(b)  ((b) % 16 < 5)
#define KIRLI_KAT 5.0

static uint16_t adc(double v) {
    int c = (int)lround(2048 + v / ADC_VOLT);
    return c < 0 ? 0 : c > 4095 ? 4095 : c;
}

// Devre simülasyonundan (ngspice) gelen giriş gürültüsü: X 13.8, Y 20.7, Z 17.8 nV/√Hz
static const double GN[3] = {13.8e-9, 20.7e-9, 17.8e-9};
static double gurultu_kat = 1;

typedef struct {
    double r, aci, yon, kay, T, L, faz, guc;
} vt;  // uzaklık, bakış açısı, vericinin eğikliği, Hz, periyot s, darbe s, başlangıç s, güç katı

static double jit[8][4000];

static void gerilim(const vt *q, double V[3]) {  // manyetik dipol alanı -> üç eksendeki gerilim
    double a = q->yon * PI2 / 360, m = TX_MOMENT * q->guc / (4 * M_PI * q->r * q->r * q->r), bx = m * 2 * cos(a),
           by = -m * sin(a), g = q->aci * PI2 / 360;
    double hx = bx * cos(g) + by * sin(g), hy = bx * sin(g) - by * cos(g), H5 = TX_MOMENT / (PI2 * 125);
    V[0] = hx / H5 * KAL_X;
    V[1] = hy / H5 * KAL_Y;
    V[2] = 0.05 * bx / H5 * KAL_Z;
}

static int acik(const vt *q, double t) {
    double c = fmod(t - q->faz + 100 * q->T, q->T);
    return c < q->L;
}

// a) Tam yol: ADC örneklerini tek tek üret (yavaş, gerçeğe en yakın)
static long n_or;

static void calis_adc(const vt *q, int nq, double sn) {
    double V[4][3];
    for (int i = 0; i < nq; i++)
        gerilim(&q[i], V[i]);
    double gl = 0.66e-3;
    for (long b = 0; b < (long)(sn * BLOK_HZ); b++) {
        for (int i = 0; i < BLOK_ORNEK; i++, n_or++) {
            double t = n_or / (double)ORNEK_HZ + adc_gecikme(1, i) / (double)SAAT_HZ;
            for (int e = 0; e < 3; e++) {
                double complex x = 0, u3, u5, y3, y5;
                for (int k = 0; k < nq; k++)
                    if (acik(&q[k], t))
                        x += V[k][e] * cexp(I * (PI2 * (TASIYICI_HZ + q[k].kay) * (t + e * SIRA_GECIKME_S) + 0.7 + k));
                double complex h = kirp(x * KAZANC_HI, KIRP_ADC, &u3, &u5), l = kirp(x * KAZANC_LO, KIRP_ADC, &y3, &y5);
                double vh = creal(h + u3 + u5) + GN[e] * gurultu_kat * sqrt(ORNEK_HZ / 2) * KAZANC_HI * rnd(),
                       vl = creal(l + y3 + y5) + gl * rnd();
                hi[3 * i + e] = adc(fmax(-1.65, fmin(1.65, vh)));
                lo[3 * i + e] = adc(fmax(-1.65, fmin(1.65, vl)));
            }
        }
        paket_t a1, a2;
        int s = dsp_iq(hi, &a1);
        dsp_iq(lo, &a2);
        if (dsp_ekle(&a1, &a2, s > DOYMA, KIRLI(b)))
            dsp_pencere();
    }
}

// b) Kısa yol: 1 ms'lik I/Q paketlerini doğrudan üret (300 kat hızlı, yüzlerce deneme için)
static double saat;

static void calis(const vt *q, int nq, double sn) {
    double V[8][3];
    for (int i = 0; i < nq; i++)
        gerilim(&q[i], V[i]);
    double K = 2 * (BLOK_ORNEK / 4) / ADC_VOLT, kok = sqrt(2 * (BLOK_ORNEK / 4));
    for (long b = 0; b < (long)(sn * BLOK_HZ); b++, saat += 1 / BLOK_HZ) {
        paket_t h, l;
        int doy = 0;
        for (int e = 0; e < 3; e++) {
            double re = 0, im = 0, gen = 0;
            for (int k = 0; k < nq; k++)
                if (acik(&q[k], saat)) {
                    double f = PI2 * (fmod(q[k].kay * saat, 1) + TASIYICI_HZ * e * SIRA_GECIKME_S) + k;
                    re += V[k][e] * cos(f);
                    im += V[k][e] * sin(f);
                    gen += fabs(V[k][e]);
                }
            if (gen * KAZANC_HI > DOYMA * ADC_VOLT)
                doy = 1;
            double nh = (KIRLI(b) ? KIRLI_KAT : 1) * GN[e] * gurultu_kat * sqrt(ORNEK_HZ / 2) * KAZANC_HI / ADC_VOLT *
                        kok,
                   nl = 0.66e-3 / ADC_VOLT * kok;
            double complex x = re + I * im, zh = iq_kusuru(x * KAZANC_HI) * K, zl = iq_kusuru(x * KAZANC_LO) * K;
            h.t[e][0] = lround(creal(zh) + nh * rnd());
            h.t[e][1] = lround(cimag(zh) + nh * rnd());
            l.t[e][0] = lround(creal(zl) + nl * rnd());
            l.t[e][1] = lround(cimag(zl) + nl * rnd());
            for (int i = 0; i < 2; i++) {  // paketin içinde sinyal sabit: rampalı toplam düz toplamın yarısı
                h.r[e][i] = h.t[e][i] / 2;
                l.r[e][i] = l.t[e][i] / 2;
            }
        }
        if (dsp_ekle(&h, &l, doy, KIRLI(b)))
            dsp_pencere();
    }
}

static kalib_t K = {{KAL_X, KAL_Y, KAL_Z}, 1};
static verici_t L[EN_COK_VERICI];

static int bolum_var(int argc, char **argv, int b) {  // "sim 5 6" sadece 5. ve 6. bölümü koşar
    for (int i = 1; i < argc; i++)
        if (atoi(argv[i]) == b)
            return 1;
    return argc < 2;
}

int main(int argc, char **argv) {
#define BOLUM(b) if (bolum_var(argc, argv, b) && (srand(b), 1))
    dsp_hazirla();
    double R[] = {0.5, 1, 2, 3, 5, 10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60};
    BOLUM(1) {
        puts("1) Mesafe (verici tam bize dönük, 50 Hz kayma, 100 ms darbe, 10 sn dinleme, tam ADC yolu)");
        for (int i = 0; i < 16; i++) {
            vt q = {R[i], 0, 0, 50, 1, .1, .3, 1};
            dsp_sifirla();
            calis_adc(&q, 1, 10);
            int n = dsp_vericiler(L);
            if (n)
                printf("  gercek %5.1f m -> %5.1f m  aci %4.0f  darbe %2d/10  snr %9.0f  kayma %5.1f Hz  sure %3.0f  "
                       "periyot %4.0f  (liste %d)\n",
                       R[i], dsp_mesafe(L[0].v, &K), dsp_aci(L[0].v, &K), L[0].darbe, L[0].snr, L[0].f_hz,
                       L[0].sure_ms * 1.00659, L[0].periyot_ms, n);
            else
                printf("  gercek %5.1f m -> bulunamadi\n", R[i]);
        }
    }

    BOLUM(2) {
        puts("2) Menzil: 10 saniye dinleyince bulma olasiligi (100 deneme, rastgele frekans/ritim)");
        for (int yan = 0; yan < 2; yan++)
            for (int i = 7; i < 16; i++) {
                int var = 0, cok = 0;
                double hata = 0;
                for (int d = 0; d < 100; d++) {
                    vt q = {R[i], yan ? ara(-90, 90) : 0, yan ? 90 : 0, ara(-75, 75), ara(.8, 1.2), .1, ara(0, 1), 1};
                    dsp_sifirla();
                    calis(&q, 1, 10);
                    int n = dsp_vericiler(L);
                    if (n) {
                        var++;
                        hata += fabs(dsp_mesafe(L[0].v, &K) / (R[i] * (yan ? 1.26 : 1)) - 1);
                    }
                    if (n > 1)
                        cok++;
                }
                printf("  %s %4.0f m: %3d%%  ort. hata %%%.0f  hayalet %d\n", yan ? "yan yatik" : "karsilikli", R[i],
                       var, var ? 100 * hata / var : 0, cok);
            }
    }

    BOLUM(3) {
        puts("3) Bos hava, 30 dakika: yanlis alarm");
        {
            int y = 0;
            dsp_sifirla();
            for (int i = 0; i < 1800; i++) {
                calis(0, 0, 1);
                int n = dsp_vericiler(L);
                y += n > 0;
            }
            printf("  yanlis gosterilen saniye: %d / 1800   (gurultu %.1f nA/m)\n", y, dsp_gurultu(&K));
        }
    }

    BOLUM(4) {
        puts("4) Yon ve egiklik (10 m)");
        for (int a = -80; a <= 80; a += 40) {
            vt q = {10, a, 0, -70, .93, .08, .1, 1};
            dsp_sifirla();
            calis(&q, 1, 4);
            dsp_vericiler(L);
            printf("  gercek %4d -> %4.0f derece (%.1f m)\n", a, dsp_aci(L[0].v, &K), dsp_mesafe(L[0].v, &K));
        }
    }

    BOLUM(5) {
        puts("5) Coklu verici: 20 sn dinleme, 200 rastgele sahne (3-25 m, farkli yonler)");
        for (int ayni = 0; ayni < 2; ayni++)
            for (int nq = 2; nq <= 4; nq++) {
                int tam = 0, eksik = 0, fazla = 0, kotu = 0, top = 0;
                double hata = 0;
                for (int d = 0; d < 200; d++) {
                    vt q[4];
                    for (int k = 0; k < nq; k++) {
                        q[k] = (vt){ara(3, 25),     ara(-90, 90),  ara(0, 90), ayni ? ara(-5, 5) : ara(-70, 70),
                                    ara(.75, 1.25), ara(.07, .12), ara(0, 1),  1};
                    }
                    dsp_sifirla();
                    calis(q, nq, 20);
                    int n = dsp_vericiler(L);
                    if (n == nq)
                        tam++;
                    else if (n < nq)
                        eksik++;
                    else
                        fazla++;
                    for (int k = 0; k < nq; k++) {
                        double V[3];
                        gerilim(&q[k], V);
                        float v[3] = {V[0], V[1], V[2]};
                        double g = dsp_mesafe(v, &K), en = 9;
                        for (int j = 0; j < n; j++) {
                            double h = fabs(dsp_mesafe(L[j].v, &K) / g - 1) + fabs(L[j].periyot_ms / 1000 - q[k].T) * 5;
                            if (h < en)
                                en = h;
                        }
                        top++;
                        if (en > .15)
                            kotu++;
                        else
                            hata += en;
                    }
                }
                printf("  %d cihaz (%s): sayi dogru %%%d, eksik %%%d, fazla %%%d | mesafe+ritim dogru %%%d\n", nq,
                       ayni ? "ayni frekans, 5 Hz icinde" : "farkli frekans", tam / 2, eksik / 2, fazla / 2,
                       100 * (top - kotu) / top);
            }
    }

    BOLUM(6) {
        puts("6) Isaretleme: 3 cihaz, en yakini isaretle, 60 sn boyunca isaret korunuyor mu? (100 sahne)");
        {
            int ok = 0, geri = 0;
            for (int d = 0; d < 100; d++) {
                vt q[3];
                for (int k = 0; k < 3; k++)
                    q[k] = (vt){k ? ara(8, 20) : ara(1.5, 4),
                                ara(-90, 90),
                                ara(0, 60),
                                ara(-60, 60),
                                ara(.9, 1.1),
                                .1,
                                ara(0, 1),
                                1};
                dsp_sifirla();
                calis(q, 3, 12);
                int n = dsp_vericiler(L);
                if (!n)
                    continue;
                int no = L[0].no;
                dsp_isaretle(no, true);
                int kotu = 0;
                for (int s = 0; s < 60; s++) {
                    calis(q, 3, 1);
                    n = dsp_vericiler(L);
                    double V[3];
                    gerilim(&q[0], V);
                    float v[3] = {V[0], V[1], V[2]};
                    double g = dsp_mesafe(v, &K);
                    for (int j = 0; j < n; j++)
                        if (!L[j].isaret && dsp_mesafe(L[j].v, &K) < g * 1.2)
                            kotu = 1;
                }
                if (kotu)
                    geri++;
                else
                    ok++;
            }
            printf("  korunan %d, geri gelen %d\n", ok, geri);
        }
    }
    return 0;
}
