#include "kullanici.h"
#include "donanim.h"
#include "ekran.h"
#include "hareket.h"
#include <math.h>
#include <stdio.h>

// printf'in ondalıklısı bu küçük kütüphanede yok; 12.3 yazmak için tam ve ondalık kısmı ayrı basıyoruz.
const char *ond(float v, int basamak) {
    static char b[4][20];
    static int s;
    s = (s + 1) & 3;
    int k = basamak == 2 ? 100 : 10, t = (int)(fabsf(v) * k + 0.5f);
    if (basamak == 2)
        snprintf(b[s], 20, "%s%d.%02d", v < 0 ? "-" : "", t / k, t % k);
    else
        snprintf(b[s], 20, "%s%d.%d", v < 0 ? "-" : "", t / k, t % k);
    return b[s];
}

void mesaj(const char *a, const char *b, const char *c) {
    ekran_sil();
    yazi_orta(6, 2, a);
    yazi_orta(32, 1, b);
    yazi_orta(46, 1, c);
    ekran_gonder();
}

// bekleterek çalar (menülerde sorun değil)
void bip(int hz, int sure) {
    buzzer(hz);
    bekle(sure);
    buzzer(0);
}

// ARAMA'da bekleyemeyiz: tuşu ve gyro'yu kaçırırız. Notaları sıraya koyup arka planda çalıyoruz.
static struct {
    uint16_t hz, sure;
} nota[8];

static int n_bas, n_son;
static uint32_t n_bitis;

void ses_ekle(int hz, int sure) {
    int y = (n_son + 1) & 7;
    if (y == n_bas)
        return;
    nota[n_son].hz = hz;
    nota[n_son].sure = sure;
    n_son = y;
}

void ses_isle(void) {
    if (n_bitis) {
        if ((int32_t)(ms() - n_bitis) < 0)
            return;
        buzzer(0);
        n_bitis = 0;
    }
    if (n_bas != n_son) {
        buzzer(nota[n_bas].hz);
        n_bitis = (ms() + nota[n_bas].sure) | 1;
        n_bas = (n_bas + 1) & 7;
    }
}

bool ses_bos(void) { return !n_bitis && n_bas == n_son; }

void ses_sustur(void) {
    n_bas = n_son = 0;
    n_bitis = 0;
    buzzer(0);
}

// Tuş: her çağrıda durumu okur.  Dönüş: 0 = olay yok, 1 = kısa basıldı, 2 = uzun basıldı (0.7 sn, daha bırakmadan haber verir)
static uint32_t basti;
bool uzun;

// Şu an, ama hiç 0 olmaz (0: "yok") ve ms()'i geçmez. ms() | 1 yazsaydık bazen 1 ms ileriyi gösterir, "geçen süre" dev bir sayı çıkardı.
uint32_t simdi(void) { return (ms() - 1) | 1; }

int tus_olay(void) {
    if (tus()) {
        if (!basti) {
            basti = simdi();
            uzun = false;
        } else if (!uzun && ms() - basti > 700) {
            uzun = true;
            return 2;
        }
        return 0;
    }
    // Temas sıçraması 10 ms'den kısadır.  Eşiği büyütme: ekran çizilirken 25 ms bakamıyoruz, hızlı bir dokunuş o kadar kısa görünür.
    int r = basti && !uzun && ms() - basti > 10 ? 1 : 0;
    basti = 0;
    return r;
}

// Bırakılmasını bekler, ama en çok 2.5 sn: tuş kar ya da çanta altında basılı kalmışsa cihaz takılmasın.
// O zaman basılı tuş yok sayılır, bırakılıp yeniden basılana kadar olay üretmez.
void tus_birak(void) {
    uint32_t b = ms();
    while (tus() && ms() - b < 2500)
        bekle(10);
    if (tus()) {
        basti = simdi();
        uzun = true;
    } else {
        basti = 0;
        uzun = false;
    }
}

// Menü: kısa basış ilerletir, uzun basış seçer. 6 sn dokunmazsan kapanır.  Dönüş: seçilen satır, -1 = vazgeçildi
int menu(const char *baslik, const char *const *satir, int n) {
    int s = 0, bas = 0;
    uint32_t son = ms();
    tus_birak();
    for (;;) {
        ekran_sil();
        yazi(0, 0, 1, baslik);
        yazi(128 - yazi_genislik(1, "UZUN: SEÇ"), 0, 1, "UZUN: SEÇ");
        cizgi(0, 9, 127, 9);
        if (s < bas)
            bas = s;
        if (s > bas + 4)
            bas = s - 4;
        for (int i = 0; i < 5 && bas + i < n; i++) {
            yazi(4, 13 + i * 10, 1, satir[bas + i]);
            if (bas + i == s)
                ters(0, 12 + i * 10, 128, 10);
        }
        ekran_gonder();
        for (;;) {
            int o = tus_olay();
            hareket_oku();
            if (o == 1) {
                s = (s + 1) % n;
                son = ms();
                bip(2000, 15);
                break;
            }
            if (o == 2) {
                bip(2700, 60);
                tus_birak();
                return s;
            }
            if (ms() - son > 6000)
                return -1;
            UYU();
        }
    }
}
