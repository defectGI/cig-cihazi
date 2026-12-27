// main.c — cihazın davranışı.  Büyük resim:
//
//   açılış testi ──> kol YAYIN'da:   YAYIN    (saniyede bir 100 ms darbe)
//                                     ilk 5 sn tuş: GRUP TESTİ       uzun tuş: menü (grup testi, bekleme, cihaz no)
//                    kol ARA'da:     ARAMA    (cihaz listesi, mesafe, ok, sesler)
//                                     tuş: İŞARETLE                  uzun tuş: menü (sonraki, tarama, analog ses, ...)
//                    BEKLEME:       ne yayın ne arama (kazan ekip, arayanı şaşırtmasın)
//
//   ARAMA ya da BEKLEME'de 2 dk kıpırdamazsan 15 sn öter, sonra kendiliğinden YAYIN'a döner.
//   Tuş basılıyken cihazı aç, bırak, tekrar bas: USB'den yükleme modu (DFU)
//   Tuş takılı kalsa bile yayın durmaz, hareketsizlikten yayına dönüş de çalışır.
//
//   Modüller: yayin.c  arama.c  kalibrasyon.c  anten_ayari.c  hareket.c  pil.c  kullanici.c  ortak.c
//             dsp.c (sinyal işleme)  donanim.c (çip)  ekran.c (OLED)       bkz. belgeler/4-yazilim.md
#include "anten_ayari.h"
#include "arama.h"
#include "ekran.h"
#include "kullanici.h"
#include "ortak.h"
#include "pil.h"
#include "yayin.h"
#include <stdio.h>
#include <string.h>

int main(void) {
    kristal = hw_baslat();
    bekle(80);
    ekran_baslat();
    if (tus()) {  // tuş basılı açıldı: bırakıp 4 sn içinde yeniden basarsan USB yükleme modu. Basılı KALDIYSA normal açıl.
        mesaj("USB YÜKLEME", "TUŞU BIRAK", "SONRA TEKRAR BAS");
        tus_birak();
        uint32_t b = ms();
        while (!tus() && ms() - b < 4000)
            bekle(10);
        if (tus() && !uzun)
            dfu_atla();
    }
    nobetci_baslat();
    imu_var = imu_baslat();
    if (!ayar_oku(&ayar))
        ayar.no = 1 + cip_no() % CIHAZ_SAY;
    pil = pil_volt();
    pil_bas(pil);
    led(true);
    bip(2700, 80);
    led(false);
    if (!kristal)
        for (;;) {
            mesaj("HATA", "24 MHZ KRİSTAL", "ÇALIŞMIYOR");
            bip(800, 200);
            bekle(2000);
        }
    // Kendi kendine test: üç anten + sensör + pil.  (Yayın testi YAYIN'a girince yapılır: 3 bip)
    ayar_arama();
    char s[32];
    bool a[3];
    for (int e = 0; e < 3; e++)
        a[e] = ayar_v[e] >= 3e-3f;
    bool pil_iyi = pil_durum <= PIL_IYI;
    ekran_sil();
    yazi(0, 0, 1, "AÇILIŞ TESTİ");
    snprintf(s, sizeof s, "NO %d", ayar.no);
    yazi(98, 0, 1, s);
    cizgi(0, 9, 127, 9);
    snprintf(s, sizeof s, "ANTEN X:%s Y:%s Z:%s", a[0] ? "OK" : "--", a[1] ? "OK" : "--", a[2] ? "OK" : "--");
    yazi(0, 14, 1, s);
    snprintf(s, sizeof s, "SENSÖR: %s", imu_var ? "OK" : "YOK");
    yazi(0, 26, 1, s);
    yazi(128 - yazi_genislik(1, "V" SURUM), 26, 1, "V" SURUM);
    snprintf(s, sizeof s, "KALİBRASYON: %s", ayar.kal_var ? "VAR" : "YOK");
    yazi(0, 38, 1, s);
    if (pil < 1.0f)
        strcpy(s, "PİL: USB");
    else
        snprintf(s, sizeof s, "PİL: %s V%s", ond(pil, 2), pil_iyi ? " OK" : pil_yazi());
    yazi(0, 50, 1, s);
    ekran_gonder();
    if (a[0] && a[1] && a[2] && imu_var && pil_iyi)
        bekle(1500);
    else {
        bip(800, 300);
        bekle(3500);
    }
    bool zorla = false;
    for (;;) {
        yayin(zorla);
        zorla = arama();
    }
}
