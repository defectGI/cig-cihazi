// islemci.c — sanal STM32G431. Komutları Unicorn çalıştırır, çipin geri kalanı (saat ağacı, zamanlayıcılar, ADC, DMA, I2C, flash,
// kesmeler) burada. Kaynak: ST RM0440 ve DS12589. Yazılım çipin bir kuralını çiğnerse kart_hata() ile not edilir.
#include "kart.h"
#include <math.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#define FLASH_ADR 0x08000000u
#define FLASH_BOY 0x20000u
#define AYAR_ADR  0x0801F000u
#define RAM_ADR   0x20000000u
#define RAM_BOY   0x8000u
#define DONUS     0x1FFFE000u  // kesmeden dönüş adresi
#define SISTEM    0x1FFF0000u

#define R(b, a) ((b)[(a) >> 2])
// apb1: 0x40000000   apb2: 0x40010000   ahb1: 0x40020000   ahb2: 0x48000000   adc: 0x50000000   ppb: 0xE000E000
#define TIM2(a)    R(k->apb1, 0x0000 + (a))
#define TIM3(a)    R(k->apb1, 0x0400 + (a))
#define TIM6(a)    R(k->apb1, 0x1000 + (a))
#define I2C(a)     R(k->apb1, 0x5800 + (a))
#define PWR(a)     R(k->apb1, 0x7000 + (a))
#define DMA(a)     R(k->ahb1, 0x0000 + (a))
#define DMAMUX(a)  R(k->ahb1, 0x0800 + (a))
#define RCC(a)     R(k->ahb1, 0x1000 + (a))
#define FLS(a)     R(k->ahb1, 0x2000 + (a))
#define GPIO(p, a) R(k->ahb2, (p) * 0x400 + (a))
#define ADC(n, a)  R(k->adc, (n) * 0x100 + (a))
#define ADCC(a)    R(k->adc, 0x300 + (a))
#define PPB(a)     R(k->ppb, a)

void kart_hata(kart *k, const char *s, ...) {
    char b[96];
    va_list v;
    va_start(v, s);
    vsnprintf(b, sizeof b, s, v);
    va_end(v);
    for (int i = 0; i < k->hata_say && i < 24; i++)
        if (!strcmp(k->hata[i], b))
            return;
    if (k->hata_say < 24)
        strcpy(k->hata[k->hata_say], b);
    k->hata_say++;
}

static uint32_t pc(kart *k) {
    uint32_t p = 0;
    uc_reg_read(k->uc, UC_ARM_REG_PC, &p);
    return p;
}

// ---------------------------------------------------------------- komut süreleri (Cortex-M4 TRM, tablo 3-1; flash beklemesi "yavas" ile)
static uint16_t sure[FLASH_BOY / 2], sure_boy[FLASH_BOY / 2];
static float mA[FLASH_BOY / 2];  // bu komut bloğu çalışırken çekilen akım

static int say1(uint32_t x) { return __builtin_popcount(x); }

// Akım: DS12589 tablo 17-19'daki "farklı programlar" satırlarının yayılımından kaba ayrım (170 MHz, mA)
#define I_ALU  25.0
#define I_BELL 30.0
#define I_FPU  30.0
#define I_BOL  22.0
#define I_UYKU 8.0

static int blok_suresi(const uint8_t *f, uint32_t boy, float *akim) {
    int c = 0;
    double q = 0;
#define SAY(n, i)                                                                                                      \
    do {                                                                                                               \
        int n_ = (n);                                                                                                  \
        c += n_;                                                                                                       \
        q += n_ * (i);                                                                                                 \
    } while (0)
    for (uint32_t i = 0; i + 1 < boy;) {
        uint32_t a = f[i] | f[i + 1] << 8;
        if (a < 0xE800) {  // 16 bitlik
            i += 2;
            if ((a & 0xF000) == 0xD000 || (a & 0xF800) == 0xE000 || (a & 0xFF00) == 0x4700 || (a & 0xF500) == 0xB100)
                SAY((a & 0xF000) == 0xD000 || (a & 0xF500) == 0xB100 ? 2 : 3, I_ALU);  // dal: şartlının yarısı atlar
            else if ((a & 0xF600) == 0xB400)
                SAY(1 + say1(a & 0x1FF) + ((a & 0xFF00) == 0xBD00 ? 3 : 0), I_BELL);
            else if ((a & 0xF000) == 0xC000)
                SAY(1 + say1(a & 0xFF), I_BELL);
            else if ((a >= 0x5000 && a < 0xA000) || (a & 0xF800) == 0x4800)
                SAY((a & 0x0800) || (a & 0xF800) == 0x4800 ? 2 : 1, I_BELL);
            else
                SAY(1, I_ALU);
            continue;
        }
        uint32_t b = i + 3 < boy ? (uint32_t)(f[i + 2] | f[i + 3] << 8) : 0;
        i += 4;
        if ((a & 0xFE40) == 0xE800)
            SAY(1 + say1(b), I_BELL);  // LDM / STM
        else if ((a & 0xFE40) == 0xE840)
            SAY((a & 0xFFF0) == 0xE8D0 && (b & 0xFFE0) == 0xF000 ? 5 : 3, I_BELL);  // TBB, LDRD, STRD
        else if ((a & 0xF800) == 0xF000 && (b & 0x8000))
            SAY((b & 0x5000) ? 3 : 2, I_ALU);  // B.W, BL
        else if ((a & 0xFE00) == 0xF800)
            SAY((a & 0x0010) ? 2 : 1, I_BELL);  // LDR.W / STR.W
        else if ((a & 0xFFD0) == 0xFB90)
            SAY(7, I_BOL);  // SDIV / UDIV: 2-12
        else if ((a & 0xEE00) == 0xEC00 && (b & 0x0E00) == 0x0A00) {  // VFP yükleme
            if (((a & 0x0F00) == 0x0D00 && !(a & 0x0020)) || (a & 0x0FE0) == 0x0C40)
                SAY(2, I_BELL);
            else
                SAY(1 + (int)(b & 0xFF), I_BELL);
        } else if ((a & 0xFF00) == 0xEE00 && (b & 0x0E10) == 0x0A00) {  // VFP işlem
            int o = a >> 4 & 0xB;
            if (o == 8 || (o == 0xB && (a & 0xF) == 1 && (b & 0xC0) == 0xC0))
                SAY(14, I_BOL);  // VDIV, VSQRT
            else
                SAY(o == 0 || o == 1 || o == 9 || o == 0xA ? 3 : 1, I_FPU);  // VMLA, VNMLA, VFMA: 3
        } else
            SAY(1, I_ALU);
    }
    *akim = c ? (float)(q / c) : I_ALU;
    return c < 1 ? 1 : c;
}

static void akim_ekle(kart *k, uint64_t a, uint64_t b, double ma);

static void blok(uc_engine *uc, uint64_t adr, uint32_t boy, void *u) {
    kart *k = u;
    uint32_t i = ((uint32_t)adr - FLASH_ADR) >> 1;
    int c = 1;
    if (i < FLASH_BOY / 2) {
        if (sure_boy[i] != boy) {
            sure[i] = blok_suresi(k->flash + i * 2, boy, &mA[i]);
            sure_boy[i] = boy;
        }
        c = sure[i];
    } else
        i = 0;
    k->artan += c * k->tik * k->yavas;
    uint64_t d = (uint64_t)k->artan;
    k->artan -= d;
    if (k->pz.kat > 0 && k->adc_calisiyor && k->tut)
        akim_ekle(k, k->t, k->t + d, mA[i]);
    k->t += d;
    if (k->t >= k->sonraki)
        uc_emu_stop(uc);
}

static void wfi_geldi(uc_engine *uc, uint64_t adr, uint32_t boy, void *u) {
    ((kart *)u)->wfi = true;
    uc_emu_stop(uc);
}

static void dfu_geldi(uc_engine *uc, uint64_t adr, uint32_t boy, void *u) {
    kart *k = u;
    uint32_t vt =
        PPB(0xD08);  // ST'nin yükleyicisi kesme kullanır: tablosu ya VTOR'la ya da 0 adresine eşlenerek görünmeli
    if (vt != SISTEM && !(vt == 0 && (R(k->apb2, 0) & 7) == 1))
        kart_hata(k, "yukleyiciye atlarken kesme tablosu %08x'de kaldi", vt);
    k->dfu = k->bitti = true;
    uc_emu_stop(uc);
}

static bool bellek_yok(uc_engine *uc, uc_mem_type tip, uint64_t adr, int boy, int64_t v, void *u) {
    kart *k = u;
    kart_hata(k, "gecersiz bellek erisimi: adres %08x, komut %08x", (uint32_t)adr, pc(k));
    return false;
}

static void kesme_komutu(uc_engine *uc, uint32_t no, void *u) {
    kart *k = u;
    kart_hata(k, "beklenmeyen istisna %u, komut %08x", no, pc(k));
    k->bitti = true;
    uc_emu_stop(uc);
}

// ---------------------------------------------------------------- saat ağacı
static double sysclk(kart *k) {
    uint32_t sw = RCC(0x08) >> 2 & 3, p = RCC(0x0C);
    double kay = (p & 3) == 3 ? 24e6 : (p & 3) == 2 ? 16e6 : 0;
    if (sw == 1)
        return 16e6;
    if (sw == 2)
        return 24e6;
    if (sw == 3) {
        double gir = kay / ((p >> 4 & 15) + 1), vco = gir * (p >> 8 & 127), r = 2 * ((p >> 25 & 3) + 1);
        if (gir < 2.66e6 || gir > 16e6)
            kart_hata(k, "PLL girisi %.2f MHz (2.66-16 olmali)", gir * 1e-6);
        if (vco < 96e6 || vco > 344e6)
            kart_hata(k, "PLL VCO %.0f MHz (96-344 olmali)", vco * 1e-6);
        return vco / r;
    }
    return 16e6;
}

static void saat_degisti(kart *k) {
    double f = sysclk(k), h = f;
    uint32_t hp = RCC(0x08) >> 4 & 15;
    static const int b[8] = {2, 4, 8, 16, 64, 128, 256, 512};
    if (hp & 8)
        h /= b[hp & 7];
    uint32_t yeni = (uint32_t)(TIK_HZ / h + 0.5);
    if (fabs(yeni * h - TIK_HZ) > 1)
        kart_hata(k, "beklenmeyen saat %.3f MHz", h * 1e-6);
    // SysTick kaldığı yerden yeni hızla sürer
    uint64_t gecen = (k->t - k->st_bas) / k->tik;
    if (yeni != k->tik)
        k->st_bas = k->t - gecen * yeni;
    k->tik = yeni;
    // kurallar: gerilim kademesi ve flash beklemesi (RM0440 tablo 29)
    int vos = PWR(0x00) >> 9 & 3, ws = FLS(0x00) & 15;
    bool boost = !(PWR(0x80) >> 8 & 1);
    double en = vos == 1 ? (boost ? 170e6 : 150e6) : 26e6;
    if (h > en + 1)
        kart_hata(k, "%.0f MHz, gerilim kademesi %d%s icin fazla", h * 1e-6, vos, boost ? " boost" : "");
    int gerek = vos == 1 ? (int)ceil(h / (boost ? 34e6 : 30e6)) - 1 : (int)ceil(h / 12e6) - 1;
    if (ws < gerek)
        kart_hata(k, "flash beklemesi %d, %.0f MHz icin en az %d olmali", ws, h * 1e-6, gerek);
}

static bool saatli(kart *k, uint32_t a) {  // çevre biriminin saati açık mı
    uint32_t a1 = RCC(0x48), a2 = RCC(0x4C), b1 = RCC(0x58), b2 = RCC(0x60);
    if (a >= 0x50000000)
        return a2 >> 13 & 1;
    if (a >= 0x48000000)
        return a2 >> ((a - 0x48000000) >> 10) & 1;
    if (a >= 0x40021000)
        return true;
    if (a >= 0x40020800)
        return a1 >> 2 & 1;
    if (a >= 0x40020000)
        return a1 & 1;
    if (a >= 0x40010000)
        return b2 & 1;
    switch (a >> 10 & 63) {
        case 0:
            return b1 & 1;
        case 1:
            return b1 >> 1 & 1;
        case 4:
            return b1 >> 4 & 1;
        case 12:
            return true;  // IWDG
        case 22:
            return b1 >> 22 & 1;
        case 28:
            return b1 >> 28 & 1;
    }
    return false;
}

// ---------------------------------------------------------------- bacaklar
int pin_cikis(const kart *k, int p, int n) {
    if ((GPIO(p, 0) >> (2 * n) & 3) != 1)
        return -1;
    return GPIO(p, 0x14) >> n & 1;
}

static bool pin_af(const kart *k, int p, int n, int af) {
    return (GPIO(p, 0) >> (2 * n) & 3) == 2 && (GPIO(p, n < 8 ? 0x20 : 0x24) >> (4 * (n & 7)) & 15) == (uint32_t)af;
}

static bool pin_analog(const kart *k, int p, int n) { return (GPIO(p, 0) >> (2 * n) & 3) == 3; }

static uint32_t pin_oku(kart *k, int p) {
    uint32_t v = 0, m = GPIO(p, 0), pu = GPIO(p, 0x0C), o = GPIO(p, 0x14);
    for (int n = 0; n < 16; n++) {
        int kip = m >> (2 * n) & 3, dis = -1;
        if (kip == 3)
            continue;
        if (p == 0 && n == 10 && k->kol)
            dis = 0;  // U11 (DRV5032AJ, açık drenaj): mıknatıs gelince 0'a çeker, yoksa bırakır
        if (p == 0 && n == 15 && k->tus)
            dis = 0;
        int b = kip == 1 ? (int)(o >> n & 1) : dis >= 0 ? dis : (pu >> (2 * n) & 3) == 1 ? 1 : 0;
        v |= (uint32_t)b << n;
    }
    return v;
}

// ---------------------------------------------------------------- yayın
double yayin_hz(const kart *k) {  // TIM3'ün ortalama frekansı; DMA tablosu varsa onunla
    if (!(TIM3(0) & 1))
        return 0;
    double tur = TIM3(0x2C) + 1.0;
    uint32_t ccr = DMA(0x08 + 2 * 0x14);
    if ((ccr & 1) && (TIM3(0x0C) & 0x100) && (DMAMUX(8) & 127) == 65) {
        uint32_t n = DMA(0x0C + 2 * 0x14), m = DMA(0x14 + 2 * 0x14);
        double s = 0;
        if (DMA(0x10 + 2 * 0x14) != 0x4000042C)
            kart_hata((kart *)k, "yayin DMA'si yanlis adrese yaziyor");
        for (uint32_t i = 0; i < n; i++) {
            uint32_t a = m - RAM_ADR + 2 * i;
            s += (k->ram[a] | k->ram[a + 1] << 8) + 1.0;
        }
        tur = s / n;
    }
    return 170e6 / tur;
}

static void cikislar(kart *k) { devre_degisti(k); }

// ---------------------------------------------------------------- I2C2
static double bit_suresi(kart *k) {  // tik
    uint32_t t = I2C(0x10);
    double s = (((t & 255) + 1) + ((t >> 8 & 255) + 1)) * ((t >> 28) + 1.0) / 170e6;
    return (s + 0.45e-6) * TIK_HZ;  // + kenarların yükselmesi (5.1k, 60 pF) ve süzgeçler
}

static void hat_kaydet(kart *k, uint64_t a, uint64_t b) {
    aralik *s = &k->hat[(k->hat_i + 63) & 63];
    if (s->t1 + 40 * TIK_US >= a && s->t1) {
        if (b > s->t1)
            s->t1 = b;
        return;
    }
    k->hat[k->hat_i].t0 = a;
    k->hat[k->hat_i].t1 = b;
    k->hat_i = (k->hat_i + 1) & 63;
}

static void dalga_ekle(kart *k, zd *dizi, uint64_t a, uint64_t b, double y);

static void hat_dalga(kart *k, uint64_t bas, uint8_t v) {  // bir baytın SCL ve SDA dalgası (0 / 1 düzeyi)
    if (!(k->pz.kat > 0) || !k->adc_calisiyor || !k->tut)
        return;
    double b = bit_suresi(k);
    for (int i = 0; i < 9; i++) {
        uint64_t x0 = bas + (uint64_t)(i * b), x1 = bas + (uint64_t)((i + 1) * b), y = bas + (uint64_t)((i + .62) * b);
        dalga_ekle(k, k->hat_z, y, x1, 1);  // SCL
        if (i < 8 && (v >> (7 - i) & 1))
            dalga_ekle(k, k->hat_z, x0, x1, 1);  // SDA
    }
}

static void i2c_kaydir(kart *k, uint8_t v) {  // TXDR'deki bayt hatta çıkıyor
    uint64_t bas = k->t > k->i2c.bitis ? k->t : k->i2c.bitis, son = bas + (uint64_t)(9 * bit_suresi(k));
    k->i2c.a->yaz(k->i2c.a, v);
    k->i2c.kalan--;
    k->i2c.txis = bas;
    k->i2c.bitis = son;
    hat_kaydet(k, bas, son);
    hat_dalga(k, bas, v);
}

static uint32_t i2c_isr(kart *k) {
    uint32_t v = 0;
    uint64_t t = k->t;
    if (k->hat_takili)
        return 0x8001;
    bool mesgul = k->i2c.durum != 0;
    if (k->i2c.durum == 1 && t >= k->i2c.bitis) {  // adres gitti
        if (!k->i2c.ack) {
            k->i2c.nack = true;
            k->i2c.bitti_bayrak = true;
            k->i2c.stop_t = k->i2c.bitis;
            k->i2c.durum = 0;
        } else if (I2C(0x04) >> 10 & 1) {
            k->i2c.durum = 3;
            k->i2c.rx_t = k->i2c.bitis + (uint64_t)(9 * bit_suresi(k));
        } else {
            k->i2c.durum = 2;
            k->i2c.txis = k->i2c.bitis;
            if (k->i2c.on_var) {  // HAL ilk baytı adresten önce TXDR'ye koyuyor
                k->i2c.on_var = false;
                i2c_kaydir(k, k->i2c.on);
            }
        }
        mesgul = k->i2c.durum != 0;
    }
    if (k->i2c.durum == 2) {
        if (k->i2c.kalan > 0 && t >= k->i2c.txis)
            v |= 2;  // TXIS
        if (k->i2c.kalan == 0 && t >= k->i2c.bitis) {
            if (I2C(0x04) >> 25 & 1) {  // AUTOEND
                k->i2c.bitti_bayrak = true;
                k->i2c.durum = 0;
                mesgul = false;
            } else
                v |= I2C(0x04) >> 24 & 1 ? 0x80 : 0x40;  // TCR / TC
        }
    }
    if (k->i2c.durum == 3) {
        if (k->i2c.kalan > 0 && t >= k->i2c.rx_t)
            v |= 4;  // RXNE
        if (k->i2c.kalan == 0) {
            if (I2C(0x04) >> 25 & 1) {
                k->i2c.bitti_bayrak = true;
                k->i2c.durum = 0;
                mesgul = false;
            } else
                v |= 0x40;
        }
    }
    if (k->i2c.nack)
        v |= 0x10;
    if (k->i2c.bitti_bayrak)
        v |= 0x20;
    if (mesgul)
        v |= 0x8000;
    if (!k->i2c.on_var && ((v & 2) || k->i2c.durum != 2 || k->i2c.kalan == 0))
        v |= 1;  // TXE
    return v;
}

static void i2c_cr2(kart *k, uint32_t v) {
    I2C(0x04) = v;
    if (v & 0x2000) {  // START
        if (!(I2C(0) & 1))
            kart_hata(k, "I2C kapaliyken START");
        if (!pin_af(k, 0, 8, 4) || !pin_af(k, 0, 9, 4))
            kart_hata(k, "I2C2 bacaklari ayarli degil");
        if (!(GPIO(0, 4) >> 8 & 1) || !(GPIO(0, 4) >> 9 & 1))
            kart_hata(k, "I2C bacaklari acik drenaj degil");
        I2C(0x04) = v & ~0x2000u;
        if (k->hat_takili)
            return;
        double b = bit_suresi(k);
        if (TIK_HZ / b > 400e3)
            kart_hata(k, "I2C %.0f kHz, sinir 400", TIK_HZ / b * 1e-3);
        uint64_t bas = k->t;
        k->i2c.a = 0;
        for (int i = 0; i < 4; i++)
            if (k->aygitlar[i] && !k->aygitlar[i]->yok && k->aygitlar[i]->adr == (v >> 1 & 127))
                k->i2c.a = k->aygitlar[i];
        k->i2c.ack = k->i2c.a != 0;
        k->i2c.durum = 1;
        k->i2c.kalan = v >> 16 & 255;
        k->i2c.bitis = bas + (uint64_t)(10.5 * b);
        if (k->i2c.ack)
            k->i2c.a->basla(k->i2c.a, v >> 10 & 1);
        hat_kaydet(k, bas, k->i2c.bitis);
        hat_dalga(k, bas, v & 255);
    } else if ((v & 0x4000) && k->i2c.durum) {  // STOP
        I2C(0x04) = v & ~0x4000u;
        k->i2c.durum = 0;
        k->i2c.bitti_bayrak = true;
    }
}

static void i2c_txdr(kart *k, uint8_t v) {
    if (k->i2c.durum == 2 && k->i2c.kalan > 0)
        i2c_kaydir(k, v);
    else {
        k->i2c.on = v;
        k->i2c.on_var = true;
    }
}

static uint32_t i2c_rxdr(kart *k) {
    if (k->i2c.durum != 3 || k->i2c.kalan <= 0)
        return 0;
    uint8_t v = k->i2c.a->oku(k->i2c.a);
    k->i2c.kalan--;
    uint64_t bas = k->t > k->i2c.rx_t ? k->t : k->i2c.rx_t, son = bas + (uint64_t)(9 * bit_suresi(k));
    hat_kaydet(k, k->i2c.rx_t - (uint64_t)(9 * bit_suresi(k)), k->i2c.rx_t);
    hat_dalga(k, bas, v);
    k->i2c.rx_t = son;
    return v;
}

// ---------------------------------------------------------------- ADC + DMA
static int kanal_listesi(kart *k, int a, int kn[4]) {
    uint32_t s = ADC(a, 0x30);
    int n = (s & 15) + 1;
    if (n > 4)
        n = 4;
    for (int i = 0; i < n; i++)
        kn[i] = s >> (6 * (i + 1)) & 31;
    return n;
}

static double ornek_suresi(kart *k, int a, int kan) {
    static const double s[8] = {2.5, 6.5, 12.5, 24.5, 47.5, 92.5, 247.5, 640.5};
    return s[(kan < 10 ? ADC(a, 0x14) >> (3 * kan) : ADC(a, 0x18) >> (3 * (kan - 10))) & 7];
}

static void adc_kontrol(kart *k, int a) {  // tetik geldiğinde ayarlar doğru mu
    if (((ADC(a, 0x0C) >> 5) & 31) != 13 || (ADC(a, 0x0C) >> 10 & 3) != 1)
        kart_hata(k, "ADC%d TIM6 ile tetiklenmiyor", a + 1);
    if ((ADCC(8) >> 16 & 3) != 3)
        kart_hata(k, "ADC saati HCLK/4 degil");
    if (!(ADC(a, 0x0C) & 1) || !(ADC(a, 0x0C) & 2))
        kart_hata(k, "ADC%d surekli DMA'da degil", a + 1);
    if ((DMAMUX(a * 4) & 127) != (a ? 36u : 5u))
        kart_hata(k, "ADC%d yanlis DMA istegine bagli", a + 1);
    if (DMA(0x10 + a * 0x14) != 0x50000040u + a * 0x100u)
        kart_hata(k, "ADC%d DMA kaynagi yanlis", a + 1);
    if ((DMA(0x08 + a * 0x14) & 0x0FF0) != 0x05A0 - 0x0000)
        kart_hata(k, "ADC%d DMA ayari %04x (16 bit, dairesel, bellek artan olmali)", a + 1,
                  DMA(0x08 + a * 0x14) & 0xFFF);
    if (((TIM6(4) >> 4) & 7) != 2)
        kart_hata(k, "TIM6 TRGO guncelleme degil");
    int kn[4], n = kanal_listesi(k, a, kn);
    double top = 0;
    for (int i = 0; i < n; i++)
        top += ornek_suresi(k, a, kn[i]) + 12.5;
    if (top * 4 > TIM6(0x2C) + 1)
        kart_hata(k, "ADC%d dizisi %.0f saat, tetik araligi %u", a + 1, top * 4, TIM6(0x2C) + 1);
    static const int bacak[2][20] = {{-1, 0, 1, 2, 3, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
                                     {-1, 0, 1, 6, 7, -1, -1, -1, -1, -1, -1, -1, -1, 5, -1, -1, -1, 4, -1, -1}};
    for (int i = 0; i < n; i++) {
        int b = kn[i] < 20 ? bacak[a][kn[i]] : -1;
        if (b < 0)
            kart_hata(k, "ADC%d kanal %d bagli degil", a + 1, kn[i]);
        else if (!pin_analog(k, 0, b))
            kart_hata(k, "PA%d analog degil", b);
    }
}

static void adc_yarim(kart *k) {  // DMA tamponunun bir yarısı doldu
    int nk[4];
    if (k->uyuyor && k->pz.kat > 0) {
        akim_ekle(k, k->uyku_t, k->t, I_UYKU);
        k->uyku_t = k->t;
    }
    uint32_t bolen = TIM6(0x2C) + 1;
    int yari = k->adc_yari & 1, orn = 0;
    for (int a = 0; a < 2; a++) {
        uint32_t c = 0x08 + a * 0x14;
        if (!(ADC(a, 8) & 4) || !(DMA(c) & 1) || !(ADC(a, 8) & 1))
            continue;
        if (k->adc_yari == 0)
            adc_kontrol(k, a);
        int n = kanal_listesi(k, a, nk), top = DMA(c + 4) / 2;
        orn = top / n;
        static uint16_t tam[4096];
        uint64_t t0 = k->adc_t0 + (k->adc_yari * orn + 1) * (uint64_t)bolen * k->tik;
        adc_ornekle(k, a, t0, orn, nk, n, tam);
        uint32_t m = DMA(c + 12) - RAM_ADR + yari * top * 2;
        if (m + top * 2 > RAM_BOY)
            kart_hata(k, "DMA bellek disina yaziyor");
        else
            uc_mem_write(k->uc, RAM_ADR + m, tam, top * 2);
        uint32_t b = yari ? 2 : 4;  // TC : HT
        DMA(0) |= (b | 1) << (4 * a);
        if ((yari ? DMA(c) >> 1 : DMA(c) >> 2) & 1) {
            if (k->bekleyen_irq >> (11 + a) & 1)
                k->kacan++;
            k->bekleyen_irq |= 1u << (11 + a);
        }
    }
    k->adc_yari++;
}

static uint64_t yarim_zamani(kart *k) {
    if (!k->adc_calisiyor || k->dma_ariza)
        return UINT64_MAX;
    int nk[4], n = 0, top = 0;
    for (int a = 0; a < 2; a++)
        if ((ADC(a, 8) & 4) && (DMA(0x08 + a * 0x14) & 1)) {
            n = kanal_listesi(k, a, nk);
            top = DMA(0x0C + a * 0x14) / 2;
        }
    if (!n)
        return UINT64_MAX;
    return k->adc_t0 + ((k->adc_yari + 1) * (top / n) * (uint64_t)(TIM6(0x2C) + 1) + n * 100) * k->tik;
}

// ---------------------------------------------------------------- flash
static void flash_kelime(kart *k, uint32_t a, uint32_t v) {  // a: AYAR_ADR'ye göre
    if (!(FLS(0x14) & 1) || (FLS(0x14) >> 31)) {
        kart_hata(k, "flash kilitliyken yazma");
        FLS(0x10) |= 0x80;
        return;
    }
    if (!(a & 4)) {
        k->flash_ilk = v;
        k->flash_ilk_adr = a;
        return;
    }
    if (k->flash_ilk_adr != (int)a - 4) {
        kart_hata(k, "flash cift kelime sirasi bozuk");
        return;
    }
    for (int i = 0; i < 8; i++)
        if (k->ayar_sayfa[a - 4 + i] != 0xFF) {
            kart_hata(k, "silinmemis flash'a yazma");
            FLS(0x10) |= 8;
            return;
        }
    memcpy(k->ayar_sayfa + a - 4, &k->flash_ilk, 4);
    memcpy(k->ayar_sayfa + a, &v, 4);
    k->t += 82 * TIK_US;
}

static uint64_t sayfa_oku(uc_engine *uc, uint64_t o, unsigned n, void *u) {
    kart *k = u;
    uint64_t v = 0;
    memcpy(&v, k->ayar_sayfa + o, n);
    if (k->sayfa_bozuk && o >= 2048) {  // RM0440 3.3.10: iki bitlik ECC hatası -> ECCD ve NMI
        FLS(0x18) |= 1u << 31;
        k->bekleyen_nmi = true;
        k->sonraki = 0;
    }
    return v;
}

static void sayfa_yaz(uc_engine *uc, uint64_t o, unsigned n, uint64_t v, void *u) {
    if (n != 4)
        kart_hata(u, "flash'a %u baytlik yazma", n);
    else
        flash_kelime(u, (uint32_t)o, (uint32_t)v);
}

// ---------------------------------------------------------------- yazmaç okuma
static uint32_t *yuva(kart *k, uint32_t a) {
    if (a >= 0xE000E000u && a < 0xE000F000u)
        return &k->ppb[(a & 0xFFF) >> 2];
    if (a >= 0xE0001000u && a < 0xE0002000u) {
        if (a == 0xE0001004u && (k->dwt[0] & 1) && (PPB(0xDFC) >> 24 & 1))  // CYCCNT: işlemci uyurken durur
            k->dwt[1] = (uint32_t)((k->t - k->uyku) / k->tik);
        return &k->dwt[(a & 7) >> 2];
    }
    if (a >= 0x50000000u && a < 0x50001000u)
        return &k->adc[(a & 0xFFF) >> 2];
    if (a >= 0x48000000u && a < 0x48002000u)
        return &k->ahb2[(a & 0x1FFF) >> 2];
    if (a >= 0x40020000u && a < 0x40023000u)
        return &k->ahb1[(a - 0x40020000u) >> 2];
    if (a >= 0x40010000u && a < 0x40011000u)
        return &k->apb2[(a & 0xFFF) >> 2];
    if (a >= 0x40000000u && a < 0x40008000u)
        return &k->apb1[(a & 0x7FFF) >> 2];
    return 0;
}

static uint32_t oku32(kart *k, uint32_t a) {
    uint32_t *y = yuva(k, a);
    if (!y)
        return 0;
    if (a < 0xE0000000u && !saatli(k, a)) {
        kart_hata(k, "saati kapali birimden okuma: %08x", a);
        return 0;
    }
    if (a >= 0x48000000u && a < 0x48002000u && (a & 0x3FF) == 0x10)
        return pin_oku(k, a >> 10 & 7);
    switch (a) {
        case 0x40005818:
            return i2c_isr(k);
        case 0x40005824:
            return i2c_rxdr(k);
        case 0x40007014:
            return 0;  // PWR_SR2: VOSF hemen iner
        case 0xE000E018: {
            uint32_t l = PPB(0x14) & 0xFFFFFF;
            uint64_t g = (k->t - k->st_bas) / k->tik;
            return g > l ? 0 : l - (uint32_t)g;
        }
        case 0xE000E010: {
            uint32_t v = *y;
            *y &= ~0x10000u;
            return v;
        }
        case 0xE000ED04:
            return (k->bekleyen_pendsv ? 1u << 28 : 0) | (k->bekleyen_systick ? 1u << 26 : 0) |
                   (k->derin ? k->etkin[k->derin - 1].no : 0);
    }
    if (a >= 0x50000000u && a < 0x50000200u) {
        int n = a >> 8 & 1;
        switch (a & 0xFF) {
            case 0x00: {
                uint32_t v = *y;
                if (ADC(n, 8) & 1)
                    v |= 1;
                if (k->adc_tek[n] && k->t >= k->adc_eoc[n])
                    v |= 0xC;
                return v;
            }
            case 0x08:
                if ((*y >> 31) && k->t >= k->adc_cal[n])
                    *y &= ~(1u << 31);
                return *y;
            case 0x40:
                k->adc_tek[n] = false;
                ADC(n, 8) &= ~4u;
                return k->adc_dr[n];
        }
    }
    return *y;
}

static void yaz32(kart *k, uint32_t a, uint32_t v) {
    uint32_t *y = yuva(k, a);
    if (!y)
        return;
    if (a == 0x40001000 || a == 0x40003000 || (a >= 0xE000E010 && a <= 0xE000E018) || a == 0xE000E100 ||
        a == 0xE000E200 || a == 0xE000ED04 || a == 0x40021008)
        k->sonraki = 0;  // bir sonraki olayın zamanı değişmiş olabilir: komut bloğu bitince yeniden bak
    if (a < 0xE0000000u && !saatli(k, a)) {
        kart_hata(k, "saati kapali birime yazma: %08x", a);
        return;
    }
    // ---- GPIO
    if (a >= 0x48000000u && a < 0x48002000u) {
        int p = a >> 10 & 7;
        uint32_t eski = GPIO(p, 0x14), em = GPIO(p, 0);
        switch (a & 0x3FF) {
            case 0x18:
                GPIO(p, 0x14) = (eski & ~(v >> 16)) | (v & 0xFFFF);
                break;
            case 0x28:
                GPIO(p, 0x14) = eski & ~(v & 0xFFFF);
                break;
            case 0x10:
                break;
            default:
                *y = v;
        }
        if (GPIO(p, 0x14) != eski || GPIO(p, 0) != em)
            cikislar(k);
        return;
    }
    // ---- ADC
    if (a >= 0x50000000u && a < 0x50000200u) {
        int n = a >> 8 & 1;
        uint32_t r = a & 0xFF;
        if ((r == 0x30 || r == 0x14 || r == 0x18 || r == 0x0C) && (ADC(n, 8) & 4) && *y != v)
            kart_hata(k, "ADC%d calisirken ayari degisti (yazmac %02x)", n + 1, r);
        switch (r) {
            case 0x00:
                *y &= ~v;
                if (v & 0xC)
                    k->adc_tek[n] = false;
                return;
            case 0x08: {
                uint32_t c = *y & 0x70000001u;
                if (r == 8 && (v & 0x20000000u) == 0)
                    c &= ~0x20000000u;
                if (v & 0x20000000u)
                    c |= 0x20000000u;
                c = (c & ~0x50000000u) | (v & 0x50000000u);
                if (v & 0x80000000u) {
                    if ((c & 1) || !(c & 0x10000000u) || (c & 0x20000000u))
                        kart_hata(k, "ADC%d kalibrasyonu yanlis durumda", n + 1);
                    c |= 0x80000000u;
                    k->adc_cal[n] = k->t + 116 * 4 * k->tik;
                }
                if (v & 1) {
                    if (!(c & 0x10000000u) || (c & 0x20000000u))
                        kart_hata(k, "ADC%d regulatoru kapaliyken acildi", n + 1);
                    c |= 1;
                }
                if (v & 2)
                    c &= ~1u;  // ADDIS
                if (*y & 4)
                    c |= 4;
                if (v & 4) {  // ADSTART
                    if (!(c & 1))
                        kart_hata(k, "ADC%d kapaliyken baslatildi", n + 1);
                    c |= 4;
                    if (!(ADC(n, 0x0C) >> 10 & 3)) {  // yazılımla tek ölçüm
                        int kn[4];
                        kanal_listesi(k, n, kn);
                        k->adc_tek[n] = true;
                        k->adc_eoc[n] = k->t + (uint64_t)((ornek_suresi(k, n, kn[0]) + 12.5) * 4) * k->tik;
                        double d = adc_dc(k, n, kn[0]) + 0.8 * nrm(k);
                        k->adc_dr[n] = d < 0 ? 0 : d > 4095 ? 4095 : (uint16_t)(d + 0.5);
                    }
                }
                if (v & 0x10)
                    c &= ~4u;  // ADSTP
                *y = c;
                return;
            }
        }
        *y = v;
        return;
    }
    // ---- DMA
    if (a == 0x40020004) {
        for (int c = 0; c < 6; c++) {
            uint32_t b = v >> (4 * c) & 15;
            if (b & 1)
                b = 15;
            DMA(0) &= ~(b << (4 * c));
            if (!(DMA(0) >> (4 * c) & 14))
                DMA(0) &= ~(1u << (4 * c));
        }
        return;
    }
    if (a > 0x40020004 && a < 0x40020080 && ((a - 0x40020008) % 0x14) &&
        (DMA(((a - 0x40020008) / 0x14) * 0x14 + 8) & 1))
        kart_hata(k, "DMA kanali acikken ayari degisti");
    switch (a) {
        case 0x40005804:
            i2c_cr2(k, v);
            return;
        case 0x40005810:
            if (I2C(0) & 1)
                kart_hata(k, "I2C acikken TIMINGR yazildi");
            *y = v;
            return;
        case 0x40005818:
            if (v & 1)
                k->i2c.on_var = false;
            return;
        case 0x4000581C:
            if (v & 0x10)
                k->i2c.nack = false;
            if (v & 0x20)
                k->i2c.bitti_bayrak = false;
            return;
        case 0x40005828:
            i2c_txdr(k, v);
            return;
        case 0x40005800:
            *y = v;
            if (!(v & 1)) {  // PE = 0: yazılım sıfırlaması
                k->i2c.durum = 0;
                k->i2c.nack = k->i2c.bitti_bayrak = k->i2c.on_var = false;
            }
            return;
        case 0x40003000:  // IWDG
            if (v == 0xCCCC) {
                k->iwdg_acik = true;
                k->iwdg_son = k->t;
            }
            if (v == 0xAAAA)
                k->iwdg_son = k->t;
            return;
        case 0x40021000: {  // RCC_CR
            uint32_t c = v & ~0x02020400u;
            if (((RCC(8) >> 2 & 3) == 3 && !(v >> 24 & 1)) || ((RCC(8) >> 2 & 3) == 2 && !(v >> 16 & 1)) ||
                ((RCC(8) >> 2 & 3) == 1 && !(v >> 8 & 1)))
                kart_hata(k, "kullanilan saat kaynagi kapatildi");
            if (v & 0x100)
                c |= 0x400;
            if ((v & 0x10000) && !k->kristal_yok)
                c |= 0x20000;
            if (v & 0x1000000)
                c |= 0x2000000;
            *y = c;
            return;
        }
        case 0x40021008:  // RCC_CFGR
            *y = (v & ~0xCu) | (v & 3) << 2;
            if ((v & 3) == 3 && !(RCC(0) >> 25 & 1))
                kart_hata(k, "PLL hazir degilken secildi");
            saat_degisti(k);
            return;
        case 0x4002100C:
            if ((RCC(0) >> 25 & 1) && ((*y ^ v) & ~0x01110000u))
                kart_hata(k, "PLL acikken ayari degisti");
            *y = v;
            return;
        case 0x40022000:
        case 0x40007000:
        case 0x40007080:
            *y = v;
            saat_degisti(k);
            return;
        case 0x40022008:
            if (v == 0x45670123u)
                k->anahtar = 1;
            else if (v == 0xCDEF89ABu && k->anahtar == 1) {
                FLS(0x14) &= 0x7FFFFFFFu;
                k->anahtar = 0;
            }
            return;
        case 0x40022010:
            *y &= ~v;
            return;
        case 0x40022018:
            *y = (*y & ~v & 0xC0000000u) | (v & 0x01000000u);
            return;
        case 0x40022014:
            if (*y >> 31 && !(v >> 31)) {
                kart_hata(k, "flash kilitliyken CR yazildi");
                return;
            }
            *y = v;
            if ((v & 0x10002) == 0x10002) {  // sayfa sil
                uint32_t s = v >> 3 & 127;
                if (s < 62)
                    kart_hata(k, "program sayfasi %u siliniyor", s);
                else
                    memset(k->ayar_sayfa + (s - 62) * 2048, 0xFF, 2048);
                if (s == 63)
                    k->sayfa_bozuk = false;
                k->t += 22 * TIK_MS;  // çip bu sırada flash'tan komut okuyamaz, durur
                *y &= ~0x10000u;
            }
            return;
        // ---- zamanlayıcılar
        case 0x40001000:  // TIM6 CR1
            if ((v & 1) && !(*y & 1)) {
                k->adc_t0 = k->t;
                k->adc_yari = 0;
                k->adc_calisiyor = true;
            }
            if (!(v & 1))
                k->adc_calisiyor = false;
            *y = v;
            return;
        case 0x40000400:  // TIM3 CR1, ARR, CCR3, CCR4, DIER
        case 0x4000042C:
        case 0x4000043C:
        case 0x40000440:
        case 0x4000040C:
        case 0x40000420:
        case 0x4000041C:
            *y = v;
            cikislar(k);
            return;
        case 0x40000000:  // TIM2: buzzer
        case 0x4000002C:
        case 0x4000003C: {
            *y = v;
            int hz = (TIM2(0) & 1) && TIM2(0x3C) && pin_af(k, 1, 10, 1)
                         ? (int)(170e6 / (TIM2(0x28) + 1) / (TIM2(0x2C) + 1))
                         : 0;
            if ((k->ses_n ? k->ses[k->ses_n - 1].hz : 0) != hz) {
                if (k->ses_n == 4096)
                    memmove(k->ses, k->ses + 2048, (k->ses_n = 2048) * sizeof k->ses[0]);
                k->ses[k->ses_n].t = k->t;
                k->ses[k->ses_n].us = (int)TIM2(0x2C) + 1;
                k->ses[k->ses_n++].hz = hz;
            }
            return;
        }
        // ---- çekirdek
        case 0xE000E010:
            if ((v & 1) && !(*y & 1))
                k->st_bas = k->t;
            *y = v;
            return;
        case 0xE000E018:
            k->st_bas = k->t;
            return;
        case 0xE000ED04:
            if (v >> 28 & 1) {
                if (k->bekleyen_pendsv)
                    k->kacan++;  // bir önceki pencere daha işlenmemiş
                k->bekleyen_pendsv = true;
            }
            if (v >> 27 & 1)
                k->bekleyen_pendsv = false;
            return;
        case 0xE000ED0C:
            if (v >> 16 != 0x5FA)
                return;  // anahtarsız yazma yok sayılır
            *y = 0xFA050000u | (v & 0x700);
            if (v & 4) {
                k->yeniden = true;
                k->sonraki = 0;
            }
            return;
        case 0xE000E100:
            *y |= v;
            PPB(0x180) = *y;
            return;
        case 0xE000E180:
            PPB(0x100) &= ~v;
            *y = PPB(0x100);
            return;
        case 0xE000E280:
            k->bekleyen_irq &= ~v;
            return;
        case 0xE000E200:
            k->bekleyen_irq |= v;
            return;
    }
    *y = v;
}

typedef struct {
    kart *k;
    uint32_t taban;
} bolge;

static uint64_t mm_oku(uc_engine *uc, uint64_t o, unsigned n, void *u) {
    bolge *b = u;
    uint32_t a = b->taban + (uint32_t)o, v = oku32(b->k, a & ~3u);
    v >>= 8 * (a & 3);
    return n == 1 ? v & 0xFF : n == 2 ? v & 0xFFFF : v;
}

static void mm_yaz(uc_engine *uc, uint64_t o, unsigned n, uint64_t v, void *u) {
    bolge *b = u;
    uint32_t a = b->taban + (uint32_t)o, w = (uint32_t)v;
    if (n < 4) {
        uint32_t *y = yuva(b->k, a & ~3u), m = (n == 1 ? 0xFFu : 0xFFFFu) << (8 * (a & 3));
        w = ((y ? *y : 0) & ~m) | (w << (8 * (a & 3)) & m);
    }
    yaz32(b->k, a & ~3u, w);
}

// ---------------------------------------------------------------- kesmeler
static int oncelik(kart *k, int no) {
    if (no >= 16)
        return (PPB(0x400 + ((no - 16) & ~3)) >> (8 * ((no - 16) & 3)) & 0xFF) >> 4;
    if (no == 14 || no == 15)
        return PPB(0xD20) >> (no == 14 ? 20 : 28) & 15;
    return no == 2 ? -2 : -1;
}

static const int KR[8] = {UC_ARM_REG_R0,  UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3,
                          UC_ARM_REG_R12, UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_XPSR};

static void kesme_gir(kart *k, int no) {
    uint32_t c[26], sp;
    for (int i = 0; i < 8; i++)
        uc_reg_read(k->uc, KR[i], &c[i]);
    for (int i = 0; i < 16; i++)
        uc_reg_read(k->uc, UC_ARM_REG_S0 + i, &c[8 + i]);
    uc_reg_read(k->uc, UC_ARM_REG_FPSCR, &c[24]);
    uc_reg_read(k->uc, UC_ARM_REG_SP, &sp);
    c[25] = sp;
    uint32_t yeni = (sp - sizeof c) & ~7u, lr = DONUS | 1, vt = PPB(0xD08), adr = 0;
    uc_mem_write(k->uc, yeni, c, sizeof c);
    uc_reg_write(k->uc, UC_ARM_REG_SP, &yeni);
    uc_reg_write(k->uc, UC_ARM_REG_LR, &lr);
    uc_mem_read(k->uc, (vt ? vt : FLASH_ADR) + 4 * no, &adr, 4);
    uc_reg_write(k->uc, UC_ARM_REG_PC, &adr);
    if (c[7] &
        0x0600FC00) {  // IT bloğunun ortasında kesildi: çip gibi IT durumunu temizle, yoksa kesmenin ilk komutları atlanır
        uint32_t x = c[7] & ~0x0600FC00u;
        uc_reg_write(k->uc, UC_ARM_REG_XPSR, &x);
    }
    k->etkin[k->derin].no = no;
    k->etkin[k->derin++].on = oncelik(k, no);
    if (k->pz.kat > 0)
        akim_ekle(k, k->t, k->t + 16 * k->tik, I_BELL);
    k->t += 16 * k->tik;
    if (no == 14)
        k->pencere_bas = k->t;
    if (no == 28)
        k->paket_bas = k->t;
}

static void kesme_cik(kart *k) {
    uint32_t sp, c[26];
    uc_reg_read(k->uc, UC_ARM_REG_SP, &sp);
    uc_mem_read(k->uc, sp, c, sizeof c);
    if (c[25] < sp || c[25] > RAM_ADR + RAM_BOY || c[25] - sp > 112)
        kart_hata(k, "kesme donusunde yigin bozuk");
    for (int i = 0; i < 16; i++)
        uc_reg_write(k->uc, UC_ARM_REG_S0 + i, &c[8 + i]);
    uc_reg_write(k->uc, UC_ARM_REG_FPSCR, &c[24]);
    for (int i = 0; i < 8; i++) {
        uint32_t v = c[i];
        if (i == 6)
            v |= 1;
        uc_reg_write(k->uc, KR[i], &v);
    }
    uc_reg_write(k->uc, UC_ARM_REG_SP, &c[25]);
    int no = k->etkin[--k->derin].no;
    if (k->pz.kat > 0)
        akim_ekle(k, k->t, k->t + 12 * k->tik, I_BELL);
    k->t += 12 * k->tik;
    if (no == 14) {
        uint64_t s = k->t - k->pencere_bas;
        if (s > k->pencere_en)
            k->pencere_en = s;
        k->pencere_top += s;
        k->pencere_say++;
    }
    if (no == 28 && k->t - k->paket_bas > k->paket_en)
        k->paket_en = k->t - k->paket_bas;
}

static int sirada(kart *k) {  // en öncelikli bekleyen kesme, 0: yok
    int en = 0, eo = 99;
    if (k->bekleyen_nmi)
        return 2;
    if (k->bekleyen_systick)
        en = 15, eo = oncelik(k, 15);
    uint32_t b = k->bekleyen_irq & PPB(0x100);
    for (int i = 0; b; i++, b >>= 1)
        if ((b & 1) && oncelik(k, 16 + i) < eo)
            en = 16 + i, eo = oncelik(k, 16 + i);
    if (k->bekleyen_pendsv && oncelik(k, 14) < eo)
        en = 14;
    return en;
}

static void kesmeleri_al(kart *k) {
    for (;;) {
        int n = sirada(k);
        if (!n)
            return;
        if (k->derin && oncelik(k, n) >= k->etkin[k->derin - 1].on)
            return;
        uint32_t pm = 0;
        uc_reg_read(k->uc, UC_ARM_REG_PRIMASK, &pm);
        if ((pm & 1) && n != 2)
            return;
        if (n == 2)
            k->bekleyen_nmi = false;
        else if (n == 15)
            k->bekleyen_systick = false;
        else if (n == 14)
            k->bekleyen_pendsv = false;
        else
            k->bekleyen_irq &= ~(1u << (n - 16));
        kesme_gir(k, n);
    }
}

// ---------------------------------------------------------------- işlemcinin akım dalgalanması
// Akım komuttan komuta ve uykuda değişir. Bu dalganın taşıyıcı frekansındaki bileşenini her 1 ms'lik paket için toplarız (mA, tepe);
// antene ne kadar geçtiğini parazit_t.cpu belirler. Paket tam 460 taşıyıcı turudur, o yüzden sabit akımın payı sıfırdır.
#define PAKET_TIK (368ull * 465 * 24)

static zd *paket_yeri(kart *k, zd *dizi, uint64_t p) {
    if (p > k->akim_paket + 3 || p + 4 < k->akim_paket) {
        if (p > k->akim_paket + 7 || p + 4 < k->akim_paket) {
            memset(k->akim, 0, sizeof k->akim);
            memset(k->hat_z, 0, sizeof k->hat_z);
            k->akim_paket = p;
        }
        while (p > k->akim_paket + 3) {
            k->akim[k->akim_paket & 7] = k->hat_z[k->akim_paket & 7] = 0;
            k->akim_paket++;
        }
    }
    return &dizi[p & 7];
}

static void dalga_ekle(kart *k, zd *dizi, uint64_t a, uint64_t b, double y) {  // [a, b) arasında y düzeyi
    static zd E[372 * 24 / 8 + 1];
    static bool hazir;
    if (!hazir) {
        for (int i = 0; i <= 372 * 3; i++)
            E[i] = cexp(-2 * M_PI * I * i / (372.0 * 3)) / (I * 2 * M_PI) / 460 * 2;
        hazir = true;
    }
    if (a < k->adc_t0)
        a = k->adc_t0;
    while (a < b) {
        uint64_t p = (a - k->adc_t0) / PAKET_TIK, son = k->adc_t0 + (p + 1) * PAKET_TIK, s = b < son ? b : son;
        *paket_yeri(k, dizi, p) += y * (E[(a - k->adc_t0) % (372 * 24) / 8] - E[(s - k->adc_t0) % (372 * 24) / 8]);
        a = s;
    }
}

static void akim_ekle(kart *k, uint64_t a, uint64_t b, double ma) {
    if (k->adc_calisiyor && b > a)
        dalga_ekle(k, k->akim, a, b, ma);
}

// ---------------------------------------------------------------- açılış ve ana döngü
static void sifirla(kart *k) {
    uint32_t s = 0, z = 0;
    memset(k->apb1, 0, sizeof k->apb1);
    memset(k->apb2, 0, sizeof k->apb2);
    memset(k->ahb1, 0, sizeof k->ahb1);
    memset(k->ahb2, 0, sizeof k->ahb2);
    memset(k->adc, 0, sizeof k->adc);
    memset(k->ppb, 0, sizeof k->ppb);
    for (int p = 0; p < 7; p++)
        GPIO(p, 0) = p == 0 ? 0xABFFFFFFu : p == 1 ? 0xFFFFFEBFu : 0xFFFFFFFFu;
    GPIO(0, 0x0C) = 0x64000000u;
    GPIO(1, 0x0C) = 0x100u;
    RCC(0x00) = 0x500;
    RCC(0x08) = 0x5;
    RCC(0x0C) = 0x1000;
    RCC(0x48) = 0x100;
    RCC(0x58) = 0x400;
    PWR(0x00) = 0x200;
    PWR(0x80) = 0x100;
    FLS(0x00) = 0x40600;
    FLS(0x14) = 0xC0000000u;
    ADC(0, 8) = ADC(1, 8) = 0x20000000u;
    ADC(0, 0x0C) = ADC(1, 0x0C) = 0x80000000u;
    TIM2(0x2C) = 0xFFFFFFFFu;
    TIM3(0x2C) = TIM6(0x2C) = 0xFFFF;
    PPB(0xD00) = 0x410FC241u;
    k->tik = 255;
    k->st_bas = k->t;
    k->bekleyen_irq = 0;
    k->bekleyen_pendsv = k->bekleyen_systick = k->bekleyen_nmi = false;
    k->derin = 0;
    k->uyuyor = k->wfi = false;
    k->iwdg_acik = false;
    k->adc_calisiyor = false;
    k->dma_ariza = false;
    k->i2c.durum = 0;
    k->i2c.nack = k->i2c.bitti_bayrak = false;
    k->anahtar = 0;
    for (int i = 0; i < 13; i++)
        uc_reg_write(k->uc, UC_ARM_REG_R0 + i, &z);
    uc_reg_write(k->uc, UC_ARM_REG_PRIMASK, &z);
    memcpy(&s, k->flash, 4);
    uc_reg_write(k->uc, UC_ARM_REG_SP, &s);
    memcpy(&s, k->flash + 4, 4);
    uc_reg_write(k->uc, UC_ARM_REG_PC, &s);
    cikislar(k);
}

static uint64_t olaylar(kart *k) {  // zamanı gelenleri işle, bir sonrakinin anını döndür
    uint64_t en = UINT64_MAX;
    if (PPB(0x10) & 1) {
        uint64_t P = ((PPB(0x14) & 0xFFFFFF) + 1ull) * k->tik;
        int n = 0;
        while (k->t >= k->st_bas + P) {
            k->st_bas += P;
            PPB(0x10) |= 0x10000u;
            if (PPB(0x10) & 2)
                k->bekleyen_systick = true;
            n++;
        }
        en = k->st_bas + P;
    }
    uint64_t y;
    while ((y = yarim_zamani(k)) <= k->t)
        adc_yarim(k);
    if (y < en)
        en = y;
    if (k->iwdg_acik) {
        static const int b[8] = {4, 8, 16, 32, 64, 128, 256, 256};
        uint64_t s = k->iwdg_son + (uint64_t)(4096.0 * b[4] / 32000 * TIK_HZ);
        if (k->t >= s) {
            k->sifirlama++;
            sifirla(k);
            return k->t;
        }
        if (s < en)
            en = s;
    }
    return en;
}

void kart_calis(kart *k, uint64_t hedef) {
    besleme(k);
    while (k->t < hedef && !k->bitti) {
        uint64_t s = olaylar(k);
        if (k->uyuyor) {
            if (!sirada(k)) {
                uint64_t h = s < hedef ? s : hedef;
                if (h > k->t) {
                    k->uyku += h - k->t;
                    k->t = h;
                }
                continue;
            }
            k->uyuyor = false;
            if (k->pz.kat > 0)
                akim_ekle(k, k->uyku_t, k->t, I_UYKU);
        }
        kesmeleri_al(k);
        k->sonraki = s < hedef ? s : hedef;
        if (sirada(k) && k->sonraki > k->t + 200 * k->tik)
            k->sonraki = k->t + 200 * k->tik;  // PRIMASK ya da öncelik yüzünden bekleyen var: sık bak
        uint32_t p = pc(k);
        uc_err e = uc_emu_start(k->uc, p | 1, DONUS, 0, 0);
        p = pc(k);
        if (k->yeniden) {
            k->yeniden = false;
            k->yeniden_say++;
            sifirla(k);
        } else if ((p & ~1u) == DONUS) {
            if (!k->derin) {
                kart_hata(k, "kesme disinda donus");
                k->bitti = true;
            } else
                kesme_cik(k);
        } else if (k->wfi) {
            k->wfi = false;
            p = (p + 2) | 1;
            uc_reg_write(k->uc, UC_ARM_REG_PC, &p);
            k->uyuyor = true;
            k->uyku_t = k->t;
        } else if (e != UC_ERR_OK) {
            kart_hata(k, "islemci durdu: %s, komut %08x", uc_strerror(e), p);
            if (!k->iwdg_acik) {
                k->bitti = true;
                break;
            }
            k->t = k->iwdg_son + (uint64_t)(9 * TIK_HZ);  // HardFault sonsuz döngüsü: bekçi köpeği gelene kadar
        }
    }
}

void yigin_olc(kart *k) {  // hiç dokunulmamış en alt adresi bul
    uint32_t a = 0;
    static uint8_t r[RAM_BOY];
    uc_mem_read(k->uc, RAM_ADR, r, RAM_BOY);
    // .bss'ten sonraki desen 0xA5C3 ile dolduruldu
    uint32_t bos_bas = RAM_BOY, bos_en = 0;
    for (a = 0; a + 1 < RAM_BOY; a += 2) {
        uint32_t b = a;
        while (b + 1 < RAM_BOY && r[b] == 0xC3 && r[b + 1] == 0xA5)
            b += 2;
        if (b - a > bos_en) {
            bos_en = b - a;
            bos_bas = a;
        }
        if (b > a)
            a = b;
    }
    k->yigin_dip = bos_en;
    (void)bos_bas;
}

kart *kart_yap(const char *bin, uint64_t tohum) {
    kart *k = calloc(1, sizeof *k);
    k->flash = aligned_alloc(4096, FLASH_BOY);
    k->ram = aligned_alloc(4096, RAM_BOY);
    memset(k->flash, 0xFF, FLASH_BOY);
    memset(k->ayar_sayfa, 0xFF, sizeof k->ayar_sayfa);
    FILE *f = fopen(bin, "rb");
    if (!f) {
        fprintf(stderr, "%s acilamadi\n", bin);
        exit(1);
    }
    size_t n = fread(k->flash, 1, FLASH_BOY - 4096, f);
    fclose(f);
    k->yavas = 1;
    k->rs[0] = 0x9E3779B97F4A7C15ull * (tohum + 1);
    k->rs[1] = k->rs[0] ^ 0xD1B54A32D192ED03ull;
    for (int i = 0; i < 20; i++)
        rst(k);
    uc_err e = uc_open(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS, &k->uc);
    if (e) {
        fprintf(stderr, "Unicorn: %s\n", uc_strerror(e));
        exit(1);
    }
    uc_ctl_set_cpu_model(k->uc, UC_CPU_ARM_CORTEX_M4);
    uc_mem_map_ptr(k->uc, FLASH_ADR, FLASH_BOY - 4096, UC_PROT_READ | UC_PROT_EXEC, k->flash);
    uc_mem_map_ptr(k->uc, 0, FLASH_BOY - 4096, UC_PROT_READ | UC_PROT_EXEC, k->flash);
    uc_mmio_map(k->uc, AYAR_ADR, 4096, sayfa_oku, k, sayfa_yaz, k);
    uc_mem_map_ptr(k->uc, RAM_ADR, RAM_BOY, UC_PROT_READ | UC_PROT_WRITE, k->ram);
    uc_mem_map(k->uc, DONUS & ~0xFFFu, 4096, UC_PROT_ALL);
    uint32_t dur = 0xE7FEE7FEu;
    uc_mem_write(k->uc, DONUS, &dur, 4);
    // ST'nin yükleyicisi: oraya atlanırsa USB yükleme modu demektir
    uc_mem_map(k->uc, SISTEM, 0x8000, UC_PROT_ALL);
    uint32_t sis[2] = {RAM_ADR + 0x3000, SISTEM + 0x101};
    uc_mem_write(k->uc, SISTEM, sis, 8);
    uc_mem_write(k->uc, SISTEM + 0x100, &dur, 4);
    uint32_t kimlik[3] = {(uint32_t)(rst(k) * 4e9), (uint32_t)(rst(k) * 4e9), (uint32_t)(rst(k) * 4e9)},
             boy = 0xFFFF0080u;
    uc_mem_write(k->uc, 0x1FFF7590, kimlik, 12);
    uc_mem_write(k->uc, 0x1FFF75E0, &boy, 4);
    // İç gerilim referansı ve fabrikada 3,0 V'ta ölçülmüş değeri (DS12589: 1,182-1,232 V)
    k->an.vref = 1.207 + .02 * (((k->rs[0] >> 9 & 1023) / 511.5) - 1);
    uint16_t vk = (uint16_t)(k->an.vref / 3.0 * 4096 + .5);
    uc_mem_write(k->uc, 0x1FFF75AA, &vk, 2);
    k->an.adc_faz = k->rs[1] >> 21 & 3;
    const uint32_t yer[][2] = {{0x40000000, 0x8000}, {0x40010000, 0x1000}, {0x40020000, 0x3000}, {0x48000000, 0x2000},
                               {0x50000000, 0x1000}, {0xE000E000, 0x1000}, {0xE0001000, 0x1000}};
    for (int i = 0; i < 7; i++) {
        bolge *q = malloc(sizeof *q);
        q->k = k;
        q->taban = yer[i][0];
        e = uc_mmio_map(k->uc, yer[i][0], yer[i][1], mm_oku, q, mm_yaz, q);
        if (e)
            fprintf(stderr, "mmio %08x: %s\n", yer[i][0], uc_strerror(e));
    }
    uc_hook h;
    uc_hook_add(k->uc, &h, UC_HOOK_BLOCK, blok, k, 1, 0);
    uc_hook_add(k->uc, &h, UC_HOOK_MEM_INVALID, bellek_yok, k, 1, 0);
    uc_hook_add(k->uc, &h, UC_HOOK_INTR, kesme_komutu, k, 1, 0);
    uc_hook_add(k->uc, &h, UC_HOOK_CODE, dfu_geldi, k, SISTEM + 0x100, SISTEM + 0x102);
    for (size_t i = 0; i + 1 < n; i += 2)
        if (k->flash[i] == 0x30 && k->flash[i + 1] == 0xBF)
            uc_hook_add(k->uc, &h, UC_HOOK_CODE, wfi_geldi, k, FLASH_ADR + i, FLASH_ADR + i);
    for (uint32_t i = 0; i < RAM_BOY; i += 2) {
        k->ram[i] = 0xC3;
        k->ram[i + 1] = 0xA5;
    }
    cevre_kur(k);
    return k;
}

void kart_ac(kart *k) { sifirla(k); }

void kart_birak(kart *k) {
    uc_close(k->uc);
    free(k->flash);
    free(k->ram);
    free(k->an.tablo);
    free(k);
}
