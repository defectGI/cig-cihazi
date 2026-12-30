// sanal.c — uçtan uca testler.  Sınanan şey yüklenecek dosyanın kendisi (cihaz.bin); hiçbir iç değişkenine bakılmaz.
// Cihaza ancak bir insanın yapabildiği yapılır (kolu çevir, tuşa bas, yürü), sonuç ancak bir insanın görebildiği yerden okunur:
// ekrandaki yazı, buzzer sesi ve antenden çıkan yayın.
//
//   sanal cihaz.bin devre.txt                    bütün senaryolar (işlemci sayısı kadar paralel)
//   sanal cihaz.bin devre.txt acilis kol ...     sadece bunlar
//   sanal cihaz.bin devre.txt uret 200 [tohum]   rastgele üretilmiş 200 cihaz: her biri yayın + arama sınavından geçer
//                                                (sonuna "duz" eklenirse antenlerin telleri hep doğru sırada)
//   sanal cihaz.bin devre.txt yuru 50 tohum      50 kişi oku izleyerek yürür
//   sanal cihaz.bin devre.txt kapsama            ayar kondansatörleri hangi endüktansları karşılıyor
#include "dunya.h"
#include <math.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static const char *BIN, *DEVRE;
static int gecti, kaldi;
static dunya D;

// Cihazın kendi akımlarının antenlerde yarattığı alan (A/m, 1 A başına; X, Y, Z). elektronik/simulasyon/parazit.py kart çiziminden hesaplar.
static const parazit_t PARAZIT = {
    .cpu = {4.65e-3, 1.15e-3, 2.5e-6}, .bip = {4.7e-3, 1.85e-3, 4.3e-5}, .hat = {3.2e-3, 2.0e-3, 4.8e-3}, .kat = 1};

static bool bak(bool ok, const char *s, ...) {
    va_list v;
    va_start(v, s);
    printf("   %s  ", ok ? "tamam" : "KALDI");
    vprintf(s, v);
    printf("\n");
    va_end(v);
    if (ok)
        gecti++;
    else
        kaldi++;
    return ok;
}

// Senaryoda kullanılan her cihaz, senaryo neyi sınarsa sınasın, sonunda bu karneden geçer
static int cihaz_n, ihlal_n, sifir_n;
static char ilk_ihlal[96];

static void karne(const kart *k) {
    cihaz_n++;
    sifir_n += k->sifirlama;
    if (k->hata_say && !ihlal_n++)
        snprintf(ilk_ihlal, sizeof ilk_ihlal, "%s", k->hata[0]);
}

static void birak(kart *k) {
    karne(k);
    for (int i = 0; i < D.n; i++)
        if (D.c[i].k == k)
            D.c[i].k = 0;
    kart_birak(k);
}

static void yeni_dunya(void) {
    for (int i = 0; i < D.n; i++)
        if (D.c[i].k)
            karne(D.c[i].k);
    dunya_kur(&D);
}

static double an(void) { return D.t / TIK_HZ; }

static void sn(double s) { dunya_calis(&D, D.t + (uint64_t)(s * TIK_HZ)); }

// Yeni üretilmiş bir cihaz.  dagilim 0: bütün parçalar tam değerinde,  1: parçalar, sarımlar, ferrit, sıcaklık rastgele
static kart *cihaz(uint64_t tohum, double dagilim, double x, double y) {
    kart *k = kart_yap(BIN, tohum);
    if (!devre_oku(&k->dv, DEVRE)) {
        printf("%s okunamadı\n", DEVRE);
        exit(2);
    }
    devre_uret(k, dagilim);
    devre_hesapla(k);
    k->pz = PARAZIT;
    k->t = D.t;
    dunya_ekle(&D, k, x, y, 0);
    return k;
}

static int kurban(double x, double y, int no,
                  double bakis) {  // yapay verici.  no 0: başka marka, yoksa bizim cihazlardan biri gibi
    int i = dunya_ekle(&D, 0, x, y, 0);
    cisim *c = &D.c[i];
    c->bas = D.t / TIK_HZ + .13 * i;
    if (no) {
        c->periyot = (880 + 17 * no) * 1e-3;
        c->f = 457000 - 60 + 10 * ((no * 5) % 13);
    } else
        c->periyot = 1.05;
    yonelt(c, bakis, 0, 0);
    return i;
}

static double bekle_yazi(kart *k, const char *y, double s) {  // yazı görünene kadar; kaç saniye sürdü, görünmediyse -1
    double b = an();
    while (an() - b < s) {
        if (ekranda(k, y))
            return an() - b;
        sn(.05);
    }
    return -1;
}

static void bas(kart *k, double s) {
    k->tus = true;
    sn(s);
    k->tus = false;
    sn(.2);
}

static void menu_sec(kart *k, int satir) {  // uzun bas: menü açılır; kısa basışlarla satıra in; uzun bas: seç
    bas(k, 1.0);
    sn(.3);
    for (int i = 0; i < satir; i++)
        bas(k, .1);
    bas(k, 1.0);
}

static bool mesafe_oku(const kart *k, double *r) {  // arama ekranındaki büyük sayı
    char m[16];
    ekran_sayi(k, 0, 13, 4, m, sizeof m);
    if (m[0] < '0' || m[0] > '9')
        return false;
    *r = atof(m);
    return true;
}

static void satirlar(const kart *k) {  // başarısız kontrolde ne göründüğünü kısaca yaz (Türkçe harfler okunmaz)
    static const int Y[] = {0, 2, 12, 14, 22, 26, 32, 38, 42, 50, 54, 56};
    char m[32];
    printf("      ekranda:");
    for (int i = 0; i < 12; i++)
        if (ekran_sayi(k, 0, Y[i], 1, m, sizeof m) > 1)
            printf(" [%s]", m);
    printf("\n");
}

static double sar180(double a) {  // ok önü mü arkayı mı gösteriyor ayırt etmeden fark
    a = fmod(a, 180);
    return fabs(a > 90 ? a - 180 : a < -90 ? a + 180 : a);
}

// ---------------------------------------------------------------- yayını dışarıdan ölç
typedef struct {
    int n;
    double p_en_az, p_en_cok, sure_en_az, sure_en_cok, f, h_en_az, h_en_cok, ilk,
        son;  // s, s, Hz (mutlak), µA/m (10 m'de), s
} yayin_t;

static yayin_t yayin_olc(const kart *k, double t0) {
    yayin_t y = {0};
    y.p_en_az = y.sure_en_az = y.h_en_az = 1e9;
    double onceki = -1;
    for (int i = 0; i < k->yayin_n; i++) {
        const yayin_olay *o = &k->yayin[i];
        double b = o->t / TIK_HZ, s = i + 1 < k->yayin_n ? o[1].t / TIK_HZ : an(), h = o->mom / (2 * M_PI * 1000) * 1e6;
        if (o->mom == 0 || b < t0 || s - b < .04)  // 40 ms'den kısalar anten ayarı
            continue;
        if (!y.n)
            y.ilk = b;
        y.n++;
        y.son = b;
        y.f = o->f * (1 + k->an.ppm * 1e-6);
        y.sure_en_az = fmin(y.sure_en_az, s - b);
        y.sure_en_cok = fmax(y.sure_en_cok, s - b);
        y.h_en_az = fmin(y.h_en_az, h);
        y.h_en_cok = fmax(y.h_en_cok, h);
        if (onceki >= 0) {
            y.p_en_az = fmin(y.p_en_az, b - onceki);
            y.p_en_cok = fmax(y.p_en_cok, b - onceki);
        }
        onceki = b;
    }
    return y;
}

static bool yayin_bak(const kart *k, double t0, const char *ne) {  // standardın (EN 300 718) istedikleri
    yayin_t y = yayin_olc(k, t0);
    bool ok = y.n >= 3 && y.p_en_az > .7 && y.p_en_cok < 1.3 && y.sure_en_az >= .07 && fabs(y.f - 457000) <= 80 &&
              y.h_en_az > .5 && y.h_en_cok < 2.23;
    return bak(ok, "%s: %d darbe, aralık %.3f-%.3f s, uzunluk %.0f ms, %+.0f Hz, 10 m'de %.2f-%.2f µA/m", ne, y.n,
               y.p_en_az, y.p_en_cok, y.sure_en_az * 1e3, y.f - 457000, y.h_en_az, y.h_en_cok);
}

static int bip_say(const kart *k, double t0, double t1, int hz0, int hz1) {
    int n = 0;
    for (int i = 0; i < k->ses_n; i++)
        n += k->ses[i].t >= t0 * TIK_HZ && k->ses[i].t < t1 * TIK_HZ && k->ses[i].hz >= hz0 && k->ses[i].hz <= hz1;
    return n;
}

static void saglam(const kart *k,
                   const char *ne) {  // çipin kurallarına aykırı bir şey yapmadı, kilitlenmedi, veri kaçırmadı
    bak(!k->hata_say && !k->sifirlama && !k->kacan, "%s: kural ihlali %d, sıfırlanma %d, kaçan paket %ld%s%s", ne,
        k->hata_say, k->sifirlama, k->kacan, k->hata_say ? ", ilki: " : "", k->hata_say ? k->hata[0] : "");
}

// Aramadaki kişi: ekrana bakar, oka döner, yürür. Dönüşü sensör de görür.
typedef struct {
    kart *k;
    int i;
    double bakis, hiz, adim;
} yuruyen;

static void yurut(yuruyen *y, double s, double donus_hizi, double hiz) {  // donus_hizi: °/s, + sağa
    for (double t = 0; t < s - 1e-9; t += .02) {
        cisim *c = &D.c[y->i];
        y->bakis += donus_hizi * .02;
        c->yer[0] += hiz * .02 * sin(y->bakis * M_PI / 180);
        c->yer[1] += hiz * .02 * cos(y->bakis * M_PI / 180);
        y->adim += .02 * 2 * M_PI * 1.8;
        double e = 4 * sin(y->adim * .5), u = hiz > 0 ? .12 : .03;  // adım sarsıntısı ve elin sallanması
        yonelt(c, y->bakis, e, e * .7);
        y->k->sensor.donus[2] = -donus_hizi;
        y->k->sensor.ivme[0] = .07 * sin(y->adim * .5) + u * .3 * sin(y->adim);
        y->k->sensor.ivme[1] = .05 * sin(y->adim * .5);
        y->k->sensor.ivme[2] = 1 + u * sin(y->adim);
        sn(.02);
    }
    y->k->sensor.donus[2] = 0;
}

static double uzaklik(int a, int b) { return hypot(D.c[a].yer[0] - D.c[b].yer[0], D.c[a].yer[1] - D.c[b].yer[1]); }

// Oku izleyerek yürü. Sinyal yokken kare çizerek tarar, 3 metreden yakında (ok kapanınca) sayı büyüyorsa en küçük olduğu yere dönüp yana sapar.
// Dönüş: hedeflerden birine "dur" metre kalana kadar geçen süre, olmadıysa -1.  hedef: cisim numaraları (-1: sayma)
static double izle(yuruyen *y, const int *hedef, int n, double dur, double en_cok, int *hangi) {
    double b = an(), sessiz = 0, en_az = 99, x0 = 0, y0 = 0;
    cisim *c = &D.c[y->i];
    while (an() - b < en_cok) {
        for (int i = 0; i < n; i++)
            if (hedef[i] >= 0 && uzaklik(y->i, hedef[i]) < dur) {
                *hangi = i;
                return an() - b;
            }
        double r = 99, a = ekran_oku_acisi(y->k), hiz = 1, don = 0;
        bool var = mesafe_oku(y->k, &r);
        sessiz = var || a < 900 ? 0 : sessiz + .1;
        if (a < 900) {
            don = a > 60 ? 90 : a < -60 ? -90 : a * 1.5;
            hiz = fabs(a) > 50 ? 0 : r > 10 ? 1.2 : r > 4 ? .7 : .35;  // önce dön, sonra yürü
            en_az = 99;
        } else if (var) {
            hiz = .35;
            if (r < en_az) {
                en_az = r;
                x0 = c->yer[0];
                y0 = c->yer[1];
            } else if (r > en_az + .3) {
                c->yer[0] = x0;
                c->yer[1] = y0;
                yurut(y, 1, 90, 0);
                en_az += .05;
            }
        } else if (fmod(sessiz, 12) > 10.9)
            don = 90;
        yurut(y, .1, don, hiz);
    }
    return -1;
}

// ================================================================ SENARYOLAR
static void s_acilis(void) {
    kart *k = cihaz(1, 0, 0, 0);
    kart_ac(k);
    bak(bekle_yazi(k, "AÇILIŞ TESTİ", 3) >= 0 && ekranda(k, "ANTEN X:OK Y:OK Z:OK") && ekranda(k, "SENSÖR: OK"),
        "açılış testi ekranda: antenler ve sensör OK");
    bak(bekle_yazi(k, "YAYIN TAMAM", 8) >= 0, "ekranda YAYIN TAMAM");
    sn(12);
    yayin_t y = yayin_olc(k, 0);
    bak(y.ilk < 6, "pil takıldıktan %.1f s sonra ilk darbe", y.ilk);
    bak(bip_say(k, y.ilk, y.ilk + 1.5, 2600, 2800) == 3, "ilk darbeden sonra 3 onay bipi");
    yayin_bak(k, 0, "ilk darbeden itibaren");
    saglam(k, "çip");
    yigin_olc(k);
    bak(k->yigin_dip > 2048, "yığında hiç kullanılmamış yer: %u bayt", k->yigin_dip);
}

static void s_yayin(void) {
    int iyi = 0, N = 16;
    double en_az = 9, en_cok = 0, fe = 0, bt = 0, ge = 0;
    for (int i = 0; i < N; i++) {
        yeni_dunya();
        kart *k = cihaz(500 + i, 1, 0, 0);
        kart_ac(k);
        sn(9);
        yayin_t y = yayin_olc(k, 0);
        bool ok = y.n >= 3 && y.p_en_az > .7 && y.p_en_cok < 1.3 && y.sure_en_az >= .07 && fabs(y.f - 457000) <= 80 &&
                  y.h_en_az > .5 && y.h_en_cok < 2.23 && !k->hata_say;
        iyi += ok;
        if (!ok)
            printf("      cihaz %d: %d darbe, %.3f-%.3f s, %+.0f Hz, %.2f-%.2f µA/m, L sapması %+.0f %+.0f %+.0f %%\n",
                   i, y.n, y.p_en_az, y.p_en_cok, y.f - 457000, y.h_en_az, y.h_en_cok, (k->an.L[0] / 68.5e-6 - 1) * 100,
                   (k->an.L[1] / 199.3e-6 - 1) * 100, (k->an.L[2] / 93.6e-6 - 1) * 100);
        en_az = fmin(en_az, y.h_en_az);
        en_cok = fmax(en_cok, y.h_en_cok);
        fe = fmax(fe, fabs(y.f - 457000));
        bt = fmax(bt, y.ilk);
        ge = fmax(ge, k->anten_en);
        birak(k);
    }
    bak(ge < 20, "güç ayarlanırken antende en çok %.1f V görüldü: kapalı anahtarlarda %.0f V (sınır 50)", ge, 2 * ge);
    bak(iyi == N,
        "rastgele üretilmiş %d cihazın %d'i standarda uygun yayın yaptı: 10 m'de %.2f-%.2f µA/m (izin 0.50-2.23), en "
        "çok %.0f Hz kayık (izin 80), en geç %.1f s'de",
        N, iyi, en_az, en_cok, fe, bt);
}

static void s_bul(void) {
    static const double R[] = {5, 10, 15, 20, 25};
    for (int j = 0; j < 5; j++) {
        int N = 6, bul = 0;
        double en_gec = 0, so = 0, oh = 0;
        for (int i = 0; i < N; i++) {
            yeni_dunya();
            kart *k = cihaz(700 + j * 20 + i, 1, 0, 0);
            yonelt(&D.c[0], 360 * rst(k), 0, 0);
            int h = kurban(0, R[j], 1 + i, 360 * rst(k));
            k->kol = true;
            kart_ac(k);
            double r = 0, g, y;
            bekle_yazi(k, "ARAMA", 6);
            double b = an();
            while (an() - b < 9 && !mesafe_oku(k, &r))
                sn(.1);
            double t = an() - b;
            sn(3);
            gercek(&D, 0, h, &g, &y);
            if (mesafe_oku(k, &r)) {
                bul++;
                en_gec = fmax(en_gec, t);
                so += fabs(r / g - 1);
                if (g > 3.2)
                    oh = fmax(oh, sar180(ekran_oku_acisi(k) - y));
            }
            birak(k);
        }
        bak(bul == N && so / N < .2 && oh < (R[j] < 18 ? 15 : 30),
            "%2.0f m: %d/%d cihaz buldu, en geç %.1f s'de, mesafe hatası ortalama %%%.0f, ok hatası en çok %.0f°", R[j],
            bul, N, en_gec, so / (bul ? bul : 1) * 100, oh);
    }
}

// Antenlerin iki teli klemense hangi sırayla takıldı?  Bilinmez: her biri yarı yarıya ters
static void teller(kart *k) {
    for (int e = 0; e < 3; e++)
        k->an.isaret[e] = rst(k) < .5 ? -1 : 1;
}

static double bir_yuruyus(uint64_t tohum, bool dik, bool kurulmus,
                          double *uz) {  // 20-28 m öteden başlayıp 2 metre yakınına kadar kaç saniye
    int j;
    yeni_dunya();
    kart *k = cihaz(tohum, 1, 0, 0);
    teller(k);
    double ac = 2 * M_PI * rst(k);
    *uz = 20 + 8 * rst(k);
    int h = kurban(*uz * sin(ac), *uz * cos(ac), 0, 360 * rst(k));
    D.c[h].yer[2] = -(.5 + rst(k));
    D.c[0].yer[2] = .7;
    yonelt(&D.c[h], 360 * rst(k), dik ? 80 : 60 * (rst(k) - .5), 0);
    yuruyen y = {.k = k, .i = 0, .bakis = 360 * rst(k)};
    if (kurulmus) {  // devreye almanın 3. adımı: 9 metredeki cihaza karşı sağa sola dön, ok yönünü öğrensin ve saklasın
        D.c[h].sus = true;
        int a = kurban(0, 9, 3, 20);
        yuruyen u = {.k = k, .i = 0};
        k->kol = true;
        kart_ac(k);
        bekle_yazi(k, "ŞERİT", 8);
        for (int s = 0; s < 40; s++)
            yurut(&u, .5, 45 * sin(an() * 1.1), 0);
        k->kol = false;
        sn(4);
        D.c[a].sus = true;
        D.c[h].sus = false;
    }
    k->kol = true;
    kart_ac(k);
    bekle_yazi(k, "ARAMA", 6);
    yurut(&y, 3, 0, 0);
    double t = izle(&y, &h, 1, 2, 240, &j);
    birak(k);
    return t;
}

static void s_yuru(void) {
    int iyi = 0, N = 10;
    double top = 0, en = 0, uz;
    for (int i = 0; i < N; i++) {
        double t = bir_yuruyus(900 + i, i >= 8, false, &uz);
        iyi += t > 0;
        top += t > 0 ? t : 0;
        en = fmax(en, t);
        if (t < 0)
            printf("      tohum %d: %.0f m öteden başladı, 4 dakikada bulamadı%s\n", 900 + i, uz,
                   i >= 8 ? " (verici dikine)" : "");
    }
    bak(iyi >= N - 1,
        "20-28 m öteden, ne yana bakarsa baksın, oku izleyerek: %d/%d kişi 2 metre yakınına vardı, ortalama %.0f s, en "
        "uzunu %.0f s",
        iyi, N, top / (iyi ? iyi : 1), en);
}

static void s_kol(void) {
    kart *k = cihaz(2, 1, 0, 0);
    kurban(0, 8, 3, 20);
    kart_ac(k);
    sn(9);
    int iyi = 0;
    double en_gec_dur = 0, en_gec_bas = 0, en_gec_bul = 0;
    for (int i = 0; i < 6; i++) {
        double t = an();
        k->kol = true;
        double r = 0, b = an();
        while (an() - b < 8 && !mesafe_oku(k, &r))
            sn(.05);
        en_gec_bul = fmax(en_gec_bul, an() - b);
        yayin_t y = yayin_olc(k, t + .15);
        bool sus = y.n == 0;
        en_gec_dur = fmax(en_gec_dur, y.n ? y.son - t : 0);
        t = an();
        k->kol = false;
        sn(4.1 + .13 * i);
        y = yayin_olc(k, t);
        en_gec_bas = fmax(en_gec_bas, y.n ? y.ilk - t : 99);
        iyi += sus && r > 0 && y.n && y.ilk - t < 3;
    }
    bak(iyi == 6,
        "kol 6 kez ARA-YAYIN: ARA'da hiç yayın yok, en geç %.1f s'de cihazı gördü, YAYIN'a dönünce en geç %.1f s'de "
        "ilk darbe",
        en_gec_bul, en_gec_bas);
    double t = an();
    sn(6);
    yayin_bak(k, t, "sonunda");
    saglam(k, "çip");
}

static void s_coklu(void) {
    kart *k = cihaz(3, 1, 0, 0);
    int hedef[3] = {kurban(0, 5, 2, 10), kurban(9, 9, 7, 80), kurban(-14, 6, 11, 200)}, isaretli = 0, j;
    yuruyen y = {.k = k, .i = 0};
    k->kol = true;
    kart_ac(k);
    bekle_yazi(k, "ARAMA", 6);
    double t = bekle_yazi(k, "3 CİHAZ", 25), b = an();
    bak(t >= 0, "üç gömülü cihazı da %.0f s içinde saydı", t);
    while (isaretli < 3 && izle(&y, hedef, 3, 1.5, 150, &j) >= 0) {
        yurut(&y, 2, 0, 0);
        bas(k, .15);
        if (bekle_yazi(k, "BULDUN MU?", 1) < 0) {
            satirlar(k);
            break;
        }
        bas(k, 1.0);
        isaretli += bekle_yazi(k, "İŞARETLİ", 1.5) >= 0;
        hedef[j] = -1;
        yurut(&y, 2, 0, 0);
    }
    bak(isaretli == 3, "oku izleyerek %d cihaz bulundu ve işaretlendi, %.0f s'de", isaretli, an() - b);
    bak(bekle_yazi(k, "BAŞKA YOK", 10) >= 0, "üçü de işaretlenince ekranda BAŞKA YOK");
    saglam(k, "çip");
}

static void elde(kart *k, double s) {  // elde hafifçe oynuyor, yoksa 2 dakika sonra yayına döner
    for (double b = an(); an() - b < s;) {
        k->sensor.ivme[0] = .1 * sin(3 * an());
        sn(.5);
    }
}

// Aynı numarada bırakılmış iki cihaz: ritmi ve frekansı aynı.  İlki bulunup işaretlenince ikincisi "bulundu" sanılmamalı;
// ilki dakikalar sonra yeniden duyulunca da yeni biri sanılmamalı.
static void s_ayni_no(void) {
    int N = 4, buldu = 0, gorundu = 0, kare = 0, tek = 0;
    for (int i = 0; i < N; i++) {
        yeni_dunya();
        kart *k = cihaz(1800 + i, 1, 0, 0);
        int a = kurban(0, 4, 1, 20 * i), b = kurban(9, 11, 1, 70 * i);
        D.c[a].f += 1;
        D.c[b].f -= 1;
        D.c[b].bas = D.c[a].bas + .25 + .13 * i;
        D.c[b].sus = true;
        k->kol = true;
        kart_ac(k);
        bekle_yazi(k, "ARAMA", 6);
        elde(k, 14);
        bas(k, .15);
        if (bekle_yazi(k, "BULDUN MU?", 1) >= 0)
            bas(k, 1.0);
        bool isaretlendi = bekle_yazi(k, "BAŞKA YOK", 6) >= 0;
        D.c[a].sus = true;  // ilkinden uzaklaştık
        D.c[b].sus = false;
        elde(k, 15);
        double r = 0, g, y;
        gercek(&D, 0, b, &g, &y);
        bool v = mesafe_oku(k, &r);
        gorundu += isaretlendi && v && fabs(r / g - 1) < .25;
        elde(k, i < 2 ? 30 : 200);  // ikisinde araya antenlerin yeniden ayarı da giriyor
        D.c[a].sus = false;
        for (int j = 0; j < 40; j++) {
            elde(k, .5);
            kare++;
            tek += ekranda(k, "1 CİHAZ");
        }
        buldu += isaretlendi;
        birak(k);
    }
    bak(buldu == N && gorundu == N, "aynı numaralı iki cihaz: ilki işaretlenince ikincisi gizlenmedi (%d/%d)", gorundu,
        N);
    bak(tek >= .9 * kare, "ilki 30-200 s sonra yeniden duyulunca bulunmuş olarak tanındı (karelerin %%%.0f'i)",
        100. * tek / kare);
}

static int cihaz_say(const kart *k) {  // sol üstteki "3 CİHAZ": 0 yazmıyorsa
    char m[16];
    return ekran_sayi(k, 0, 0, 1, m, sizeof m) > 0 && m[0] >= '0' && m[0] <= '9' ? atoi(m) : 0;
}

// Yanımızdaki arkadaş ARA'ya geç geçiyor: cihazı aramanın ilk saniyelerinde burnumuzun dibinde basıyor, sonra susuyor. Gömülü kişinin
// numarası da onunkiyle aynı. Arkadaşın darbesi alıcı daha ısınırken gelirse gömülü kişi "sürekli parazit" sanılıp gizlenmemeli.
static void s_arkadas(void) {
    // arama ekranı açıldıktan kaç saniye sonra: arkadaşın darbesi, kurbanın darbesi. Hepsi 0.3.0'dan önce kurbanı gizleyen anların çevresi
    static const double Z[][2] = {{0, .42},   {.06, .50}, {.12, .52}, {.12, .55},
                                  {.12, .57}, {.12, .60}, {.12, .62}, {.18, .66}};

    int N = 8, gordu = 0;
    double en_gec = 0;
    for (int i = 0; i < N; i++) {
        yeni_dunya();
        kart *k = cihaz(1900 + i % 3, 1, 0, 0);
        int a = kurban(0, 1, 4, 10), b = kurban(10.6, 10.6, 4, 60);
        D.c[a].f += 1;
        D.c[b].f -= 1;
        D.c[a].sus = D.c[b].sus = true;
        k->kol = true;
        kart_ac(k);
        bekle_yazi(k, "ŞERİT", 8);
        double t = an() - D.c[a].periyot;
        D.c[a].bas = t + Z[i][0];
        D.c[b].bas = t + Z[i][1];
        D.c[a].sus = D.c[b].sus = false;
        elde(k, 5);
        D.c[a].sus = true;
        double r = 0, g, y, u = an();
        gercek(&D, 0, b, &g, &y);
        while (an() - u < 14 && !(mesafe_oku(k, &r) && fabs(r / g - 1) < .3))
            elde(k, .5);
        bool v = an() - u < 14;
        gordu += v;
        if (v)
            en_gec = fmax(en_gec, an() - u);
        else
            printf("      darbeler %.2f ve %.2f s: gömülü cihaz hiç görünmedi\n", Z[i][0], Z[i][1]);
        birak(k);
    }
    bak(gordu == N, "arkadaş 5 s sonra susunca 15 m'deki aynı numaralı cihaz: %d/%d gösterildi, en geç %.1f s'de",
        gordu, N, en_gec);
}

// Bulunan cihaz yanı başımızda basmaya devam ederken az ötede ikinci biri var: "BAŞKA YOK" denmemeli
static void s_yanyana(void) {
    static const struct {
        int na, nb;
        double fark, rb;
    } T[] = {{3, 3, .15, 6}, {3, 3, .30, 9}, {1, 2, .15, 6}, {5, 9, .40, 12}, {0, 0, .20, 7}, {7, 7, .60, 15}};

    int N = 6, iyi = 0;
    double en_kotu = 1;
    for (int i = 0; i < N; i++) {
        yeni_dunya();
        kart *k = cihaz(1920 + i, 1, 0, 0);
        int a = kurban(.3, .9, T[i].na, 25 * i), b = kurban(T[i].rb * .6, T[i].rb * .8, T[i].nb, 40 * i);
        D.c[b].bas = D.c[a].bas + T[i].fark;
        D.c[b].f += T[i].na == T[i].nb ? 1.5 : 0;
        D.c[b].sus = true;
        k->kol = true;
        kart_ac(k);
        bekle_yazi(k, "ARAMA", 6);
        elde(k, 12);
        bas(k, .15);
        if (bekle_yazi(k, "BULDUN MU?", 1) >= 0)
            bas(k, 1.0);
        bool is = bekle_yazi(k, "BAŞKA YOK", 6) >= 0;
        D.c[b].sus = false;
        elde(k, 8);
        int g = 0, n = 0;
        double r, u, y;
        gercek(&D, 0, b, &u, &y);
        for (int j = 0; j < 40; j++, n++) {
            elde(k, .5);
            g += mesafe_oku(k, &r) && fabs(r / u - 1) < .35;
        }
        iyi += is && g >= .8 * n;
        en_kotu = fmin(en_kotu, (double)g / n);
        if (!is || g < .8 * n)
            printf("      %d. durum (no %d ve %d, %.0f ms, %.0f m): işaretlendi %d, karelerin %%%.0f'inde göründü\n", i,
                   T[i].na, T[i].nb, T[i].fark * 1e3, T[i].rb, is, 100. * g / n);
        birak(k);
    }
    bak(iyi == N,
        "işaretlenen cihaz 1 m'de basmayı sürdürürken 6-15 m'deki ikinci kişi: %d/%d durumda göründü (en kötüsünde "
        "karelerin %%%.0f'i)",
        iyi, N, en_kotu * 100);
}

// Aynı numarada iki kişinin darbeleri üst üste: tek cihaz gibi görünür. Biri bulunup işaretlenince ekran "BULUNANI KAPAT" demeli,
// kapatılınca öbürü ortaya çıkmalı ya da (darbeler neredeyse aynı andaysa) yazı kalkmayarak kendini belli etmeli
static void s_bitisik(void) {
    static const double FARK[] = {.012, .03, .05, .07, .09, .11, .14, .18};
    int N = 8, uyardi = 0, belli = 0, cikti = 0;
    for (int i = 0; i < N; i++) {
        yeni_dunya();
        kart *k = cihaz(1940 + i, 1, 0, 0);
        int a = kurban(1, 2, 6, 25 * i), b = kurban(-2, 2.5, 6, 40 * i);
        D.c[a].f += 1;
        D.c[b].f -= 1;
        D.c[b].bas = D.c[a].bas + FARK[i];
        k->kol = true;
        kart_ac(k);
        bekle_yazi(k, "ARAMA", 6);
        elde(k, 14);
        for (int j = 0; j < 2; j++) {  // ayrı ayrı görünüyorlarsa ikisi de işaretlenir
            bas(k, .15);
            if (bekle_yazi(k, "BULDUN MU?", 1) >= 0)
                bas(k, 1.0);
            elde(k, 3);
            double r;
            if (j || !mesafe_oku(k, &r))
                break;
            cikti++;  // ikincisi zaten görünüyor
            belli++;
            uyardi++;
            goto sonraki;
        }
        uyardi += ekranda(k, "BULUNANI KAPAT");
        D.c[a].sus = true;
        elde(k, 9);
        double r;
        bool v = mesafe_oku(k, &r);
        cikti += v;
        belli += v || ekranda(k, "BULUNANI KAPAT");
        if (!v && !ekranda(k, "BULUNANI KAPAT"))
            printf("      %.0f ms fark: ikinci kişi gizli kaldı\n", FARK[i] * 1e3);
    sonraki:
        birak(k);
    }
    bak(uyardi == N && belli == N,
        "aynı numaralı iki kişinin darbeleri 12-180 ms arayla: %d/%d cihaz ikincisini ya hemen gösterdi ya \"BULUNANI "
        "KAPAT\" dedi; "
        "kapatılınca %d'inde ikinci kişi göründü, %d'inde yazı kalkmadı",
        uyardi, N, cikti, belli - cikti);
}

// Tek verici var ve çok yakında: yükselteç doyar, ADC'nin ve doymanın yarattığı hayaletler ikinci cihaz gibi görünmemeli
static void s_tek_yakin(void) {
    static const double R[] = {.3, .45, .6, .8, 1, 1.3, 1.6, 2, 3, 5};
    int N = 30, temiz = 0, kare = 0, fazla = 0, ilk_iyi = 0;
    for (int i = 0; i < N; i++) {
        yeni_dunya();
        kart *k = cihaz(2000 + i, 1, 0, 0);
        double rr = R[i % 10], ac = 2 * M_PI * rst(k), r = 0, g, y;
        int h = kurban(rr * sin(ac), rr * cos(ac), i % 13, 360 * rst(k));
        if (i % 13 == 0)
            D.c[h].f += 60 * (rst(k) - .5);
        D.c[h].yer[2] = -.1;
        k->kol = true;
        kart_ac(k);
        bekle_yazi(k, "ŞERİT", 8);
        gercek(&D, 0, h, &g, &y);
        double b = an();
        while (an() - b < 5 && !mesafe_oku(k, &r))
            sn(.05);
        ilk_iyi += r > 0 && (g < .8 ? r < 1.2 : fabs(r / g - 1) < .3);
        int f = 0;
        for (int j = 0; j < 40; j++) {
            sn(.25);
            kare++;
            f += cihaz_say(k) > 1;
        }
        fazla += f;
        temiz += !f;
        if (f)
            printf("      %.2f m, %+.0f Hz: karelerin %%%.0f'inde birden çok cihaz\n", rr, D.c[h].f - 457000, f / .4);
        birak(k);
    }
    bak(!fazla, "tek verici, 0.3-5 m: %d/%d cihaz hep tek cihaz gösterdi (karelerin %%%.1f'inde fazlası var)", temiz, N,
        100. * fazla / kare);
    bak(ilk_iyi == N, "ilk gösterilen mesafe %d/%d kez doğru (%%30)", ilk_iyi, N);
}

// Y anteninin telleri ters takılmış, kimse test etmemiş. Kişi olduğu yerde sağa sola dönünce ok kendini düzeltmeli
static void s_ok_ogren(void) {
    int N = 8, iyi = 0, yanlis = 0, kalici = 0;
    double en_gec = 0;
    for (int i = 0; i < N; i++) {
        yeni_dunya();
        kart *k = cihaz(1960 + i, 1, 0, 0);
        bool ters = i % 4 != 3;  // dörtte biri doğru takılmış: onlarda ok bozulmamalı
        k->an.isaret[0] = i & 1 ? -1 : 1;
        k->an.isaret[1] = (ters ? -1 : 1) * k->an.isaret[0];
        k->an.isaret[2] = i & 2 ? -1 : 1;
        devre_hesapla(k);
        double uz = 8 + 2 * i, ac = 40 + 100 * i;
        int h = kurban(uz * sin(ac * M_PI / 180), uz * cos(ac * M_PI / 180), 1 + i, 77 * i);
        yuruyen y = {.k = k, .i = 0};
        k->kol = true;
        kart_ac(k);
        bekle_yazi(k, "ŞERİT", 8);
        double b = an(), dogru = -1, g, yo;
        for (int s = 0; s < 40; s++) {
            yurut(&y, .5, 45 * sin(an() * 1.1), 0);
            gercek(&D, 0, h, &g, &yo);
            double e = ekran_oku_acisi(k);
            if (e < 900 && sar180(e - yo) > 30)
                dogru = -1;
            else if (e < 900 && dogru < 0)
                dogru = an() - b;
        }
        bool ok = dogru >= 0;
        iyi += ok;
        yanlis += !ok && !ters;
        if (ok)
            en_gec = fmax(en_gec, dogru);
        else
            printf("      cihaz %d (%s takılı): ok %.0f°, gerçek %.0f°\n", i, ters ? "ters" : "doğru",
                   ekran_oku_acisi(k), yo);
        k->kol = false;  // öğrendiğini aramadan çıkarken saklar
        sn(4);
        kart_ac(k);
        kalici += bekle_yazi(k, "OK YÖNÜ: ÖĞRENDİ", 5) >= 0;
        birak(k);
    }
    bak(iyi == N,
        "tellerin yönü bilinmeyen %d cihazın %d'inde ok, kişi sağa sola dönerken en geç %.0f s'de kendini düzeltti", N,
        iyi, en_gec);
    bak(kalici == N, "%d/%d cihaz öğrendiğini hafızaya yazdı", kalici, N);
}

// Bulunan kişi işaretlendi, arayan BEKLEME'ye geçti (kazıyor). Dönünce bulduğu kişi yeniden "bulunmamış" görünmemeli
static void s_bekleme(void) {
    int N = 3, iyi = 0;
    for (int i = 0; i < N; i++) {
        yeni_dunya();
        kart *k = cihaz(1980 + i, 1, 0, 0);
        kurban(1, 2, 3 + i, 25 * i);
        k->kol = true;
        kart_ac(k);
        bekle_yazi(k, "ARAMA", 6);
        elde(k, 14);
        bas(k, .15);
        if (bekle_yazi(k, "BULDUN MU?", 1) >= 0)
            bas(k, 1.0);
        bool a = bekle_yazi(k, "BAŞKA YOK", 6) >= 0;
        menu_sec(k, 4);
        a &= bekle_yazi(k, "BEKLEME", 3) >= 0;
        elde(k, 30 + 60 * i);
        double t = an();
        bak(yayin_olc(k, t - 25).n == 0, "BEKLEME'de %d s boyunca yayın yok", 30 + 60 * i);
        bas(k, .1);
        elde(k, 9);
        int yok = 0;
        for (int j = 0; j < 20; j++) {
            elde(k, .5);
            yok += ekranda(k, "BAŞKA YOK");
        }
        iyi += a && yok >= 18;
        birak(k);
    }
    bak(iyi == N, "BEKLEME'den dönünce bulunmuş kişi bulunmuş olarak kaldı (%d/%d)", iyi, N);
}

static void s_ekransiz(void) {
    kart *k = cihaz(4, 1, 0, 0);
    k->ekran.a.yok = true;
    kart_ac(k);
    sn(14);
    yayin_bak(k, 0, "ekran takılı değilken");
    bak(yayin_olc(k, 0).ilk < 8, "ilk darbe %.1f s'de", yayin_olc(k, 0).ilk);
    k->ekran.a.yok = false;  // tel sallanıyordu, oturdu
    bak(bekle_yazi(k, "YAYIN TAMAM", 12) >= 0, "ekran sonradan gelince kendiliğinden açıldı");
    k->ekran.a.yok = true;
    kurban(0, 6, 4, 0);
    double t = an();
    k->kol = true;
    sn(10);
    bak(bip_say(k, t + 2, an(), 1500, 3500) >= 5, "ekransız ARAMA'da cihazı sesle bildiriyor (%d bip)",
        bip_say(k, t + 2, an(), 1500, 3500));
    saglam(k, "çip");
}

static void s_hat(void) {
    kart *k = cihaz(5, 1, 0, 0);
    k->hat_takili = true;
    kart_ac(k);
    sn(16);
    yayin_bak(k, 0, "ekran/sensör hattı toprağa kısa devreyken");
    kurban(0, 6, 4, 0);
    double t = an();
    k->kol = true;
    sn(9);
    bak(bip_say(k, t + 2, an(), 1500, 3500) >= 4, "ARAMA'da cihazı sesle bildiriyor (%d bip)",
        bip_say(k, t + 2, an(), 1500, 3500));
    k->hat_takili = false;
    double r, b = an();
    while (an() - b < 10 && !mesafe_oku(k, &r))
        sn(.1);
    bak(an() - b < 10, "kısa devre kalkınca ekran %.1f s sonra geri geldi", an() - b);
    bak(!k->hata_say && !k->sifirlama, "kural ihlali %d%s%s, sıfırlanma %d", k->hata_say, k->hata_say ? ": " : "",
        k->hata_say ? k->hata[0] : "", k->sifirlama);
}

static void s_sh1106(void) {
    kart *k = cihaz(6, 1, 0, 0);
    k->ekran.tur = 1;
    kart_ac(k);
    bak(bekle_yazi(k, "YAYIN TAMAM", 9) >= 0, "SH1106'lı ekran modülünde de yazılar okunuyor (iki nokta sola kayık)");
    saglam(k, "çip");
}

static void s_sensorsuz(void) {
    kart *k = cihaz(7, 1, 0, 0);
    k->sensor.a.yok = true;
    int h = kurban(7, 7, 5, 45);
    kart_ac(k);
    bak(bekle_yazi(k, "SENSÖR: YOK", 3) >= 0, "açılışta SENSÖR: YOK yazıyor");
    sn(12);
    yayin_bak(k, 0, "hareket sensörü bozukken");
    k->kol = true;
    sn(8);
    double r = 0, g, y;
    gercek(&D, 0, h, &g, &y);
    bool v = mesafe_oku(k, &r);
    bak(v && sar180(ekran_oku_acisi(k) - y) < 20, "ARAMA çalışıyor: %.1f m (gerçek %.1f), ok hatası %.0f°", r, g,
        sar180(ekran_oku_acisi(k) - y));
    // sensör yokken kıpırdayıp kıpırdamadığı bilinemez: iki dakika tuşa basılmazsa yayına dönmeli
    bas(k, .1);
    double t = an();
    sn(112);
    bak(yayin_olc(k, t).n == 0, "sensörsüz ARAMA'da son tuştan sonraki 112 s boyunca aramayı sürdürdü");
    bak(bekle_yazi(k, "TUŞA BAS", 14) >= 0, "sonra \"TUŞA BAS\" diye geri sayım başladı");
    bas(k, .1);
    sn(20);
    bak(yayin_olc(k, t).n == 0, "tuşa basınca aramaya devam etti");
    sn(128);
    yayin_t w = yayin_olc(k, t);
    bak(w.n >= 2, "kimse basmayınca %.0f s sonra kendiliğinden yayında", w.n ? w.ilk - t : -1);
    saglam(k, "çip");
}

// Sensör aramanın ortasında susuyor (ekranla aynı teller), sonra geri geliyor
static void s_sensor_kaybi(void) {
    kart *k = cihaz(30, 1, 0, 0);
    int h = kurban(6, 8, 5, 45);
    yuruyen y = {.k = k, .i = 0};
    k->kol = true;
    kart_ac(k);
    sn(8);
    k->sensor.a.yok = true;
    yurut(&y, 2, 20, 0);
    k->sensor.a.yok = false;
    yurut(&y, 6, 0, 0);
    for (int i = 0; i < 6; i++)
        yurut(&y, .5, i & 1 ? -70 : 70, 0);
    yurut(&y, .2, -60, 0);
    double g, yo;
    gercek(&D, 0, h, &g, &yo);
    bak(sar180(ekran_oku_acisi(k) - yo) < 25, "sensör 2 s sustu, geri gelince ok yine dönüşü izliyor (hata %.0f°)",
        sar180(ekran_oku_acisi(k) - yo));
    double t = an();
    sn(150);
    yayin_t w = yayin_olc(k, t);
    bak(w.n >= 2, "ardından kıpırdamadan kaldı: %.0f s sonra kendiliğinden yayında", w.n ? w.ilk - t : -1);
    saglam(k, "çip");
}

static void s_kristal(void) {
    kart *k = cihaz(8, 1, 0, 0);
    k->kristal_yok = true;
    kart_ac(k);
    bak(bekle_yazi(k, "24 MHZ KRİSTAL", 4) >= 0, "kristal çalışmazsa ekranda söylüyor");
    sn(8);
    bak(yayin_olc(k, 0).n == 0 && bip_say(k, 0, an(), 700, 900) >= 3,
        "yanlış frekansta yayın yapmıyor, ötüyor (%d bip)", bip_say(k, 0, an(), 700, 900));
    k->kristal_yok = false;  // ısındı, çalışmaya başladı
    double t = an();
    sn(20);
    yayin_t y = yayin_olc(k, t);
    bak(y.n >= 3 && k->yeniden_say == 1, "kristal sonradan çalışınca kendini yeniden başlattı, %.0f s'de yayında",
        y.n ? y.ilk - t : -1);
}

// Ayar sayfası yazılırken pil çıkmış: çip orayı okurken "düzeltilemeyen bit hatası" verir
static void s_bozuk_ayar(void) {
    kart *k = cihaz(31, 1, 0, 0);
    k->sayfa_bozuk = true;
    kart_ac(k);
    sn(12);
    yayin_bak(k, 0, "ayar sayfası yarım yazılmışken");
    bas(k, 1.0);
    bas(k, .1);
    bas(k, .1);
    bas(k, 1.0);
    bekle_yazi(k, "KISA: DEĞİŞTİR", 3);
    bas(k, .1);
    bas(k, 1.0);
    bak(bekle_yazi(k, "KUTUYA DA YAZ", 3) >= 0 && !k->sayfa_bozuk, "yeni ayar yazılınca sayfa silindi ve düzeldi");
    kart_ac(k);
    double t = an();
    sn(12);
    yayin_bak(k, t, "ondan sonraki açılışta");
    saglam(k, "çip");
}

static void s_unutulan(void) {  // yayını durduran ekranlar açık kalırsa cihaz kendiliğinden yayına dönmeli
    kart *k = cihaz(32, 1, 0, 0);
    kart_ac(k);
    sn(10);
    menu_sec(k, 2);
    bak(bekle_yazi(k, "KISA: DEĞİŞTİR", 3) >= 0, "CİHAZ NO ekranı açık bırakıldı");
    double t = an();
    sn(20);
    yayin_t y = yayin_olc(k, t);
    bak(y.n >= 3, "%.0f s sonra yeniden yayında", y.n ? y.ilk - t : -1);
    menu_sec(k, 2);
    sn(1);
    t = an();
    k->kol = true;
    t = bekle_yazi(k, "ŞERİT", 6);
    bak(t >= 0, "aynı ekrandayken kol ARA'ya alınınca %.1f s'de aramaya geçti", t);
    menu_sec(k, 5);
    bak(ekranda(k, "GÜRÜLTÜ"), "ARAMA'da AYRINTI sayfası açık bırakıldı, cihaz kıpırdamıyor");
    t = an();
    sn(150);
    y = yayin_olc(k, t);
    bak(y.n >= 2, "%.0f s sonra kendiliğinden yayında", y.n ? y.ilk - t : -1);
    k->kol = false;
    sn(6);
    menu_sec(k, 0);
    sn(2);
    t = an();
    sn(70);
    y = yayin_olc(k, t);
    bak(y.n >= 3, "GRUP TESTİ açık bırakıldı, kimse gelmedi: %.0f s sonra yeniden yayında", y.n ? y.ilk - t : -1);
    saglam(k, "çip");
}

static void anten_boz(kart *k, int eksen, bool kisa) {  // tel koptu (endüktans yok) ya da sarımlar birbirine değiyor
    k->an.L[eksen] = kisa ? k->an.L[eksen] * .02 : 1;
    k->an.Q[eksen] = kisa ? 1 : 60;
    for (int j = 0; j < 3; j++)
        k->an.A[eksen][j] *= kisa ? .02 : 0;
    devre_hesapla(k);
}

static void s_anten(void) {
    static const char *const ad[] = {"X", "Y", "Z"};
    for (int e = 0; e < 3; e++)
        for (int kisa = 0; kisa < 2; kisa++) {
            yeni_dunya();
            kart *k = cihaz(20 + e * 2 + kisa, 1, 0, 0);
            anten_boz(k, e, kisa);
            kart_ac(k);
            char s[32], *ne = kisa ? "kısa devre" : "kopuk";
            snprintf(s, sizeof s, "%s TEL KOPUK / KISA", ad[e]);
            bak(bekle_yazi(k, s, 9) >= 0, "%s anteni %s: açılışta \"%s\" yazıyor", ad[e], ne, s);
            sn(14);
            if (e == 0)
                bak(ekranda(k, "X ANTENİNE BAK") && bip_say(k, 8, an(), 2900, 3100) >= 6,
                    "%s anteni %s: yayın çıkmıyor, ekranda uyarı ve sürekli alarm", ad[e], ne);
            else
                yayin_bak(k, 0, "yayın bundan etkilenmiyor");
            int h = kurban(5, 7, 4, 35);
            k->kol = true;
            sn(9);
            double r = 0, g, y;
            gercek(&D, 0, h, &g, &y);
            bool v = mesafe_oku(k, &r);
            bak(v, "kalan iki antenle ARAMA yine buluyor: %.1f m (gerçek %.1f)", r, g);
            saglam(k, "çip");
            birak(k);
        }
}

static void s_pil(void) {
    static const double V[] = {3.9, 3.6, 3.4, 3.2, 3.05};
    for (int i = 0; i < 5; i++) {
        yeni_dunya();
        kart *k = cihaz(40 + i, 1, 0, 0);
        k->an.pil = V[i] + .02;
        k->an.pil_r = 1.0;  // soğuk alkalin
        kart_ac(k);
        sn(15);
        char s[48];
        snprintf(s, sizeof s, "3 pil toplam %.2f V", V[i]);
        yayin_bak(k, 0, s);
        const char *uy = ekranda(k, "SON!")      ? "SON!"
                         : ekranda(k, "BİTİYOR") ? "BİTİYOR"
                         : ekranda(k, "AZALDI")  ? "AZALDI"
                                                 : "yok";
        static const char *const UY[] = {"yok", "AZALDI", "BİTİYOR", 0, "SON!"};
        if (UY[i])  // 3.2 V tam sınırda: iki uyarıdan biri
            bak(!strcmp(uy, UY[i]), "pil uyarısı: %s", uy);
        int h = kurban(0, 15, 3, 10);
        k->kol = true;
        sn(9);
        double r = 0, g, y;
        gercek(&D, 0, h, &g, &y);
        bool v = mesafe_oku(k, &r);
        bak(v && fabs(r / g - 1) < .35, "aynı pille ARAMA 15 m'dekini buluyor: %.1f m (gerçek %.1f)", r, g);
        saglam(k, "çip");
        birak(k);
    }
}

static void s_tus(void) {
    kart *k = cihaz(9, 1, 0, 0);
    k->tus = true;  // tuş basılı kalmış halde açıldı, hiç bırakılmıyor
    kart_ac(k);
    sn(22);
    bak(!k->dfu && yayin_olc(k, 0).ilk < 12, "tuş takılıyken açıldı: ilk darbe %.1f s'de", yayin_olc(k, 0).ilk);
    yayin_bak(k, 0, "tuş takılıyken");
    k->tus = false;
    sn(3);
    double t = an();
    k->tus = true;  // yayındayken takıldı (menü açılır)
    sn(25);
    k->tus = false;
    sn(25);
    t = an();
    sn(6);
    yayin_bak(k, t, "yayındayken 25 s basılı kaldıktan sonra");
    bak(!k->hata_say && !k->sifirlama, "kural ihlali %d%s%s, sıfırlanma %d", k->hata_say, k->hata_say ? ": " : "",
        k->hata_say ? k->hata[0] : "", k->sifirlama);
}

static void s_menu_unut(void) {  // menüye girip unutan kişinin cihazı yayına dönmeli
    kart *k = cihaz(10, 1, 0, 0);
    kart_ac(k);
    sn(10);
    double t = an();
    bas(k, 1.2);
    sn(45);
    yayin_t y = yayin_olc(k, t + 1.5);
    bak(y.n >= 3, "YAYIN menüsü açık unutuldu: %.0f s sonra yeniden yayında", y.n ? y.ilk - t : -1);
    saglam(k, "çip");
}

static void s_hareketsiz(void) {
    kart *k = cihaz(11, 1, 0, 0);
    k->kol = true;
    kart_ac(k);
    sn(119);
    bak(yayin_olc(k, 0).n == 0, "ARA'da 2 dakika kıpırdamadı: henüz yayın yok");
    bak(bekle_yazi(k, "SN SONRA", 10) >= 0 && bip_say(k, an() - 1, an() + 5, 3100, 3300) + 1 > 0,
        "sonra geri sayım başlıyor");
    double t = an();
    sn(26);
    yayin_t y = yayin_olc(k, t);
    bak(y.n >= 3, "%.0f s sonra kendiliğinden yayında (kol hâlâ ARA'da)", y.n ? y.ilk - t : -1);
    yayin_bak(k, t, "hareketsizlik yayını");
    saglam(k, "çip");
    birak(k);
    // kıpırdayan kişi yayına düşmemeli
    yeni_dunya();
    k = cihaz(12, 1, 0, 0);
    k->kol = true;
    kart_ac(k);
    yuruyen w = {.k = k, .i = 0};
    sn(5);
    for (int i = 0; i < 20; i++) {
        yurut(&w, 1, 5, .5);
        yurut(&w, 7, 0, 0);
    }
    bak(yayin_olc(k, 0).n == 0, "ara ara kıpırdayan kişi 165 s boyunca ARAMA'da kaldı");
}

// Verici yokken hayalet cihaz göstermemeli.  kat: kendi parazitinin hesaplanan değerin kaç katı olduğu
static void s_hayalet(void) {
    static const double KAT[] = {1, 3};
    for (int j = 0; j < 2; j++) {
        int hay = 0, N = 6;
        for (int i = 0; i < N; i++) {
            yeni_dunya();
            kart *k = cihaz(1100 + 10 * j + i, 1, 0, 0);
            k->pz.kat = KAT[j];
            k->kol = true;
            kart_ac(k);
            yuruyen y = {.k = k, .i = 0};
            sn(4);
            int g = 0;
            for (int s = 0; s < 80; s++) {
                double r;
                yurut(&y, .5, 6, .8);
                g += mesafe_oku(k, &r);
            }
            hay += g > 0;
            birak(k);
        }
        bak(!hay, "verici yok, kendi paraziti hesaplananın %.0f katı: 40 s yürüyüşte %d/%d cihaz hayalet gösterdi",
            KAT[j], hay, N);
    }
}

static void s_dis_parazit(void) {  // telsiz, telefon, bilgisayar: sabit tonlar

    static const struct {
        double df, H;
    } T[] = {{0, 30e-9}, {37, 100e-9}, {-52, 300e-9}, {450, 1e-6}, {-300, 100e-9}, {90, 3e-6}};

    for (int i = 0; i < 6; i++) {
        yeni_dunya();
        kart *k = cihaz(1200 + i, 1, 0, 0);
        D.d[0] = (dis_ton){457000 + T[i].df, {T[i].H * .8, T[i].H * .5, T[i].H * .33}, 0, 1e9};
        D.nd = 1;
        k->kol = true;
        kart_ac(k);
        sn(4);
        int g = 0;
        double r = 0;
        for (int s = 0; s < 60; s++) {
            sn(.2);
            g += mesafe_oku(k, &r);
        }
        double uy = 5 * cbrt(1.146e-5 / T[i].H),
               m = uy < 12 ? uy * .5 : 8;  // paraziti bastıracak kadar yakındaki cihaz
        int h = kurban(0, m, 3, 15);
        double b = an(), ge, y;
        while (an() - b < 9 && !(mesafe_oku(k, &r) && r < m * 2))
            sn(.1);
        sn(1.5);
        gercek(&D, 0, h, &ge, &y);
        bool v = mesafe_oku(k, &r);
        bak(g <= 12 && v && fabs(r / ge - 1) < .4,
            "%+4.0f Hz'te %4.0f nA/m sabit parazit: %d/60 karede hayalet, %.0f m'deki cihaz %s %.1f m (gerçek %.1f)",
            T[i].df, T[i].H * 1e9, g, m, v ? "bulundu," : "YOK", r, ge);
        birak(k);
    }
}

// Kol ARA'ya çevrilirken bir metre ötedeki kişi hâlâ yayında. Antenler o sırada ayarlanıyor; ayar bozulursa sonraki aramada
// mesafe ve ok yanlış çıkar.
static void s_dipdibe(void) {
    int N = 10, iyi = 0;
    double mh = 0, oh = 0;
    for (int i = 0; i < N; i++) {
        yeni_dunya();
        kart *k = cihaz(1700 + i, 1, 0, 0);
        double r, g, y;
        int a = kurban(0, 1, 5, 360 * rst(k)), b = kurban(12 * sin(i), 12 * cos(i), 2, 40 * i);
        D.c[a].periyot = .75;
        D.c[a].sure = .11;
        D.c[a].bas = D.c[b].bas = .07 * i;
        kart_ac(k);
        sn(5);
        k->kol = true;
        sn(2);
        D.c[a].sus = true;
        sn(12);
        gercek(&D, 0, b, &g, &y);
        bool v = mesafe_oku(k, &r);
        double e = v ? fabs(r / g - 1) : 9, o = v ? sar180(ekran_oku_acisi(k) - y) : 180;
        iyi += e < .15 && o < 20;
        mh = fmax(mh, e);
        oh = fmax(oh, o);
        birak(k);
    }
    bak(iyi == N,
        "yanı başındaki cihaz yayındayken ARA'ya geçen %d cihazın %d'i sonradan uzaktakini doğru gösterdi (mesafe "
        "hatası en çok %%%.0f, ok hatası en çok %.0f°)",
        N, iyi, mh * 100, oh);
}

// Cepten çıkan cihaz soğuyor: ferritin geçirgenliği düşer, üç antenin endüktansı kayar
static void s_soguma(void) {
    double r, g, y, o1 = 0, o2 = 0, m1 = 0, m2 = 0;
    int N = 2, iyi = 0;
    for (int i = 0; i < N; i++) {
        yeni_dunya();
        kart *k = cihaz(1720 + i, 1, 0, 0);
        int h = kurban(12 * sin(1 + i), 12 * cos(1 + i), 2, 50 * i);
        gercek(&D, 0, h, &g, &y);
        k->kol = true;
        kart_ac(k);
        sn(9);
        for (int e = 0; e < 3; e++)
            k->an.L[e] *= .97 - .005 * e;
        devre_hesapla(k);
        sn(6);
        bool v = mesafe_oku(k, &r);
        m1 = fmax(m1, v ? fabs(r / g - 1) : 9);
        o1 = fmax(o1, v ? sar180(ekran_oku_acisi(k) - y) : 180);
        elde(k, 175);
        v = mesafe_oku(k, &r);
        double e = v ? fabs(r / g - 1) : 9, o = v ? sar180(ekran_oku_acisi(k) - y) : 180;
        m2 = fmax(m2, e);
        o2 = fmax(o2, o);
        iyi += e < .15 && o < 20;
        birak(k);
    }
    bak(iyi == N,
        "endüktans aramanın ortasında %%3 kaydı: önce mesafe hatası en çok %%%.0f, ok %.0f°; üç dakikada bir yapılan "
        "ayardan sonra %%%.0f, ok %.0f°",
        m1 * 100, o1, m2 * 100, o2);
}

// EN 300 718-1: alıcı 80 nA/m'yi duymalı (4.3.1.3), 450 kHz'te 25 dBµA/m'lik (17.8 µA/m) bir yayın varken bile (4.3.2.3)
static void s_engelleme(void) {
    for (int j = 0; j < 2; j++) {
        int N = 8, bul = 0, hay = 0;
        double gec = 0;
        for (int i = 0; i < N; i++) {
            yeni_dunya();
            kart *k = cihaz(1500 + 10 * j + i, 1, 0, 0);
            yonelt(&D.c[0], 0, 0, 0);
            if (j) {
                D.d[0] = (dis_ton){450000, {17.8e-6 * .5, 17.8e-6 * .8, 17.8e-6 * .33}, 0, 1e9};
                D.nd = 1;
            }
            k->kol = true;
            kart_ac(k);
            sn(9);
            double r, b = an();
            hay += mesafe_oku(k, &r);
            kurban(0, 10 * cbrt(1.432 / .080), 3, 0);  // karşılıklı, 80 nA/m
            while (an() - b < 10 && !mesafe_oku(k, &r))
                sn(.1);
            if (mesafe_oku(k, &r)) {
                bul++;
                gec = fmax(gec, an() - b);
            }
            birak(k);
        }
        bak(bul == N && !hay, "80 nA/m'lik yayın%s: %d/%d cihaz duydu, en geç %.1f s'de; yayın yokken hayalet %d",
            j ? ", yanında 450 kHz'te 17.8 µA/m varken" : "", bul, N, gec, hay);
    }
}

static void s_yakin(void) {
    kart *k = cihaz(13, 1, 0, 0);
    int h = kurban(0, 8, 6, 0);
    k->kol = true;
    kart_ac(k);
    sn(7);
    double onceki = 99;
    int iyi = 0, n = 0;
    printf("         gerçek -> ekran (m):");
    for (double r = 8; r > .24; r *= .8) {
        D.c[h].yer[1] = r;
        sn(2.6);
        double m = -1, g, y;
        gercek(&D, 0, h, &g, &y);
        bool v = mesafe_oku(k, &m);
        printf(" %.2f->%.1f", g, m);
        iyi += v && m <= onceki + .11 && (g < .5 || fabs(m / g - 1) < .3);
        n++;
        onceki = m;
    }
    printf("\n");
    bak(iyi == n, "8 metreden 0.25 metreye yaklaşırken sayı hep küçüldü, 0.5 m'ye kadar hata %%30'un altında (%d/%d)",
        iyi, n);
    saglam(k, "çip");
}

static void s_yavas(void) {
    kart *k = cihaz(14, 1, 0, 0);
    k->yavas = 1.5;
    for (int i = 0; i < 6; i++)
        kurban(6 * cos(i), 8 + 2 * i, 1 + i, 40 * i);
    k->kol = true;
    kart_ac(k);
    sn(25);
    double r;
    bool v = mesafe_oku(k, &r);
    bak(!k->kacan && v,
        "işlemci %%50 yavaş sayıldı, altı verici var: kaçan paket %ld, en uzun sinyal hesabı %.1f ms (sınır 16)",
        k->kacan, k->pencere_en / (double)TIK_MS);
    bak(!k->hata_say && !k->sifirlama, "kural ihlali %d%s%s, sıfırlanma %d", k->hata_say, k->hata_say ? ": " : "",
        k->hata_say ? k->hata[0] : "", k->sifirlama);
}

static void s_ayar(void) {  // cihaz numarasını değiştir, pili çıkar tak
    kart *k = cihaz(15, 0, 0, 0);
    kart_ac(k);
    sn(9);
    double p0 = yayin_olc(k, 0).p_en_az;
    bas(k, 1.0);  // uzun basış: menü
    bool m = bekle_yazi(k, "GRUP TESTİ", 2) >= 0;
    bas(k, .1);
    bas(k, .1);  // CİHAZ NO satırı
    bas(k, 1.0);
    m &= bekle_yazi(k, "KISA: DEĞİŞTİR", 3) >= 0;
    bas(k, .1);
    bas(k, .1);
    bas(k, .1);
    bas(k, 1.0);
    bool kay = bekle_yazi(k, "KUTUYA DA YAZ", 3) >= 0;
    sn(6);
    double t = an();
    sn(6);
    double p1 = yayin_olc(k, t).p_en_az;
    kart_ac(k);  // pil çıkarılıp takıldı
    t = an();
    sn(12);
    double p2 = yayin_olc(k, t).p_en_az;
    double fark = fabs(p1 - p0);
    bak(m && kay && (fabs(fark - .051) < .002 || fabs(fark - .153) < .002),
        "menüden numara 3 artırıldı: ritim %.0f ms'den %.0f ms'ye geçti", p0 * 1e3, p1 * 1e3);
    bak(fabs(p2 - p1) < .002, "pil çıkıp takılınca numara hafızada kaldı (%.0f ms)", p2 * 1e3);
    saglam(k, "çip");
}

static void s_dfu(void) {
    kart *k = cihaz(16, 0, 0, 0);
    k->tus = true;
    kart_ac(k);
    bak(bekle_yazi(k, "USB YÜKLE", 2) >= 0, "tuş basılı açılınca USB YÜKLEME ekranı");
    sn(1);
    k->tus = false;
    sn(.5);
    k->tus = true;
    sn(1);
    bak(k->dfu && !k->hata_say, "bırakıp yeniden basınca ST'nin yükleyicisine geçti");
}

static void s_bekci(void) {  // örnekleme donanımı ortada kalırsa cihaz kendini toparlamalı
    kart *k = cihaz(17, 1, 0, 0);
    kurban(0, 9, 2, 0);
    k->kol = true;
    kart_ac(k);
    sn(8);
    double r = 0;
    bool once = mesafe_oku(k, &r);
    k->dma_ariza = true;
    sn(20);
    bool sonra = mesafe_oku(k, &r);
    bak(once && k->sifirlama == 1 && sonra,
        "ARAMA'da örnekleme durdu: bekçi köpeği cihazı yeniden başlattı, arama geri geldi (%d sıfırlanma)",
        k->sifirlama);
}

static void s_uzun(void) {
    kart *k = cihaz(18, 1, 0, 0);
    kart_ac(k);
    sn(45);
    bak(!k->ekran.acik, "30 s sonra ekran kapandı");
    double t = an();
    uint64_t u = k->uyku;
    sn(300);
    yayin_bak(k, t, "ekran kapalı 5 dakika");
    yayin_t y = yayin_olc(k, t);
    bak(y.p_en_cok - y.p_en_az < .003, "ritim kaymıyor: aralıklar arasında en çok %.1f ms fark",
        (y.p_en_cok - y.p_en_az) * 1e3);
    bak((k->uyku - u) / (300 * TIK_HZ) > .85, "zamanın %%%.0f'inde işlemci uykuda", (k->uyku - u) / (3 * TIK_HZ));
    bas(k, .1);
    double u2 = bekle_yazi(k, "YAYIN TAMAM", 2);
    bak(u2 >= 0, "tuşa basınca ekran %.1f s'de geri geliyor", u2 + .2);
    saglam(k, "çip");
}

static void s_grup(void) {
    kart *a = cihaz(19, 1, 0, 0), *b = cihaz(1019, 1, 0, 1);
    D.c[1].yer[1] = 1.0;
    kart_ac(a);
    kart_ac(b);
    bekle_yazi(a, "TUŞ: GRUP TESTİ", 9);
    bas(a, .1);
    bak(bekle_yazi(a, "FREKANS", 15) >= 0, "GRUP TESTİ 1 metredeki ikinci cihazı ölçtü");
    bak(bekle_yazi(a, "TAMAM", 6) >= 0, "sonuç TAMAM (iki cihaz da rastgele üretilmiş)");
    saglam(a, "ölçen");
    saglam(b, "ölçülen");
}

static void s_oz_test(void) {
    int iyi = 0, N = 6, m0 = 999, m1 = 0, g0 = 999, g1 = 0;
    for (int i = 0; i < N; i++) {
        yeni_dunya();
        kart *k = cihaz(1300 + i, 1, 0, 0);
        kart_ac(k);
        sn(9);
        menu_sec(k, 3);
        bool a = bekle_yazi(k, "KENDİNİ TEST  V", 15) >= 0;
        sn(.5);
        char y[32];  // "MENZİL 41 M  4 NA/M"
        int ha = ekran_sayi(k, 42, 54, 1, y, sizeof y), me = atoi(y),
            gu = ekran_sayi(k, 42 + 6 * (ha + 4), 54, 1, y, sizeof y) ? atoi(y) : -1;
        m0 = me < m0 ? me : m0, m1 = me > m1 ? me : m1, g0 = gu < g0 ? gu : g0, g1 = gu > g1 ? gu : g1;
        bas(k, .1);
        bool ok = a && bekle_yazi(k, "HER ŞEY TAMAM", 4) >= 0;
        iyi += ok;
        if (!ok)
            satirlar(k);
        birak(k);
    }
    bak(iyi == N,
        "KENDİNİ TEST: rastgele üretilmiş %d sağlam cihazın %d'i HER ŞEY TAMAM dedi; yazdıkları menzil %d-%d m, "
        "gürültü %d-%d nA/m",
        N, iyi, m0, m1, g0, g1);

    // yanlış sarılmış bobin: ne yapılacağını söylemeli
    static const struct {
        int e;
        double kat;
        const char *s;
    } B[] = {{0, 1.75, "X 1 SARIM SÖK"}, {0, .70, "X 1 SARIM EKLE"}, {1, 1.55, "Y 1 SARIM SÖK"},
             {1, .70, "Y 1 SARIM EKLE"}, {2, 1.55, "Z 1 SARIM SÖK"}, {2, .75, "Z 1 SARIM EKLE"}};

    for (int i = 0; i < 6; i++) {
        yeni_dunya();
        kart *k = cihaz(60 + i, 0, 0, 0);
        k->an.L[B[i].e] *= B[i].kat;
        devre_hesapla(k);
        kart_ac(k);
        bak(bekle_yazi(k, B[i].s, 9) >= 0, "bobinin endüktansı %.2f katıyken açılışta \"%s\" yazıyor", B[i].kat,
            B[i].s);
        birak(k);
    }
}

// Ekranın iç saatinin bir harmoniği 457 kHz'in tam üstünde: kendini test bunu fark edip sessiz bir saat seçmeli, seçimi saklamalı
static void s_ekran_parazit(void) {
    kart *k = cihaz(25, 1, 0, 0);
    k->pz.ekran = 40e-9;
    k->pz.ekran_hz = 368320;
    kart_ac(k);
    sn(9);
    int once = k->ekran.saat >> 4;
    menu_sec(k, 3);
    bak(bekle_yazi(k, "SESSİZ AYAR ARANIYOR", 12) >= 0,
        "ekran 40 nA/m parazit yapıyor (menzili yarıya indirir): kendini test fark etti");
    bool a = bekle_yazi(k, "KENDİNİ TEST  V", 25) >= 0;
    sn(.5);
    bas(k, .1);
    a &= bekle_yazi(k, "HER ŞEY TAMAM", 4) >= 0;
    bak(a && k->ekran.saat >> 4 != once, "ekranın saatini %d. koddan %d. koda aldı, sonuç HER ŞEY TAMAM", once,
        k->ekran.saat >> 4);
    int yeni = k->ekran.saat;
    kart_ac(k);
    sn(4);
    bak(k->ekran.saat == yeni, "pil çıkıp takılınca da aynı ayarla açıldı");
    kurban(0, 25, 3, 0);
    k->kol = true;
    double r = 0, b = an();
    while (an() - b < 15 && !mesafe_oku(k, &r))
        sn(.1);
    bak(r > 0, "ardından 25 m'deki cihazı %.1f s'de buldu", an() - b);
    saglam(k, "çip");
}

static void s_ok_yonu(void) {  // Y'nin iki teli ters takılmış
    kart *k = cihaz(21, 1, 0, 0);
    k->an.isaret[1] = -1;
    devre_hesapla(k);
    int h = kurban(2.1, 2.1, 5, 45 + 180);
    k->kol = true;
    kart_ac(k);
    sn(6);
    menu_sec(k, 6);
    bool a = bekle_yazi(k, "SAĞ ÖNE KOY", 3) >= 0;
    bas(k, .1);
    bool b = bekle_yazi(k, "KAYDEDİLDİ", 12) >= 0;
    bak(a && b, "OK YÖNÜ TESTİ bitti ve kaydedildi");
    D.c[h].yer[0] = 5;
    D.c[h].yer[1] = 5;
    sn(9);
    double g, y;
    gercek(&D, 0, h, &g, &y);
    bak(sar180(ekran_oku_acisi(k) - 45) < 15, "Y anteni ters takılı olduğu halde ok sağ öne bakıyor (%.0f°)",
        ekran_oku_acisi(k));
    kart_ac(k);
    sn(9);
    bak(sar180(ekran_oku_acisi(k) - 45) < 15, "pil çıkıp takılınca da doğru (%.0f°)", ekran_oku_acisi(k));
    saglam(k, "çip");
}

static void s_rastgele(void) {  // kolu ve tuşu rastgele kurcala; sonunda YAYIN'a alınınca mutlaka yayın yapmalı
    int iyi = 0, N = 4, ihlal = 0;
    for (int i = 0; i < N; i++) {
        yeni_dunya();
        kart *k = cihaz(1400 + i, 1, 0, 0);
        kurban(0, 7, 3, 20);
        kurban(6, 4, 9, 70);
        yuruyen y = {.k = k, .i = 0};
        kart_ac(k);
        sn(4);
        double b = an();
        while (an() - b < 240) {
            double u = rst(k);
            if (u < .25)
                k->kol = !k->kol;
            else if (u < .75)
                k->tus = !k->tus;
            yurut(&y, .02 + (rst(k) < .3 ? 3 : .6) * rst(k), 60 * (rst(k) - .5), .3);
        }
        k->tus = false;
        k->kol = true;
        sn(.5);
        k->kol = false;
        sn(14);
        double t = an();
        sn(5);
        yayin_t q = yayin_olc(k, t);
        iyi += q.n >= 4 && q.h_en_az > .5;
        ihlal += k->hata_say + k->sifirlama;
        if (q.n < 4)
            satirlar(k);
        birak(k);
    }
    bak(iyi == N, "4'er dakika rastgele kol ve tuş: %d/%d cihaz sonunda doğru yayında", iyi, N);
    bak(!ihlal, "bu sırada kural ihlali ya da sıfırlanma: %d", ihlal);
}

static void s_iki(void) {  // iki tam cihaz: birinin yazılımı yayında, öbürününki aramada
    kart *a = cihaz(22, 1, 0, 0), *b = cihaz(1022, 1, 6, 16);
    yonelt(&D.c[1], 130, 0, 0);
    a->kol = true;
    kart_ac(a);
    kart_ac(b);
    yuruyen y = {.k = a, .i = 0, .bakis = 90};
    yurut(&y, 11, 0, 0);
    double r = 0, g, yo;
    gercek(&D, 0, 1, &g, &yo);
    bool v = mesafe_oku(a, &r);
    bak(v && fabs(r / g - 1) < .3, "iki sanal cihaz: 17 m'de ekranda %.1f m (alana göre %.1f)", r, g);
    int hedef = 1, j;
    double t = izle(&y, &hedef, 1, 2, 90, &j);
    bak(t > 0, "biri öbürünü oku izleyerek %.0f s'de buldu", t);
    saglam(a, "arayan");
    saglam(b, "gömülü");
}

// ================================================================ rastgele üretilmiş çok sayıda cihaz
static void uret(int N, uint64_t tohum,
                 bool duz) {  // duz: anten telleri doğru sırada (okun yönünü öğrenemeyen eski sürüm için)
    for (int i = 0; i < N; i++) {
        yeni_dunya();
        kart *k = cihaz(tohum + i, 1, 0, 0);
        if (!duz)
            teller(k);
        kart_ac(k);
        sn(7.5);
        bool anten = !ekranda(k, "SARIM") && !ekranda(k, "KOPUK");
        yayin_t y = yayin_olc(k, 0);
        double kat = rst(k) < .8 ? 1 : 3, uz = 4 + 26 * rst(k);
        bool yok = rst(k) < .25;
        k->pz.kat = kat;
        yonelt(&D.c[0], 360 * rst(k), 0, 0);
        int h = yok ? -1 : kurban(0, uz, (int)(13 * rst(k)), 360 * rst(k));
        yonelt(&D.c[0], 360 * rst(k), 0, 0);
        k->kol = true;
        sn(2);
        double b = an(), r = -1, g = 0, yo = 0, bul = -1;
        int kare = 0, cok = 0;
        yuruyen yr = {.k = k, .i = 0, .bakis = atan2(D.c[0].ek[0][0], D.c[0].ek[0][1]) * 180 / M_PI};
        for (int s = 0; s < 100; s++) {
            yurut(&yr, .1, 45 * sin(an() * 1.1), 0);  // sağa sola bakınıyor
            double q;
            cok += cihaz_say(k) > 1;
            if (mesafe_oku(k, &q)) {
                kare++;
                r = q;
                if (bul < 0)
                    bul = an() - b;
            }
        }
        double ok = ekran_oku_acisi(k);
        if (h >= 0)
            gercek(&D, 0, h, &g, &yo);
        // cihaz  yayın(darbe, s aralık, Hz, µA/m)  L sapmaları  kat  verici var mı, gerçek m, ekrandaki m, ok hatası, bulma süresi, görünen kare,
        // ihlal, sıcaklık, Q, birden çok cihaz yazan kare
        printf("U %d %d %d %.4f %.4f %.1f %.3f %.3f %.2f %.3f %.3f %.3f %.0f %.2f %.2f %.1f %.1f %d %d %.0f %.1f %d\n",
               (int)(tohum + i), anten, y.n, y.p_en_az, y.p_en_cok, y.f - 457000, y.h_en_az, y.h_en_cok, y.ilk,
               k->an.L[0] / 68.5e-6, k->an.L[1] / 199.3e-6, k->an.L[2] / 93.6e-6, kat, g, r,
               ok < 900 && h >= 0 ? sar180(ok - yo) : -1, bul, kare, k->hata_say + k->sifirlama + (int)k->kacan,
               k->an.T - 273, k->an.Q[0], cok);
        fflush(stdout);
        birak(k);
    }
}

// Bobinler hesaplanan endüktanstan ne kadar sapabilir?  Kapalı BSS138'lerin sığası 25-50 pF arasında oynar, iki uçta da bakılır
static void kapsama(void) {
    kart *k = kart_yap(BIN, 1);
    devre_oku(&k->dv, DEVRE);
    for (int c = 25; c <= 50; c += 25) {
        double L0[3], en[3][2] = {{0}}, yer[3][2] = {{0}};
        devre_uret(k, 0);
        k->an.coss = c * 1e-12;
        memcpy(L0, k->an.L, sizeof L0);
        for (int s = 0; s <= 130; s++) {
            double f = .45 * pow(1.01, s);
            for (int e = 0; e < 3; e++)
                k->an.L[e] = L0[e] * f;
            devre_hesapla(k);
            for (int e = 0; e < 3; e++)
                for (int uc = 0; uc < 2; uc++) {  // en küçük ve en büyük kodda hangi endüktans rezonansta
                    double u = devre_test_v(k, e, uc ? (e < 2 ? 31 : 15) : 0) / f;
                    if (u > en[e][uc]) {
                        en[e][uc] = u;
                        yer[e][uc] = f;
                    }
                }
        }
        printf("kapalı anahtar %d pF: ", c);
        for (int e = 0; e < 3; e++)
            printf("  %c %.1f µH, izin %%%+.0f ... %%%+.0f", "XYZ"[e], L0[e] * 1e6, 100 * (yer[e][1] - 1),
                   100 * (yer[e][0] - 1));
        printf("\n");
    }
    birak(k);
}

// ================================================================ ana program
static const struct {
    const char *ad, *ne;
    void (*f)(void);
} S[] = {
    {"acilis", "pil takıldı, kol YAYIN'da", s_acilis},
    {"yayin", "rastgele üretilmiş cihazların yayını", s_yayin},
    {"bul", "rastgele üretilmiş cihazlarla arama, 5-25 m", s_bul},
    {"yuru", "oku izleyerek yürüyüş", s_yuru},
    {"iki", "iki tam cihaz birbirini buluyor", s_iki},
    {"kol", "YAYIN-ARA geçişleri", s_kol},
    {"coklu", "üç gömülü cihaz, işaretleme", s_coklu},
    {"ayni_no", "aynı numaralı iki cihaz, işaretin korunması", s_ayni_no},
    {"arkadas", "arama başlarken yanımızdaki cihaz basıyor", s_arkadas},
    {"yanyana", "bulunan cihaz basarken az ötedeki ikincisi", s_yanyana},
    {"bitisik", "aynı numaralı iki kişinin darbeleri değiyor", s_bitisik},
    {"bekleme", "BEKLEME'den aramaya dönüş", s_bekleme},
    {"yakin", "ince arama", s_yakin},
    {"tek_yakin", "tek ve çok yakın verici: hayalet olmamalı", s_tek_yakin},
    {"hayalet", "verici yokken cihaz görmemeli", s_hayalet},
    {"dis_parazit", "dışarıdan gelen sabit tonlar", s_dis_parazit},
    {"engelleme", "standardın duyarlılık ve engelleme sınavı", s_engelleme},
    {"dipdibe", "yanındaki cihaz yayındayken ARA'ya geçmek", s_dipdibe},
    {"soguma", "arama sürerken antenlerin kayması", s_soguma},
    {"ekransiz", "ekran takılı değil / sonradan geliyor", s_ekransiz},
    {"hat", "ekran ve sensör hattı kısa devre", s_hat},
    {"sh1106", "yanlış ekran sürücüsü (SH1106)", s_sh1106},
    {"sensorsuz", "hareket sensörü bozuk", s_sensorsuz},
    {"sensor_kaybi", "hareket sensörü aramada susup geri geliyor", s_sensor_kaybi},
    {"kristal", "24 MHz kristal çalışmıyor", s_kristal},
    {"bozuk_ayar", "ayar sayfası yarım yazılmış", s_bozuk_ayar},
    {"anten", "her antenin kopuk ve kısa devre hali", s_anten},
    {"pil", "zayıflayan pil", s_pil},
    {"tus", "takılı kalan tuş", s_tus},
    {"menu", "açık unutulan menü", s_menu_unut},
    {"unutulan", "yayını durduran ekranlar açık kalırsa", s_unutulan},
    {"hareketsiz", "ARA'da kıpırdamadan kalan kişi", s_hareketsiz},
    {"yavas", "işlemci hesaptan yavaş çıkarsa", s_yavas},
    {"ayar", "cihaz numarası kalıcı hafızada", s_ayar},
    {"dfu", "USB'den yükleme moduna giriş", s_dfu},
    {"bekci", "donanım takılırsa kendini toparlama", s_bekci},
    {"uzun", "uzun süreli yayın", s_uzun},
    {"grup", "grup testi ekranı", s_grup},
    {"oz_test", "kendini test ve sarım önerisi", s_oz_test},
    {"ekran_parazit", "ekranın iç saati 457 kHz'e denk geliyor", s_ekran_parazit},
    {"ok_yonu", "Y anteni ters takılı, test ediliyor", s_ok_yonu},
    {"ok_ogren", "antenlerin yönü bilinmiyor, kendi öğreniyor", s_ok_ogren},
    {"rastgele", "rastgele kurcalama", s_rastgele},
};

#define NS ((int)(sizeof S / sizeof S[0]))

int main(int c, char **v) {
    if (c < 3) {
        fprintf(stderr, "kullanım: sanal cihaz.bin devre.txt [senaryo... | uret N [tohum]]\n");
        return 2;
    }
    BIN = v[1];
    DEVRE = v[2];
    setvbuf(stdout, 0, _IOLBF, 0);
    if (c > 4 && !strcmp(v[3], "uret")) {
        uret(atoi(v[4]), c > 5 ? strtoull(v[5], 0, 10) : 100000, c > 6);
        return 0;
    }
    if (c > 3 && !strcmp(v[3], "kapsama")) {
        kapsama();
        return 0;
    }
    if (c > 5 && !strcmp(v[3], "yuru")) {  // sanal ... yuru N tohum [kurulmus]: çok sayıda yürüyüş
        for (int i = 0; i < atoi(v[4]); i++) {
            double uz, t = bir_yuruyus(strtoull(v[5], 0, 10) + i, false, c > 6, &uz);
            printf("Y %d %.1f %.0f\n", atoi(v[5]) + i, uz, t);
        }
        return 0;
    }
    int is = (int)sysconf(_SC_NPROCESSORS_ONLN), calisan = 0, kac = 0, basarisiz = 0;

    static struct {
        pid_t p;
        FILE *f;
        int s, durum;
        bool bitti;
    } G[NS];

    for (int i = 0; i < NS; i++) {
        bool sec = c == 3;
        for (int j = 3; j < c; j++)
            sec |= !strcmp(v[j], S[i].ad);
        if (sec)
            G[kac++].s = i;
    }
    int siradaki = 0, yazilan = 0;
    while (yazilan < kac) {
        while (calisan < is && siradaki < kac) {
            G[siradaki].f = tmpfile();
            fflush(stdout);
            if (!(G[siradaki].p = fork())) {
                dup2(fileno(G[siradaki].f), 1);
                dunya_kur(&D);
                gecti = kaldi = 0;
                S[G[siradaki].s].f();
                yeni_dunya();
                int izin = !strcmp(S[G[siradaki].s].ad, "bekci");  // orada takılmayı bilerek yaratıyoruz
                bak(!ihlal_n && sifir_n == izin,
                    "senaryodaki %d cihazda çipin kurallarına aykırı iş: %d%s%s, bekçi köpeği sıfırlaması: %d", cihaz_n,
                    ihlal_n, ihlal_n ? ", ilki: " : "", ilk_ihlal, sifir_n);
                printf("#%d %d\n", gecti, kaldi);
                fflush(stdout);
                _exit(kaldi > 0);
            }
            siradaki++;
            calisan++;
        }
        int d;
        pid_t p = wait(&d);
        for (int i = 0; i < siradaki; i++)
            if (G[i].p == p) {
                G[i].bitti = true;
                G[i].durum = d;
                calisan--;
            }
        while (yazilan < kac && G[yazilan].bitti) {
            char l[2048];
            int a = 0, b = 0;
            printf("%s: %s\n", S[G[yazilan].s].ad, S[G[yazilan].s].ne);
            rewind(G[yazilan].f);
            while (fgets(l, sizeof l, G[yazilan].f))
                if (sscanf(l, "#%d %d", &a, &b) != 2)
                    fputs(l, stdout);
            if (!a && !b) {
                printf("   KALDI  senaryo yarıda kesildi (durum %d)\n", G[yazilan].durum);
                b = 1;
            }
            gecti += a;
            kaldi += b;
            basarisiz += b > 0;
            fclose(G[yazilan++].f);
        }
    }
    printf("\n%d senaryo, %d kontrol: %d tamam, %d KALDI\n", kac, gecti + kaldi, gecti, kaldi);
    return basarisiz > 0;
}
