#include "arama.h"
#include "anten_ayari.h"
#include "ekran.h"
#include "hareket.h"
#include "kalibrasyon.h"
#include "kullanici.h"
#include "ortak.h"
#include "yayin.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// ------------------------------------------------------------------------------------------ ARAMA
static struct {
    int no;
    bool elle;  // hedefteki cihazın liste numarası, kullanıcı mı seçti
    int32_t t;  // işlediğimiz son darbesi
    float r, en_az, yum, dip;  // mesafe, ince aramadaki en küçük, yumuşatılmış mesafe ve onun gördüğü en küçük değer
    float aci, donus0;
    bool aci_var;  // son darbedeki açı ve o andaki dönüşümüz
    bool ters;
    uint32_t ters_t;  // "geri dön" uyarısı
    float ince0;
    bool ince;  // ince aramaya girerkenki yönümüz
    bool aykiri;  // son darbenin yönü beklediğimizden çok farklıydı
    float f;  // frekansı: sinyal kesilip geri gelince aynı cihaz mı diye bakmak için
    float ilk;  // ilk duyduğumuzdaki mesafe
    uint32_t ilk_t;  // ve ne zaman duyduğumuz
    float ham, ham_donus;
    uint32_t ham_t;  // son güçlü darbenin ölçülen açısı, o andaki dönüşümüz, ne zaman (0: yok)
} h;

// Oku izleyip yürürken sinyal tamamen kesildi. Boş ARAMA ekranına düşmek yerine en olası yönü göstermeyi sürdürüyoruz: ters yöne
// gidiyorduysak geri, yaklaşıyorduysak ileri (menzilin ucunda darbeler arada kaçar). İlk duyduğumuz yere dönecek kadar süre geçtiği
// halde ses yoksa tahminimiz yanlıştı: oku bir kez çevirip iki katı kadar öbür yöne yolluyoruz.
#define KAYIP_MS 25000u

static struct {
    uint32_t t, sure;  // ne zaman kaybettik (0: yok), ne kadar gösterelim
    float aci, donus0;
    bool ikinci;  // öbür yönü deniyoruz
} kayip;

static bool kayip_var(void) { return kayip.t && ms() - kayip.t < kayip.sure; }

static void hedef_degistir(int no, bool elle) {
    memset(&h, 0, sizeof h);
    h.no = no;
    h.elle = elle;
    h.en_az = 99;
    if (kayip.t && no &&
        ms() - kayip.t < kayip.sure + 15000) {  // kaybettiğimizi yeniden duyduk: okun hangi ucu doğru, biliyoruz
        h.aci = kayip.aci;
        h.donus0 = kayip.donus0;
        h.aci_var = true;
    }
    kayip.t = 0;
}

static float sar(float a) {
    while (a > 180)
        a -= 360;
    while (a < -180)
        a += 360;
    return a;
}

static float ok_acisi(void) { return sar(h.aci + (imu_var ? donus - h.donus0 : 0)); }

// Sinyal tam şimdi kesildi: ters yöne mi gidiyorduk?  Mesafe büyüyorsa evet. Menzilin ucunda ise sayı büyümez, çünkü oradan ancak
// şansla güçlü gelen darbeler duyulur; o yüzden yürüdüğümüz halde belirgin şekilde azalmadıysa da evet: yaklaşsaydık sinyal kesilmezdi.
static bool ters_yonde(void) {
    if (h.dip <= INCE_MESAFE)
        return false;
    if (h.ters)
        return true;
    if (h.ters_t &&
        ms() - h.ters_t < 20000)  // az önce geri döndürdük: belirgin uzaklaşma yoksa doğru yöndeyiz, bir daha çevirme
        return h.yum > h.dip * 1.15f;
    bool yurudu = !imu_var || ms() - hareket < 6000;
    return h.yum > h.dip * 1.03f || (yurudu && h.yum > (h.dip > 15 ? 0.8f : 0.95f) * h.ilk);
}

// Ok önümüzü gösteriyorsa çevir: arkaya dönmemiz lazım. Zaten arkayı gösteriyorsa kişi henüz dönmemiştir, dokunma.
static void oku_cevir(void) {
    if (!imu_var || fabsf(ok_acisi()) < 90)
        h.aci = sar(h.aci + 180);
}

static void uyari_sesi(void) {
    ses_ekle(700, 150);
    ses_ekle(0, 60);
    ses_ekle(700, 150);
}

// Hedefi seç: en yakın işaretsiz cihaz. Arada gidip gelmesin diye, yenisi %20'den daha yakın değilse eskisinde kal.
static verici_t *hedef_sec(verici_t *l, int n) {
    verici_t *s = 0, *y = 0;
    for (int i = 0; i < n; i++)
        if (!l[i].isaret && (l[i].yas_ms < 5000 || l[i].no == h.no)) {
            if (!y)
                y = &l[i];
            if (l[i].no == h.no)
                s = &l[i];
        }
    if (!s || (!h.elle && y != s && dsp_mesafe(y->v, &kal) < 0.8f * dsp_mesafe(s->v, &kal))) {
        if (y && !s && h.no && fabsf(y->f_hz - h.f) < 6 && dsp_mesafe(y->v, &kal) < 2 * h.r &&
            dsp_mesafe(y->v, &kal) > 0.5f * h.r)
            h.no = y->no;  // aynı cihaz listeye yeni bir satırla girdi: bildiklerimizi unutma
        else if (y)
            hedef_degistir(y->no, false);
        else if (h.no) {  // hedefi tamamen kaybettik
            if (h.aci_var && (ters_yonde() || h.dip > 15)) {
                kayip.t = simdi();
                kayip.sure = ms() - h.ilk_t + 5000;
                if (kayip.sure > KAYIP_MS)
                    kayip.sure = KAYIP_MS;
                kayip.aci = h.aci;
                kayip.donus0 = h.donus0;
                kayip.ikinci = false;
            }
            h.no = 0;
        }
        s = y;
    }
    return s;
}

// OKUN SAĞI SOLU.  Y anteninin hangi ucunun klemensin hangi deliğine girdiğini bilemeyiz; ters girdiyse ok sağ yerine solu gösterir.
// Bunu kişiye sormadan öğreniyoruz. Olduğun yerde 30° sola dönersen verici sana göre 30° sağa kayar; ne kadar döndüğümüzü sensör söylüyor.
//     ölçülen açı da 30° sağa kaydıysa işaret doğru,  30° sola kaydıysa ters.
// Yürürken alan çizgisi de döndüğü için tek dönüş yetmez: her belirgin dönüş bir oy, üç oy farkla karar.
#define YON_KESIN 3
static int yon_oy;  // + ters, - doğru

static float sar90(float a) {  // iki doğru arasındaki açı
    a = sar(a);
    return a > 90 ? a - 180 : a < -90 ? a + 180 : a;
}

static bool yon_belli(void) { return ayar.yon_var || yon_oy <= -YON_KESIN; }

static bool yonu_ogren(const verici_t *v, float a, float r) {  // true: işaret tersmiş, düzeltildi
    bool guclu = v->snr > 60 && !v->cakisma;
    float d = donus_o_an(v->yas_ms);
    if (imu_var && guclu && h.ham_t && ms() - h.ham_t < 3500 && r > 1.5f * INCE_MESAFE) {
        float fark = a - h.ham, don = d - h.ham_donus, duz = fabsf(sar90(fark - don)), ters_ = fabsf(sar90(fark + don));
        if (fminf(duz, ters_) < 20 && fabsf(duz - ters_) > 30)
            yon_oy += ters_ < duz ? 1 : -1;
        if (yon_oy < -2 * YON_KESIN)
            yon_oy = -2 * YON_KESIN;
    }
    h.ham = a;
    h.ham_donus = d;
    h.ham_t = guclu ? simdi() : 0;
    if (yon_oy < YON_KESIN)
        return false;
    kal.y_isaret = -kal.y_isaret;
    yon_oy = -YON_KESIN;
    h.ham_t = 0;
    return true;
}

// Aramadan çıkarken: öğrendiğimizi sakla
static void yonu_yaz(void) {
    if (yon_oy > -YON_KESIN || (ayar.yon_var && ayar.y_isaret == kal.y_isaret))
        return;
    ayar.y_isaret = kal.y_isaret;
    ayar.yon_var = 2;
    ayar_yaz(&ayar);
}

// Hedeften yeni darbe geldi: mesafe, yön, "uzaklaşıyor muyuz?"
static void yeni_darbe(const verici_t *v) {
    float r = dsp_mesafe(v->v, &kal), a = dsp_aci(v->v, &kal);
    if (yonu_ogren(v, a, r)) {
        a = dsp_aci(v->v, &kal);
        h.aci_var = false;  // eski ok aynadaki yönü gösteriyordu: ileri geri bilgisi de yeni baştan
        h.dip = h.yum = 0;
        h.ilk_t = 0;
    }
    h.t = v->t;
    h.f = v->f_hz;
    if (!h.ilk_t) {
        h.ilk = r;
        h.ilk_t = simdi();
    }
    if (h.aci_var && imu_var) {
        // sinyal "ileri mi geri mi" diyemez; dönüşümüzü bildiğimiz için tahmine yakın olanı seçeriz
        float tahmin = sar(h.aci + donus_o_an(v->yas_ms) - h.donus0);
        if (fabsf(sar(a + 180 - tahmin)) < fabsf(sar(a - tahmin)))
            a = sar(a + 180);
        // Menzilin ucunda tek bir darbenin yönü 90° yanılabilir. Yönümüzü bildiğimiz için böyle bir sıçramaya ilkinde inanmıyoruz,
        // arka arkaya ikinci kez gelirse doğrudur.
        h.aykiri = v->snr < 60 && fabsf(sar(a - tahmin)) > 45 && !h.aykiri;
        if (h.aykiri)
            a = tahmin;
    }
    h.aci = a;
    h.donus0 = imu_var ? donus_o_an(v->yas_ms) : 0;
    h.aci_var = true;
    // Yumuşatılmış mesafe, gördüğümüz en küçük değerden %12 + 0.8 m fazlaysa uzaklaşıyoruz demektir: oku ters çevir.
    //   örnek: 30 m'den başladık, 27'ye indik, şimdi 31.5 ölçüyoruz  ->  27·1.12 + 0.8 = 31.0 < 31.5  ->  GERİ DÖN
    if (!v->cakisma) {
        h.yum = h.yum > 0 ? h.yum + 0.5f * (r - h.yum) : r;
        if (h.dip <= 0 || h.yum < h.dip)
            h.dip = h.yum;
        if (h.yum > h.dip * 1.12f + 0.8f && r > 4 && ms() - h.ters_t > 5000) {
            h.dip = h.yum;
            // son ölçüde de uzaklaşıyoruz. Yaklaşmaya başladıysa (dönmüş) dokunma: yumuşatma geriden gelir
            if (r > h.r) {
                h.ters = true;
                h.ters_t = ms();
                oku_cevir();
            }
        }
    }
    h.r = r;
    if (r < h.en_az)
        h.en_az = r;
    if (r < INCE_MESAFE && !h.ince) {
        h.ince = true;
        h.ince0 = donus;
        h.en_az = r;
    } else if (r > INCE_MESAFE * 1.3f)
        h.ince = false;
}

// alt satır: her cihaz bir kutu.  dolu = hedef,  üstü çizili = işaretli
static void liste_seridi(const verici_t *l, int n) {
    for (int i = 0; i < n && i < 8; i++) {
        int x = i * 16;
        const char *s = isim(&l[i]);
        yazi(x + 7 - yazi_genislik(1, s) / 2, 56, 1, s);
        if (l[i].isaret)
            cizgi(x + 1, 63, x + 13, 55);
        if (l[i].no == h.no)
            ters(x, 54, 15, 10);
    }
}

static void arama_ekrani(const verici_t *l, int n, const verici_t *v, uint32_t bas) {
    char s[40];
    ekran_sil();
    int sn = (ms() - bas) / 1000, isaretli = 0;
    for (int i = 0; i < n; i++)
        isaretli += l[i].isaret;
    snprintf(s, sizeof s, "%d:%02d", sn / 60, sn % 60);
    yazi(128 - yazi_genislik(1, s), 0, 1, s);  // aramaya başlayalı ne kadar oldu
    if (!v && kayip_var()) {
        float a = sar(kayip.aci + (imu_var ? donus - kayip.donus0 : 0));
        yazi(0, 11, 2, "SİNYAL");
        yazi(0, 28, 2, "YOK");
        if (imu_var)
            ok_ciz(106, 28, 16, a);
        yazi_orta(47, 1, fabsf(a) > 90 ? "GERİ DÖN" : "BU YÖNE DEVAM");
        ters(0, 46, 128, 9);
        liste_seridi(l, n);
        ekran_gonder();
        return;
    }
    if (!v) {
        float m = dsp_menzil(&kal), normal = KAL_MESAFE * cbrtf(kal.ref[0] / (3.32f * 72e-9f));
        int serit = (int)(m / 5) * 5;
        if (serit < 5)
            serit = 5;
        if (serit > 60)
            serit = 60;
        // Bulunan kişinin cihazı kapatılmazsa aynı numaradaki ikinci kişiyi örtebilir. O yüzden bulduğumuz hâlâ basıyorsa hatırlatıyoruz;
        // kapatıldığı halde yazı kalkmıyorsa ses başka birinden geliyordur. Darbesi iki cihazlık uzunsa bunu doğrudan söylüyoruz.
        bool cift = false, basiyor = false;
        for (int i = 0; i < n; i++) {
            basiyor |= l[i].isaret && l[i].yas_ms < 3500;
            cift |= l[i].isaret && l[i].yas_ms < 3500 && cift_mi(&l[i]);
        }
        yazi_orta(12, 2, cift ? "2 KİŞİ?" : isaretli ? "BAŞKA YOK" : "ARAMA");
        snprintf(s, sizeof s, "ŞERİT %d M", serit);
        yazi_orta(32, 1, isaretli ? "TUŞ: İŞARETİ GERİ AL" : s);
        if (m < normal * 0.7f) {
            yazi_orta(43, 1, "PARAZİT VAR");
            ters(0, 42, 128, 10);
        } else if (basiyor) {
            yazi_orta(43, 1, "BULUNANI KAPAT");
            if (cift)
                ters(0, 42, 128, 10);
        } else {
            int k = (ms() / 250) % 8;
            for (int i = 0; i < 8; i++)
                kutu(34 + i * 8, 45, 3, i == k ? 6 : 3);
        }
        liste_seridi(l, n);
        ekran_gonder();
        return;
    }
    if (n > 1) {
        snprintf(s, sizeof s, "%d CİHAZ", n - isaretli);
        yazi(0, 0, 1, s);
    }
    bool eski = v->yas_ms > 3500;
    int x = yazi(0, 13, 4, metre(h.r));
    yazi(x - 2, 34, 1, "M");
    if (v->yas_ms < 300)
        kutu(84, 0, 6, 6);
    const char *bilgi = 0;
    if (h.r > INCE_MESAFE)
        ok_ciz(106, 28, 16, ok_acisi());
    else {
        snprintf(s, sizeof s, "EN AZ");
        yazi(92, 14, 1, s);
        yazi(92, 25, 2, metre(h.en_az));
    }
    if (eski)
        bilgi = h.ters ? "SİNYAL YOK, GERİ DÖN" : "SİNYAL KAYBOLDU";
    else if (v->cakisma)
        bilgi = "YAVAŞLA, ÇAKIŞMA VAR";
    else if (h.ters && ms() - h.ters_t < 4000)
        bilgi = "GERİ DÖN";
    else if (h.ince && fabsf(donus - h.ince0) > 45)
        bilgi = "CİHAZI ÇEVİRME";
    else if (imu_var && yatik > 40)
        bilgi = "CİHAZI DÜZ TUT";
    else if (h.r <= INCE_MESAFE)
        bilgi = "EN KÜÇÜK SAYIYI BUL";
    else if (!yon_belli() && imu_var && h.r > 1.5f * INCE_MESAFE)
        bilgi = "SAĞA SOLA DÖN";  // ilk kullanım: okun hangi yanı gösterdiğini öğreniyor
    else if (h.r <= 10)
        bilgi = "YAVAŞLA";
    if (bilgi) {
        yazi_orta(45, 1, bilgi);
        if (eski || v->cakisma || h.ters)
            ters(0, 44, 128, 9);
    }
    if (h.ters && !eski && ms() - h.ters_t >= 4000)
        h.ters = false;
    liste_seridi(l, n);
    ekran_gonder();
}

static void tarama(void) {  // hepsini mesafesiyle listele
    uint32_t bas = ms(), ciz = 0;
    tus_birak();
    while (sw_arama() && ms() - bas < 15000 && !tus_olay()) {
        hareket_oku();
        if (ms() - ciz > 300) {
            ciz = ms();
            verici_t l[EN_COK_VERICI];
            int n = vericiler(l), y5 = 0, y20 = 0;
            char s[32];
            ekran_sil();
            for (int i = 0; i < n; i++) {
                float r = dsp_mesafe(l[i].v, &kal);
                y5 += r <= 5;
                y20 += r <= 20;
            }
            snprintf(s, sizeof s, "5M:%d  20M:%d  HEPSİ:%d", y5, y20, n);
            yazi(0, 0, 1, s);
            cizgi(0, 9, 127, 9);
            for (int i = 0; i < n && i < 5; i++) {
                snprintf(s, sizeof s, "NO %s", isim(&l[i]));
                yazi(0, 13 + i * 10, 1, s);
                snprintf(s, sizeof s, "%s M", metre(dsp_mesafe(l[i].v, &kal)));
                yazi(48, 13 + i * 10, 1, s);
                if (l[i].isaret)
                    yazi(92, 13 + i * 10, 1, "BULDUK");
            }
            if (!n)
                yazi_orta(30, 1, "KİMSE YOK");
            ekran_gonder();
        }
        UYU();
    }
    tus_birak();
}

static void ayrinti(void) {  // mühendis sayfası
    uint32_t ciz = 0;
    tus_birak();
    while (sw_arama() && !tus_olay() && ms() - hareket < HAREKETSIZ_SN * 1000u) {
        hareket_oku();
        if (ms() - ciz > 200) {
            ciz = ms();
            verici_t l[EN_COK_VERICI];
            int n = vericiler(l);
            const verici_t *v = n ? &l[0] : 0;
            for (int i = 0; i < n; i++)
                if (l[i].no == h.no)
                    v = &l[i];
            char s[40];
            ekran_sil();
            static const char *ad[3] = {"X", "Y", "Z"};
            for (int e = 0; e < 3; e++) {
                snprintf(s, sizeof s, "%s %d UV", ad[e], (int)(v ? v->v[e] * 1e6f : 0));
                yazi(0, e * 10, 1, s);
                snprintf(s, sizeof s, "K%d Q%d", anten[e].kod, (int)(anten[e].q + 0.5f));
                yazi(70, e * 10, 1, s);
            }
            snprintf(s, sizeof s, "GÜRÜLTÜ %s NA/M", ond(dsp_gurultu(&kal), 1));
            yazi(0, 31, 1, s);
            if (v) {
                snprintf(s, sizeof s, "%d HZ  %d MS  %d MS", (int)v->f_hz - TASIYICI_FARK, (int)(v->periyot_ms + 0.5f),
                         (int)v->sure_ms);
                yazi(0, 41, 1, s);
                snprintf(s, sizeof s, "SNR %d  DARBE %d", (int)fminf(v->snr, 999999), v->darbe);
                yazi(0, 51, 1, s);
            }
            ekran_gonder();
        }
        UYU();
    }
    tus_birak();
}

// Eldiven ya da panikle basılan tuş kurbanı listeden silmesin: işaret ancak tuşu basılı tutarak onaylanır.
static bool onayla(void) {
    uint32_t b = ms();
    mesaj("BULDUN MU?", "EVET: BASILI TUT", "HAYIR: BEKLE");
    bip(2000, 60);
    while (ms() - b < 4000 && sw_arama()) {
        hareket_oku();
        int o = tus_olay();
        if (o == 2)
            return true;
        if (o == 1)
            return false;
        UYU();
    }
    return false;
}

bool arama(void) {  // dönüş: true = hareketsizlikten çıkıldı
    mesaj("ARAMA", "ANTEN AYARI", "");
    ayar_arama();
    listeyi_unut();
    adc_baslat(ADC_ARAMA);
    imu_gyro(true);
    kayip.t = 0;
    hedef_degistir(0, false);
    uint32_t bas = ms(), ciz = 0, tekrar = 0, duydu = 0, yalniz = ms(), ayarli = ms();
    hareket = ms();
    yon_oy = ayar.yon_var ? -2 * YON_KESIN : 0;
    bool analog = false;
    ses_kirletir = true;
    int bilinen = 0;
    tus_birak();
    while (sw_arama()) {
        hareket_oku();
        verici_t l[EN_COK_VERICI];
        int n = vericiler(l);
        verici_t *v = hedef_sec(l, n);
        // ---- sesler.  Yaklaştıkça incelir: 40 m -> 1000 Hz, 0.5 m -> 3500 Hz
        int hz = v ? (int)(3500 - 1310 * log10f(fmaxf(dsp_mesafe(v->v, &kal), 0.5f) / 0.5f)) : 0;
        if (hz < 900)
            hz = 900;
        if (n > bilinen) {
            // yeni cihaz duyuldu: çift bip
            bilinen = n;
            if (!analog) {
                ses_ekle(1800, 60);
                ses_ekle(0, 40);
                ses_ekle(2600, 60);
                ses_ekle(0, 60);
            }
        }
        if (n)
            duydu = yalniz = ms();
        else if (ms() - duydu > 10000)
            bilinen = 0;
        bool yeni = v && v->t != h.t;
        if (yeni) {
            yeni_darbe(v);
            ciz = 0;
            tekrar = ms();
            if (!analog) {
                if (h.ters && ms() - h.ters_t < 100)
                    uyari_sesi();
                else
                    ses_ekle(hz, 60);
            }
        } else if (v && v->yas_ms > (h.dip > 15 ? 5500 : 3500) && !h.ters && ters_yonde()) {
            // uzaklaşırken sinyal kesildi: menzilden çıkıyoruz, bir sonraki darbeyi beklemeden geri çevir. Uzakta darbelerin yarısı zaten
            // kaçar, orada biraz daha sabırlıyız
            h.ters = true;
            h.ters_t = ms();
            oku_cevir();
            h.dip = h.yum;
            if (!analog)
                uyari_sesi();
        } else if (v && !analog && h.r < INCE_MESAFE && v->yas_ms < 2000 &&
                   ms() - tekrar > (uint32_t)(100 + 250 * h.r / INCE_MESAFE * 2)) {
            // ince arama: yaklaştıkça sıklaşan bip
            tekrar = ms();
            if (ses_bos())
                ses_ekle(hz, 30);
        }
        if (!v && kayip.t && !kayip.ikinci && !kayip_var()) {
            kayip.ikinci = true;
            kayip.t = simdi();
            kayip.sure *= 2;
            kayip.aci = sar(kayip.aci + 180);
            if (!analog)
                uyari_sesi();
        }
        // Cepten karın üstüne çıkan ferrit soğudukça antenlerin ayarı kayar: arada bir yeniden ayarla. 0,35 sn sürer; hedefin darbesi
        // az önce bittiyse sonrakine yetişir. İnce aramada yapma, o sırada sayıların birbiriyle karşılaştırılması önemli.
        if (ms() - ayarli > AYAR_TAZELE_DK * 60000u && !analog && (v ? yeni && !h.ince : ses_bos())) {
            ayar_arama();
            adc_baslat(ADC_ARAMA);
            ayarli = ms();
        }
        if (analog) {
            // duyduğun her darbeyi aynen çal: çakışan cihazları kulakla ayırt etmek için
            float a = dsp_anlik();
            if (a > 14) {
                int f = (int)(600 + 330 * log10f(a));
                buzzer(f > 3800 ? 3800 : f);
            } else
                buzzer(0);
        } else
            ses_isle();
        if (ms() - ciz > 120 || !ciz) {
            arama_ekrani(l, n, v, bas);
            ciz = simdi();
        }
        // ---- tuş
        int o = tus_olay();
        if (o) {
            hareket = yalniz = ms();
            ses_sustur();
        }
        if (ms() - yalniz > YALNIZ_DK * 60000u) {
            // kol çantaya takılıp ARA'ya geçmiş olabilir: yürürken hareket ettiği için kendiliğinden yayına dönmez
            yalniz = ms();
            ses_sustur();
            mesaj("ARA'DASIN", "YAYIN YAPMIYORSUN", "KOLU YAYIN'A AL");
            for (int i = 0; i < 3; i++) {
                bip(700, 250);
                bekle(150);
            }
            bekle(1500);
            ciz = 0;
        }
        if (o == 1 && v) {
            if (h.r <= ISARET_MESAFE) {
                if (!onayla())
                    goto devam;  // yanlışlıkla basılmış
                isaretle(v->no, true);
                mesaj("İŞARETLİ", kim(v) ? "NO" : "", kim(v) ? isim(v) : "");
                bip(2000, 80);
                bip(2700, 80);
                bip(3400, 120);
                for (uint32_t b = ms(); ms() - b < 700; bekle(5))
                    tus_olay();  // tuşa bakmayı sürdür: bırakıp hemen yeniden basarsa bu yeni bir basış olsun, eskisinin devamı değil
                hedef_degistir(0, false);
            } else {
                mesaj("ÇOK UZAK", "İŞARET İÇİN", "6 METREYE GİR");
                bip(700, 200);
                bekle(900);
            }
        } else if (o == 1 && kayip_var())
            kayip.t = 0;  // SİNYAL YOK ekranını kapat, düz aramaya dön
        else if (o == 1) {
            for (int i = 0; i < n; i++)  // BAŞKA YOK ekranı: yanlış işaretlediysen tuş geri getirir
                if (l[i].isaret)
                    isaretle(l[i].no, false);
        } else if (o == 2) {
            static const char *const m[] = {"SONRAKİ CİHAZ", "TARAMA",  "İŞARETLERİ KALDIR", "ANALOG SES",
                                            "BEKLEME",       "AYRINTI", "OK YÖNÜ TESTİ",     "ÇIK"};
            switch (menu("ARAMA", m, 8)) {
                case 0: {
                    int j = -1, k = -1;
                    for (int i = 0; i < n; i++)
                        if (l[i].no == h.no)
                            j = i;
                    for (int a = 1; a <= n && k < 0; a++)
                        if (!l[(j + a) % n].isaret)
                            k = (j + a) % n;
                    if (k >= 0)
                        hedef_degistir(l[k].no, true);
                    break;
                }
                case 1:
                    tarama();
                    break;
                case 2:
                    for (int i = 0; i < n; i++)
                        if (l[i].isaret)
                            isaretle(l[i].no, false);
                    break;
                case 3:
                    analog = !analog;
                    ses_kirletir = !analog;
                    ses_sustur();
                    break;
                case 4:
                    bekleme();
                    if (!sw_arama())
                        goto son;
                    if (ms() - hareket > HAREKETSIZ_SN * 1000u)
                        goto dondu;
                    anten_alici(true);
                    bekle(20);
                    adc_baslat(ADC_ARAMA);
                    break;
                case 5:
                    ayrinti();
                    break;
                case 6:
                    ok_yonu_testi();
                    if (ayar.yon_var)
                        yon_oy = -2 * YON_KESIN;
                    listeyi_unut();
                    hedef_degistir(0, false);
                    break;
            }
            if (ms() - hareket < HAREKETSIZ_SN * 1000u)  // ayrıntı sayfasından hareketsizlik yüzünden çıkmadıysak
                hareket = ms();
        }
    devam:
        if (ms() - hareket > HAREKETSIZ_SN * 1000u) {
            ses_sustur();
            if (hareketsiz_mi())
                goto dondu;
        }
        UYU();
    }
son:
    ses_sustur();
    adc_durdur();
    anten_alici(false);
    yonu_yaz();
    return false;
dondu:
    ses_sustur();
    adc_durdur();
    anten_alici(false);
    yonu_yaz();
    return true;
}
