#include "oz_test.h"
#include "anten_ayari.h"
#include "ekran.h"
#include "kullanici.h"
#include "ortak.h"
#include "pil.h"
#include <stdio.h>
#include <string.h>

// ---------------------------------------------------------------------------------------------
// KENDİNİ TEST.  YAYIN menüsünden girilir, 6 saniye sürer. Her satır bir parçayı sınar:
//   antenler   test sinyali -> bobin sarımı doğru mu, tel sağlam mı, kalite (Q) yeterli mi
//   yayın      antendeki gerçek gerilim hedefe ulaşıyor mu
//   gürültü    kendi kartımız ve çevre ne kadar parazit yapıyor -> bu gürültüyle menzil kaç metre
//   ekran      ekran açıkken gürültü artıyor mu.  Artıyorsa ekranın iç saatini değiştirip en sessizini bulur ve saklar
// Antenlerin yanında metal, telefon, bilgisayar varken menzil düşük çıkar: açık havada dene.
// ---------------------------------------------------------------------------------------------
const char *anten_yazi(int e) {
    static char s[24];
    static const char *const ad[3] = {"X", "Y", "Z"}, *const hal[] = {"", "TEL KOPUK / KISA", "1 SARIM SÖK",
                                                                      "1 SARIM EKLE", "KALİTE DÜŞÜK"};
    const anten_t *a = &anten[e];
    if (a->hal == ANTEN_IYI)
        snprintf(s, sizeof s, "%s Q%d K%d OK", ad[e], (int)(a->q + 0.5f), a->kod);
    else
        snprintf(s, sizeof s, "%s %s", ad[e], hal[a->hal]);
    return s;
}

static bool satir(int y, const char *s, bool iyi) {
    yazi(0, y, 1, s);
    if (!iyi)
        ters(0, y - 1, 128, 9);
    return iyi;
}

static float gurultu(uint32_t sure) {  // dinle, gürültüyü nA/m olarak ver
    dsp_gurultu_yenile();
    bekle(sure);
    return dsp_gurultu(&kal);
}

static bool tus_ya_da(uint32_t sure) {
    uint32_t b = ms();
    while (tus() && ms() - b < sure)
        bekle(10);
    while (!tus() && ms() - b < sure)
        bekle(10);
    return tus();
}

void oz_test(void) {
    char s[32];
    bool hepsi = true;
    mesaj("TEST", "ANTENLER", "");
    ayar_arama();
    mesaj("TEST", "GÜRÜLTÜ: 5 SN DİNLE", "EKRAN KAPANIP AÇILIR");
    listeyi_unut();
    adc_baslat(ADC_ARAMA);
    bekle(300);
    float acik = gurultu(1800);
    ekran_ac(false);
    bekle(100);
    float kapali = gurultu(1800);
    ekran_ac(true);
    if (acik > 1.25f * kapali) {
        mesaj("TEST", "EKRAN PARAZİT YAPIYOR", "SESSİZ AYAR ARANIYOR");
        int en = ayar.saat;
        for (int s = 0; s < 16; s++) {
            ekran_saat(s);
            bekle(50);
            float g = gurultu(700);
            if (g < 0.95f * acik) {
                acik = g;
                en = s;
            }
        }
        ekran_saat(en);
        if (en != ayar.saat) {
            ayar.saat = en;
            ayar_yaz(&ayar);
        }
        gurultu(700);
    }
    float menzil = dsp_menzil(&kal);
    adc_durdur();
    mesaj("TEST", "YAYIN", "");
    ayar_yayin();
    tx_guc(tx_n);
    float m;
    adc_baslat(ADC_YAYIN);
    adc_ortala(20, 0, &m);
    tx_guc(0);
    adc_durdur();
    float volt = m / MON_ORAN;
    ekran_sil();
    yazi(0, 0, 1, "KENDİNİ TEST  V" SURUM);
    cizgi(0, 9, 127, 9);
    for (int e = 0; e < 3; e++)
        hepsi &= satir(12 + e * 10, anten_yazi(e), anten[e].hal == ANTEN_IYI);
    snprintf(s, sizeof s, "YAYIN %s V GÜÇ %d", ond(volt, 1), tx_n);
    hepsi &= satir(42, s, volt > TX_GERILIM * 0.7f);
    snprintf(s, sizeof s, "MENZİL %d M  %d NA/M", (int)menzil, (int)(kapali + 0.5f));
    hepsi &= satir(54, s, menzil > 25);
    ekran_gonder();
    tus_ya_da(20000);
    ekran_sil();
    snprintf(s, sizeof s, "EKRAN PARAZİTİ X%s", ond(kapali > 0 ? acik / kapali : 0, 1));
    hepsi &= satir(2, s, acik < 1.6f * kapali);
    snprintf(s, sizeof s, "SENSÖR %s", imu_var ? "OK" : "YOK");
    hepsi &= satir(14, s, imu_var);
    snprintf(s, sizeof s, "PİL %s V%s", ond(pil = pil_volt(), 2), pil_yazi());
    satir(26, s, true);
    snprintf(s, sizeof s, "OK YÖNÜ: %s", yon_yazi());
    satir(38, s, ayar.yon_var);
    yazi_orta(54, 1, hepsi ? "HER ŞEY TAMAM" : "TERS SATIRLARA BAK");
    ekran_gonder();
    if (hepsi) {
        bip(2700, 60);
        bekle(50);
        bip(3300, 90);
    } else
        bip(700, 400);
    tus_ya_da(20000);
    anten_alici(false);
    tus_birak();
}
