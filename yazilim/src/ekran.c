// ekran.c — SSD1306 sürücüsü ve minik çizim fonksiyonları.
#include "ekran.h"
#include "donanim.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define ADR 0x3C
uint8_t ekran_bellek[1024];

// 5x7 harfler: her harf 5 sütun, her byte bir sütun (bit0 en üst piksel). Sıra: boşluktan Z'ye.
static const uint8_t F[][5] = {{0, 0, 0, 0, 0},
                               {0, 0, 0x5F, 0, 0},
                               {0, 7, 0, 7, 0},
                               {0x14, 0x7F, 0x14, 0x7F, 0x14},
                               {0x24, 0x2A, 0x7F, 0x2A, 0x12},
                               {0x23, 0x13, 8, 0x64, 0x62},
                               {0x36, 0x49, 0x55, 0x22, 0x50},
                               {0, 5, 3, 0, 0},
                               {0, 0x1C, 0x22, 0x41, 0},
                               {0, 0x41, 0x22, 0x1C, 0},
                               {0x14, 8, 0x3E, 8, 0x14},
                               {8, 8, 0x3E, 8, 8},
                               {0, 0x50, 0x30, 0, 0},
                               {8, 8, 8, 8, 8},
                               {0, 0x60, 0x60, 0, 0},
                               {0x20, 0x10, 8, 4, 2},
                               {0x3E, 0x51, 0x49, 0x45, 0x3E},
                               {0, 0x42, 0x7F, 0x40, 0},
                               {0x42, 0x61, 0x51, 0x49, 0x46},
                               {0x21, 0x41, 0x45, 0x4B, 0x31},
                               {0x18, 0x14, 0x12, 0x7F, 0x10},
                               {0x27, 0x45, 0x45, 0x45, 0x39},
                               {0x3C, 0x4A, 0x49, 0x49, 0x30},
                               {1, 0x71, 9, 5, 3},
                               {0x36, 0x49, 0x49, 0x49, 0x36},
                               {6, 0x49, 0x49, 0x29, 0x1E},
                               {0, 0x36, 0x36, 0, 0},
                               {0, 0x56, 0x36, 0, 0},
                               {8, 0x14, 0x22, 0x41, 0},
                               {0x14, 0x14, 0x14, 0x14, 0x14},
                               {0, 0x41, 0x22, 0x14, 8},
                               {2, 1, 0x51, 9, 6},
                               {0x32, 0x49, 0x79, 0x41, 0x3E},
                               {0x7E, 0x11, 0x11, 0x11, 0x7E},
                               {0x7F, 0x49, 0x49, 0x49, 0x36},
                               {0x3E, 0x41, 0x41, 0x41, 0x22},
                               {0x7F, 0x41, 0x41, 0x22, 0x1C},
                               {0x7F, 0x49, 0x49, 0x49, 0x41},
                               {0x7F, 9, 9, 9, 1},
                               {0x3E, 0x41, 0x49, 0x49, 0x7A},
                               {0x7F, 8, 8, 8, 0x7F},
                               {0, 0x41, 0x7F, 0x41, 0},
                               {0x20, 0x40, 0x41, 0x3F, 1},
                               {0x7F, 8, 0x14, 0x22, 0x41},
                               {0x7F, 0x40, 0x40, 0x40, 0x40},
                               {0x7F, 2, 0x0C, 2, 0x7F},
                               {0x7F, 4, 8, 0x10, 0x7F},
                               {0x3E, 0x41, 0x41, 0x41, 0x3E},
                               {0x7F, 9, 9, 9, 6},
                               {0x3E, 0x41, 0x51, 0x21, 0x5E},
                               {0x7F, 9, 0x19, 0x29, 0x46},
                               {0x46, 0x49, 0x49, 0x49, 0x31},
                               {1, 1, 0x7F, 1, 1},
                               {0x3F, 0x40, 0x40, 0x40, 0x3F},
                               {0x1F, 0x20, 0x40, 0x20, 0x1F},
                               {0x3F, 0x40, 0x38, 0x40, 0x3F},
                               {0x63, 0x14, 8, 0x14, 0x63},
                               {7, 8, 0x70, 8, 7},
                               {0x61, 0x51, 0x49, 0x45, 0x43}};
// Türkçe büyük harfler:            Ç                          Ş                          İ                    Ğ                          Ö                          Ü
static const uint8_t T[6][5] = {{0x3E, 0x41, 0xC1, 0x41, 0x22}, {0x46, 0x49, 0xC9, 0x49, 0x31},
                                {0, 0x44, 0x7D, 0x44, 0},       {0x38, 0x45, 0x56, 0x55, 0x74},
                                {0x38, 0x45, 0x44, 0x45, 0x38}, {0x3C, 0x41, 0x40, 0x41, 0x3C}};

static const uint8_t *harf(const char **s) {  // UTF-8 çöz, bir sonraki harfe ilerle
    uint8_t a = (uint8_t) * (*s)++;
    if (a < 0x80)
        return (a >= ' ' && a <= 'Z') ? F[a - ' '] : F['?' - ' '];
    uint8_t b = (uint8_t) * (*s)++;
    if (a == 0xC3)
        return b == 0x87 ? T[0] : b == 0x96 ? T[4] : T[5];
    if (a == 0xC5)
        return T[1];
    return b == 0xB0 ? T[2] : T[3];
}

void nokta(int x, int y, bool d) {
    if (x < 0 || x > 127 || y < 0 || y > 63)
        return;
    uint8_t m = 1 << (y & 7);
    if (d)
        ekran_bellek[x + (y >> 3) * 128] |= m;
    else
        ekran_bellek[x + (y >> 3) * 128] &= ~m;
}

void kutu(int x, int y, int w, int h) {
    for (int i = 0; i < w; i++)
        for (int j = 0; j < h; j++)
            nokta(x + i, y + j, true);
}

void ters(int x, int y, int w, int h) {
    for (int i = x; i < x + w; i++)
        for (int j = y; j < y + h; j++)
            if (i >= 0 && i < 128 && j >= 0 && j < 64)
                ekran_bellek[i + (j >> 3) * 128] ^= 1 << (j & 7);
}

void cizgi(int x0, int y0, int x1, int y1) {
    int a = abs(x1 - x0), b = abs(y1 - y0), n = a > b ? a : b;
    for (int i = 0; i <= n; i++)
        nokta(x0 + (n ? (x1 - x0) * i / n : 0), y0 + (n ? (y1 - y0) * i / n : 0), true);
}

int yazi(int x, int y, int o, const char *s) {
    while (*s) {
        const uint8_t *h = harf(&s);
        for (int c = 0; c < 5; c++)
            for (int r = 0; r < 8; r++)
                if (h[c] >> r & 1)
                    kutu(x + c * o, y + r * o, o, o);
        x += 6 * o;
    }
    return x;
}

int yazi_genislik(int o, const char *s) {
    int n = 0;
    while (*s) {
        harf(&s);
        n++;
    }
    return n * 6 * o - o;
}

void yazi_orta(int y, int o, const char *s) { yazi((128 - yazi_genislik(o, s)) / 2, y, o, s); }

void ok_ciz(int cx, int cy, int r, float a) {
    float s = sinf(a * 0.0174533f), c = cosf(a * 0.0174533f);
    int ux = cx + (int)(r * s), uy = cy - (int)(r * c), kx = cx - (int)(r * s), ky = cy + (int)(r * c);
    for (int k = -1; k <= 1; k++) {
        cizgi(kx + k, ky, ux + k, uy);
        cizgi(kx, ky + k, ux, uy + k);
    }
    for (float b = -0.6f; b <= 0.61f; b += 0.05f)
        cizgi(ux, uy, ux - (int)(r * 0.75f * sinf(a * 0.0174533f + b)),
              uy + (int)(r * 0.75f * cosf(a * 0.0174533f + b)));
}

void ekran_sil(void) { memset(ekran_bellek, 0, sizeof ekran_bellek); }
#ifndef BILGISAYAR
// Ekran takılı değilse ya da kablosu koptuysa cihazın asıl işi (yayın ve arama) aksamasın: ilk hatada ekranı bırak, 5 saniyede bir yokla.
bool ekran_var;
static uint8_t giden[1024];  // ekranda şu an duran resim: sadece değişen yerleri göndermek için
static bool giden_gecerli, istenen_acik = true;
static uint32_t son_deneme;
static int saat = 8;

static bool gonder(const uint8_t *v, int n) {
    if (ekran_var && !i2c_yaz(ADR, v, n)) {
        ekran_var = false;
        son_deneme = ms();
    }
    return ekran_var;
}

void ekran_saat(int kod) {
    const uint8_t k[3] = {0x00, 0xD5, (saat = kod & 15) << 4};
    gonder(k, 3);
}

// Sayfa kipi (0x20, 0x02): SSD1306'da da, aynı kartla satılabilen SH1106'da da çalışır.
bool ekran_baslat(void) {
    static const uint8_t k[] = {0x00, 0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0,    0x40, 0x8D, 0x14, 0x20, 0x02,
                                0xA1, 0xC8, 0xDA, 0x12, 0x81, 0x8F, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6};
    son_deneme = ms();
    ekran_var = true;
    giden_gecerli = false;
    if (!gonder(k, sizeof k))
        return false;
    ekran_saat(saat);
    ekran_gonder();  // önce resmi yaz, sonra aç: açılışta karlı görüntü çıkmasın
    ekran_ac(istenen_acik);
    return ekran_var;
}

static bool ekran_hazir(void) {
    if (!ekran_var && ms() - son_deneme > 5000)
        ekran_baslat();
    return ekran_var;
}

void ekran_ac(bool ac) {
    const uint8_t k[4] = {0x00, 0x8D, ac ? 0x14 : 0x10, ac ? 0xAF : 0xAE};
    istenen_acik = ac;
    gonder(k, 4);
}

void ekran_gonder(void) {
    if (!ekran_hazir())
        return;
    for (int s = 0; s < 8; s++) {
        const uint8_t *y = ekran_bellek + s * 128;
        uint8_t *g = giden + s * 128;
        for (int a = 0; a < 128;) {
            if (giden_gecerli && y[a] == g[a]) {
                a++;
                continue;
            }
            int b =
                a + 1;  // değişen parça a..b.  Arada 7'den az değişmemiş sütun varsa atlamaya değmez, onları da gönder
            for (int i = b; i < 128 && i < b + 7; i++)
                if (!giden_gecerli || y[i] != g[i])
                    b = i + 1;
            const uint8_t yer[] = {0x00, 0xB0 | s, a & 15, 0x10 | a >> 4};
            uint8_t v[129];
            v[0] = 0x40;
            memcpy(v + 1, y + a, b - a);
            if (!gonder(yer, 4) || !gonder(v, b - a + 1))
                return;
            memcpy(g + a, y + a, b - a);
            a = b;
        }
    }
    giden_gecerli = true;
}
#endif
