#include "pil.h"
#include "ayarlar.h"
#include "donanim.h"
#include "kullanici.h"

// ---------------------------------------------------------------------------------------------
// PİL UYARISI.  Yanında yedek pil olmayabilir ya da çantanın dibinde olabilir; durmadan öten cihaz kapatılır.
// Her uyarı bir saniyeden kısa: öter ve susar. Susturmak için hiçbir şeye basmak gerekmez.
//   AZALDI   bir kez, çift bip
//   BİTİYOR  üç kısa ses, iki saatte bir
//   SON      üç kısa ses, yarım saatte bir
// Aynı seviye bir açılışta bir kez duyurulur: gerilim sınırda gidip gelse de tekrar baştan ötmez.
// ARAMA'da pil için hiç ötmez, arama sesleriyle karışmasın.
// ---------------------------------------------------------------------------------------------
pil_t pil_durum;
static pil_t duyurulan;  // bu açılışta duyurulan en kötü seviye
static int kotu, iyi;
static uint32_t son;

static pil_t seviye(float v) {
    return v < 1.0f            ? PIL_USB
           : v < PIL_SON_V     ? PIL_SON
           : v < PIL_BITIYOR_V ? PIL_BITIYOR
           : v < PIL_AZALDI_V  ? PIL_AZALDI
                               : PIL_IYI;
}

void pil_bas(float volt) {
    pil_durum = seviye(volt);
    duyurulan = PIL_IYI;
    kotu = iyi = 0;
}

// Soğukta ya da ağır yükte gerilim bir an düşebilir: 3 ölçüm (30 sn) üst üste kötüyse inan, 5 dakika iyiyse geri al.
void pil_olc(float volt) {
    pil_t s = seviye(volt);
    if (s == PIL_USB || pil_durum == PIL_USB) {
        pil_durum = s;
        kotu = iyi = 0;
        return;
    }
    kotu = s > pil_durum ? kotu + 1 : 0;
    iyi = seviye(volt - 0.1f) < pil_durum ? iyi + 1 : 0;
    if (kotu >= 3) {
        pil_durum++;
        kotu = 0;
    } else if (iyi >= 30) {
        pil_durum--;
        iyi = 0;
    }
}

bool pil_uyari(void) {
    if (pil_durum < PIL_AZALDI)
        return false;
    bool yeni = pil_durum > duyurulan;
    uint32_t dk = pil_durum == PIL_SON ? 30 : pil_durum == PIL_BITIYOR ? 120 : 0;
    if (!yeni && (!dk || ms() - son < dk * 60000u))
        return false;
    son = ms();
    if (yeni)
        duyurulan = pil_durum;
    // inceden kalına inen kısa sesler; yayının üç eşit bip'iyle karışmaz
    bip(2200, 90);
    bekle(60);
    bip(1700, 90);
    if (pil_durum > PIL_AZALDI) {
        bekle(60);
        bip(1200, 160);
    }
    return true;
}

const char *pil_yazi(void) {
    static const char *const a[] = {"USB", "", " AZALDI", " BİTİYOR", " SON!"};
    return a[pil_durum];
}
