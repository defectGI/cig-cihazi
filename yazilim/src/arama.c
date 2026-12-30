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
} h;

static void hedef_degistir(int no, bool elle) {
    memset(&h, 0, sizeof h);
    h.no = no;
    h.elle = elle;
    h.en_az = 99;
}

static float sar(float a) {
    while (a > 180)
        a -= 360;
    while (a < -180)
        a += 360;
    return a;
}

// Hedefi seç: en yakın işaretsiz cihaz. Arada gidip gelmesin diye, yenisi %20'den daha yakın değilse eskisinde kal.
static verici_t *hedef_sec(verici_t *l, int n) {
    verici_t *s = 0, *y = 0;
    for (int i = 0; i < n; i++)
        if (!l[i].isaret && l[i].yas_ms < 5000) {
            if (!y)
                y = &l[i];
            if (l[i].no == h.no)
                s = &l[i];
        }
    if (!s || (!h.elle && y != s && dsp_mesafe(y->v, &kal) < 0.8f * dsp_mesafe(s->v, &kal))) {
        if (y)
            hedef_degistir(y->no, false);
        else
            h.no = 0;
        s = y;
    }
    return s;
}

// Hedeften yeni darbe geldi: mesafe, yön, "uzaklaşıyor muyuz?"
static void yeni_darbe(const verici_t *v) {
    float r = dsp_mesafe(v->v, &kal), a = dsp_aci(v->v, &kal);
    h.t = v->t;
    if (h.aci_var && imu_var) {
        // sinyal "ileri mi geri mi" diyemez; dönüşümüzü bildiğimiz için tahmine yakın olanı seçeriz
        float tahmin = sar(h.aci + donus_o_an(v->yas_ms) - h.donus0);
        if (fabsf(sar(a + 180 - tahmin)) < fabsf(sar(a - tahmin)))
            a = sar(a + 180);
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
            if (r > h.r) {  // son ölçüde de uzaklaşıyoruz. Yaklaşmaya başladıysa (dönmüş) dokunma: yumuşatma geriden gelir
                h.ters = true;
                h.ters_t = ms();
                if (imu_var && fabsf(sar(h.aci + donus - h.donus0)) < 90)
                    h.aci = sar(h.aci + 180);  // ok zaten arkayı gösteriyorsa kişi henüz dönmemiştir: çevirme, sadece uyar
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

static float ok_acisi(void) { return sar(h.aci + (imu_var ? donus - h.donus0 : 0)); }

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
    if (!v) {
        float m = dsp_menzil(&kal), normal = KAL_MESAFE * cbrtf(kal.ref[0] / (3.32f * 72e-9f));
        int serit = (int)(m / 5) * 5;
        if (serit < 5)
            serit = 5;
        if (serit > 60)
            serit = 60;
        yazi_orta(12, 2, isaretli ? "BAŞKA YOK" : "ARAMA");
        snprintf(s, sizeof s, "ŞERİT %d M", serit);
        yazi_orta(32, 1, isaretli ? "TUŞ: İŞARETİ GERİ AL" : s);
        if (m < normal * 0.7f) {
            yazi_orta(43, 1, "PARAZİT VAR");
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
    } else if (!ayar.kal_var)
        yazi(0, 0, 1, "KALİBRASYONSUZ");
    bool eski = v->yas_ms > 3500;
    int x = yazi(0, 13, 4, metre(h.r));
    yazi(x - 2, 34, 1, "M");
    if (v->yas_ms < 300)
        kutu(84, 0, 6, 6);
    const char *not = 0;
    if (h.r > INCE_MESAFE)
        ok_ciz(106, 28, 16, ok_acisi());
    else {
        snprintf(s, sizeof s, "EN AZ");
        yazi(92, 14, 1, s);
        yazi(92, 25, 2, metre(h.en_az));
    }
    if (eski)
        not = "SİNYAL KAYBOLDU";
    else if (v->cakisma)
        not = "YAVAŞLA, ÇAKIŞMA VAR";
    else if (h.ters && ms() - h.ters_t < 4000)
        not = "GERİ DÖN";
    else if (h.ince && fabsf(donus - h.ince0) > 45)
        not = "CİHAZI ÇEVİRME";
    else if (imu_var && yatik > 40)
        not = "CİHAZI DÜZ TUT";
    else if (h.r <= INCE_MESAFE)
        not = "EN KÜÇÜK SAYIYI BUL";
    else if (h.r <= 10)
        not = "YAVAŞLA";
    if (not) {
        yazi_orta(45, 1, not);
        if (eski || v->cakisma || h.ters)
            ters(0, 44, 128, 9);
    }
    if (h.ters && ms() - h.ters_t >= 4000)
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
    while (sw_arama() && !tus_olay()) {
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
            int kod[3] = {rx_x, rx_y, rx_z};
            for (int e = 0; e < 3; e++) {
                snprintf(s, sizeof s, "%s %d UV", ad[e], (int)(v ? v->v[e] * 1e6f : 0));
                yazi(0, e * 10, 1, s);
                snprintf(s, sizeof s, "K%d %d MV", kod[e], (int)(ayar_v[e] * 1e3f));
                yazi(70, e * 10, 1, s);
            }
            snprintf(s, sizeof s, "GÜRÜLTÜ %d NV", (int)(dsp_gurultu() * 1e9f));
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
    hedef_degistir(0, false);
    uint32_t bas = ms(), ciz = 0, tekrar = 0, duydu = 0, yalniz = ms();
    hareket = ms();
    bool analog = false;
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
        if (v && v->t != h.t) {
            yeni_darbe(v);
            ciz = 0;
            tekrar = ms();
            if (!analog) {
                if (h.ters && ms() - h.ters_t < 100) {
                    ses_ekle(700, 150);
                    ses_ekle(0, 60);
                    ses_ekle(700, 150);
                } else
                    ses_ekle(hz, 60);
            }
        } else if (v && !analog && h.r < INCE_MESAFE && v->yas_ms < 2000 &&
                   ms() - tekrar > (uint32_t)(100 + 250 * h.r / INCE_MESAFE * 2)) {
            // ince arama: yaklaştıkça sıklaşan bip
            tekrar = ms();
            if (ses_bos())
                ses_ekle(hz, 30);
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
            ciz = ms() | 1;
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
                mesaj("İŞARETLENDİ", kim(v) ? "NO" : "", kim(v) ? isim(v) : "");
                bip(2000, 80);
                bip(2700, 80);
                bip(3400, 120);
                bekle(700);
                hedef_degistir(0, false);
            } else {
                mesaj("ÇOK UZAK", "İŞARET İÇİN", "6 METREYE GİR");
                bip(700, 200);
                bekle(900);
            }
        } else if (o == 1) {
            for (int i = 0; i < n; i++)  // BAŞKA YOK ekranı: yanlış işaretlediysen tuş geri getirir
                if (l[i].isaret)
                    isaretle(l[i].no, false);
        } else if (o == 2) {
            static const char *const m[] = {"SONRAKİ CİHAZ", "TARAMA",  "İŞARETLERİ KALDIR", "ANALOG SES",
                                            "BEKLEME",       "AYRINTI", "KALİBRASYON",       "ÇIK"};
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
                    kalibrasyon();
                    listeyi_unut();
                    hedef_degistir(0, false);
                    break;
            }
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
    return false;
dondu:
    ses_sustur();
    adc_durdur();
    anten_alici(false);
    return true;
}
