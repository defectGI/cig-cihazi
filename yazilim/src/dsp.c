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
#define ADIM    16  // her 16 ms'de bir pencereyi yeniden incele
#define H       256  // dönen tampon: biten bir darbeye geri dönüp bakabilmek için pencereden uzun
#define KY      18  // frekans taraması: -18..+18 adım, adım = 993/160 = 6.2 Hz  ->  ±112 Hz (standart ±80)
#define KS      (2 * KY + 1)
#define TEPE    3  // aynı anda en fazla kaç cihazın sesini ayırmaya çalışalım
#define TEPE_EN 5  // bunlara ek olarak pencereden en fazla iki sürekli paraziti de temizleyebiliriz

typedef struct {
    int16_t re, im;
} kar16;

// Paketleri 16 bitle saklıyoruz (RAM 32 KB). Yüksek kazançta 8'e, düşükte 16'ya bölüp sığdırıyoruz.
static const int KAYDIR[2] = {3, 4};
static kar16 halka[2][3][H];  // [0: yüksek kazanç, 1: düşük][eksen][zaman]
static int32_t onceki[2][3][2];  // bir önceki paketin rampalı toplamı (dsp_ekle)
static bool onceki_doydu, onceki_kirli;
static bool doy[H], kir[H];  // bu pakette yükselteç doydu mu,  cihazın kendi ekranı / buzzer'ı çalışıyor muydu
static volatile uint32_t sayi;  // toplam kaç paket geldi (aynı zamanda saatimiz: 1 paket ≈ 1.007 ms)
static uint32_t taban;  // tampon en son ne zaman boşaltıldı
static volatile uint32_t son_p;  // incelenecek pencerenin bittiği yer
static float cs[2 * N], sn[2 * N];  // hazır cos/sin tablosu (her seferinde hesaplamamak için)

// 1 paket -> volt (yükselteç girişinde)
static const float OLCEK[2] = {8 * IQ_VOLT / KAZANC_HI, 16 * IQ_VOLT / KAZANC_LO};
static float gec_c[3], gec_s[3];  // eksenler arasındaki faz farkı (dsp_fazlar)
static float duy[3] = {1 / KAL_X, 1 / KAL_Y, 1 / KAL_Z};  // volt -> alan (dsp_duyarlik)

// Her eksenin gürültü gücü (V², pencere çıkışında)
static float gur[3], gur_gecmis[3][96];
static int gur_i, gur_n;
#define GUR_LO (0.75e-6f * 0.75e-6f)  // düşük kazançta gürültüyü ADC belirler, sabit
static float anlik;

// Hiç değişmeyen ton: işlemcimiz her pakette aynı işi aynı anda yaptığı için kendi taşıyıcımızın tam üstünde küçük, sabit bir ton
// bırakır. Sinyal olmayan 16 paketlik parçaların uzun ortalaması bu tonu verir, her pencereden çıkarırız. Karşı cihaz saniyenin
// onda birinde yayın yaptığı için bu ortalamaya karışmaz.
typedef struct {
    float re, im;
} kar;

static kar ort[3];
static bool ort_var;
static bool dolu16[H / 16];  // bu 16'lık parçada bir sinyal vardı: ortalamaya katma

// Her frekansta "olağan" düzey: sinyal/gürültü oranının zaman içindeki ortancası (saf gürültüde 2.2). Bir frekansta hep bir şey
// varsa (kendi kartımızdan ya da dışarıdan) o frekansın eşiği kendiliğinden yükselir. Saniyenin onda birinde yayın yapan bir cihaz
// ortancayı oynatamaz.
#define ORTANCA 2.2f
static float olagan[KS];
static int olagan_n;

// Sürekli parazit (radyo, güç kaynağı, telefon): yarım saniyeden uzun süren ton. O frekanstaki "darbelere" inanma.
// Hüküm kalıcı değil: parazit hep oradadır, çığ cihazı ise saniyenin onda birinde. Pencerelerin yarısında bile görünmüyorsa vazgeçiyoruz;
// yoksa bir kez yanlış hüküm verilen cihazın kendi darbeleri o hükmü tazeler ve gömülü kişi arama boyunca hiç görünmezdi.
#define PARAZIT_SAY 3

static struct {
    float f, guc, dol;  // dol: son pencerelerin ne kadarında vardı (0..1)
    uint32_t son;
} par[PARAZIT_SAY];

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
    float guc, f;
    bool kirpik;
} biten[4];

static int biten_i;

void dsp_hazirla(void) {
    for (int i = 0; i < 2 * N; i++) {
        cs[i] = cosf(PI2 * i / (2 * N));
        sn[i] = sinf(PI2 * i / (2 * N));
    }
    for (int e = 0; e < 3; e++) {  // antenler ölçülene kadar sadece ADC sırasının farkı
        float f = PI2 * TASIYICI_HZ * SIRA_GECIKME_S * e;
        gec_c[e] = cosf(f);
        gec_s[e] = sinf(f);
    }
    dsp_sifirla();
}

// Üç anten aynı alanı aynı anda görür ama sinyalleri ADC'ye aynı fazda varmaz. İki sebep var:
//   1) ADC eksenleri sırayla ölçüyor: 588 ns sonra ölçülen eksen 97° geride görünür.
//   2) Kondansatör basamakları kaba: tam ayarda olmayan anten sinyali 60°'ye kadar kaydırır.
// Fark alınmazsa eksenler birbirini götürür ve ok yanlış yönü gösterir. Test sinyali üç antene aynı fazda girdiği için, onun
// üç antendeki fazı tam olarak geri almamız gereken açıdır.
void dsp_fazlar(const float v[3][2]) {
    for (int e = 0; e < 3; e++) {
        float b = sqrtf(v[e][0] * v[e][0] + v[e][1] * v[e][1]);
        if (b > 0) {
            gec_c[e] = v[e][0] / b;
            gec_s[e] = v[e][1] / b;
        }
    }
}

void dsp_devam(float ara) {
    static float artik;  // tam pakete yuvarlarken kalan
    artik += ara;
    uint32_t n = (uint32_t)artik;
    artik -= n;
    sayi += n;
    memset(aktif, 0, sizeof aktif);
    memset(biten, 0, sizeof biten);
    memset(doy, 0, sizeof doy);
    memset(kir, 0, sizeof kir);
    memset(par, 0, sizeof par);
    memset(dolu16, 0, sizeof dolu16);
    ort_var = false;
    for (int k = 0; k < KS; k++)
        olagan[k] = ORTANCA;
    olagan_n = 0;
    onceki_kirli = true;  // ilk paketin öncesi yok
    onceki_doydu = false;
    taban = sayi;
    gur_n = gur_i = 0;
    anlik = 0;
}

void dsp_sifirla(void) {
    memset(liste, 0, sizeof liste);
    sonraki_no = 0;
    dsp_devam(0);
}

// ---------------------------------------------------------------------------------------------
// 1) Ham örnek -> I/Q
//    Ardışık örnekler 90° arayla geliyor: x0 = A·cos(f), x1 = -A·sin(f), x2 = -A·cos(f), x3 = A·sin(f)
//    O zaman:  I = x0 - x2 = 2A·cos(f)      Q = x3 - x1 = 2A·sin(f)
//    Çıkarma yaptığımız için ortadaki sabit 1.65 V (ADC'de 2048) kendiliğinden yok oluyor.
//    368 örneği böyle toplayınca 92 dörtlü birikir: gürültü birbirini götürür, sinyal büyür.
// ---------------------------------------------------------------------------------------------
int dsp_iq(const uint16_t *h, paket_t *p) {
    int en = 0, dus = 4095;
    for (int e = 0; e < 3; e++) {
        const uint16_t *x = h + e;
        int32_t i = 0, q = 0, ri = 0, rq = 0;
        for (int a = 1; a < BLOK_ORNEK / 2; a += 2, x += 12) {  // 4 zaman x 3 eksen = 12 sayı.  a: rampa, 1..183
            int x0 = x[0], x1 = x[3], x2 = x[6], x3 = x[9], di = x0 - x2, dq = x3 - x1;
            i += di;
            q += dq;
            ri += di * a;
            rq += dq * a;
            en = x0 > en ? x0 : en;
            en = x1 > en ? x1 : en;
            en = x2 > en ? x2 : en;
            en = x3 > en ? x3 : en;
            dus = x0 < dus ? x0 : dus;
            dus = x1 < dus ? x1 : dus;
            dus = x2 < dus ? x2 : dus;
            dus = x3 < dus ? x3 : dus;
        }
        p->t[e][0] = i;
        p->t[e][1] = q;
        p->r[e][0] = ri / (BLOK_ORNEK / 2);
        p->r[e][1] = rq / (BLOK_ORNEK / 2);
    }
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

// Tampona girenler 1 ms'lik düz ortalamalar olsaydı, 457'den 7 kHz uzaktaki güçlü bir yayın 200'de birine inerek içeri sızar ve
// bizim bandımıza katlanırdı. Onun yerine her paketi bir öncekiyle üçgen ağırlıkla birleştiriyoruz: öncekinin rampası çıkar, yeninin
// rampası iner. Sızıntı 40 000'de bire düşer. Sinyal/gürültü değişmez, çünkü pencerenin içindeki bütün örnekler yine eşit sayılır.
//       /\/\/\/\      her üçgen iki paket uzunluğunda, yarı yarıya üst üste
bool dsp_ekle(const paket_t *hi, const paket_t *lo, bool doydu, bool kirli) {
    int y = sayi % H;
    bool d = doydu, bos = false;
    for (int g = 0; g < 2; g++) {
        const paket_t *p = g ? lo : hi;
        for (int e = 0; e < 3; e++) {
            kar16 *h = &halka[g][e][y];
            h->re = sig(onceki[g][e][0] + p->t[e][0] - p->r[e][0], KAYDIR[g], g ? &bos : &d);
            h->im = sig(onceki[g][e][1] + p->t[e][1] - p->r[e][1], KAYDIR[g], g ? &bos : &d);
        }
        memcpy(onceki[g], p->r, sizeof onceki[g]);
    }
    doy[y] = d || onceki_doydu;
    kir[y] = kirli || onceki_kirli;
    onceki_doydu = doydu;
    onceki_kirli = kirli;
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
static kar w[3][N];  // incelenen pencerenin kopyası (volt), kirli paketler sıfır
static kar X[KS][3];  // sonuç: her frekans, her eksen
static bool ge[N];  // bu paket geçerli mi (kirli değil)
static uint8_t gn[N + 1];  // baştan buraya kadar kaç geçerli paket var

// Pencerenin n. paketini tampondan w'ya al.  b: pencerenin başı, g: kazanç (0 yüksek, 1 düşük)
static void paket_al(uint32_t b, int n, int g) {
    for (int e = 0; e < 3; e++) {
        const kar16 *q = &halka[g][e][(b + n) % H];
        float r = (q->re - (g ? 0 : ort[e].re)) * OLCEK[g], i = (q->im - (g ? 0 : ort[e].im)) * OLCEK[g];
        w[e][n].re = r * gec_c[e] + i * gec_s[e];
        w[e][n].im = i * gec_c[e] - r * gec_s[e];  // faz farkını geri al
    }
}

//
//    Hız için iki kısayol: +k ve -k aynı dört çarpımı kullanır, birlikte hesaplıyoruz. Kirli paketleri pencereye katıp çıkarırken de
//    hepsini baştan toplamıyor, X'e sadece o paketlerin payını ekliyor ya da çıkarıyoruz.
static void spektrum(const bool *sec, float isaret,
                     int eski_n) {  // sec: hangi paketler (0: hepsi),  eski_n: X kaç paketin ortalamasıydı
    float b1 = 1.0f / gn[N], eski = eski_n * b1, yeni = isaret * b1;
    for (int k = 0; k <= KY; k++) {
        float y[3][4], a0 = 0, b0 = 0, c0 = 0, d0 = 0, a1 = 0, b2 = 0, c1 = 0, d1 = 0, a2 = 0, b3 = 0, c2 = 0, d2 = 0;
        int t = 0;
        for (int n = 0; n < N; n++) {
            if (!sec || sec[n]) {
                float c = cs[t], z = sn[t];
                const kar *p = &w[0][n], *q = &w[1][n], *r = &w[2][n];
                a0 += p->re * c, b0 += p->im * z, c0 += p->im * c, d0 += p->re * z;
                a1 += q->re * c, b2 += q->im * z, c1 += q->im * c, d1 += q->re * z;
                a2 += r->re * c, b3 += r->im * z, c2 += r->im * c, d2 += r->re * z;
            }
            t += k;
            if (t >= 2 * N)
                t -= 2 * N;
        }
        y[0][0] = a0, y[0][1] = b0, y[0][2] = c0, y[0][3] = d0;
        y[1][0] = a1, y[1][1] = b2, y[1][2] = c1, y[1][3] = d1;
        y[2][0] = a2, y[2][1] = b3, y[2][2] = c2, y[2][3] = d2;
        for (int e = 0; e < 3; e++)
            for (int yon = 1; yon >= -1; yon -= 2) {
                kar *x = &X[KY + yon * k][e];
                x->re = eski * x->re + yeni * (y[e][0] + yon * y[e][1]);
                x->im = eski * x->im + yeni * (y[e][2] - yon * y[e][3]);
                if (k == 0)
                    break;
            }
    }
}

static bool kp[N];  // penceredeki kirli paketler

static void kirlileri_kat(uint32_t b) {
    int o = gn[N];
    for (int n = 0; n < N; n++) {
        if (kp[n]) {
            paket_al(b, n, 0);
            ge[n] = true;
        }
        gn[n + 1] = gn[n] + ge[n];
    }
    spektrum(kp, 1, o);
}

static void kirlileri_at(void) {
    int o = gn[N];
    for (int n = 0; n < N; n++) {
        ge[n] &= !kp[n];
        gn[n + 1] = gn[n] + ge[n];
    }
    spektrum(kp, -1, o);
    for (int n = 0; n < N; n++)
        if (kp[n])
            w[0][n] = w[1][n] = w[2][n] = (kar){0, 0};
}

// Pencereden c genlikli bir ton çıkardık; spektrumu baştan hesaplamak yerine aynı tonu ondan da çıkar (3 kat hızlı, sonuç aynı).
//     tonun k frekansındaki izi:  G_k = 1/n · Σ e^(j·2·pi·(f - f_k)·i / 993)
static void spektrumdan_cikar(float f, int i0, int i1, const kar c[3]) {
    float b1 = 1.0f / gn[N];
    for (int k = -KY; k <= KY; k++) {
        float h = PI2 * (f / BLOK_HZ - (float)k / (2 * N)), dc = cosf(h), ds = sinf(h), co = cosf(h * i0),
              si = sinf(h * i0);
        float a = 0, b = 0;
        for (int i = i0; i < i1; i++) {
            if (ge[i]) {
                a += co;
                b += si;
            }
            float y = co * dc - si * ds;
            si = si * dc + co * ds;
            co = y;
        }
        a *= b1;
        b *= b1;
        for (int e = 0; e < 3; e++) {
            X[k + KY][e].re -= c[e].re * a - c[e].im * b;
            X[k + KY][e].im -= c[e].re * b + c[e].im * a;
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
    bool bas, son;  // başını / sonunu gerçekten gördük mü (hemen önceki / sonraki paketler geçerliydi ve sessizdi)
    bool parazit;  // bu frekansta hep bu kadar güçlü bir şey var
} tepe_t;

static void arayi_dinle(uint32_t p, const tepe_t *t, int n);

static float esik_kati(int k) { return olagan[k] > 1.5f * ORTANCA ? olagan[k] / ORTANCA : 1; }

// w'yu f frekansında geri döndürüp i0..i1 arasındaki geçerli paketleri ortalar (her eksen için ortalama I/Q)
static void ayikla(float f, int i0, int i1, kar c[3]) {
    float dc = cosf(PI2 * f / BLOK_HZ), ds = sinf(PI2 * f / BLOK_HZ), co = cosf(PI2 * f / BLOK_HZ * i0),
          si = sinf(PI2 * f / BLOK_HZ * i0);
    int n = gn[i1] - gn[i0];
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
    for (int e = 0; e < 3 && n; e++) {
        c[e].re /= n;
        c[e].im /= n;
    }
}

// Hangi aralıkta sinyal var?  (toplam)²/uzunluk en büyük olan aralık.  top: birikimli toplam,  en: bütün pencerenin puanı + 18
// (kısa aralık ancak belirgin şekilde iyiyse kabul)
static void aralik(const float *top, float kat, float en, int *i0, int *i1) {
    float uz[N + 1];  // gn'nin kesirli hali: döngünün içinde tam sayıdan çevirmeyelim, 3000 kez dönüyor
    int a = 0, z = N;
    for (int i = 0; i <= N; i++)
        uz[i] = gn[i];
    for (int i = 0; i <= N - 4; i++) {
        float ti = top[i], ui = uz[i];
        for (int j = i + 4; j <= N; j++) {
            float y = top[j] - ti, u = uz[j] - ui;
            if (y * y * kat > en * u && u > 3.5f) {
                en = y * y * kat / u;
                a = i;
                z = j;
            }
        }
    }
    while (!ge[a])
        a++;
    while (!ge[z - 1])
        z--;
    *i0 = a;
    *i1 = z;
}

static float ilk_L[KS];  // hiçbir şey çıkarılmadan önceki spektrum

// Güçlü sinyalde (yaklaşık 24 metreden yakın) kirli paketler de işe yarar: içlerindeki kendi parazitimiz sinyalin yanında küçük kalır.
// Onlarsız darbenin başı ya da sonu üçte bir ihtimalle boşluğa denk gelir ve üst üste binen iki cihazı ayırmak zorlaşır. Bu yüzden
// önce bütün paketlerle güçlüleri bulup çıkarıyoruz, sonra kirlileri atıp zayıfları arıyoruz.
#define GUCLU 500

static int tepeleri_bul(tepe_t *t, const float g[3], uint32_t b, bool dusuk) {
    static float L[KS], top[N + 1];
    int n = 0;
    float oran = (float)gn[N] / N;  // eksik paketli pencerenin gürültüsü o kadar fazladır
    bool ilk = true, acik = false;  // acik: kirli paketler de pencerede
    spektrum(0, 1, 0);
    for (;;) {
        int m = 0;
        for (int k = 0; k < KS; k++) {
            L[k] = birlestir(X[k], g, 0) * oran;
            if (L[k] > L[m])
                m = k;
        }
        if (ilk) {
            ilk = false;
            anlik = L[m] / esik_kati(m);
            memcpy(ilk_L, L, sizeof ilk_L);
            if (!dusuk && L[m] > GUCLU && gn[N] < N) {
                kirlileri_kat(b);
                acik = true;
                oran = 1;
                continue;
            }
        }
        if (acik && (n == TEPE_EN || L[m] < GUCLU)) {
            kirlileri_at();
            acik = false;
            oran = (float)gn[N] / N;
            continue;
        }
        if (n == TEPE_EN || L[m] < ESIK_ZAYIF)
            return n;
        t[n].parazit = L[m] < ESIK_ZAYIF * esik_kati(m);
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
            float kat = 2.0f / (N * S);
            aralik(top, kat, top[N] * top[N] / gn[N] * kat + 18.0f, &i0, &i1);
            // Aralığın iki yarısı arasındaki faz farkından frekansı inceltebiliriz
            if (S > 60) {
                int o = (i0 + i1) / 2, m1 = 0, m2 = 0, n1 = gn[o] - gn[i0], n2 = gn[i1] - gn[o];
                if (n1 >= 4 && n2 >= 4) {
                    for (int i = i0; i < i1; i++)
                        if (ge[i]) {
                            if (i < o)
                                m1 += i;
                            else
                                m2 += i;
                        }
                    kar c1[3], c2[3];
                    ayikla(f, i0, o, c1);
                    ayikla(f, o, i1, c2);
                    float re = 0, im = 0;
                    for (int e = 0; e < 3; e++) {
                        re += (c1[e].re * c2[e].re + c1[e].im * c2[e].im) / g[e];
                        im += (c1[e].re * c2[e].im - c1[e].im * c2[e].re) / g[e];
                    }
                    f += atan2f(im, re) / PI2 / ((float)m2 / n2 - (float)m1 / n1) * BLOK_HZ;
                }
            }
        }
        ayikla(f, i0, i1, c);
        t[n].snr = birlestir(c, g, &aci) * (gn[i1] - gn[i0]) / N;
        t[n].f = f;
        t[n].i0 = i0;
        t[n].i1 = i1;
        t[n].bas = i0 >= 4 && ge[i0 - 1] && ge[i0 - 2];
        t[n].son = i1 <= N - 4 && ge[i1] && ge[i1 + 1];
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
            if (ge[i])
                for (int e = 0; e < 3; e++) {
                    w[e][i].re -= c[e].re * co - c[e].im * si;
                    w[e][i].im -= c[e].im * co + c[e].re * si;
                }
            float y = co * dc - si * ds;
            si = si * dc + co * ds;
            co = y;
        }
        spektrumdan_cikar(f, i0, i1, c);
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
        gur_gecmis[e][gur_i] = s / KS * gn[N] / N;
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
static int parazit_mi(float f, float guc) {  // bilinen sürekli parazitlerden biri mi: sırası, değilse -1
    for (int i = 0; i < PARAZIT_SAY; i++)
        if (par[i].guc > 0 && fabsf(f - par[i].f) < 9 && guc < 4 * par[i].guc)
            return i;
    return -1;
}

static void parazit_ekle(float f, float guc, uint32_t p) {
    int en = parazit_mi(f, 0);
    if (en < 0)  // boş ya da en eski satır
        for (int i = en = 0; i < PARAZIT_SAY; i++)
            if (par[i].guc == 0 || (par[en].guc > 0 && par[i].son < par[en].son))
                en = i;
    par[en].f = f;
    par[en].guc = guc;
    par[en].dol = 1;
    par[en].son = p;
}

// Yükseltecin çıkışı bu genlikten sonra kırpılır (yaklaşık yarım metreden yakındaki cihaz)
static bool kirpik_mi(const float v[3]) { return fmaxf(fabsf(v[0]), fmaxf(fabsf(v[1]), fabsf(v[2]))) > 0.12f; }

// Zayıf darbe (f, guc, ilk..son), aynı anda duyulan güçlü bir darbenin (g...) ürünü mü?  Üç yoldan doğar:
//   çıkarma artığı   güçlü sinyali pencereden çıkarırken kalan kırıntı. 1000 kat zayıf, güçlünün süresi içinde.
//   ayna             ADC'nin I ile Q'yu tam 90° arayla ölçememesinden: güçlünün frekansı f ise -f'te, 10 000 kat zayıf.
//   kırpılma         yükselteç doyunca dalganın tepesi düzleşir, 3. ve 5. harmonik doğar. Örneklemede -3f ve +5f'e düşerler.
// İki darbe aynı pencerelere hiç girmediyse bunların hiçbiri olamaz: o zaman zayıf olan gerçek bir cihazdır.
static bool urunu_mu(float f, float guc, uint32_t ilk, uint32_t son, float gf, float gguc, uint32_t gilk, uint32_t gson,
                     bool kirpik) {
    if (gilk > son || gson < ilk)
        return false;
    float oran = gguc / guc;
    bool ayna = fabsf(f + gf) < 10, ic = ilk + ADIM >= gilk && son <= gson + ADIM;
    return oran > 10000 || (oran > 1000 && (ayna || ic)) ||
           (kirpik && oran > 4 && (ayna || fabsf(f + 3 * gf) < 14 || fabsf(f - 5 * gf) < 18));
}

static void darbe_bitti(darbe_t *d) {
    d->var = false;
    float f = d->top_gf / d->top_g;
    if (parazit_mi(f, d->guc) >= 0)
        return;
    for (int i = 0; i < TEPE; i++) {
        const darbe_t *g = &aktif[i];
        if (g->var &&
            urunu_mu(f, d->guc, d->ilk, d->son, g->top_gf / g->top_g, g->guc, g->ilk, g->son, kirpik_mi(g->v)))
            return;
    }
    for (int i = 0; i < 4; i++)
        if (biten[i].guc > 0 &&
            urunu_mu(f, d->guc, d->ilk, d->son, biten[i].f, biten[i].guc, biten[i].ilk, biten[i].son, biten[i].kirpik))
            return;
    biten[biten_i].ilk = d->ilk;
    biten[biten_i].son = d->son;
    biten[biten_i].guc = d->guc;
    biten[biten_i].f = f;
    biten[biten_i].kirpik = kirpik_mi(d->v);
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
    if (fabsf(f) > 95)
        return;  // standart ±80 Hz
    takip_ekle((int32_t)(d->ilk * 16) + (int32_t)(orta * 16), f, sure, d->v, d->snr);
}

// Sinyalsiz 16'lık parçalardan sabit tonu öğren.  b: parçanın başladığı paket
static void ortalama(uint32_t b) {
    float re[3] = {0, 0, 0}, im[3] = {0, 0, 0};
    int n = 0;
    for (int i = 0; i < ADIM; i++)
        if (!kir[(b + i) % H] && !doy[(b + i) % H]) {
            for (int e = 0; e < 3; e++) {
                re[e] += halka[0][e][(b + i) % H].re;
                im[e] += halka[0][e][(b + i) % H].im;
            }
            n++;
        }
    if (n < 4)
        return;
    for (int e = 0; e < 3; e++) {
        ort[e].re += (re[e] / n - ort[e].re) * n / 1024;
        ort[e].im += (im[e] / n - ort[e].im) * n / 1024;
    }
}

// İlk değer: son 16 parçanın ortancası. O sırada bir iki darbe geldiyse sonucu bozmasın diye ortalama değil ortanca.
static void ortalama_baslat(uint32_t p) {
    for (int e = 0; e < 3; e++)
        for (int q = 0; q < 2; q++) {
            float d[H / ADIM];
            int m = 0;
            for (uint32_t b = p - H; b != p; b += ADIM) {
                float t = 0;
                int n = 0;
                for (int i = 0; i < ADIM; i++) {
                    int y = (b + i) % H;
                    if (!kir[y] && !doy[y]) {
                        t += q ? halka[0][e][y].im : halka[0][e][y].re;
                        n++;
                    }
                }
                if (n < 4)
                    continue;
                t /= n;
                int j = m++;
                for (; j > 0 && d[j - 1] > t; j--)
                    d[j] = d[j - 1];
                d[j] = t;
            }
            float o = m ? 0.5f * (d[(m - 1) / 2] + d[m / 2]) : 0;
            if (q)
                ort[e].im = o;
            else
                ort[e].re = o;
        }
    ort_var = true;
}

void dsp_pencere(void) {
    uint32_t p = son_p, b = p - N;
    int g = 0;
    // Süren bir darbeyi bir pencere boyu hiç görmediysek bitmiştir. Bunu erken dönüşlerden ÖNCE yapıyoruz: açık kalan kayıt bir saniye
    // sonra başkasının darbesiyle birleşir, "yarım saniyedir sürüyor, demek ki parazit" sanılırdı.
    for (int j = 0; j < TEPE; j++)
        if (aktif[j].var && p - aktif[j].son >= N)
            darbe_bitti(&aktif[j]);
    for (uint32_t i = b; i != p; i++)
        if (doy[i % H])
            g = 1;  // doyma varsa düşük kazanca geç
    if (!g && !ort_var) {
        if (p - taban < H)
            return;  // ilk 0.26 saniye: sabit tonu öğrenecek kadar paket birikmedi
        ortalama_baslat(p);
    }
    gn[0] = 0;
    for (int n = 0; n < N; n++) {
        kp[n] = kir[(b + n) % H];
        ge[n] = g || !kp[n];  // yükselteci doyuran sinyalde kendi parazitimizin önemi yok
        gn[n + 1] = gn[n] + ge[n];
    }
    if (gn[N] < N / 2) {
        takip_zaman();
        return;  // pencerenin yarısından çoğu kirli: hüküm verme
    }
    for (int n = 0; n < N; n++)
        if (ge[n])
            paket_al(b, n, g);
        else
            w[0][n] = w[1][n] = w[2][n] = (kar){0, 0};
    static const float lo[3] = {GUR_LO, GUR_LO, GUR_LO};
    if (!g && gur_n < 20) {
        // ilk 0.3 saniye sadece dinle
        spektrum(0, 1, 0);
        gurultu_olc();
        takip_zaman();
        return;
    }
    static tepe_t t[TEPE_EN];
    int n = tepeleri_bul(t, g ? lo : gur, b, g);
    if (!g) {
        gurultu_olc();  // sinyaller çıkarılmış halde kalan = gürültü
        bool darbe =
            false;  // bu pencerede bir cihazın güçlü darbesi varsa bütün frekansları kaldırır: olağan düzeyi ondan öğrenme
        for (int i = 0; i < n; i++)
            darbe |= t[i].snr > 60 && parazit_mi(t[i].f, t[i].guc) < 0;
        float adim = darbe           ? 0
                     : olagan_n < 40 ? 0.10f
                                     : 0.02f;  // ortanca izleyici: üstündeyse biraz yükselt, altındaysa biraz indir
        olagan_n += !darbe;
        for (int k = 0; k < KS; k++) {
            olagan[k] *= ilk_L[k] > olagan[k] ? 1 + adim : 1 - adim;
            if (olagan[k] < 1)
                olagan[k] = 1;
        }
    }
    for (int s = 0; s < N / ADIM; s++) {
        bool *d = &dolu16[(b / ADIM + s) % (H / ADIM)];
        *d |= g != 0;
        for (int i = 0; i < n; i++)
            *d |= t[i].i0 < (s + 1) * ADIM && t[i].i1 > s * ADIM;
    }
    bool *eski = &dolu16[(b / ADIM) % (H / ADIM)];  // bu parça bir daha pencereye girmeyecek
    if (!*eski && ort_var)
        ortalama(b);
    *eski = false;
    bool dolu[TEPE] = {false};
    for (int i = 0, kac = 0; i < n; i++) {
        bool golge = false;  // güçlü ve sürekli bir parazitin aynası (urunu_mu): o darbe olmadığı için burada bakıyoruz
        for (int j = 0; j < n; j++)
            golge |= t[j].guc > 1000 * t[i].guc && fabsf(t[i].f + t[j].f) < 10 &&
                     (t[j].parazit || parazit_mi(t[j].f, t[j].guc) >= 0);
        if (t[i].parazit || golge || ++kac > TEPE)
            continue;
        int pr = parazit_mi(t[i].f, t[i].guc);
        if (pr >= 0) {  // tanıdık parazit: darbe sayma, sadece hâlâ orada olduğunu not et
            par[pr].son = p;
            par[pr].f += 0.1f * (t[i].f - par[pr].f);
            continue;
        }
        darbe_t *d = 0;
        int uz = t[i].i1 - t[i].i0, hangi = -1;
        float en = 0.9f * BLOK_HZ / uz;  // kısa parçanın frekansı belirsizdir (8 paket: ±110 Hz)
        for (int j = 0; j < TEPE; j++)
            if (aktif[j].var) {
                // Aynı frekansta olsa da: öbürünün bittiğini gördükten sonra başlayan, ya da ondan sonra başlayıp 30 kat güçlü olan
                // sinyal başka bir cihazındır. Yoksa peş peşe basan iki cihaz tek uzun darbe gibi görünüyor.
                float x0 = (float)((int32_t)(b - aktif[j].ilk)) + t[i].i0;
                if (t[i].bas && ((aktif[j].son_var && x0 > aktif[j].bit + 3) ||
                                 (aktif[j].bas_var && x0 > aktif[j].bas + ADIM && t[i].guc > 30 * aktif[j].guc)))
                    continue;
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
        if (uz >= 32 && t[i].bas) {
            // başı bu pencerede
            float x = son + t[i].i0;
            if (!d->bas_var || x < d->bas)
                d->bas = x;
            d->bas_var = true;
        }
        if (uz >= 32 && t[i].son) {
            // sonu bu pencerede
            float x = son + t[i].i1;
            if (!d->son_var || x > d->bit)
                d->bit = x;
            d->son_var = true;
        }
        if (uz >= 32 && t[i].snr > d->snr) {  // kısacık parçanın genliğine güvenilmez
            d->guc = t[i].guc;
            d->snr = t[i].snr;
            memcpy(d->v, t[i].v, sizeof d->v);
        }
    }
    for (int j = 0; j < TEPE; j++)
        if (aktif[j].var) {
            if (p - aktif[j].son >= 2 * ADIM)
                darbe_bitti(&aktif[j]);
            else if (p - aktif[j].ilk > 500) {
                aktif[j].var = false;  // bu kadar uzun darbe olmaz: sürekli parazit
                parazit_ekle(aktif[j].top_gf / aktif[j].top_g, aktif[j].guc, p);
            }
        }
    bool baskasi = false;  // güçlü bir cihaz basarken parazit zaten görünmez: o pencereyi sayma
    for (int i = 0; i < n; i++)
        baskasi |= t[i].snr > 30 && !t[i].parazit && parazit_mi(t[i].f, t[i].guc) < 0;
    for (int i = 0; i < PARAZIT_SAY; i++) {
        bool var = par[i].son == p;
        if (var || !baskasi)
            par[i].dol += (var - par[i].dol) / 48;
        if (par[i].dol < 0.45f)
            par[i].guc = 0;
    }
    if (!g)
        arayi_dinle(p, t, n);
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

// Hassas saat.  İşaretlediğimiz cihazı dakikalar sonra yeniden duyunca "bu o mu?" sorusunu darbesinin geldiği an yanıtlıyor; periyottaki
// 0.1 ms'lik yanlış 150 saniyede 16 ms eder. Güçlü darbenin anını 1 ms'den iyi biliyoruz; hepsinden geçen en iyi doğruyu buluyoruz (en
// küçük kareler). Eski darbeleri saklamadan: N. darbede sapmanın (4N-2)/(N(N+1)) kadarı saate, 6/(N(N+1)) kadarı periyoda eklenir.
//     örnek: 14 darbe  ->  periyot 0.05 ms'ye kadar, 150 saniye sonra 8 ms kayar
static float saat_sapmasi(const verici_t *a, int32_t t, float *tur) {  // darbe beklenen andan kaç ms sonra geldi
    float g = gecen(t, a->saat_t);
    *tur = floorf(g / a->saat_T + 0.5f);
    return g - *tur * a->saat_T;
}

static bool saati_var(const verici_t *a) { return a->saat_n >= 6; }

static void saat_kur(verici_t *a, int32_t t) {
    float k = 0, x = a->saat_n ? saat_sapmasi(a, t, &k) : 0, n = a->saat_n;
    if (a->saat_n &&
        (k < 1 || fabsf(x) > 5 + 6 * k / n)) {  // başkasıyla karışmış darbe: ölçüye katma. Hep böyleyse saat yanlıştır
        if (++a->saat_uymaz >= 3)
            a->saat_n = 0;
        return;
    }
    a->saat_uymaz = 0;
    a->saat_n += a->saat_n < 60;
    if (n < 1) {
        a->saat_t = t;
        a->saat_T = a->periyot_ms;
        return;
    }
    n = a->saat_n;
    float b = n * (n + 1);
    a->saat_t += (int32_t)((k * a->saat_T + (4 * n - 2) / b * x) * 16 / PAKET_MS);
    a->saat_T += 6 / b * x / k;
}

#define DUYULMAZ_MS 7000.0f  // bu kadar süredir sesi çıkmayan cihaz listede gösterilmez

// Gerçek bir çığ cihazı darbeleri arasında susar. Listedeki her cihazın frekansını, darbesi olmadığı anlarda da dinle:
// orada hâlâ aynı şiddette bir şey varsa duyduğumuz şey yanıp sönen bir parazittir.
static void arayi_dinle(uint32_t p, const tepe_t *t, int n) {
    for (int i = 0; i < EN_COK_VERICI; i++) {
        verici_t *a = &liste[i];
        if (!a->no || gecen((int32_t)((p - N) * 16), a->t) < 90)
            continue;  // pencere son darbesine değiyor
        int k = (int)floorf(a->f_hz * 2 * N / BLOK_HZ + 0.5f) + KY;
        bool baskasi = k < 1 || k > KS - 2;
        for (int j = 0; j < n;
             j++)  // o sırada başka frekansta güçlü bir yayın varsa gücü buraya da sızar: bu pencere sayılmaz
            baskasi |= t[j].snr > 30 && fabsf(t[j].f - a->f_hz) > 12;
        if (baskasi)
            continue;
        // Aynı frekansta başka bir cihaz da olabilir; o bizimkinden çok güçlü diye ortalamayı uçurmasın: en çok 1 say
        float L = fmaxf(ilk_L[k], fmaxf(ilk_L[k - 1], ilk_L[k + 1])) / a->snr;
        a->ara_say++;
        a->ara += ((L < 1 ? L : 1) - a->ara) / (a->ara_say < 30 ? a->ara_say : 30);
    }
}

static void takip_ekle(int32_t t, float f, float sure, const float v[3], float snr) {
    verici_t *en = 0;
    const int32_t t0 = t;  // ölçülen an (t aşağıda beklenen ana doğru düzeltilebilir)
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
            if (!a->no || a->periyot_ms <= 0 || a->darbe < 2 || sure < fmaxf(a->sure_ms, 100) + 12 ||
                fabsf(f - a->f_hz) > 12 || gecen(t, a->t) < 200)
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
            verici_t *a = u[i];
            float g = gecen(yt[i], a->t), fark = g - a->periyot_ms * floorf(g / a->periyot_ms + 0.5f);
            // oturmuş cihazın saatini az oynat: yanlış eşleştiysek öbürünün ritmine kapılıp gitmesin
            a->t = yt[i] - (a->darbe < 8 ? 0 : (int32_t)(0.7f * fark * 16 / PAKET_MS));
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
            // Kaç ms sapma olağan?  Az darbe duyduysak ritmi kaba biliyoruz, uzun süre duymadıysak hata birikmiştir.
            // İşaretlinin ritmini çok iyi biliyoruz ve ona yanlışlıkla başkasının darbesini yazarsak o kişiyi gizleriz: dar tut.
            float n = d / a->periyot_ms;
            bool hassas = a->isaret && n > 4 && saati_var(a);
            float pay = a->isaret      ? (snr <= 300 || sure <= 0 ? 6.0f + 0.02f * n
                                          : hassas                ? 2.0f + 0.012f * n
                                                                  : 3.0f + 0.02f * n)
                        : a->darbe < 4 ? 20 + 1.2f * fminf(n, 15)
                        : a->darbe < 8 ? 6 + 1.2f * fminf(n, 15)
                                       : 4 + 1.2f * fminf(n, 15);
            float tur, h = (hassas ? fabsf(saat_sapmasi(a, t, &tur)) : ritim_hatasi(a, t)) / pay;
            if (h < 3.5f) {
                ceza = df * df + h * h + 0.5f * da * da;
                if (sure > 0 && a->sure_ms > 0) {
                    float du = (sure - a->sure_ms) / 12;
                    ceza += du * du;
                }
            }
            // Ritmi tutmuyor. Sırasını zaten kaçırdıysa (ritmi değişmiş olabilir) frekans ve şiddetten tanı.
            // Oturmuş bir cihazda yapma: aynı frekanstaki başka birinin darbesi onun saatini kaydırır.
            // İşaretlide hiç yapma: yanlış eşleşme bulunmamış birini gizler.
            else if (!a->isaret && d > a->periyot_ms + 60 && df < 2 && da < 1.5f && a->darbe > 2 && a->darbe < 8 &&
                     snr > 100)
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
    if (!en) {  // yeni cihaz: boş satır, yoksa en uzun süredir duymadığımız, yoksa en zayıf emin olmadığımız satır
        for (int i = 0; i < EN_COK_VERICI && !en; i++)
            if (!liste[i].no)
                en = &liste[i];
        float eski = DUYULMAZ_MS;
        for (int i = 0; i < EN_COK_VERICI && (!en || en->no); i++)
            if (!liste[i].isaret && gecen(t, liste[i].t) > eski) {
                eski = gecen(t, liste[i].t);
                en = &liste[i];
            }
        if (en && en->no)
            sil(en);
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
        en->t = en->ilk_t = t;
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
    } else if (!cakisti) {
        // Ritmi incelt.  İki darbe arasını ölçmek yetmez: her darbenin zamanı birkaç ms yanlış. İlk darbeden bu yana geçen süreyi
        // aradaki tur sayısına böl; 15 tur sonra aynı yanlış periyotta 15'te bire iner.
        // Çok güçlü darbenin zamanını ±2 ms biliriz; ilk böyle darbede ölçüye oradan yeniden başla ve ondan sonra kaba darbelere inanma.
        float n = floorf(d / en->periyot_ms + 0.5f), uz = gecen(t, en->ilk_t), k = floorf(uz / en->periyot_ms + 0.5f),
              sapma = uz - k * en->periyot_ms;
        bool yeni = en->darbe < 8, guclu = snr > 100, kesin = snr > 1000 && sure > 0,
             inan = kesin || (!en->ilk_kesin && !en->isaret && (yeni || guclu));
        if (kesin && !en->ilk_kesin && !yeni) {
            en->ilk_t = t;
            en->ilk_kesin = true;
        } else if (!inan)
            ;
        else if (fabsf(sapma) < 40) {
            if (k > 3 || !en->ilk_kesin)
                en->periyot_ms = uz / k;
            en->uymaz = 0;
            if (k > 30)  // çok eskiye bağlı kalma
                en->ilk_t = t - (int32_t)(15 * en->periyot_ms * 16 / PAKET_MS);
        } else if (++en->uymaz >= 3 || (n <= 1 && d > 450 && d < 1450 && guclu && yeni)) {  // ritmi gerçekten değişmiş
            en->ilk_t = en->t;
            en->ilk_kesin = false;
            en->periyot_ms = d / (n < 1 ? 1 : n);
            en->uymaz = 0;
        }
        if ((!inan || sure <= 0) && !yeni && n >= 1)  // zamanı kaba bilinen darbe: saati beklenen ana yakın tut
            t -= (int32_t)((!en->isaret ? 0.6f : guclu ? 0.9f : 1) * (d - n * en->periyot_ms) * 16 / PAKET_MS);
    }
    if (!cakisti && snr > 1000 && sure > 0)
        saat_kur(en, t0);
    en->t = t;
    en->darbe++;
    en->cakisma = cakisti;
    en->f_hz += (cakisti || (en->darbe > 8 && snr < 100) ? 0.05f : 0.3f) * (f - en->f_hz);
    if (!cakisti) {  // karışık darbeden mesafe okuma, eskisi kalsın
        float isr = v[0] * en->v[0] + v[1] * en->v[1] + v[2] * en->v[2] < 0 ? -1 : 1,
              k = snr > 40 ? 1.0f : 0.6f;  // v ile -v aynı şey
        for (int e = 0; e < 3; e++)
            en->v[e] += k * (isr * v[e] - en->v[e]);
        en->snr = snr;
        // Darbenin uzunluğu sabittir. Ucunu göremediğimiz (0) ya da başkasıyla karışan bir darbe bildiğimizi bozmasın
        float f = sure - en->sure_ms, ad = en->darbe < 5 ? 20 : 6;
        if (sure > 0)
            en->sure_ms = en->sure_ms <= 0 ? sure : en->sure_ms + fmaxf(-ad, fminf(ad, f));
    }
    if (en->darbe >= (en->snr > 25   ? 3
                      : en->snr > 16 ? 4
                                     : 5) &&
        (en->snr > 100 || (en->periyot_ms > 680 && en->periyot_ms < 1330)) && (en->ara_say < 10 || en->ara < 0.5f))
        en->dogru =
            true;  // zayıfladıkça bir darbe daha iste; ritmi standarda (1000 ± 300 ms) uymayan zayıf sinyale inanma
    // Bir süredir duyulmayan bir cihaz geri mi geldi?  Öyleyse numarasını ve işaretini geri ver.
    // İşaretliyi yanlış tanımak tehlikeli: henüz bulunmamış birini "bulundu" sayıp gizleriz. Aynı marka iki cihazın frekansı ve ritmi
    // aynı olabilir; ayıran tek şey darbelerin hangi ana denk geldiği. O yüzden sinyal güçlenip zamanı ±2 ms bilinene kadar
    // bekliyoruz (o arada yeni cihaz gibi görünür), sonra üçü birden tutmalı: frekans, ritim ve an.
    if (!en->isaret && en->darbe >= 3)
        for (int i = 0; i < EN_COK_VERICI; i++) {
            verici_t *a = &liste[i];
            if (!a->no || a == en || !a->dogru || fabsf(a->f_hz - en->f_hz) > 4 || a->periyot_ms <= 0)
                continue;
            bool hassas = a->isaret && saati_var(a);
            float g = gecen(t0, hassas ? a->saat_t : a->t), T = hassas ? a->saat_T : a->periyot_ms,
                  n = floorf(g / T + 0.5f), an = fabsf(g - n * T), o = boy(a->v) / boy(en->v),
                  fark = fabsf(a->periyot_ms - en->periyot_ms);
            bool ayni = a->isaret ? snr > 300 && sure > 0 && fark < 3 &&
                                        an < (hassas ? fminf(5 + 0.04f * n, 16) : fminf(8 + 0.06f * n, 25))
                                  : n > 1 && (fark < 5 || (o > 0.6f && o < 1.7f && g < 10000));
            if (ayni) {
                en->isaret = a->isaret;
                en->no = a->no;
                en->dogru = true;
                if (a->isaret && n > 20) {  // aradaki uzun süre ritmi çok iyi ölçtürüyor
                    en->periyot_ms = en->saat_T = g / n;
                    en->saat_t = t0;
                    en->saat_n = 40;
                }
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
        // Menzilin ucunda darbelerin yarısı kaçar. Ritmini bildiğimiz cihazı 40 saniye daha hatırlıyoruz (ekranda görünmez): geri gelince
        // tek darbesi yeter. Unutsaydık yeniden inanmak için aynı ritimde beş darbe beklerdik, o arada kişi uzaklaşıp giderdi.
        float d = gecen(s, a->t), T = a->periyot_ms > 0 ? a->periyot_ms : 1000;
        if (d > (a->isaret      ? 600000.0f
                 : !a->dogru    ? 2.6f * T + 250
                 : a->darbe < 3 ? 2300.0f
                 : a->darbe < 5 ? DUYULMAZ_MS
                                : 40000.0f))
            sil(a);
    }
}

void dsp_duyarlik(const float ref[3]) {
    for (int e = 0; e < 3; e++)
        duy[e] = 1 / ref[e];
}

static float alan2(
    const float v[3]) {  // alanın karesi. Z anteni üç kat az duyar; volta bakarsak Z'den gelen yakın cihaz uzak görünür
    float t = 0;
    for (int e = 0; e < 3; e++)
        t += v[e] * v[e] * duy[e] * duy[e];
    return t;
}

int dsp_vericiler(verici_t l[EN_COK_VERICI]) {
    int n = 0;
    int32_t s = (int32_t)(sayi * 16);
    for (int i = 0; i < EN_COK_VERICI; i++)
        if (liste[i].no && liste[i].dogru) {
            verici_t a = liste[i];
            a.yas_ms = gecen(s, a.t);
            if (!a.isaret && a.yas_ms > DUYULMAZ_MS)
                continue;  // hatırlıyoruz ama şu an duymuyoruz
            int j = n++;
            while (j > 0 && alan2(l[j - 1].v) < alan2(a.v)) {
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

// 5 metredeki alan 11.5 µA/m = 11 459 nA/m.  Üç eksenin ortalaması
float dsp_gurultu(const kalib_t *k) {
    float t = 0;
    for (int e = 0; e < 3; e++)
        t += gur[e] / (k->ref[e] * k->ref[e]);
    return sqrtf(t / 3) * 11459.0f;
}

void dsp_gurultu_yenile(void) { gur_n = gur_i = 0; }

float dsp_anlik(void) { return anlik; }

// ---------------------------------------------------------------------------------------------
// Mesafe.  Alan mesafenin küpüyle azalır:  H = sabit / r³   ->   r = (sabit / H)^(1/3)
//    Sabiti anten ayarından biliyoruz (anten_ayari.c): 5 metrede h = 1.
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
