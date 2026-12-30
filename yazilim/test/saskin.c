// saskin.c — cihaz, kafası karışmış birini iyi yönlendiriyor mu?
//
// Cihazın GERÇEK kodu çalışır (arayuz.c'deki sahte donanım ve dünya ile). Elinde tutan ise hata yapan sanal bir insan:
//   * Cihazın içini bilmez. Sadece ekrana çizileni ve sesi algılar, onu da arada bir bakarak ve gecikmeyle.
//   * Yanlış yöne gider, donup kalır, cihazı eğer, tuşa yanlışlıkla basar, ince aramayı yarım bırakır.
//   * Bulduğunu sandığı yere sonda sokar. Doğru yerdeyse sahne biter, değilse zaman kaybeder ve yeniden arar.
//
// yazilim/ klasöründe:
//   gcc -O2 -DBILGISAYAR -Iinclude -Isrc test/saskin.c src/ekran.c src/dsp.c -lm -o /tmp/saskin
//   /tmp/saskin                          kişi başına 40 sahne, yaklaşık 7 dakika
//   /tmp/saskin 100 1                    sadece 1 numaralı kişi, 100 sahne
//   ACIK=1 /tmp/saskin 100 1             bulunamayan her sahneyi anlat
//   IZ=71 /tmp/saskin 72 1               71 numaralı sahneyi saniye saniye yaz
//   DERINLIK=3 UZAK=18 /tmp/saskin       derinliği ve başlangıç uzaklığını sabitle
//
// "acemi" uydurma değil: hata oranları, cihazı hiç kullanmamış 50 kişinin 100 aramasından (PMC12415072, tablo 2).
// Öbür kişilerdeki sıklıklar (dakikada kaç kere donar, kaç kere tuşa basar) TAHMİN: insanları değil, cihazın iki sürümünü
// karşılaştırmak için kullan.
#define SASKIN
#include "../src/ekran.h"

// ------------------------------------------------------------------------------------------ GÖZ: ekrana ne çizildi?
static struct {
    char s[16][40];
    int n;
    bool ok;
    float aci;  // okun gösterdiği yön, + = sağ
    char sayi[8];  // büyük yazılan mesafe
} goz;

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void goz_sil(void) {
    memset(&goz, 0, sizeof goz);
    ekran_sil();
}

static void goz_ekle(const char *s) {
    if (goz.n < 16)
        snprintf(goz.s[goz.n++], 40, "%s", s);
}

static void goz_orta(int y, int b, const char *s) {
    goz_ekle(s);
    yazi_orta(y, b, s);
}

static int goz_yazi(int x, int y, int b, const char *s) {
    if (b == 4)
        snprintf(goz.sayi, sizeof goz.sayi, "%s", s);
    else
        goz_ekle(s);
    return yazi(x, y, b, s);
}

static void goz_ok(int x, int y, int r, float a) {
    goz.ok = true;
    goz.aci = a;
    ok_ciz(x, y, r, a);
}

#define ekran_sil()        goz_sil()
#define yazi_orta(y, b, s) goz_orta(y, b, s)
#define yazi(x, y, b, s)   goz_yazi(x, y, b, s)
#define ok_ciz(x, y, r, a) goz_ok(x, y, r, a)
#include "arayuz.c"

static bool var(const char *s) {
    for (int i = 0; i < goz.n; i++)
        if (strstr(goz.s[i], s))
            return true;
    return false;
}

// "EN AZ" yazısının altındaki sayı, yoksa 0
static double en_az_yazan(void) {
    for (int i = 0; i + 1 < goz.n; i++)
        if (!strcmp(goz.s[i], "EN AZ"))
            return atof(goz.s[i + 1]);
    return 0;
}

typedef enum { E_DIGER, E_OK, E_INCE, E_ARAMA, E_BASKA_YOK, E_MENU, E_YAYIN, E_BEKLEME, E_HAREKET, E_MESAJ } ekr;

static ekr ne_yaziyor(void) {
    if (var("UZUN: SEÇ"))
        return E_MENU;
    if (var("YAYIN YOK"))
        return E_BEKLEME;
    if (var("HAREKET?"))
        return E_HAREKET;
    if (var("İŞARETLİ") || var("ÇOK UZAK") || var("BULDUN MU") || var("ARA'DASIN") || var("ANTEN AYARI") ||
        var("AÇILIŞ"))
        return E_MESAJ;
    if (goz.sayi[0])
        return goz.ok ? E_OK : E_INCE;
    if (var("BAŞKA YOK") || var("2 KİŞİ"))
        return E_BASKA_YOK;
    if (var("ŞERİT"))
        return E_ARAMA;
    if (var("YAYIN"))
        return E_YAYIN;
    return E_DIGER;
}

// ------------------------------------------------------------------------------------------ KİŞİLER
typedef struct {
    const char *ad;
    float bakis, tepki;  // kaç saniyede bir ekrana bakar, gördüğüne kaç saniyede uyar
    float hiz;  // kaba aramada yürüyüş, m/s
    float hacsiz, hizli, ani, yuksek,
        dar;  // olasılık: ince aramada haç yok / hızlı / ani hareket / kardan yüksek / sondası dar
    float ok_yanlis;  // her bakışta oku yanlış anlama olasılığı
    float egme;  // cihazı ne kadar eğer, derece
    float tus, don, kac;  // dakikada: yanlışlıkla tuşa basma, donup kalma, ekrana bakmadan koşma
    float don_sn;  // donunca en çok kaç saniye
    float akil;  // cihaz yardım etmezse kaç saniyede kendi aklına gelir (ekran yanlış, sayı artık küçülmüyor)
    bool arkadas;  // yanındaki, cihazını YAYIN'da unutmuş
} kisi;

static const kisi KISI[] = {
    // ad              bakış tepki hız  haçsız hızlı ani  yük  dar  ok   eğme tuş don kaç don_sn akıl arkadaş
    {"egitimli", .7, .3, 1.4, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 12, false},
    {"acemi", 1.2, .6, 1.4, .35, .24, .24, .13, .33, .05, 12, 0, 0, 0, 0, 40, false},
    {"panikle kosan", 1.5, .8, 2.4, .6, 1, .6, .3, .5, .10, 20, 0, 0, 0, 0, 60, false},
    {"ekrana az bakan", 5, 1.5, 1.4, .35, .24, .24, .13, .33, .05, 12, 0, 0, 0, 0, 60, false},
    {"cihazi egen", 1.2, .6, 1.4, .35, .24, .24, .13, .33, .05, 70, 0, 0, 0, 0, 40, false},
    {"tusa basan", 1.2, .6, 1.4, .35, .24, .24, .13, .33, .05, 12, 3, 0, 0, 0, 40, false},
    {"donup kalan", 1.5, 1, 1.2, .35, .24, .24, .13, .33, .05, 12, 0, .4, 0, 180, 60, false},
    {"saga sola kosan", 1.5, .8, 1.8, .35, .5, .5, .13, .33, .05, 15, 0, 0, 1.5, 0, 60, false},
    {"arkadasi yayinda", 1.2, .6, 1.4, .35, .24, .24, .13, .33, .05, 12, 0, 0, 0, 0, 40, true},
    {"hepsi birden", 2.5, 1.2, 1.8, .5, .5, .5, .3, .5, .15, 45, 1.5, .3, .7, 60, 60, true},
};
#define KISI_SAY ((int)(sizeof KISI / sizeof KISI[0]))

// İnsanın zarı dünyanınkinden ayrı: cihazın kodu değişse de aynı sahne aynı kişiyle başlar.
static uint64_t zar_;

static double zar(void) {
    zar_ ^= zar_ << 13;
    zar_ ^= zar_ >> 7;
    zar_ ^= zar_ << 17;
    return (zar_ >> 11) * (1.0 / 9007199254740992.0);
}

static double zara(double a, double b) { return a + (b - a) * zar(); }

static double zarn(void) { return sqrt(-2 * log(zar() + 1e-12)) * cos(PI2_ * zar()); }

// ------------------------------------------------------------------------------------------ SANAL İNSAN
typedef enum { I_KABA, I_INCE, I_SONDA } isi;

static struct {
    const kisi *k;
    // bu sahnedeki huyları
    bool hacsiz, hizli, ani, yuksek;
    double sonda_r;
    // gördüğü ve düşündüğü
    double bakacak, uyacak;  // sıradaki bakış, son gördüğüne uyma anı (sn)
    ekr e, e_yeni;
    double sayi, sayi_yeni, aci, aci_yeni, enaz, enaz_yeni;
    double bx, by, sx, sy;  // bir önceki ve son baktığı yer
    bool kendi;  // ince aramaya cihaz söylemeden, kendi aklıyla geçti
    bool gordu, duz_tut, yavas;
    // yaptığı
    isi is;
    double yon, hizi;  // gitmek istediği yön (derece), hızı
    int kol;  // ince aramada haçın kaçıncı kolu
    double en_iyi, ix, iy, kx, ky;
    bool donuyor;  // en küçük sayının yerine geri yürüyor
    double sonda_bit, kac_bit, don_bit, tus_bit, tus_son;
    double enaz_kaba, enaz_t;  // kaba aramada gördüğü en küçük sayı ve zamanı
    double ters_ekran;  // "burada olmamalıydım" ekranı ne zamandır karşısında
    double hx, hy;  // sinyal yokken yürüdüğü nokta
    double burun_h, yan_h, egme_t;
    double arkadas_t;
    uint32_t duydugu;
    bool sikti;  // bip'ler zaten sıktı
    double ders;  // hedefi her kaçırışında biraz yavaşlar
    double kol_t;  // yan kolu YAYIN'a alıp geri çevirme
} I;

// sonuçlar
static struct {
    double basla, buldu;
    int yanlis_sonda;
    double sure[10];  // hangi ekranda kaç saniye geçti
    bool ince_gordu;
    double kaba, ince;  // ilk sondaya kadar kaba ve ince aramada geçen süre
    double ok_var, ok_ters;  // ok ekranda / ok kurbanın tersini gösteriyor (90 dereceden fazla yanlış)
    double hayalet;  // olandan fazla cihaz listelenen süre
} R;

#define KURBAN  G[0]
#define ARKADAS G[1]

static bool iz;  // IZ=<sahne>: o sahneyi saniye saniye yaz

static double kurbana(void) { return hypot(ax - KURBAN.x, ay - KURBAN.y); }

static void sonraki_kol(void) {
    I.kol++;
    I.donuyor = true;
}

static void inceye_basla(double sayi) {
    I.is = I_INCE;
    I.kol = 0;
    I.en_iyi = sayi;
    I.ix = I.kx = ax;
    I.iy = I.ky = ay;
    I.donuyor = false;
}

static void sondala(double t) {
    I.is = I_SONDA;
    // isabet 38-51 sn, boşa giden 105-114 sn sürüyor (aynı çalışma, tablo 3); boşa gidende bir kısmı yeniden aramadır
    I.sonda_bit = t + fmax(20, (kurbana() < I.sonda_r ? 45 : 75) + 12 * zarn());
}

// Cihaz "EN AZ 2.3" diyor ama kendisi 2.3'ü hiç görmedi: demek ki iki bakış arasında üstünden geçti, geri dönsün
static bool enaz_bak(void) {
    if (I.enaz <= 0 || I.enaz > I.en_iyi - 0.15)
        return false;
    double u = zara(.3, .9);
    I.en_iyi = I.enaz;
    I.ix = ax + u * (I.bx - ax);
    I.iy = ay + u * (I.by - ay);
    I.donuyor = true;
    if (I.kol > 0)
        I.kol--;
    return true;
}

// Ekrana bakıp gördüğüne uyma anı geldi
static void uy(double t) {
    const kisi *k = I.k;
    I.e = I.e_yeni;
    I.sayi = I.sayi_yeni;
    I.aci = I.aci_yeni;
    I.enaz = I.enaz_yeni;
    if (I.is == I_SONDA)
        return;
    bool sayili = I.e == E_OK || I.e == E_INCE;
    if (!sayili)
        return;
    if (I.is == I_KABA) {
        if (I.sayi < I.enaz_kaba * 0.95) {
            I.enaz_kaba = I.sayi;
            I.enaz_t = t;
        }
        // Cihaz ince aramayı açtı, ya da açmıyor ama insan sayının artık küçülmediğini kendisi fark etti
        if (I.e == E_INCE || (I.sayi < 8 && I.sayi < I.enaz_kaba * 1.3 && t - I.enaz_t > k->akil)) {
            inceye_basla(I.sayi);
            I.kendi = I.e != E_INCE;
            enaz_bak();
            return;
        }
        if (zar() < k->ok_yanlis)
            return;  // oku yanlış anladı: bildiği yöne devam
        I.yon = bas_ - I.aci;
        if (fabs(I.aci) > 120 && I.sayi < 12)
            I.ders = fmax(.45, I.ders * .85);  // yine geçmiş
        I.hizi = fmax(.7, (I.yavas && !I.hizli ? 0.8 : k->hiz) * (I.sayi < 12 ? I.ders : 1));
        return;
    }
    // ---- ince arama: sayılara bak, haçın kollarını dene
    if (I.sayi > fmax(8, 1.8 * I.en_iyi) || (I.e == E_OK && !I.kendi && !I.donuyor && zar() < .7)) {
        I.is = I_KABA;  // çok uzaklaştı ya da ok geri geldi: yine oka uy
        I.enaz_kaba = I.sayi;
        I.enaz_t = t;
        return;
    }
    if (enaz_bak())
        return;
    if (I.sayi < I.en_iyi - 0.04) {
        I.en_iyi = I.sayi;
        I.ix = ax;
        I.iy = ay;
    } else if (!I.donuyor && (I.sayi > I.en_iyi + fmax(0.3, 0.1 * I.en_iyi) ||
                              hypot(ax - I.kx, ay - I.ky) > fmax(1.5, 1.2 * I.en_iyi)))
        sonraki_kol();
}

static void bak(double t) {
    I.e_yeni = ne_yaziyor();
    I.sayi_yeni = atof(goz.sayi);
    I.aci_yeni = goz.aci;
    I.enaz_yeni = en_az_yazan();
    I.duz_tut = var("DÜZ TUT");
    I.yavas = var("YAVAŞLA");
    I.gordu = true;
    I.bx = I.sx;
    I.by = I.sy;
    I.sx = ax;
    I.sy = ay;
    I.uyacak = t + I.k->tepki * zara(.6, 1.4);
    I.bakacak = t + fmax(.3, -I.k->bakis * log(zar() + 1e-9));
    if (I.e_yeni == E_INCE)
        R.ince_gordu = true;
}

// Beklemediği bir ekran görünce ne yapar?  Kendi haline bırakır, sonra tuşa basar ya da kolu kapatıp açar.
static void yanlis_ekran(double t) {
    const kisi *k = I.k;
    bool ters = I.e == E_YAYIN || I.e == E_BEKLEME || I.e == E_BASKA_YOK || I.e == E_HAREKET || I.e == E_DIGER;
    if (!ters) {
        I.ters_ekran = 0;
        return;
    }
    if (!I.ters_ekran)
        I.ters_ekran = t;
    double bekledi = t - I.ters_ekran, sabir = k->akil * 0.4;
    if (I.e == E_HAREKET)
        return;  // kıpırdayınca zaten geçer
    if (I.e == E_BEKLEME || I.e == E_DIGER) {
        if (bekledi > sabir && t - I.tus_son > 3)
            I.tus_bit = t + 0.15, I.tus_son = t;
        if (bekledi > 3 * sabir + 10)
            I.kol_t = t, I.ters_ekran = 0;
        return;
    }
    if (I.e == E_BASKA_YOK && var("TUŞ:")) {  // ekranda ne yapacağı yazıyor
        if (bekledi > sabir && t - I.tus_son > 5)
            I.tus_bit = t + 0.2, I.tus_son = t;
        return;
    }
    if (bekledi > (I.e == E_YAYIN ? sabir : k->akil)) {
        I.kol_t = t;
        I.ters_ekran = 0;
    }
}

static void insan(void) {
    double t = T / 1000.0, dt = 0.05;
    const kisi *k = I.k;
    ekr simdi = ne_yaziyor();
    if (!R.basla) {
        if (simdi != E_ARAMA)
            return;
        R.basla = t;
        I.enaz_t = t;
    }
    R.sure[simdi] += dt;
    if (!R.yanlis_sonda && I.is != I_SONDA)
        *(I.is == I_KABA ? &R.kaba : &R.ince) += dt;
    if (simdi == E_OK || simdi == E_INCE) {
        verici_t l[EN_COK_VERICI];
        R.hayalet += dt * (dsp_vericiler(l) > NG);
        if (simdi == E_OK && kurbana() > 3) {
            R.ok_var += dt;
            R.ok_ters += dt * (fabs(sar(bas_ - goz.aci - atan2(KURBAN.y - ay, KURBAN.x - ax) * 57.29578)) > 90);
        }
    }
    if (iz && T % 1000 == 0)
        printf("    %4.0f sn  yer %5.1f m  ekran %-5s ok %4.0f  is %s kol %d%s  en az %.1f  not: %s\n", t - R.basla,
               kurbana(), goz.sayi, goz.aci, (const char *[]){"kaba", "ince", "SONDA"}[I.is], I.kol,
               I.donuyor ? " donuyor" : "", I.en_iyi, goz.n > 1 ? goz.s[goz.n - 2] : "");
    // ---- arkadaş 3-8 m yanında geziyor, cihazı yayında
    if (k->arkadas && NG > 1 && ARKADAS.L > 0) {
        double f = t * 0.15;
        ARKADAS.x = ax + (5.5 + 2.5 * sin(f * 1.7)) * cos(f);
        ARKADAS.y = ay + (5.5 + 2.5 * sin(f * 1.7)) * sin(f);
        ARKADAS.z = -yuk_ - 1.0;
        // sayı küçük ama bir türlü bulunmuyor: arkadaşının cihazından şüphelenir
        if ((I.e == E_OK || I.e == E_INCE) && I.sayi < 12)
            I.arkadas_t += dt;
        if (I.arkadas_t > k->akil * 1.5)
            ARKADAS.L = 0;
    }
    // ---- yanlışlıkla tuş
    if (k->tus > 0 && zar() < k->tus * dt / 60 && I.tus_bit < t)
        I.tus_bit = t + zara(.1, 1.1);
    tus_ = t < I.tus_bit;
    // ---- yan kol: YAYIN'a alıp 1,5 saniye sonra ARA'ya
    sw = !(I.kol_t > 0 && t - I.kol_t < 1.5);
    // ---- donup kalma: el titrer ama yürümez, ekrana bakmaz
    if (k->don > 0 && t > I.don_bit && zar() < k->don * dt / 60)
        I.don_bit = t + zara(10, k->don_sn);
    if (t < I.don_bit) {
        hareketli = false;
        donme = 0;
        // cihaz bağırmaya başlayınca kendine gelme ihtimali
        if (simdi == E_HAREKET && zar() < 0.15 * dt)
            I.don_bit = t;
        return;
    }
    hareketli = true;
    // ---- eğme
    if (t > I.egme_t) {
        I.egme_t = t + zara(3, 12);
        I.burun_h = k->egme * zara(-1, 1);
        I.yan_h = k->egme * zara(-.6, .6);
    }
    if (I.duz_tut && zar() < 0.5 * dt) {  // "DÜZ TUT" yazısını görünce ortalama 2 saniyede düzeltir
        I.burun_h *= .2;
        I.yan_h *= .2;
        I.egme_t = t + 20;
        I.duz_tut = false;
    }
    burun_ += fmax(-3, fmin(3, I.burun_h - burun_));
    yan_ += fmax(-3, fmin(3, I.yan_h - yan_));
    yuk_ += fmax(-.05, fmin(.05, (I.is == I_KABA || I.yuksek ? 1.0 : 0.1) - yuk_));
    // ---- bakış.  Uyarı sesi (700 Hz) ve birden sıklaşan bip'ler (ince arama) dikkatini çeker, ama her zaman değil
    bool yeni_ses = son_ses != I.duydugu;
    double ara_ = (son_ses - I.duydugu) / 1000.0;
    if (yeni_ses) {
        bool sik = ara_ > .12 && ara_ < .75;
        if (((son_hz == 700 && ara_ > .06) || (sik && !I.sikti)) && I.bakacak > t + .4 && zar() < .5)
            I.bakacak = t + .3;
        if (ara_ > .06)
            I.sikti = sik;
        I.duydugu = son_ses;
    }
    if (t >= I.bakacak)
        bak(t);
    if (I.gordu && t >= I.uyacak) {
        I.gordu = false;
        uy(t);
    }
    yanlis_ekran(t);
    // ---- ekrana bakmadan koşma
    if (k->kac > 0 && t > I.kac_bit && I.is != I_SONDA && zar() < k->kac * dt / 60) {
        I.kac_bit = t + zara(4, 15);
        I.yon = zara(0, 360);
        I.is = I_KABA;
        I.enaz_kaba = 99;
    }
    // ---- sonda
    if (I.is == I_SONDA) {
        donme = 0;
        if (t < I.sonda_bit)
            return;
        if (kurbana() < I.sonda_r) {
            R.buldu = t;
            bitis = T;  // sahne bitti
            return;
        }
        R.yanlis_sonda++;
        I.sonda_r = fmin(2, I.sonda_r * 1.4);  // bir dahakine daha geniş sondalar
        if (zar() < .6)
            I.hacsiz = false;  // sonda boşa gidince çoğu insan bu sefer iki yönde de arar
        ax += zara(-1, 1);
        ay += zara(-1, 1);
        I.is = I_KABA;
        I.enaz_kaba = 99;
        I.enaz_t = t;
        return;
    }
    double hedef = I.yon, v = I.hizi;
    if (t < I.kac_bit)
        v = k->hiz;
    else if (I.is == I_KABA && (I.e == E_ARAMA || I.e == E_BASKA_YOK || I.e == E_MESAJ)) {
        // sinyal yok: alanda gezin
        if (hypot(I.hx - ax, I.hy - ay) < 1.5) {
            I.hx = zara(-25, 25);
            I.hy = zara(-25, 25);
        }
        hedef = atan2(I.hy - ay, I.hx - ax) * 57.29578;
        v = k->hiz;
    } else if (I.is == I_KABA && I.e != E_OK && I.e != E_INCE)
        v = 0;  // ekrana ne olduğunu anlamaya çalışıyor
    else if (I.is == I_INCE) {
        v = I.hizli ? 1.0 : 0.3;
        if (I.donuyor) {
            double d = hypot(I.ix - ax, I.iy - ay);
            double g = atan2(I.iy - ay, I.ix - ax);
            v = fmin(I.hizli ? 1.2 : 0.7, d / dt);
            ax += v * dt * cos(g);
            ay += v * dt * sin(g);
            donme = 0;
            if (d < 0.05) {
                // en küçük sayının yerini tam hatırlamaz
                ax += 0.12 * zarn() * (I.hizli ? 2 : 1);
                ay += 0.12 * zarn() * (I.hizli ? 2 : 1);
                I.kx = ax;
                I.ky = ay;
                I.donuyor = false;
                if (I.kol >= (I.hacsiz ? 2 : 4))
                    sondala(t);
            }
            return;
        }
        // cihazı çevirmeden ileri, geri, sola, sağa
        double g = (bas_ + (const double[]){0, 180, 90, -90}[I.kol & 3]) / 57.29578;
        ax += v * dt * cos(g);
        ay += v * dt * sin(g);
        donme = 0;
        if (I.ani && zar() < 0.25 * dt) {  // ani hareket: cihazı savurur
            bas_ += zara(-70, 70);
            ax += zara(-.6, .6);
            ay += zara(-.6, .6);
        }
        return;
    }
    double a = sar(hedef - bas_);
    donme = fmax(-100, fmin(100, a * 3));
    if (fabs(a) > 60)
        v *= 0.2;
    ax += v * dt * cos(bas_ / 57.29578);
    ay += v * dt * sin(bas_ / 57.29578);
}

// ------------------------------------------------------------------------------------------ SAHNE
// Gömülme derinliği: ortanca 80 cm, yarısı 50-130 cm arası (İsviçre, 879 kişi, PMC3080528). 3 m'lik sonda yetsin diye en çok 2,8 m.
static double derinlik(void) {
    double d;
    do
        d = 0.8 * exp(0.71 * zarn());
    while (d < 0.3 || d > 2.8);
    return d;
}

static void sahne(const kisi *k, int no, double der, double uzak) {
    srand(9000 + no);
    zar_ = 88172645463325252ull + 7919ull * no;
    for (int i = 0; i < 20; i++)
        zar();
    memset(&I, 0, sizeof I);
    memset(&R, 0, sizeof R);
    memset(&h, 0, sizeof h);
    memset(&goz, 0, sizeof goz);
    ayar = (ayar_t){1.0f, 1, 1};
    I.k = k;
    I.hacsiz = zar() < k->hacsiz;
    I.hizli = zar() < k->hizli;
    I.ani = zar() < k->ani;
    I.yuksek = zar() < k->yuksek;
    I.sonda_r = zar() < k->dar ? 0.6 : 1.1;
    I.enaz_kaba = 99;
    I.hizi = k->hiz;
    I.ders = 1;
    double y = zara(0, 360) / 57.29578, r = uzak > 0 ? uzak : zara(12, 30), d = derinlik();
    NG = 1;
    KURBAN = bizimki(r * cos(y), r * sin(y), der > 0 ? der : d, 1 + no % 12);
    if (k->arkadas) {
        NG = 2;
        ARKADAS = yabanci(5, 0, 0);
    }
    ax = ay = 0;
    bas_ = zara(0, 360);  // kurban arkasında da kalabilir
    I.yon = bas_;
    donme = burun_ = yan_ = 0;
    yuk_ = 1;
    tus_ = false;
    hareketli = true;
    sw = 1;
    son_hz = 0;
    yavas_ = calisiyor = false;
    ilk_acilis = false;
    uzun = false;
    basti = 0;
    donus = 0;
    ses_sustur();
    dsp_sifirla();
    yuruyen = insan;
    hareket = T;
    bitis = T + 610000;
    t0_ = T;
    if (!setjmp(cik_))
        cihaz_main();
    tus_ = false;
}

static int kucuk(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

int main(int c, char **v) {
    int S = c > 1 ? atoi(v[1]) : 40, tek = c > 2 ? atoi(v[2]) : -1;
    double der = getenv("DERINLIK") ? atof(getenv("DERINLIK")) : 0, uzak = getenv("UZAK") ? atof(getenv("UZAK")) : 0;
    dsp_hazirla();
    if (tek <= 0)
        printf("Saskin arayan: %d sahne, 1 gomulu, 10 dakika. Sure = arama ekranindan sonda isabetine kadar.\n", S);
    for (int i = 0; i < KISI_SAY; i++) {
        if (tek >= 0 && i != tek)
            continue;
        int bul = 0, bul5 = 0, sonda = 0, kaza = 0, inc = 0;
        double *s = malloc(S * sizeof *s), ek[10] = {0}, top = 0, hay = 0, kab = 0, inc_ = 0, okv = 0, okt = 0;
        for (int n = 0; n < S; n++) {
            iz = getenv("IZ") && atoi(getenv("IZ")) == n;
            sahne(&KISI[i], n, der, uzak);
            if (R.buldu) {
                s[bul++] = R.buldu - R.basla;
                bul5 += R.buldu - R.basla < 300;
            } else if (getenv("ACIK"))
                printf("      sahne %3d bulunamadi: derinlik %.1f, uzaklik %.1f m, ekran %d, is %d, "
                       "yanlis sonda %d, 'baska yok' %.0f sn, ince gordu %d, h.r %.1f\n",
                       n, KURBAN.z, kurbana(), ne_yaziyor(), I.is, R.yanlis_sonda, R.sure[E_BASKA_YOK], R.ince_gordu,
                       h.r);
            sonda += R.yanlis_sonda;
            kaza += R.sure[E_BASKA_YOK] > 0;
            inc += R.ince_gordu;
            hay += R.hayalet;
            okv += R.ok_var;
            okt += R.ok_ters;
            kab += R.kaba / S;
            inc_ += R.ince / S;
            for (int e = 0; e < 10; e++) {
                ek[e] += R.sure[e];
                top += R.sure[e];
            }
        }
        qsort(s, bul, sizeof *s, kucuk);
        double ort = 0, kar = 0;
        int b3 = 0;
        for (int n = 0; n < bul; n++)
            ort += s[n] / bul, b3 += s[n] < 180;
        for (int n = 0; n < bul; n++)
            kar += (s[n] - ort) * (s[n] - ort) / bul;
        if (uzak > 0)
            printf("  %-17s ortalama %.0f +- %.0f sn, 3 dakikadan kisa %%%d | kaba %.0f sn, ince %.0f sn\n", KISI[i].ad,
                   ort, sqrt(kar), 100 * b3 / S, kab, inc_);
        double hepsi = ek[E_OK] + ek[E_INCE],
               kayip = ek[E_MENU] + ek[E_YAYIN] + ek[E_BEKLEME] + ek[E_BASKA_YOK] + ek[E_DIGER] + ek[E_HAREKET];
        printf("  %-17s bulan %%%3d | 5 dk icinde %%%2d | ortanca %3.0f sn | bosa sonda %.2f | ok ters %%%2.0f | "
               "kurbani yanlislikla isaretleyen %%%2d | yanlis ekranda %%%2.0f | hayalet cihaz %%%2.0f | ince ekrani "
               "goren %%%d\n",
               KISI[i].ad, 100 * bul / S, 100 * bul5 / S, bul ? s[bul / 2] : 0, (double)sonda / S,
               100 * okt / fmax(okv, 1), 100 * kaza / S, 100 * kayip / top, 100 * hay / fmax(hepsi, 1), 100 * inc / S);
        fflush(stdout);
        free(s);
    }
    return 0;
}
