// dsp.c — 457 kHz'i ham ADC sayılarından bulup "kaç cihaz var, nerede" sorusuna çeviren kısım.
//
//  ham ADC ─> dsp_iq ─> 1 ms'lik I/Q ─> 80 ms pencere + frekans taraması ─> tepeler ─> darbeler ─> cihaz listesi
//             (1)                        (2)                                 (3)        (4)         (5)
//
#include "dsp.h"
#include "ayarlar.h"
#include <math.h>
#include <string.h>

#define PI2 6.28318530718f
#define N                                                                                                              \
    80  // pencere: 80 paket ≈ 80 ms.  Uzun pencere = az gürültü, ama en kısa darbe 70 ms olduğu için fazla uzatamıyoruz
#define ADIM 16  // her 16 ms'de bir pencereyi yeniden incele
#define H    256  // dönen tampon: biten bir darbeye geri dönüp bakabilmek için pencereden uzun
#define KY   18  // frekans taraması: -18..+18 adım, adım = 993/160 = 6.2 Hz  ->  ±112 Hz (standart ±80)
#define KS   (2 * KY + 1)
#define TEPE 3  // aynı anda en fazla kaç cihazın sesini ayırmaya çalışalım

typedef struct {
    float re, im;
} kar;

typedef struct {
    int16_t re, im;
} kar16;

// Paketleri 16 bitle saklıyoruz (RAM 32 KB). Yüksek kazançta 8'e, düşükte 16'ya bölüp sığdırıyoruz.
static const int KAYDIR[2] = {3, 4};
static kar16 halka[2][3][H];  // [0: yüksek kazanç, 1: düşük][eksen][zaman]
static bool doy[H];
static volatile uint32_t sayi;  // toplam kaç paket geldi (aynı zamanda saatimiz: 1 paket ≈ 1.007 ms)
static uint32_t taban;  // tampon en son ne zaman boşaltıldı
static volatile uint32_t son_p;  // incelenecek pencerenin bittiği yer
static float cs[2 * N], sn[2 * N];  // hazır cos/sin tablosu (her seferinde hesaplamamak için)

// 1 paket -> volt (yükselteç girişinde).  I ve Q toplamı 92 dörtlüden geliyor, her biri 2A veriyor -> toplam = 184·A
#define IQ_VOLT (ADC_VOLT / (2.0f * (BLOK_ORNEK / 4)))
static const float OLCEK[2] = {8 * IQ_VOLT / KAZANC_HI, 16 * IQ_VOLT / KAZANC_LO};
static float gec_c[3], gec_s[3];  // ADC'nin eksenleri sırayla ölçmesinden gelen faz farkı

// Her eksenin gürültü gücü (V², pencere çıkışında)
static float gur[3], gur_gecmis[3][96];
static int gur_i, gur_n;
#define GUR_LO (0.75e-6f * 0.75e-6f)  // düşük kazançta gürültüyü ADC belirler, sabit
static float anlik;

static void takip_ekle(int32_t t, float f, float sure, const float v[3], float snr);
static void takip_zaman(void);
static verici_t liste[EN_COK_VERICI];
static int sonraki_no;

// Süren darbeler
typedef struct {
    bool var, bas_var, son_var;
    uint32_t ilk, son;
    float bas, bit, top_a, top_at, top_g, top_gf, guc, snr, v[3];
} darbe_t;

static darbe_t aktif[TEPE];

static struct {
    uint32_t ilk, son;
    float guc;
} biten[4];

static int biten_i;

void dsp_hazirla(void) {
    for (int i = 0; i < 2 * N; i++) {
        cs[i] = cosf(PI2 * i / (2 * N));
        sn[i] = sinf(PI2 * i / (2 * N));
    }
    for (int e = 0; e < 3; e++) {
        float f = PI2 * TASIYICI_HZ * SIRA_GECIKME_S * e;
        gec_c[e] = cosf(f);
        gec_s[e] = sinf(f);
    }
    dsp_sifirla();
}

void dsp_devam(void) {
    memset(aktif, 0, sizeof aktif);
    memset(biten, 0, sizeof biten);
    memset(doy, 0, sizeof doy);
    taban = sayi;
    gur_n = gur_i = 0;
    anlik = 0;
}

void dsp_sifirla(void) {
    memset(liste, 0, sizeof liste);
    sonraki_no = 0;
    dsp_devam();
}

// ---------------------------------------------------------------------------------------------
// 1) Ham örnek -> I/Q
//    Ardışık örnekler 90° arayla geliyor: x0 = A·cos(f), x1 = -A·sin(f), x2 = -A·cos(f), x3 = A·sin(f)
//    O zaman:  I = x0 - x2 = 2A·cos(f)      Q = x3 - x1 = 2A·sin(f)
//    Çıkarma yaptığımız için ortadaki sabit 1.65 V (ADC'de 2048) kendiliğinden yok oluyor.
//    368 örneği böyle toplayınca 92 dörtlü birikir: gürültü birbirini götürür, sinyal büyür.
// ---------------------------------------------------------------------------------------------
int dsp_iq(const uint16_t *h, int32_t iq[3][2]) {
    int32_t i0 = 0, q0 = 0, i1 = 0, q1 = 0, i2 = 0, q2 = 0;
    int en = 0, dus = 4095;
    for (int n = 0; n < BLOK_ORNEK / 4; n++, h += 12) {  // 4 zaman x 3 eksen = 12 sayı
        i0 += h[0] - h[6];
        q0 += h[9] - h[3];
        i1 += h[1] - h[7];
        q1 += h[10] - h[4];
        i2 += h[2] - h[8];
        q2 += h[11] - h[5];
        for (int j = 0; j < 12; j++) {
            if (h[j] > en)
                en = h[j];
            if (h[j] < dus)
                dus = h[j];
        }
    }
    iq[0][0] = i0;
    iq[0][1] = q0;
    iq[1][0] = i1;
    iq[1][1] = q1;
    iq[2][0] = i2;
    iq[2][1] = q2;
    int a = en - 2048, b = 2048 - dus;  // orta noktadan ne kadar uzaklaştı?
    return a > b ? a : b;  // 2048'e yakınsa yükselteç doymuş demektir
}

float dsp_genlik(const int32_t iq[2]) { return IQ_VOLT * sqrtf((float)iq[0] * iq[0] + (float)iq[1] * iq[1]); }

static int16_t sig(int32_t x, int k, bool *tasti) {  // k bit kaydır, 16 bite sığmazsa kırp
    x = (x + (1 << (k - 1))) >> k;
    if (x > 32767) {
        *tasti = true;
        return 32767;
    }
    if (x < -32767) {
        *tasti = true;
        return -32767;
    }
    return (int16_t)x;
}

bool dsp_ekle(int32_t hi[3][2], int32_t lo[3][2], bool doydu) {
    int y = sayi % H;
    bool bos = false;
    for (int e = 0; e < 3; e++) {
        halka[0][e][y].re = sig(hi[e][0], KAYDIR[0], &doydu);
        halka[0][e][y].im = sig(hi[e][1], KAYDIR[0], &doydu);
        halka[1][e][y].re = sig(lo[e][0], KAYDIR[1], &bos);
        halka[1][e][y].im = sig(lo[e][1], KAYDIR[1], &bos);
    }
    doy[y] = doydu;
    sayi++;
    if (sayi % ADIM)
        return false;
    son_p = sayi;
    return sayi - taban >= N;
}

// ---------------------------------------------------------------------------------------------
// 2) Pencereyi frekanslara ayır.   "k frekansında ne kadar sinyal var?"  (DFT'nin bir satırı)
//    Karşı cihazın kristali bizimkiyle birebir aynı değil; sinyal I/Q düzleminde yavaşça döner.
//    Dönüşü tahmin edip geri çevirirsek 80 paket aynı yöne bakar ve toplam büyür.
//    k = 4 örneği: 4 · 6.2 = 25 Hz'lik kaymayı geri alır.
// ---------------------------------------------------------------------------------------------
static kar w[3][N];  // incelenen pencerenin kopyası (volt)
static kar X[KS][3];  // sonuç: her frekans, her eksen

static void spektrum(void) {
    for (int k = -KY; k <= KY; k++) {
        int adim = k < 0 ? k + 2 * N : k;
        for (int e = 0; e < 3; e++) {
            float a = 0, b = 0;
            int t = 0;
            const kar *p = w[e];
            for (int n = 0; n < N; n++, p++) {
                a += p->re * cs[t] + p->im * sn[t];
                b += p->im * cs[t] - p->re * sn[t];
                t += adim;
                if (t >= 2 * N)
                    t -= 2 * N;
            }
            X[k + KY][e].re = a / N;
            X[k + KY][e].im = b / N;
        }
    }
}

// Üç ekseni TEK sayıda birleştir.  İki fikir var:
//   a) Her ekseni kendi gürültüsüne böl. Y anteni X'ten daha gürültülü; bölmezsek Y'nin gürültüsü X'teki zayıf sinyali boğar.
//   b) Manyetik alan tek bir çizgi boyunca salınır, yani X, Y, Z ya aynı fazdadır ya tam ters. Üç I/Q noktası
//      düzlemde orijinden geçen TEK doğrunun üstünde olmalı. O doğruyu bulup sadece onun üstündeki gücü sayarız,
//      doğruya dik olan kısım zaten gürültüdür.
//      (doğrunun açısı: en küçük kareler ->  aci = ½·atan2(2·Σre·im, Σre² - Σim²))
static float birlestir(const kar c[3], const float g[3], float *aci) {
    float a = 0, b = 0, d = 0;
    for (int e = 0; e < 3; e++) {
        a += c[e].re * c[e].re / g[e];
        d += c[e].im * c[e].im / g[e];
        b += c[e].re * c[e].im / g[e];
    }
    if (aci)
        *aci = 0.5f * atan2f(2 * b, a - d);
    return 0.5f * (a + d + sqrtf((a - d) * (a - d) + 4 * b * b));
}

// ---------------------------------------------------------------------------------------------
// 3) Tepeleri bul.  En güçlü frekansı bul, o sinyali pencereden ÇIKAR, kalanda yine en güçlüyü ara...
//    Aynı anda yayın yapan iki cihaz böyle ayrılıyor. (Frekansları en az ~12 Hz farklıysa.)
//
//    İncelik: darbe pencerenin ortasında başlamış olabilir. Sinyali pencerenin tamamından çıkarırsak boş kısma
//    olmayan bir sinyal eklemiş oluruz ve hayalet cihaz doğar. O yüzden önce darbenin pencerede nerede
//    başlayıp nerede bittiğini buluyoruz:
//          ______________
//    _____|              |_____      i0 = başladığı paket, i1 = bittiği paket
// ---------------------------------------------------------------------------------------------
typedef struct {
    float snr, f, guc, v[3];
    int i0, i1;
} tepe_t;

// w'yu f frekansında geri döndürüp i0..i1 arasında toplar (her eksen için ortalama I/Q)
static void ayikla(float f, int i0, int i1, kar c[3]) {
    float dc = cosf(PI2 * f / BLOK_HZ), ds = sinf(PI2 * f / BLOK_HZ), co = cosf(PI2 * f / BLOK_HZ * i0),
          si = sinf(PI2 * f / BLOK_HZ * i0);
    memset(c, 0, 3 * sizeof(kar));
    for (int i = i0; i < i1; i++) {
        for (int e = 0; e < 3; e++) {
            c[e].re += w[e][i].re * co + w[e][i].im * si;
            c[e].im += w[e][i].im * co - w[e][i].re * si;
        }
        float y = co * dc - si * ds;
        si = si * dc + co * ds;
        co = y;
    }
    for (int e = 0; e < 3; e++) {
        c[e].re /= i1 - i0;
        c[e].im /= i1 - i0;
    }
}

static int tepeleri_bul(tepe_t *t, const float g[3]) {
    static float L[KS], top[N + 1];
    int n = 0;
    for (;;) {
        spektrum();
        int m = 0;
        for (int k = 0; k < KS; k++) {
            L[k] = birlestir(X[k], g, 0);
            if (L[k] > L[m])
                m = k;
        }
        if (n == 0)
            anlik = L[m];
        if (n == TEPE || L[m] < ESIK_ZAYIF)
            return n;
        // gerçek tepe iki adımın arasında olabilir: üç noktadan parabol geçir
        float d = 0;
        if (m > 0 && m < KS - 1) {
            float p = L[m - 1] - 2 * L[m] + L[m + 1];
            if (p < 0)
                d = 0.5f * (L[m - 1] - L[m + 1]) / p;
        }
        float f = (m - KY + d) * BLOK_HZ / (2 * N), aci;
        kar c[3];
        int i0 = 0, i1 = N;
        for (int tur = 0; tur < 2; tur++) {
            ayikla(f, i0, i1, c);
            float S = birlestir(c, g, &aci), ca = cosf(aci), sa = sinf(aci), a[3];
            for (int e = 0; e < 3; e++)
                a[e] = (c[e].re * ca + c[e].im * sa) / g[e];
            // Üç ekseni tek bir gerçek sayı dizisine indir ve birikimli toplamını al
            float dc = cosf(PI2 * f / BLOK_HZ), ds = sinf(PI2 * f / BLOK_HZ), co = ca, si = sa;
            top[0] = 0;
            for (int i = 0; i < N; i++) {
                float y = 0;
                for (int e = 0; e < 3; e++)
                    y += a[e] * (w[e][i].re * co + w[e][i].im * si);
                top[i + 1] = top[i] + y;
                float z = co * dc - si * ds;
                si = si * dc + co * ds;
                co = z;
            }
            // Hangi aralıkta sinyal var?  (toplam)²/uzunluk en büyük olan aralık. Kısa aralık ancak belirgin şekilde iyiyse kabul.
            float kat = 2.0f / (N * S), en = top[N] * top[N] / N * kat + 18.0f;
            i0 = 0;
            i1 = N;
            for (int i = 0; i <= N - 4; i++)
                for (int j = i + 4; j <= N; j++) {
                    float y = top[j] - top[i], q = y * y * kat;
                    if (q > en * (j - i)) {
                        en = q / (j - i);
                        i0 = i;
                        i1 = j;
                    }
                }
            // Aralığın iki yarısı arasındaki faz farkından frekansı inceltebiliriz
            if (S > 60) {
                int o = (i0 + i1) / 2;
                kar c1[3], c2[3];
                ayikla(f, i0, o, c1);
                ayikla(f, o, i1, c2);
                float re = 0, im = 0;
                for (int e = 0; e < 3; e++) {
                    re += (c1[e].re * c2[e].re + c1[e].im * c2[e].im) / g[e];
                    im += (c1[e].re * c2[e].im - c1[e].im * c2[e].re) / g[e];
                }
                f += atan2f(im, re) / PI2 / ((i1 - i0) * 0.5f) * BLOK_HZ;
            }
        }
        ayikla(f, i0, i1, c);
        t[n].snr = birlestir(c, g, &aci) * (i1 - i0) / N;
        t[n].f = f;
        t[n].i0 = i0;
        t[n].i1 = i1;
        t[n].guc = 0;
        float ca = cosf(aci), sa = sinf(aci);
        for (int e = 0; e < 3; e++) {
            t[n].v[e] = c[e].re * ca + c[e].im * sa;
            t[n].guc += t[n].v[e] * t[n].v[e];
        }
        // bulduğumuzu pencereden çıkar
        float dc = cosf(PI2 * f / BLOK_HZ), ds = sinf(PI2 * f / BLOK_HZ), co = cosf(PI2 * f / BLOK_HZ * i0),
              si = sinf(PI2 * f / BLOK_HZ * i0);
        for (int i = i0; i < i1; i++) {
            for (int e = 0; e < 3; e++) {
                w[e][i].re -= c[e].re * co - c[e].im * si;
                w[e][i].im -= c[e].im * co + c[e].re * si;
            }
            float y = co * dc - si * ds;
            si = si * dc + co * ds;
            co = y;
        }
        n++;
    }
}

// Gürültü ölçümü: her pencerede her eksenin ortalama gücünü yaz, son 1.5 saniyenin en sessiz %20'sine bak.
// Yayınlar aralıklı olduğu için o sessiz anlar saf gürültüdür. (En sessizleri seçtiğimiz için 1.25 ile düzeltiyoruz.)
static void gurultu_olc(void) {
    for (int e = 0; e < 3; e++) {
        float s = 0;
        for (int k = 0; k < KS; k++)
            s += X[k][e].re * X[k][e].re + X[k][e].im * X[k][e].im;
        gur_gecmis[e][gur_i] = s / KS;
    }
    gur_i = (gur_i + 1) % 96;
    if (gur_n < 96)
        gur_n++;
    int kac = gur_n / 5 + 1;
    for (int e = 0; e < 3; e++) {  // kac'ıncı en küçük değer
        static float s[96];
        memcpy(s, gur_gecmis[e], gur_n * sizeof(float));
        for (int i = 0; i < kac; i++) {
            int m = i;
            for (int j = i + 1; j < gur_n; j++)
                if (s[j] < s[m])
                    m = j;
            float y = s[i];
            s[i] = s[m];
            s[m] = y;
        }
        gur[e] = s[kac - 1] * 1.25f + 1e-20f;
    }
}

// ---------------------------------------------------------------------------------------------
// 4) Darbe takibi: art arda pencerelerde aynı frekansta görülen tepe tek bir darbedir.
// ---------------------------------------------------------------------------------------------
static void darbe_bitti(darbe_t *d) {
    d->var = false;
    // Aynı anda 10 000 kat (genlikte 100 kat) güçlü bir darbe vardıysa bu büyük ihtimalle onun çıkarma artığıdır.
    for (int i = 0; i < TEPE; i++)
        if (aktif[i].var && aktif[i].guc > 10000 * d->guc && aktif[i].ilk <= d->son + N)
            return;
    for (int i = 0; i < 4; i++)
        if (biten[i].guc > 10000 * d->guc && biten[i].ilk <= d->son + N && biten[i].son + N >= d->ilk)
            return;
    biten[biten_i].ilk = d->ilk;
    biten[biten_i].son = d->son;
    biten[biten_i].guc = d->guc;
    biten_i = (biten_i + 1) & 3;
    // Darbenin ortası ve uzunluğu. Başını ve sonunu gördüysek kesin; zayıf sinyalde pencerelerin ağırlık merkezi.
    float orta = d->top_at / d->top_a - N / 2, sure = 0;
    if (d->bas_var && d->son_var && d->snr > 40) {
        orta = 0.5f * (d->bas + d->bit);
        sure = d->bit - d->bas;
        if (sure < 40 || sure > 500)
            return;  // çığ cihazı darbesi değil
    } else if (d->snr > 100 && (d->bas_var || d->son_var))
        orta = d->son_var ? d->bit - 45 : d->bas + 45;  // tek ucunu gördük: ~90 ms varsay
    float f = d->top_gf / d->top_g;
    if (fabsf(f) > 95)
        return;  // standart ±80 Hz
    takip_ekle((int32_t)(d->ilk * 16) + (int32_t)(orta * 16), f, sure, d->v, d->snr);
}

void dsp_pencere(void) {
    uint32_t p = son_p, b = p - N;
    int g = 0;
    for (uint32_t i = b; i != p; i++)
        if (doy[i % H])
            g = 1;  // doyma varsa düşük kazanca geç
    for (int e = 0; e < 3; e++)
        for (int n = 0; n < N; n++) {
            const kar16 *q = &halka[g][e][(b + n) % H];
            float r = q->re * OLCEK[g], i = q->im * OLCEK[g];
            w[e][n].re = r * gec_c[e] + i * gec_s[e];
            w[e][n].im = i * gec_c[e] - r * gec_s[e];  // sırayla ölçme gecikmesini geri al
        }
    static const float lo[3] = {GUR_LO, GUR_LO, GUR_LO};
    if (!g && gur_n < 20) {
        // ilk 0.3 saniye sadece dinle
        spektrum();
        gurultu_olc();
        takip_zaman();
        return;
    }
    tepe_t t[TEPE];
    int n = tepeleri_bul(t, g ? lo : gur);
    if (!g)
        gurultu_olc();  // sinyaller çıkarılmış halde kalan = gürültü
    bool dolu[TEPE] = {false};
    for (int i = 0; i < n; i++) {
        darbe_t *d = 0;
        int uz = t[i].i1 - t[i].i0, hangi = -1;
        float en = 0.9f * BLOK_HZ / uz;  // kısa parçanın frekansı belirsizdir (8 paket: ±110 Hz)
        for (int j = 0; j < TEPE; j++)
            if (aktif[j].var) {
                float fark = fabsf(t[i].f - aktif[j].top_gf / aktif[j].top_g);
                if (fark < en) {
                    en = fark;
                    d = &aktif[j];
                    hangi = j;
                }
            }
        if (d && dolu[hangi])
            continue;
        if (!d) {
            if (uz < 32)
                continue;  // yeni darbe ilan etmek için en az 32 ms'sini görmüş olalım
            for (int j = 0; j < TEPE; j++)
                if (!aktif[j].var) {
                    d = &aktif[j];
                    hangi = j;
                }
            if (!d)
                continue;
            memset(d, 0, sizeof *d);
            d->var = true;
            d->ilk = p;
        }
        dolu[hangi] = true;
        float a = sqrtf(t[i].snr),
              son = (float)((int32_t)(b - d->ilk));  // pencerenin başı, darbenin ilk görüldüğü ana göre
        d->son = p;
        d->top_a += a;
        d->top_at += a * (float)(p - d->ilk);
        d->top_g += t[i].snr;
        d->top_gf += t[i].snr * t[i].f;
        if (uz >= 32 && t[i].i0 >= 4) {
            // başı bu pencerede
            float x = son + t[i].i0;
            if (!d->bas_var || x < d->bas)
                d->bas = x;
            d->bas_var = true;
        }
        if (uz >= 32 && t[i].i1 <= N - 4) {
            // sonu bu pencerede
            float x = son + t[i].i1;
            if (!d->son_var || x > d->bit)
                d->bit = x;
            d->son_var = true;
        }
        if (t[i].snr > d->snr) {
            d->guc = t[i].guc;
            d->snr = t[i].snr;
            memcpy(d->v, t[i].v, sizeof d->v);
        }
    }
    for (int j = 0; j < TEPE; j++)
        if (aktif[j].var) {
            if (p - aktif[j].son >= 2 * ADIM)
                darbe_bitti(&aktif[j]);
            else if (p - aktif[j].ilk > 900)
                aktif[j].var = false;  // bu kadar uzun darbe olmaz: parazit
        }
    takip_zaman();
}

// ---------------------------------------------------------------------------------------------
// 5) Cihaz listesi.  Gelen her darbeye "sen kimsin?" diye soruyoruz. Üç ipucu var:
//      frekans  : her kristal birkaç Hz farklıdır
//      ritim    : her cihazın periyodu sabittir. Son darbesi 10.00 s'de, periyodu 0.95 s ise 10.95, 11.90, 12.85... diye bekleriz
//      şiddet   : bir saniyede 1-2 metreden fazla yer değiştiremeyiz, sinyal bir anda 5 katına çıkmaz
//    Üçünden ceza puanı hesaplayıp en az cezalı satıra yazıyoruz. Kimseye benzemiyorsa yeni cihazdır.
// ---------------------------------------------------------------------------------------------
#define PAKET_MS (1000.0f / BLOK_HZ)

static float boy(const float v[3]) { return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

static float gecen(int32_t t, int32_t t0) { return (t - t0) / 16.0f * PAKET_MS; }  // ms

static float ritim_hatasi(const verici_t *a, int32_t t) {  // beklenen ana kaç ms uzak (yarım periyottan büyük olamaz)
    float d = gecen(t, a->t), n = floorf(d / a->periyot_ms + 0.5f);
    return n < 1 ? 1e6f : fabsf(d - n * a->periyot_ms);
}

static void sil(verici_t *a) { memset(a, 0, sizeof *a); }

static void takip_ekle(int32_t t, float f, float sure, const float v[3], float snr) {
    verici_t *en = 0;
    float en_ceza = 14.0f, sf = snr > 60 ? 1.5f : 3.0f, b = boy(v);
    bool cakisti = false;
    // Aynı frekanstaki iki darbe üst üste binerse tek uzun darbe gibi görünür:  [A A A[AB]B B]
    // Başı bir cihazın, sonu başka bir cihazın ritmine uyuyorsa ikisinin de saatini ilerlet, mesafelerine dokunma.
    if (sure > 0) {
        int uyan = 0;
        verici_t *u[2] = {0, 0};
        int32_t yt[2];
        for (int i = 0; i < EN_COK_VERICI && uyan < 2; i++) {
            verici_t *a = &liste[i];
            if (!a->no || a->periyot_ms <= 0 || a->darbe < 2 || sure < a->sure_ms + 12 || fabsf(f - a->f_hz) > 12 ||
                gecen(t, a->t) < 200)
                continue;
            int32_t kay = (int32_t)((sure - a->sure_ms) * 8);
            int32_t ta = t - kay, tb = t + kay;
            float ha = ritim_hatasi(a, ta), hb = ritim_hatasi(a, tb);
            if (fminf(ha, hb) < 14) {
                u[uyan] = a;
                yt[uyan++] = ha < hb ? ta : tb;
            }
        }
        for (int i = 0; i < uyan; i++) {
            u[i]->t = yt[i];
            u[i]->darbe++;
            u[i]->cakisma = true;
        }
        if (uyan)
            return;
    }
    for (int i = 0; i < EN_COK_VERICI; i++) {
        verici_t *a = &liste[i];
        if (!a->no)
            continue;
        float d = gecen(t, a->t), df = fabsf(f - a->f_hz) / sf,
              da = fabsf(logf(b / boy(a->v))) / (d < 2500 ? 0.45f : 1.0f), ceza;
        if (df > 3.5f || d < 200)
            continue;
        if (a->periyot_ms > 0) {
            float n = d / a->periyot_ms, h = ritim_hatasi(a, t) / ((a->darbe < 4   ? 20.0f
                                                                    : a->darbe < 8 ? 6.0f
                                                                                   : 4.0f) +
                                                                   1.2f * (n > 15 ? 15 : n));
            if (h < 3.5f) {
                ceza = df * df + h * h + 0.5f * da * da;
                if (sure > 0 && a->sure_ms > 0) {
                    float du = (sure - a->sure_ms) / 12;
                    ceza += du * du;
                }
            }
            // Ritmi tutmuyor. Sırasını zaten kaçırdıysa (ritmi değişmiş olabilir) frekans ve şiddetten tanı.
            else if (d > a->periyot_ms + 60 && df < 2 && da < 1.5f && a->darbe > 2 && snr > 100)
                ceza = 6 + df * df + da * da;
            else
                continue;
        } else {
            if (d < 450 || d > 3000)
                continue;
            ceza = df * df + da * da;
        }
        if (ceza < en_ceza) {
            en_ceza = ceza;
            en = a;
        }
    }
    // Bu sırada başka bir cihazın da darbesi bekleniyor muydu?
    for (int i = 0; i < EN_COK_VERICI; i++) {
        verici_t *a = &liste[i];
        if (!a->no || a == en || !a->periyot_ms || gecen(t, a->t) > 6 * a->periyot_ms)
            continue;
        if (ritim_hatasi(a, t) < (sure + a->sure_ms) * 0.5f * PAKET_MS && fabsf(f - a->f_hz) < 14) {
            if (!en && b < 3 * boy(a->v))
                return;  // iki sinyalin karışımı: "yeni cihaz" sanma
            if (boy(a->v) > 0.2f * b)
                cakisti = true;
        }
    }
    if (!en) {  // yeni cihaz: boş satır, yoksa en zayıf emin olmadığımız satır
        for (int i = 0; i < EN_COK_VERICI && !en; i++)
            if (!liste[i].no)
                en = &liste[i];
        for (int i = 0; i < EN_COK_VERICI; i++)
            if (!en || (!liste[i].dogru && !en->dogru && en->no && liste[i].snr < en->snr)) {
                if (!liste[i].dogru)
                    en = &liste[i];
            }
        if (!en)
            return;
        sil(en);
        sonraki_no = sonraki_no % 250 + 1;
        en->no = sonraki_no;
        en->f_hz = f;
        en->sure_ms = sure;
        memcpy(en->v, v, sizeof en->v);
        en->t = t;
        en->snr = snr;
        en->darbe = 1;
        // Listede kimse yokken güçlü tek darbe yeter (hemen yön göster). Başkaları varken karışım olabilir: 3 düzenli darbe bekle.
        bool baska = false;
        for (int i = 0; i < EN_COK_VERICI; i++)
            if (&liste[i] != en && liste[i].no && liste[i].dogru)
                baska = true;
        en->dogru = snr > ESIK_KESIN && !baska;
        return;
    }
    float d = gecen(t, en->t);
    if (en->periyot_ms <= 0) {
        if (d < 1450)
            en->periyot_ms = d;
        else if (d < 2900)
            en->periyot_ms = d / 2;
    } else if (
        !cakisti) {  // ritmi incelt.  Güçlü darbenin zamanını tam ölçeriz, ona güven; zayıfın zamanı ±20 ms oynar
        float n = floorf(d / en->periyot_ms + 0.5f), y = d / (n < 1 ? 1 : n), fark = fabsf(y - en->periyot_ms);
        bool guclu = snr > 100, yeni = en->darbe < 6;
        if (n <= 4 && fark < (guclu || yeni ? 40 : 6) && !(en->isaret && !guclu))
            en->periyot_ms += (guclu || yeni ? 0.35f : 0.08f) * (y - en->periyot_ms);
        else if (n <= 1 && d > 450 && d < 1450 && guclu)
            en->periyot_ms = d;
    }
    en->t = t;
    en->darbe++;
    en->cakisma = cakisti;
    en->f_hz += (cakisti ? 0.05f : 0.3f) * (f - en->f_hz);
    if (!cakisti) {  // karışık darbeden mesafe okuma, eskisi kalsın
        float isr = v[0] * en->v[0] + v[1] * en->v[1] + v[2] * en->v[2] < 0 ? -1 : 1,
              k = snr > 40 ? 1.0f : 0.6f;  // v ile -v aynı şey
        for (int e = 0; e < 3; e++)
            en->v[e] += k * (isr * v[e] - en->v[e]);
        en->snr = snr;
        en->sure_ms = sure;
    }
    if (en->darbe >= (en->snr > 16 ? 3 : 4))
        en->dogru = true;  // çok zayıfsa bir darbe daha iste
    // Bir süredir duyulmayan bir cihaz geri mi geldi? Frekansı aynı ve ya ritmi ya şiddeti tutuyorsa odur: numarasını ve işaretini geri ver.
    if (!en->isaret && en->darbe >= 3)
        for (int i = 0; i < EN_COK_VERICI; i++) {
            verici_t *a = &liste[i];
            if (!a->no || a == en || !a->dogru || fabsf(a->f_hz - en->f_hz) > 4 || a->periyot_ms <= 0 ||
                gecen(t, a->t) < 1.8f * a->periyot_ms)
                continue;
            float o = boy(a->v) / boy(en->v);
            bool ritim = fabsf(a->periyot_ms - en->periyot_ms) < 5,
                 siddet = o > 0.6f && o < 1.7f && gecen(t, a->t) < 10000;
            if (ritim || siddet) {
                en->isaret = a->isaret;
                en->no = a->no;
                en->dogru = true;
                sil(a);
                break;
            }
        }
}

static void takip_zaman(void) {  // uzun süre ses vermeyenleri ve aynı cihazın ikinci kopyasını sil
    int32_t s = (int32_t)(sayi * 16);
    for (int i = 0; i < EN_COK_VERICI; i++)
        for (int j = 0; j < EN_COK_VERICI; j++) {
            verici_t *a = &liste[i], *b = &liste[j];
            if (i == j || !a->no || !b->no || b->isaret || b->snr > 80 || b->darbe > a->darbe || a->periyot_ms <= 0 ||
                fabsf(a->f_hz - b->f_hz) > 9)
                continue;
            float d = gecen(b->t, a->t), or = boy(a->v) / boy(b->v);
            if (or > 2.2f || or < 0.45f)
                continue;
            d = fabsf(d -
                      a->periyot_ms * floorf(d / a->periyot_ms + 0.5f));  // b'nin darbesi a'nın ritmine oturuyor mu?
            if (d < 40 && (b->periyot_ms <= 0 || b->darbe < 4 || fabsf(b->periyot_ms - a->periyot_ms) < 15))
                sil(b);
        }
    for (int i = 0; i < EN_COK_VERICI; i++) {
        verici_t *a = &liste[i];
        if (!a->no)
            continue;
        float d = gecen(s, a->t), T = a->periyot_ms > 0 ? a->periyot_ms : 1000;
        if (d > (a->isaret ? 600000.0f : !a->dogru ? 2.6f * T + 250 : a->darbe < 3 ? 2300.0f : 7000.0f))
            sil(a);
    }
}

int dsp_vericiler(verici_t l[EN_COK_VERICI]) {
    int n = 0;
    int32_t s = (int32_t)(sayi * 16);
    for (int i = 0; i < EN_COK_VERICI; i++)
        if (liste[i].no && liste[i].dogru) {
            verici_t a = liste[i];
            a.yas_ms = gecen(s, a.t);
            int j = n++;
            while (j > 0 && boy(l[j - 1].v) < boy(a.v)) {
                l[j] = l[j - 1];
                j--;
            }
            l[j] = a;
        }
    return n;
}

void dsp_isaretle(int no, bool isaret) {
    for (int i = 0; i < EN_COK_VERICI; i++)
        if (liste[i].no == no) {
            liste[i].isaret = isaret;
            if (!isaret && gecen((int32_t)(sayi * 16), liste[i].t) > 7000)
                sil(&liste[i]);
        }
}

float dsp_gurultu(void) { return sqrtf(gur[EKSEN_X]); }

float dsp_anlik(void) { return anlik; }

// ---------------------------------------------------------------------------------------------
// Mesafe.  Alan mesafenin küpüyle azalır:  H = sabit / r³   ->   r = (sabit / H)^(1/3)
//    Sabiti kalibrasyondan biliyoruz: 5 metrede h = 1.
//    Örnek: h = 0.125 ölçtük  ->  r = 5 · (1/0.125)^(1/3) = 5 · 2 = 10 m
// ---------------------------------------------------------------------------------------------
static void alan(const float v[3], const kalib_t *k, float h[3]) {
    for (int e = 0; e < 3; e++)
        h[e] = v[e] / k->ref[e];
    h[EKSEN_Y] *= k->y_isaret;
}

float dsp_mesafe(const float v[3], const kalib_t *k) {
    float h[3];
    alan(v, k, h);
    float b = boy(h);
    return b > 0 ? KAL_MESAFE * cbrtf(1.0f / b) : 999.0f;
}

// Yön.  X öne, Y yana bakıyor. İkisinin oranı açıyı verir: h = (1, 1) -> 45°
//    Alan çizgisinin "ileri mi geri mi" olduğu bilinemez (tüm çığ cihazlarında böyle), o yüzden ±90° içinde tutuyoruz.
float dsp_aci(const float v[3], const kalib_t *k) {
    float h[3];
    alan(v, k, h);
    float a = atan2f(h[EKSEN_Y], h[EKSEN_X]) * 57.29578f;
    return a > 90 ? a - 180 : a < -90 ? a + 180 : a;
}

// Gürültü artınca menzil düşer. Kabul ettiğimiz en zayıf sinyal: güç = ESIK_ZAYIF · gürültü.
float dsp_menzil(const kalib_t *k) {
    return KAL_MESAFE * cbrtf(k->ref[EKSEN_X] / (sqrtf(ESIK_ZAYIF * gur[EKSEN_X]) + 1e-12f));
}
