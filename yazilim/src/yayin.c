#include "yayin.h"
#include "anten_ayari.h"
#include "ekran.h"
#include "hareket.h"
#include "kullanici.h"
#include "oz_test.h"
#include "ortak.h"
#include "pil.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// ------------------------------------------------------------------------------------------ GRUP TESTİ
// Yola çıkmadan: herkes YAYIN'da, sırayla 1 metre uzağından geçin. Her cihazın dört özelliğini ölçer.
static void grup(void) {
    tx_guc(0);
    tx_frekans_sabit();
    mesaj("GRUP TESTİ", "ANTEN AYARI", "");
    ayar_arama();
    listeyi_unut();
    adc_baslat(ADC_ARAMA);
    tus_birak();
    uint32_t bas = ms(), ciz = 0, duydu = ms();
    int soylenen = 0;
    // Bu sırada yayın yok. Unutulursa ya da yanlışlıkla girildiyse: 45 saniye kimse gelmeyince, en geç 3 dakikada yayına dön
    while (!sw_arama() && ms() - bas < 180000 && ms() - duydu < 45000) {
        verici_t l[EN_COK_VERICI], *v = 0;
        int n = vericiler(l);
        float r = 0;
        if (n) {
            duydu = ms();
            r = dsp_mesafe(l[0].v, &kal);
            if (r < 2.5f && l[0].darbe >= 3 && l[0].yas_ms < 1600)
                v = &l[0];
        }
        if (ms() - ciz > 200) {
            ciz = ms();
            ekran_sil();
            yazi(0, 0, 1, "GRUP TESTİ");
            yazi(128 - yazi_genislik(1, "TUŞ: ÇIK"), 0, 1, "TUŞ: ÇIK");
            cizgi(0, 9, 127, 9);
            if (!v) {
                yazi_orta(22, 1, n ? "1 METREYE YAKLAŞ" : "CİHAZ BEKLENİYOR");
                yazi_orta(38, 1, "HERKES YAYIN'DA");
                soylenen = 0;
            } else {
                float f = v->f_hz - TASIYICI_FARK;
                bool fo = fabsf(f) <= 85, po = v->periyot_ms > 690 && v->periyot_ms < 1310, so = v->sure_ms >= 68,
                     go = r > 0.65f && r < 1.5f;
                char s[32];
                snprintf(s, sizeof s, "FREKANS %d HZ", (int)(f + (f < 0 ? -0.5f : 0.5f)));
                yazi(0, 12, 1, s);
                yazi(110, 12, 1, fo ? "OK" : "X");
                snprintf(s, sizeof s, "RİTİM %d MS", (int)(v->periyot_ms + 0.5f));
                yazi(0, 22, 1, s);
                yazi(110, 22, 1, po ? "OK" : "X");
                snprintf(s, sizeof s, "DARBE %d MS", (int)(v->sure_ms * 1.0066f + 0.5f));
                yazi(0, 32, 1, s);
                yazi(110, 32, 1, so ? "OK" : "X");
                snprintf(s, sizeof s, "GÜÇ %s M", ond(r, 1));
                yazi(0, 42, 1, s);
                yazi(110, 42, 1, go ? "OK" : "?");
                bool tamam = fo && po && so && go;
                int k = kim(v);
                if (k)
                    snprintf(s, sizeof s, "NO %d %s", k, tamam ? "TAMAM" : "BAK");
                else
                    strcpy(s, tamam ? "TAMAM" : "BAK");
                yazi_orta(54, 1, s);
                if (tamam)
                    ters(0, 52, 128, 12);
                if (soylenen != v->no) {
                    soylenen = v->no;
                    if (tamam) {
                        bip(2700, 60);
                        bekle(50);
                        bip(3300, 90);
                    } else
                        bip(700, 400);
                }
            }
            ekran_gonder();
        }
        if (tus_olay())
            break;
        UYU();
    }
    adc_durdur();
    anten_alici(false);
    tus_birak();
}

// ------------------------------------------------------------------------------------------ BEKLEME
// Aramayan, kazan ekip için: yayın yapmaz ki arayanların ekranını karıştırmasın. Kıpırdamazsan yayına döner.
void bekleme(void) {
    bool ilk = sw_arama();
    tx_guc(0);
    adc_durdur();
    anten_alici(false);  // yükselteçler boşuna çalışmasın
    hareket = ms();
    uint32_t ciz = 0, son = ms();
    tus_birak();
    while (sw_arama() == ilk) {
        hareket_oku();
        if (hareketsiz_mi())
            return;
        if (ms() - ciz > 500) {
            ciz = ms();
            ekran_sil();
            yazi_orta(4, 2, "BEKLEME");
            yazi_orta(28, 1, "YAYIN YOK");
            char s[32];
            snprintf(s, sizeof s, "%s %d SN", imu_var ? "HAREKETSİZ" : "SENSÖR YOK", (int)((ms() - hareket) / 1000));
            yazi_orta(40, 1, s);
            yazi_orta(54, 1, "TUŞ: ÇIK");
            ekran_gonder();
        }
        if (ms() - son > 15000) {
            son = ms();
            bip(1200, 60);
        }
        if (tus_olay() == 1)
            return;
        UYU();
    }
}

// ------------------------------------------------------------------------------------------ YAYIN
// Normalde yan kol YAYIN'dayken buradayız. zorla = hareketsizlikten geldik, kol hâlâ ARA'da:
// o zaman kol YAYIN'a alınana ya da tuşa basılana kadar yayında kal.
static void no_sec(void) {  // cihaz numarası: kısa basış artırır, uzun basış kaydeder
    int n = ayar.no;
    bool kol = sw_arama();
    uint32_t son = ms();
    tus_birak();
    for (;;) {
        char s[8];
        snprintf(s, sizeof s, "NO %d", n);
        mesaj(s, "KISA: DEĞİŞTİR", "UZUN: KAYDET");
        int o;
        while (!(o = tus_olay())) {
            if (ms() - son > 10000 || sw_arama() != kol)
                return;  // unutuldu ya da kol çevrildi. Bu ekranda yayın yok: numarayı değiştirmeden çık
            UYU();
        }
        son = ms();
        if (o == 1)
            n = n % CIHAZ_SAY + 1;
        else {
            if (n != ayar.no) {
                ayar.no = n;
                mesaj(ayar_yaz(&ayar) ? "TAMAM" : "HATA", "KUTUYA DA YAZ", s);
                bekle(1500);
            }
            tus_birak();
            return;
        }
    }
}

static bool cik(bool *zorla, int olay) {
    if (!*zorla)
        return sw_arama();
    if (!sw_arama())
        *zorla = false;
    return *zorla && olay;
}

static void yayin_ekrani(uint32_t sayac, float volt, int hatali, bool test) {
    char s[40];
    ekran_sil();
    yazi_orta(2, 3, "YAYIN");
    if (sayac & 1)
        kutu(120, 0, 6, 6);
    if (hatali >= 3) {
        yazi_orta(32, 1, "ANTENDE GERİLİM YOK");
        yazi_orta(44, 1, "X ANTENİNE BAK");
    } else {
        snprintf(s, sizeof s, "NO %d    %s", ayar.no, volt > TX_GERILIM * 0.7f ? "YAYIN TAMAM" : "YAYIN ZAYIF");
        yazi_orta(30, 1, s);
        if (test) {
            yazi_orta(43, 1, "TUŞ: GRUP TESTİ");
            ters(0, 41, 128, 11);
        } else {
            snprintf(s, sizeof s, "ANTEN %s V   GÜÇ %d", ond(volt, 1), tx_n);
            yazi_orta(43, 1, s);
        }
    }
    if (pil_durum == PIL_USB)
        yazi_orta(56, 1, "USB");
    else {
        snprintf(s, sizeof s, "PİL %s V%s", ond(pil, 2), pil_yazi());
        yazi_orta(56, 1, s);
    }
    ekran_gonder();
}

bool ilk_acilis = true;

void yayin(bool zorla) {
bastan:
    imu_gyro(false);
    mesaj("YAYIN", "ANTEN AYARI", "");
    ayar_arama();
    ayar_yayin();
    tx_frekans(cihaz_frekans(ayar.no));
    int periyot = cihaz_periyot(ayar.no);
    uint32_t t0 = ms(), giris = ms(), son_tus = ms(), sayac = 0;
    int hatali = 0;
    bool ekran = true, duyuruldu = false;
    float volt = 0;
    while (!cik(&zorla, 0)) {
        // ---- darbe
        led(true);
        adc_baslat(ADC_YAYIN);
        tx_guc(tx_n);
        bekle(10);
        float m;
        adc_ortala(40, 0, &m);
        adc_durdur();
        led(false);
        volt = m / MON_ORAN;
        guc_ayarla(volt);
        // Çok yüksek (antenin yanındaki metal az önce çekildi gibi): darbenin sonunu bekleme, hemen kıs
        if (volt > TX_GERILIM * 1.25f)
            tx_guc(tx_n);
        while (ms() - t0 < TX_ACIK_MS)
            UYU();
        tx_guc(0);
        bool iyi = volt > TX_GERILIM * 0.7f;
        hatali = volt < TX_GERILIM * 0.35f ? hatali + 1 : 0;
        if (iyi && !duyuruldu) {
            duyuruldu = true;
            for (int i = 0; i < 3; i++) {
                // üç bip: yayın gerçekten çıkıyor
                bip(2700, 50);
                bekle(50);
            }
        }
        // ---- pil ve uyarılar
        if (sayac % 10 == 0)
            pil_olc(pil = pil_volt());
        if (hatali >= 3) {
            bip(3000, 60);
            bekle(60);
            bip(3000, 60);
            if (hatali % 20 == 0) {
                tx_frekans_sabit();
                ayar_yayin();
                tx_frekans(cihaz_frekans(ayar.no));
            }
        } else if (sayac % 1800 == 1799) {
            // yarım saatte bir yeniden ayarla: odada açılıp soğuğa çıkınca bobin ve kondansatörler biraz kayar
            tx_frekans_sabit();
            ayar_yayin();
            tx_frekans(cihaz_frekans(ayar.no));
        } else if (sayac > 10 && pil_uyari())
            son_tus = ms();  // öttüyse ekran da açılsın, neden öttüğü görünsün
        // ---- ekran (30 sn sonra kapanır, tuş uyandırır)
        bool test = ilk_acilis && ms() - giris < 6000, acik = ms() - son_tus < 30000 || hatali >= 3;
        if (acik != ekran) {
            ekran_ac(acik);
            ekran = acik;
        }
        if (acik)
            yayin_ekrani(sayac, volt, hatali, test);
        sayac++;
        if (!test)
            ilk_acilis = false;
        // ---- bir sonraki darbeye kadar bekle, bu arada tuşu dinle
        int is = 0;
        if (!ekran && ms() - t0 < (uint32_t)periyot)
            guc_tasarruf(true);
        while (ms() - t0 < (uint32_t)periyot && !is) {
            int ol = tus_olay();
            if (ol) {
                // ekran kapalıyken ilk basış sadece ekranı açar
                son_tus = ms();
                if (!ekran) {
                    guc_tasarruf(false);
                    ekran_ac(ekran = true);
                    yayin_ekrani(sayac, volt, hatali, false);
                    ol = 0;
                }
                if (cik(&zorla, ol))
                    goto son;
                if (test && ol == 1)
                    is = 1;
                else if (ol == 2 && ekran)
                    is = 2;
            }
            if (cik(&zorla, 0))
                goto son;
            UYU();
        }
        guc_tasarruf(false);
        if (is) {
            ilk_acilis = false;
            if (is == 2) {
                static const char *const m[] = {"GRUP TESTİ", "BEKLEME", "CİHAZ NO", "KENDİNİ TEST", "ÇIK"};
                is = menu("YAYIN", m, 5) + 1;
            }
            if (is == 1) {
                grup();
                goto bastan;
            }
            if (is == 2) {
                tx_frekans_sabit();
                bekleme();
                if (sw_arama())
                    break;
                goto bastan;
            }
            if (is == 3) {
                no_sec();
                goto bastan;
            }
            if (is == 4) {
                tx_frekans_sabit();
                oz_test();
                goto bastan;
            }
            t0 = ms();
            son_tus = ms();
            continue;
        }
        t0 += periyot;
        if (ms() - t0 > 50)
            t0 = ms();  // ritim kaymasın: bir sonraki darbe tam periyot sonra
    }
son:
    guc_tasarruf(false);
    tx_guc(0);
    tx_frekans_sabit();
    led(false);
    ekran_ac(true);
    adc_durdur();
    ilk_acilis = false;
}
