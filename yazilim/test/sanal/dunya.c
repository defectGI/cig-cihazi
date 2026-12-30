// dunya.c — bkz. dunya.h
#include "dunya.h"
#include <math.h>
#include <string.h>

#define F0 (170e6 / 372)
#define DR (M_PI / 180)

void yonelt(cisim *c, double b, double e, double y) {
    double cb = cos(b * DR), sb = sin(b * DR), ce = cos(e * DR), se = sin(e * DR), cy = cos(y * DR), sy = sin(y * DR);
    double x[3] = {sb * ce, cb * ce, se};  // ön
    double s0[3] = {cb, -sb, 0};  // sağ (yatıksız)
    double u0[3] = {s0[1] * x[2] - s0[2] * x[1], s0[2] * x[0] - s0[0] * x[2], s0[0] * x[1] - s0[1] * x[0]};
    for (int i = 0; i < 3; i++) {
        c->ek[0][i] = x[i];
        c->ek[1][i] = cy * s0[i] - sy * u0[i];
        c->ek[2][i] = sy * s0[i] + cy * u0[i];
    }
}

static double ic(const double a[3], const double b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

static void alan(const cisim *v, const cisim *a, double M,
                 double H[3]) {  // v'nin yayını a'nın eksenlerinde ne kadar (A/m)
    double r[3], n = 0, m[3], h[3];
    for (int i = 0; i < 3; i++) {
        r[i] = a->yer[i] - v->yer[i];
        n += r[i] * r[i];
    }
    n = sqrt(n);
    if (n < .2)
        n = .2;
    for (int i = 0; i < 3; i++) {
        r[i] /= n;
        m[i] = M * v->ek[0][i];
    }
    double mn = ic(m, r), kat = 1 / (4 * M_PI * n * n * n);
    for (int i = 0; i < 3; i++)
        h[i] = kat * (3 * mn * r[i] - m[i]);
    for (int i = 0; i < 3; i++)
        H[i] = ic(h, a->ek[i]);
}

void gercek(const dunya *d, int ia, int iv, double *mes, double *yon) {
    double H[3];
    const cisim *v = &d->c[iv];
    double M = v->mom;
    if (v->k) {
        M = 0;
        for (int i = v->k->yayin_n - 1; i >= 0 && M == 0; i--)
            M = v->k->yayin[i].mom;
    }
    alan(v, &d->c[ia], M, H);
    double h = sqrt(ic(H, H));
    *mes = 5 * cbrt(.009 / (2 * M_PI * 125) / h);
    double a = atan2(H[1], H[0]) / DR;
    *yon = a > 90 ? a - 180 : a < -90 ? a + 180 : a;
}

static int ekle(kaynak *q, int nq, double f, double faz, const double H[3], int b, int s) {
    if (nq >= 16 || s <= b)
        return nq;
    q[nq].f = f;
    q[nq].faz = faz;
    for (int i = 0; i < 3; i++)
        q[nq].H[i] = H[i];
    q[nq].bas = b;
    q[nq].bit = s;
    return nq + 1;
}

// Ekranın hışırtısı şu anki iç saatte 457 kHz'e ne kadar düşüyor (0..1).  Her kod saati yaklaşık %4 değiştirir (D5h)
static double ekran_payi(const kart *k) {
    if (k->pz.ekran_hz <= 0)
        return 1;
    double satir = k->pz.ekran_hz * (1 + .04 * ((k->ekran.saat >> 4) - 8)) / 54, d = F0 / satir;
    d = (d - floor(d + .5)) * satir / 600;
    return exp(-d * d);
}

static int alan_ver(kart *k, uint64_t t0, uint64_t adim, int n, kaynak *q) {
    dunya *d = k->dunya;
    const cisim *a = &d->c[k->kim];
    uint64_t t1 = t0 + n * adim;
    int nq = 0;
    double H[3];
    for (int i = 0; i < d->n; i++) {
        const cisim *v = &d->c[i];
        if (i == k->kim || v->sus)
            continue;
        if (v->k) {  // sanal kart: yayın olaylarından
            const kart *b = v->k;
            for (int j = b->yayin_n - 1; j >= 0; j--) {
                uint64_t s = j + 1 < b->yayin_n ? b->yayin[j + 1].t : UINT64_MAX;
                if (s <= t0)
                    break;
                if (b->yayin[j].t >= t1 || b->yayin[j].mom == 0)
                    continue;
                int x0 = b->yayin[j].t <= t0 ? 0 : (int)((b->yayin[j].t - t0) / adim),
                    x1 = s >= t1 ? n : (int)((s - t0) / adim);
                alan(v, a, b->yayin[j].mom, H);
                nq = ekle(q, nq, b->yayin[j].f * (1 + (b->an.ppm - k->an.ppm) * 1e-6), .1 * i, H, x0, x1);
            }
        } else {
            double t = t0 / TIK_HZ, dt = adim / TIK_HZ, p = floor((t - v->bas) / v->periyot);
            for (int j = 0; j < 2; j++) {  // bu pakete değen en çok iki darbe
                double b0 = v->bas + (p + j) * v->periyot - t, b1 = b0 + v->sure;
                int x0 = b0 <= 0 ? 0 : (int)(b0 / dt), x1 = b1 >= n * dt ? n : (int)(b1 / dt);
                if (b1 <= 0 || x0 >= n || t + b0 < v->bas - 1e-9)
                    continue;
                alan(v, a, v->mom, H);
                nq = ekle(q, nq, v->f * (1 - k->an.ppm * 1e-6), .1 * i, H, x0, x1);
            }
        }
    }
    for (int i = 0; i < d->nd; i++) {
        double t = t0 / TIK_HZ;
        if (t < d->d[i].t0 || t > d->d[i].t1)
            continue;
        for (int j = 0; j < 3; j++)
            H[j] = ic(d->d[i].H, a->ek[j]);
        nq = ekle(q, nq, d->d[i].f * (1 - k->an.ppm * 1e-6), .37 * i, H, 0, n);
    }
    // ---- cihazın kendi paraziti
    const parazit_t *z = &k->pz;
    if (z->kat > 0 && nq < 12) {
        uint64_t p = k->adc_yari;
        zd cpu = k->akim[p & 7] * 1e-3 * z->kat, hat = k->hat_z[p & 7] * 0.7e-3 * z->kat, g = 0;
        if (z->ekran > 0 && k->ekran.acik)
            g = ekran_payi(k) * z->ekran * sqrt(80 / 2) *
                (nrm(k) + I * nrm(k));  // 80 ms'lik pencerede z->ekran görünen hışırtı
        q[nq] = (kaynak){.f = F0, .bas = 0, .bit = n};
        for (int i = 0; i < 3; i++)
            q[nq].H[i] = cpu * z->cpu[i] + hat * z->hat[i] + g * k->son_hacim[i];
        // akım bileşenlerinin fazı paketin başına göredir; ton üreticisi t = 0'a göre
        double f0 = fmod((double)(t0 % (372ull * 24)) / (372.0 * 24), 1.0);
        q[nq++].faz = -f0 + (1.0 / 372 * 465);
        if (z->ekran_ton > 0 && k->ekran.acik) {
            for (int i = 0; i < 3; i++)
                H[i] = k->son_hacim[(i + 1) % 3] * z->ekran_ton;
            nq = ekle(q, nq, F0 + z->ekran_kay, .2, H, 0, n);
        }
        // buzzer: her periyotta 80 mA'lik bir basamak -> m'inci harmonik 80 mA / (pi m). Taşıyıcıya en yakın ikisi
        for (int j = k->ses_n - 1; j >= 0 && nq < 15; j--) {
            uint64_t s = j + 1 < k->ses_n ? k->ses[j + 1].t : UINT64_MAX;
            if (s <= t0)
                break;
            if (k->ses[j].t >= t1 || !k->ses[j].hz)
                continue;
            int x0 = k->ses[j].t <= t0 ? 0 : (int)((k->ses[j].t - t0) / adim),
                x1 = s >= t1 ? n : (int)((s - t0) / adim);
            double fb = 1e6 / k->ses[j].us, m = floor(F0 / fb);
            for (int e = 0; e < 2; e++) {
                double b = .080 / (M_PI * (m + e)) * z->kat;
                for (int i = 0; i < 3; i++)
                    H[i] = b * z->bip[i];
                nq = ekle(q, nq, (m + e) * fb, 0, H, x0, x1);
            }
        }
    }
    return nq;
}

void dunya_kur(dunya *d) { memset(d, 0, sizeof *d); }

int dunya_ekle(dunya *d, kart *k, double x, double y, double z) {
    cisim *c = &d->c[d->n];
    memset(c, 0, sizeof *c);
    c->k = k;
    c->yer[0] = x;
    c->yer[1] = y;
    c->yer[2] = z;
    yonelt(c, 0, 0, 0);
    c->mom = .009;
    c->f = 457000;
    c->periyot = 1;
    c->sure = .1;
    if (k) {
        k->dunya = d;
        k->kim = d->n;
        k->dis_alan = alan_ver;
        double n = 0;
        for (int i = 0; i < 3; i++) {
            k->son_hacim[i] = nrm(k);
            n += k->son_hacim[i] * k->son_hacim[i];
        }
        for (int i = 0; i < 3; i++)
            k->son_hacim[i] /= sqrt(n);
    }
    return d->n++;
}

void dunya_calis(dunya *d, uint64_t hedef) {
    while (d->t < hedef) {
        uint64_t s = d->t + TIK_MS / 2;
        if (s > hedef)
            s = hedef;
        for (int tur = 0; tur < 2; tur++)  // önce yayındakiler, sonra dinleyenler
            for (int i = 0; i < d->n; i++)
                if (d->c[i].k && d->c[i].k->tut == (tur == 1) && d->c[i].k->t < s)
                    kart_calis(d->c[i].k, s);
        d->t = s;
    }
}
