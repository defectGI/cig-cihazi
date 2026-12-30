// arayuz.c — cihazın GERÇEK kodunu bilgisayarda çalıştırır. Sahte olan sadece donanım (donanim.c) ve dünya:
// karda gömülü cihazlar, yürüyen ve dönen bir arayan, gyro, tuş.  Ekranları PBM resmi olarak kaydeder.
//   make -C yazilim test
// Modüller buraya .c olarak katılıyor ki test, içlerindeki static değişkenleri de görebilsin.
#include "../src/ortak.c"
#include "../src/kullanici.c"
#include "../src/hareket.c"
#include "../src/anten_ayari.c"
#include "../src/pil.c"
#include "../src/kalibrasyon.c"
#include "../src/oz_test.c"
#include "../src/yayin.c"
#include "../src/arama.c"
#define main cihaz_main
#include "../src/main.c"
#undef main
#include <stdlib.h>
#ifndef EKRAN_KLASORU
#define EKRAN_KLASORU "/tmp"
#endif
#include "kirpma.h"
#undef I  // karmaşık birim; test/saskin.c bu adı kullanıyor
#include <setjmp.h>
#define PI2_ 6.283185307179586
static uint32_t T, bitis;
static jmp_buf cik_;
static int sw, tx_n_, kod_[3], darbe_say;
bool ses_kirletir;
static uint32_t darbe_t, en_ara;
static float pv = 4.35f;
static bool tus_, hareketli = true, antenyok, calisiyor;
// güç: hangi blok kaç ms açık kaldı.  yanlis_is: işlemci yavaşken çalışmayan bir şey kullanıldı mı
static bool yavas_, yuks, ekran_a = true, adc_a;
static uint32_t yavas_ms, yuks_ms, ekran_ms, adc_ms, yayin_ms;
static int yanlis_is;
// ses: aralarında 3 sn'den az boşluk olan bip'ler tek uyarı sayılır
static int uyari_say, pil_say[5];
static uint32_t son_ses, uyari_bas, uyari_en_sik, uyari_en_uzun;
static float (*pil_egri)(void);

// ---- dünya:  gömülü cihazlar (metre) ve arayan
typedef struct {
    double x, y, z, yon, egim, kay, T, L, faz;
} gomulu;

static gomulu G[6];
static int NG;
static double ax, ay, bas_, donme;  // arayanın yeri, baktığı yön (derece, sola +), dönme hızı (°/s)
static double yuk_, burun_,
    yan_;  // cihazın karın üstündeki yüksekliği (m), burnu yukarı ve yana yatıklığı (derece): test/saskin.c kullanır
static int son_hz;  // buzzer'ın en son çaldığı ses

// Cihazın üç ekseninin dünyadaki yönü: 0 öne (X), 1 sağa (Y), 2 kapaktan yukarı (Z)
static void eksenler(double e[3][3]) {
    double b = bas_ * PI2_ / 360, p = burun_ * PI2_ / 360, q = yan_ * PI2_ / 360;
    double sag[3] = {sin(b), -cos(b), 0}, ust[3] = {-sin(p) * cos(b), -sin(p) * sin(b), cos(p)};
    e[0][0] = cos(p) * cos(b);
    e[0][1] = cos(p) * sin(b);
    e[0][2] = sin(p);
    for (int i = 0; i < 3; i++) {
        e[1][i] = sag[i] * cos(q) + ust[i] * sin(q);
        e[2][i] = ust[i] * cos(q) - sag[i] * sin(q);
    }
}

static double rnd(void) {
    double u = (rand() + 1.0) / (RAND_MAX + 2.0), v = (rand() + 1.0) / (RAND_MAX + 2.0);
    return sqrt(-2 * log(u)) * cos(PI2_ * v);
}

static double ara(double a, double b) { return a + (b - a) * rand() / (double)RAND_MAX; }

static gomulu bizimki(double x, double y, double z, int no) {
    return (gomulu){x,
                    y,
                    z,
                    ara(0, 360),
                    ara(-60, 60),
                    cihaz_frekans(no) + TASIYICI_FARK + ara(-4, 4),
                    cihaz_periyot(no) / 1000.0,
                    .1,
                    ara(0, 1)};
}

static gomulu yabanci(double x, double y, double z) {
    return (gomulu){x, y, z, ara(0, 360), ara(-60, 60), ara(-60, 60), ara(.8, 1.25), ara(.07, .12), ara(0, 1)};
}

static double sa;  // dünyanın saati (s)
static float atlanan;  // örnekleme dururken geçen paket

static void dunya(void) {  // 1 ms'lik I/Q paketi üret ve dsp.c'ye ver
    sa += 1 / BLOK_HZ;
    const double GN[3] = {13.8e-9, 20.7e-9, 17.8e-9}, K = 2 * (BLOK_ORNEK / 4) / ADC_VOLT,
                 kok = sqrt(2 * (BLOK_ORNEK / 4)), H5 = TX_MOMENT / (PI2_ * 125);
    double re[3] = {0}, im[3] = {0}, gen[3] = {0}, ek[3][3];
    eksenler(ek);
    int doy_ = 0;
    for (int k = 0; k < NG; k++) {
        gomulu *g = &G[k];
        if (fmod(sa - g->faz + 1000 * g->T, g->T) >= g->L)
            continue;
        double d[3] = {ax - g->x, ay - g->y, -g->z - yuk_}, r = sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]),
               y = g->yon * PI2_ / 360, e = g->egim * PI2_ / 360, m[3] = {cos(e) * cos(y), cos(e) * sin(y), sin(e)},
               md = (m[0] * d[0] + m[1] * d[1] + m[2] * d[2]) / r, B[3];
        for (int i = 0; i < 3; i++)
            B[i] = TX_MOMENT / (2 * PI2_ * r * r * r) * (3 * md * d[i] / r - m[i]);
        double V[3], KV[3] = {KAL_X, KAL_Y, KAL_Z};
        for (int i = 0; i < 3; i++)
            V[i] = (B[0] * ek[i][0] + B[1] * ek[i][1] + B[2] * ek[i][2]) / H5 * KV[i];
        for (int i = 0; i < 3; i++) {
            double f = PI2_ * (fmod(g->kay * sa, 1) + TASIYICI_HZ * i * SIRA_GECIKME_S) + k;
            re[i] += V[i] * cos(f);
            im[i] += V[i] * sin(f);
            gen[i] += fabs(V[i]);
        }
    }
    paket_t hi, lo;
    for (int i = 0; i < 3; i++)
        if (gen[i] * KAZANC_HI > DOYMA * ADC_VOLT)
            doy_ = 1;
    for (int i = 0; i < 3; i++) {
        double nh = GN[i] * sqrt(ORNEK_HZ / 2) * KAZANC_HI / ADC_VOLT * kok, nl = 0.8 * kok;
        double complex x = re[i] + _Complex_I * im[i], zh = iq_kusuru(x * KAZANC_HI) * K,
                       zl = iq_kusuru(x * KAZANC_LO) * K;
        hi.t[i][0] = lround(creal(zh) + nh * rnd());
        hi.t[i][1] = lround(cimag(zh) + nh * rnd());
        lo.t[i][0] = lround(creal(zl) + nl * rnd());
        lo.t[i][1] = lround(cimag(zl) + nl * rnd());
        for (int j = 0; j < 2; j++) {
            hi.r[i][j] = hi.t[i][j] / 2;
            lo.r[i][j] = lo.t[i][j] / 2;
        }
    }
    static unsigned paket_no;
    if (dsp_ekle(&hi, &lo, doy_,
                 paket_no++ % 16 < 5))  // gerçek kartta da paketlerin üçte biri kendi işimizle çakışıyor
        dsp_pencere();
}

static void (*yuruyen)(void);

static void adim(void) {
    T++;
    yavas_ms += yavas_;
    yuks_ms += yuks;
    ekran_ms += ekran_a;
    adc_ms += adc_a;
    yayin_ms += tx_n_ > 0;
    bas_ += donme * 0.001;
    if (calisiyor)
        dunya();
    else {
        sa += 1 / BLOK_HZ;
        atlanan++;
    }
    if (yuruyen && T % 50 == 0)
        yuruyen();
    if (T >= bitis)
        longjmp(cik_, 1);
}

// ---- sahte donanım
void pc_uyu(void) { adim(); }

uint32_t ms(void) { return T; }

void bekle(uint32_t m) {
    while (m--)
        adim();
}

bool hw_baslat(void) { return true; }

void nobetci_baslat(void) {}

void yeniden_baslat(void) {}

void tx_guc(int n) {
    yanlis_is += yavas_;
    if (n > 0 && !tx_n_) {
        darbe_say++;
        if (T - darbe_t > en_ara && darbe_t)
            en_ara = T - darbe_t;
        darbe_t = T;
    }
    tx_n_ = n;
}

void tx_frekans(int h_) { (void)h_; }

void tx_frekans_sabit(void) {}

void test_sinyali(bool a) { (void)a; }

void anten_alici(bool a) { yuks = a; }

void guc_tasarruf(bool a) { yavas_ = a; }

void kod_yaz(int x, int y, int z) {
    kod_[0] = x;
    kod_[1] = y;
    kod_[2] = z;
}

void adc_baslat(adc_mod_t m) {
    yanlis_is += yavas_;
    adc_a = true;
    dsp_devam(m == ADC_ARAMA ? atlanan : 0);
    if (m == ADC_ARAMA)
        atlanan = 0;
    calisiyor = m == ADC_ARAMA;
}

void adc_durdur(void) { calisiyor = adc_a = false; }

void adc_ortala(int n, float lo[3][2], float *mon) {
    bekle(n);
    static const float AL_[3] = {AL_X, AL_Y, AL_Z}, KAL_[3] = {KAL_X, KAL_Y, KAL_Z};
    float H5 = TX_MOMENT / (6.2831853f * 125), f = 0;
    for (int e = 2; e >= 0; e--) {  // test sinyali: her anten 13. kodda tam ayarlı ve hassasiyeti KAL_X/Y/Z
        f = antenyok ? 0.01f : 1.0f / (1 + 0.1f * (kod_[e] - 13) * (kod_[e] - 13));
        if (lo) {
            lo[e][0] =
                KAL_[e] * TEST_AKIMI / (1.2566e-6f * AL_[e] * H5) * f * cosf(e * PI2_ * TASIYICI_HZ * SIRA_GECIKME_S);
            lo[e][1] =
                KAL_[e] * TEST_AKIMI / (1.2566e-6f * AL_[e] * H5) * f * sinf(e * PI2_ * TASIYICI_HZ * SIRA_GECIKME_S);
        }
    }
    if (mon)
        *mon = tx_n_ * 1.05f * f * MON_ORAN;
}

int vericiler(verici_t l[EN_COK_VERICI]) { return dsp_vericiler(l); }

void isaretle(int no, bool i) { dsp_isaretle(no, i); }

void listeyi_unut(void) { dsp_sifirla(); }

float pil_volt(void) {
    yanlis_is += yavas_;
    return pil_egri ? pil_egri() : pv;
}

void buzzer(int f) {
    if (!f)
        return;
    son_hz = f;
    yanlis_is += yavas_;
    if (T - son_ses > 3000) {
        if (uyari_say && T - uyari_bas < uyari_en_sik)
            uyari_en_sik = T - uyari_bas;
        uyari_say++;
        pil_say[pil_durum]++;
        uyari_bas = T;
    }
    son_ses = T;
    if (T - uyari_bas > uyari_en_uzun)
        uyari_en_uzun = T - uyari_bas;
}

void led(bool y) { (void)y; }

bool sw_arama(void) { return sw; }

bool tus(void) { return tus_; }

bool i2c_yaz(uint8_t a, const uint8_t *v, int n) {
    (void)a;
    (void)v;
    (void)n;
    return true;
}

bool imu_baslat(void) { return true; }

void imu_gyro(bool a) { (void)a; }

// 0.4 °/s: gyro'nun sabit hatası, kod bunu öğrenmeli
bool imu_oku(imu_t *o) {
    float s = hareketli ? 0.04f * (float)rnd() : 0;
    double e[3][3];
    eksenler(e);
    *o = (imu_t){{(float)e[0][2] + s, (float)e[1][2] + s, (float)e[2][2] + s},
                 {(float)(donme * e[0][2]) + 0.3f, (float)(donme * e[1][2]) - 0.2f, (float)(donme * e[2][2]) + 0.4f}};
    return true;
}

uint32_t cip_no(void) { return 6; }

bool ayar_oku(ayar_t *k) {
    (void)k;
    return false;
}

bool ayar_yaz(const ayar_t *k) {
    (void)k;
    return true;
}

static int dfu_say;

void dfu_atla(void) { dfu_say++; }

bool ekran_baslat(void) { return true; }

void ekran_saat(int kod) {}

void ekran_ac(bool a) {
    yanlis_is += yavas_;
    ekran_a = a;
}

void ekran_gonder(void) {
    yanlis_is += yavas_;
    bekle(24);  // gerçekte 24 ms sürüyor
}

static void kaydet(const char *n) {
    char ad[256];
    snprintf(ad, sizeof ad, EKRAN_KLASORU "/%s.pbm", n);
    FILE *f = fopen(ad, "w");
    fprintf(f, "P1\n128 64\n");
    for (int y = 0; y < 64; y++) {
        for (int x = 0; x < 128; x++)
            fprintf(f, "%d ", ekran_bellek[x + (y >> 3) * 128] >> (y & 7) & 1);
        fputc('\n', f);
    }
    fclose(f);
}

// ---- senaryo: belirli anlarda tuşa bas
static struct {
    uint32_t t;
    int sure;
} B[12];

static int nb;
static uint32_t t0_;

static void parmak(void) {
    tus_ = false;
    for (int i = 0; i < nb; i++)
        if (T - t0_ >= B[i].t && T - t0_ < B[i].t + (uint32_t)B[i].sure)
            tus_ = true;
}

static void uzaklas(void) {  // oku izleyen kişi ters yöne yürüyor
    if (T - t0_ > 6000)
        ay = -.0012 * (T - t0_ - 6000);
}

static void kos(const char *n, uint32_t sure) {
    t0_ = T;
    bitis = T + sure;
    ilk_acilis = true;
    yavas_ = false;
    if (!setjmp(cik_))
        cihaz_main();
    tus_ = false;
    if (n) {
        kaydet(n);
        printf("  %-12s t=%7.1f s  darbe %d\n", n, T / 1000.0, darbe_say);
    }
}

static void bas(uint32_t t, int sure) {
    if (!t) {
        nb = 0;
        return;
    }
    B[nb].t = t;
    B[nb++].sure = sure;
}

// ---- sanal arayan: ekrandaki oka göre döner ve yürür, 3 m altında en küçük sayıyı arar, bulunca İŞARETLE'ye basar
static int bulunan, yanlis;
static double hiz, en_iyi, ix, iy;
static uint32_t bas_t, bulma_t[6], bekle_t;
static bool alindi[6];
static int faz;

static void arayan(void) {
    tus_ = T < bas_t || (bas_t && T > bas_t + 300 && T < bas_t + 1300);  // kısa bas, sonra "BULDUN MU?" için basılı tut
    double dt = 0.05;
    if (T < bekle_t) {
        hiz = donme = 0;
        return;
    }
    if (!h.no || T / 1000 < 3) {
        // sinyal yok: zikzak
        faz = 0;
        double hedef = 90 + (((int)(ay / 12)) & 1 ? 55 : -55);
        static uint32_t ice;  // alanın dışına çıkınca 20 saniye ortaya doğru yürü, yoksa köşede gidip gelir
        if (T + 60000 < ice)
            ice = 0;  // yeni sahne
        if (ay > 58 || ay < -5 || fabs(ax) > 28)
            ice = T + 20000;
        if (T < ice)
            hedef = atan2(30 - ay, -ax) * 57.3;
        donme = fmax(-60, fmin(60, sar(hedef - bas_) * 2));
        hiz = 1.0;
    } else if (h.r > INCE_MESAFE) {
        faz = 0;
        double a = -ok_acisi();
        donme = fmax(-80, fmin(80, a * 2));
        hiz = fabs(a) > 60 ? 0.2 : h.r > 10 ? 1.4 : 0.8;
        en_iyi = 99;
    } else {  // ince arama: yönünü değiştirmeden ileri, sonra yana; en küçük sayıda dur
        donme = 0;
        if (h.r < en_iyi - 0.03) {
            en_iyi = h.r;
            ix = ax;
            iy = ay;
        }
        static uint32_t ft;
        if (faz == 0) {
            faz = 1;
            ft = T;
            en_iyi = h.r;
            ix = ax;
            iy = ay;
        }
        double b = bas_ * PI2_ / 360, yx[5] = {0, cos(b), -cos(b), sin(b), -sin(b)},
               yy[5] = {0, sin(b), -sin(b), -cos(b), cos(b)};
        hiz = 0;
        if (T - ft > 4000) {
            ax = ix;
            ay = iy;
            static double onceki_tur;
            if (++faz > 9 && onceki_tur - en_iyi > 0.08) {
                // haç taramayı iyileşme durana kadar tekrarla
                onceki_tur = en_iyi;
                faz = 1;
                ft = T;
                return;
            }
            if (faz > 9) {
                onceki_tur = 99;
                faz = 0;
                bas_t = T + 100;
                bekle_t = T + 2500;
                int k = -1;
                double e = 9e9;
                for (int i = 0; i < NG; i++) {
                    double d = hypot(ax - G[i].x, ay - G[i].y);
                    if (d < e) {
                        e = d;
                        k = i;
                    }
                }
                if (e < 2.0 && !alindi[k]) {
                    alindi[k] = true;
                    bulma_t[bulunan++] = T;
                } else {
                    yanlis++;
                    if (getenv("ACIK"))
                        printf("      bosa: en yakini %.1f m yatayda, ekran %.1f, alindi %d, no %d\n", e, h.r,
                               k >= 0 ? alindi[k] : -1, h.no);
                }
                en_iyi = 99;
                return;
            }
            ft = T;
        }
        int y = (faz - 1) % 4 + 1;
        double v = faz <= 4 ? 0.45 : 0.2;
        ax += yx[y] * v * dt;
        ay += yy[y] * v * dt;
        return;
    }
    ax += hiz * dt * cos(bas_ * PI2_ / 360);
    ay += hiz * dt * sin(bas_ * PI2_ / 360);
}

// ---- güç ve pil senaryoları: açılıştaki sesler ve ekran sayılmasın diye ölçüm 60. saniyede başlar
static uint32_t egri_t0, olcum_t;

static void olcumu_baslat(void) {
    if (T - t0_ >= 60000 || T - t0_ < 59950)
        return;
    olcum_t = T;
    yavas_ms = yuks_ms = ekran_ms = adc_ms = yayin_ms = 0;
    uyari_say = yanlis_is = 0;
    uyari_en_sik = 0xffffffff;
    uyari_en_uzun = 0;
    son_ses = uyari_bas = T;
    memset(pil_say, 0, sizeof pil_say);
}

static float egri_duz(void) { return 4.2f - 1.15f * (T - egri_t0) / (40 * 3600e3f); }

static float egri_titrek(void) { return egri_duz() + 0.08f * sinf((T - egri_t0) / 90e3f); }

#ifndef SASKIN  // test/saskin.c bu dosyayı kendi içine alır, kendi main'ini yazar
int main(void) {
    dsp_hazirla();
    srand(3);
    puts("1) Ekranlar");
    sw = 0;
    bitis = 0;
    kos("acilis", 900);
    kos("yayin_test", 4500);
    kos("yayin", 15000);
    pv = 3.6f;
    kos("pil", 14600);
    pv = 4.35f;
    antenyok = true;
    kos("anten", 22000);
    antenyok = false;
    bas(0, 0);
    yuruyen = parmak;
    bas(3500, 100);
    NG = 1;
    ax = ay = 0;
    bas_ = 90;
    G[0] = bizimki(0, 1.0, 0, 3);
    G[0].yon = 90;
    G[0].egim = 0;
    kos("grup", 14000);
    bas(0, 0);
    bas(9000, 900);
    kos("menu_yayin", 11000);
    bas(11000, 100);
    bas(12000, 900);
    kos("bekleme", 16000);
    bas(0, 0);
    bas(9000, 900);
    for (int i = 0; i < 3; i++)
        bas(11000 + 500 * i, 100);
    bas(13000, 900);
    NG = 0;
    kos("oz_test_1", 24000);
    bas(25000, 100);
    kos("oz_test_2", 26000);
    sw = 1;
    bas(0, 0);
    NG = 0;
    kos("arama_yok", 9000);
    NG = 3;
    G[0] = bizimki(-6, 12, .8, 3);
    G[1] = yabanci(9, 14, 1);
    G[2] = bizimki(2, 22, 1, 5);
    kos("arama_3", 14000);
    bas(9000, 900);
    kos("menu_arama", 11000);
    bas(11000, 100);
    bas(12500, 900);
    kos("tarama", 16500);
    bas(0, 0);
    G[0] = bizimki(.5, 1.0, .6, 3);
    kos("ince", 14000);
    bas(12000, 100);
    kos("buldun_mu", 12700);
    bas(12800, 900);
    kos("isaretlendi", 13900);
    kos("isaret_sonrasi", 18000);
    bas(0, 0);
    NG = 1;
    G[0] = bizimki(0, 24, 1, 3);
    yuruyen = uzaklas;
    kos("geri_don", 34000);
    yuruyen = parmak;
    ax = ay = 0;
    NG = 0;
    hareketli = false;
    int d0 = darbe_say;
    kos("hareketsiz", 131000);
    kos("geri_yayin", 160000);
    printf("  hareketsizlikten sonra atilan darbe: %d\n", darbe_say - d0);
    hareketli = true;
    puts("1b) Tus takili kalirsa");
    {
        yuruyen = parmak;
        NG = 0;

        struct {
            const char *ad;
            int sw, hareketli;
            uint32_t bas, sure, bas2, toplam;
        } D[] = {{"yayindayken 20. sn'den sonra hep basili", 0, 1, 20000, 1000000, 0, 180000},
                 {"cihaz tus basili aciliyor, hic birakilmiyor", 0, 1, 1, 1000000, 0, 60000},
                 {"aramada hareketsiz, 60. sn'den sonra basili", 1, 0, 60000, 1000000, 0, 300000},
                 {"basili ac, birak, tekrar bas (USB yukleme)", 0, 1, 1, 1500, 3000, 8000}};

        for (int i = 0; i < 4; i++) {
            bas(0, 0);
            bas(D[i].bas, (int)D[i].sure);
            if (D[i].bas2)
                bas(D[i].bas2, 300);
            sw = D[i].sw;
            hareketli = D[i].hareketli;
            basti = 0;
            uzun = false;
            dfu_say = 0;
            int d = darbe_say;
            darbe_t = 0;
            en_ara = 0;
            kos(0, D[i].toplam);
            printf("  %-46s darbe %3d, en uzun ara %.1f sn, son darbeden beri %.1f sn, yukleme modu %d\n", D[i].ad,
                   darbe_say - d, en_ara / 1000.0, darbe_t ? (T - darbe_t) / 1000.0 : -1, dfu_say);
        }
        bas(0, 0);
        hareketli = true;
        sw = 1;
    }
    puts("1c) Guc: yayinda hangi blok zamanin yuzde kaci acik  (ekran kapandiktan sonra 10 dakika)");
    {
        yuruyen = olcumu_baslat;
        NG = 0;
        sw = 0;
        kos(0, 660000);
        double s = T - olcum_t;
        printf("  yavas saat %%%.1f, yayin %%%.1f, ADC %%%.1f, yukseltec %%%.2f, ekran %%%.1f, yavasken yanlis is %d\n",
               100 * yavas_ms / s, 100 * yayin_ms / s, 100 * adc_ms / s, 100 * yuks_ms / s, 100 * ekran_ms / s,
               yanlis_is);
    }
    puts("1d) Pil 40 saatte 4.2 V'tan 3.05 V'a iniyor, tusa hic basilmiyor: kac kere oter?");
    for (int d = 0; d < 2; d++) {
        pil_egri = d ? egri_titrek : egri_duz;
        egri_t0 = T;
        kos(0, 40u * 3600000u);
        printf("  %-28s azaldi %d, bitiyor %d, son %d uyari | en sik %.0f dakikada bir, en uzunu %.1f sn, yavasken "
               "yanlis is %d\n",
               d ? "sinirda gidip gelen (soguk)" : "duzgun dusus", pil_say[PIL_AZALDI], pil_say[PIL_BITIYOR],
               pil_say[PIL_SON], uyari_en_sik / 60000.0, uyari_en_uzun / 1000.0, yanlis_is);
    }
    pil_egri = 0;
    puts("1e) Kol yanlislikla ARA'da, yuruyor, etrafta cihaz yok, 21 dakika");
    {
        sw = 1;
        kos("ara_hatirlatma", 21 * 60000);
        printf("  hatirlatma %d kere\n", uyari_say);
    }
    yuruyen = 0;
    puts("2) Ok, darbeler arasinda gyro ile dogru kaliyor mu?  (hedef 12 m, arayan 40 derece/sn donuyor)");
    {
        yuruyen = 0;
        NG = 1;
        ax = ay = 0;
        bas_ = 60;
        G[0] = yabanci(0, 12, 0);
        G[0].yon = 90;
        G[0].egim = 0;
        donme = 0;
        bitis = 0;
        double en = 0, top = 0;
        int n = 0;
        t0_ = T;
        bitis = T + 12000;
        if (!setjmp(cik_))
            cihaz_main();
        donme = 40;
        for (int i = 0; i < 25; i++) {
            bitis = T + 40;
            double g = sar((float)(-(90 - bas_)));
            double e_ = fabs(sar((float)(ok_acisi() - g)));
            if (i) {
                top += e_;
                n++;
                if (e_ > en)
                    en = e_;
            }
            if (!setjmp(cik_)) {
                for (;;) {
                    hareket_oku();
                    pc_uyu();
                }
            }
        }
        donme = 0;
        printf("  1 saniyede 40 derece donerken ortalama hata %.1f, en cok %.1f derece\n", top / n, en);
    }
    puts("2b) Numara tanima: 2 bizim + 1 yabanci cihaz, 5-25 m, 20 sn, 200 sahne");
    {
        yuruyen = 0;
        donme = 0;
        int dogru_ = 0, yanlis_ = 0, bilinmez = 0, yab = 0, ny = 0;
        for (int d = 0; d < 200; d++) {
            srand(5000 + d);
            NG = 3;
            int a1 = 1 + rand() % 12, a2 = 1 + (a1 + rand() % 10) % 12;
            if (a2 == a1)
                a2 = a1 % 12 + 1;
            ax = ay = 0;
            bas_ = 90;
            int no[3] = {a1, a2, 0};
            for (int k = 0; k < 3; k++) {
                double r = ara(5, 25), y = ara(0, 6.28);
                G[k] = k < 2 ? bizimki(r * cos(y), r * sin(y), .5, no[k]) : yabanci(r * cos(y), r * sin(y), .5);
            }
            dsp_sifirla();
            for (int i = 0; i < 20000; i++)
                dunya();
            verici_t l[8];
            int n = dsp_vericiler(l);
            for (int k = 0; k < 3; k++) {
                int en = -1;
                double e = 9e9;
                for (int i = 0; i < n; i++) {
                    double q = fabs(l[i].periyot_ms - G[k].T * 1000) + fabs(l[i].f_hz - G[k].kay);
                    if (q < e) {
                        e = q;
                        en = i;
                    }
                }
                if (e > 12)
                    continue;
                int b = kim(&l[en]);
                if (k == 2) {
                    ny++;
                    yab += b != 0;
                } else if (b == no[k])
                    dogru_++;
                else if (b)
                    yanlis_++;
                else
                    bilinmez++;
            }
        }
        printf("  bizimkiler: dogru numara %d, yanlis numara %d, '?' %d  |  yabanciya numara verilen %d/%d\n", dogru_,
               yanlis_, bilinmez, yab, ny);
    }
    puts("3) Sanal arama: 60 x 60 m alanda gomulu cihazlar, 1 m derin, arayan oku takip ediyor");
    for (int nq = getenv("NQ") ? atoi(getenv("NQ")) : 1; nq <= 4; nq++) {
        int tam = 0, yl = 0, ntop = 0;
        double ilk = 0, son = 0;
        int S = getenv("SAHNE") ? atoi(getenv("SAHNE")) : 20;
        for (int d = 0; d < S; d++) {
            srand(100 * nq + d);
            NG = nq;
            for (int k = 0; k < nq; k++) {
                double x = ara(-20, 20), y = ara(12, 50);
                G[k] = k & 1 ? yabanci(x, y, ara(.5, 1.5)) : bizimki(x, y, ara(.5, 1.5), 1 + k * 2 + d % 5);
            }
            ax = 0;
            ay = 0;
            bas_ = 90;
            donme = 0;
            bulunan = yanlis = 0;
            memset(alindi, 0, sizeof alindi);
            bas_t = bekle_t = 0;
            faz = 0;
            yuruyen = arayan;
            sw = 1;
            ilk_acilis = false;
            uint32_t b0 = T;
            for (int s = 0; s < 1; s++) {
                bitis = T + 600000;
                t0_ = T;
                if (!setjmp(cik_))
                    cihaz_main();
            }
            if (bulunan < nq && getenv("ACIK")) {
                printf("      eksik sahne %d: arayan (%.0f, %.0f) yon %.0f, h.no %d r %.1f ince %d faz %d\n", d, ax, ay,
                       bas_, h.no, h.r, h.ince, faz);
                for (int k = 0; k < nq; k++)
                    printf("          cihaz (%.0f, %.0f, %.1f) egim %.0f alindi %d\n", G[k].x, G[k].y, G[k].z,
                           G[k].egim, alindi[k]);
            }
            if (bulunan == nq) {
                tam++;
                ilk += (bulma_t[0] - b0) / 1000.0;
                son += (bulma_t[nq - 1] - b0) / 1000.0;
            }
            ntop += bulunan;
            yl += yanlis;
        }
        printf("  %d cihaz: %d/%d sahnede hepsi bulundu (10 dk icinde), toplam %d/%d cihaz | ilki ort. %.0f sn, "
               "sonuncusu %.0f sn | bosa isaretleme %d\n",
               nq, tam, S, ntop, S * nq, tam ? ilk / tam : 0, tam ? son / tam : 0, yl);
    }
    return 0;
}
#endif
