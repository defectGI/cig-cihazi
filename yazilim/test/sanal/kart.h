// kart.h — sanal kart: derlenmiş yazılımı (cihaz.bin) sanal bir STM32G431'de, çizilmiş devreye bağlı olarak çalıştırır.
//
//   islemci.c  çip: komutlar (Unicorn), kesmeler, saat ağacı, zamanlayıcılar, ADC + DMA, I2C, flash, bekçi köpeği
//   devre.c    karttaki devre: KiCad'den çıkarılan bağlantı listesi, antenler, yükselteçler, yayın katı, pil
//   cevre.c    ekran (SSD1306 / SH1106) ve hareket sensörü (LSM6DS3TR-C)
//   dunya.c    kar altındaki cihazlar, yürüyen kişi, dışarıdan gelen parazit
//   sanal.c    senaryolar
#pragma once
#include <complex.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <unicorn/unicorn.h>

typedef double complex zd;

#define TIK_HZ 4080000000.0  // sanal zamanın birimi: 170, 85, 24 ve 16 MHz'in hepsini tam böler
#define TIK_MS 4080000ull
#define TIK_US 4080ull

typedef struct kart kart;

// ---------------------------------------------------------------- I2C hattındaki aygıtlar
typedef struct aygit {
    uint8_t adr;
    bool yok;  // takılı değil
    void (*basla)(struct aygit *a, bool okuma);
    void (*yaz)(struct aygit *a, uint8_t v);
    uint8_t (*oku)(struct aygit *a);
    kart *k;
} aygit;

typedef struct {
    aygit a;
    int tur;  // 0: SSD1306   1: SH1106
    uint8_t ram[8][132];
    bool acik, pompa;
    int kip, sut, sut0, sut1, say, say0, say1;  // adresleme kipi, sütun ve sayfa aralığı
    int kalan, komut, arg[8], narg;
    bool veri, ilk;
    uint8_t saat;  // D5h: iç osilatör ayarı
    long komutlar, veriler;
} oled;

typedef struct {
    aygit a;
    uint8_t reg[128], adr;
    bool adr_geldi;
    double ivme[3], donus[3];  // g, °/s (gerçek değer; dunya.c yazar)
    double sapma[3], gurultu;
    double son;  // en son örnekleme anı (sn)
    int16_t cikis[7];
} imu;

// ---------------------------------------------------------------- devre
#define EN_DUGUM 160
#define EN_PARCA 260

typedef struct {
    char tur;  // R C M(osfet) O(p-amp) B(AT54/BAV99) A(nten)
    char ad[8];
    int n[4];
    double d;  // değer (toleranssız)
    double g;  // bu cihazdaki gerçek değer
    double tol;  // toleransı (0.05: %5)
} parca;

typedef struct {
    char dugum[EN_DUGUM][12];
    int nd;
    parca p[EN_PARCA];
    int np;
    int bacak[49];  // işlemcinin kaçıncı bacağı hangi düğümde
} devre_t;

typedef struct {  // tek bir ayar kodunda, taşıyıcı frekansında eksenin kazançları
    zd emf_hi, emf_lo;  // antende doğan gerilim -> ADC bacağı
    zd test_hi, test_lo;  // test çıkışı (PB1) -> ADC bacağı
    zd surus_mx, surus_mon;  // yayın sürüşü -> anten düğümü, yayın izleme bacağı
    double sicak;  // ADC bacağındaki gürültü yoğunluğu (V/√Hz), yüksek kazanç
    double sicak_lo;
} kazanc;

typedef struct {
    double L[3], Q[3], A[3][3], k[3];  // endüktans, kalite, etkin alan (m²), bağlaşım XY XZ YZ
    double coss, ron, T, yuk_gur, adc_gur, ppm;
    double pil, pil_r;  // volt, iç direnç
    double isaret[3];  // sarım yönü ±1
    kazanc *tablo;  // [3 eksen][32 kod][2: alıcı, yayın]
    double vdda, vdd;  // şu anki besleme (V)
    double vdda0, vdd0;  // pil doluyken
    double orta[3][2];  // ADC orta noktası (LSB)
    int adc_faz;  // ADC saatinin (170/4) tetiğe göre fazı, 0-3
    double vref;  // iç gerilim referansı (V)
} analog;

// Cihazın kendi ürettiği parazit: karttaki akımların antenlerde yarattığı alan. Bağlar elektronik/simulasyon/parazit.py'nin
// kart çiziminden hesapladığı sayılardır (X, Y, Z anteninde A/m, 1 A başına).
typedef struct {
    double cpu[3], bip[3], hat[3];  // işlemcinin besleme akımı, buzzer akımı, I2C hatları
    double ekran, ekran_ton, ekran_kay;  // ekranın kendi iç devresi (bilinmiyor): hışırtı A/m, sabit ton A/m ve Hz
    double
        ekran_hz;  // iç saati (Hz, 8. kodda). Satır frekansının (saat / 54) bir harmoniği 457 kHz'e yakınsa hışırtı duyulur. 0: hep duyulur
    double kat;  // hepsini çarpan: hesaba güvenmeyip payı denemek için
} parazit_t;

// ---------------------------------------------------------------- dışarıdan gelen alan
typedef struct {
    double f;  // Hz (mutlak)
    double faz;  // t = 0'daki faz (tur)
    zd H[3];  // cihazın X, Y, Z yönünde alan (A/m, tepe)
    int bas, bit;  // paketin hangi örnekleri arasında var
} kaynak;

typedef struct {  // yayın katının o anki hali; başka cihazlar bunu duyar
    uint64_t t;
    double mom, f;  // A·m², Hz
} yayin_olay;

typedef struct {
    uint64_t t;
    int hz, us;  // frekans, periyot (µs)
} ses_olay;

typedef struct {
    uint64_t t0, t1;
} aralik;

struct kart {
    uc_engine *uc;
    uint8_t *flash, *ram;
    uint64_t t, sonraki;
    uint32_t tik;  // bir işlemci saati kaç tik
    double yavas;  // 1: normal.  1.3: her komut %30 daha uzun (önbellek ıskalarına pay)
    double artan;
    bool uyuyor, wfi, bitti, dfu;
    double anten_en;  // yayında antendeki en yüksek gerilim (V)
    int sifirlama;  // bekçi köpeği kaç kez sıfırladı
    bool yeniden;  // yazılım kendini yeniden başlatmak istedi
    int yeniden_say;
    int hata_say;
    char hata[24][96];  // çipin kurallarına aykırı her şey

    uint32_t apb1[0x2000], apb2[0x400], ahb1[0xC00], ahb2[0x800], adc[0x400], ppb[0x400], dwt[2];
    uint8_t ayar_sayfa[4096];
    uint32_t flash_ilk;  // çift kelimenin ilk yarısı
    int flash_ilk_adr, anahtar;

    // kesmeler
    uint32_t bekleyen_irq;
    bool bekleyen_systick, bekleyen_pendsv, bekleyen_nmi;
    bool sayfa_bozuk;  // ayar sayfası yarım yazılmış: okununca flash çift bit hatası verir

    struct {
        int no, on;
    } etkin[8];

    int derin;
    uint64_t st_bas;  // SysTick'in son sıfırlandığı an
    uint64_t iwdg_son;
    bool iwdg_acik;

    // ADC + DMA
    uint64_t adc_t0;  // TIM6'nın başladığı an
    uint64_t adc_yari;  // işlenen yarı sayısı
    bool adc_calisiyor;
    uint64_t adc_cal[2], adc_eoc[2];
    bool adc_tek[2];
    uint16_t adc_dr[2];

    // I2C
    struct {
        int durum;  // 0 boş 1 adres 2 yazma 3 okuma
        uint64_t bitis, txis;  // kayan byte ne zaman bitiyor, TXDR ne zaman boşalıyor
        int kalan;
        bool ack, bitti_bayrak, nack;
        uint64_t stop_t;
        uint64_t rx_t;
        uint8_t on;  // TXDR'de bekleyen bayt
        bool on_var;
        aygit *a;
    } i2c;

    bool hat_takili;  // SDA toprağa kısa devre
    aygit *aygitlar[4];
    oled ekran;
    imu sensor;
    aralik hat[64];  // I2C'nin çalıştığı son aralıklar
    int hat_i;

    // bacaklar
    bool tus, kol;  // basılı mı, ARA'da mı
    bool kristal_yok;
    bool dma_ariza;  // ADC'nin DMA'sı durdu (sıfırlanana kadar)

    // işlemci akımının ve I2C hatlarının taşıyıcı frekansındaki bileşeni (her 1 ms'lik paket için, mA ve hat genliği)
    zd akim[8], hat_z[8];
    uint64_t akim_paket, uyku_t;

    // ölçümler
    uint64_t uyku, cpu_isr, pencere_en, paket_en, pencere_bas, paket_bas;
    double pencere_top;
    long pencere_say, kacan;
    uint32_t adr_pencere, adr_paket;
    uint32_t yigin_dip;

    yayin_olay yayin[4096];
    int yayin_n;
    ses_olay ses[4096];
    int ses_n;
    bool led;

    devre_t dv;
    analog an;
    parazit_t pz;
    int kod[3];
    bool tut, test;
    int tx_n;
    int yuklu;  // X anahtarlarından hangilerinin ucunda yayından kalma yük var
    uint64_t yuk_bit;

    struct {
        uint64_t t;
        int kod[3];
        bool tut, test;
        int tx_n, yuklu;
        double f;
    } gecmis[64];

    int gecmis_n;
    uint64_t rs[2];  // rastgele sayı
    uint32_t gur_i;
    int (*dis_alan)(kart *k, uint64_t t0, uint64_t ornek, int n, kaynak *q);  // dunya.c
    void *dunya;
    int kim;
    double son_hacim[3];
};

// islemci.c
kart *kart_yap(const char *bin, uint64_t tohum);
void kart_birak(kart *k);
void kart_ac(kart *k);  // pil takıldı
void kart_calis(kart *k, uint64_t hedef);  // hedef ana kadar çalıştır
void kart_hata(kart *k, const char *s, ...);
int pin_cikis(const kart *k, int port, int n);  // 0, 1, -1: çıkış değil
double yayin_hz(const kart *k);
void yigin_olc(kart *k);

// devre.c
bool devre_oku(devre_t *d, const char *dosya);
void devre_uret(kart *k, double dagilim);  // rastgele üretilmiş bir cihaz (0: tam değerler)
void devre_hesapla(kart *k);  // kazanç tablosunu bağlantı listesinden çöz
void devre_degisti(kart *k);  // bir bacak değişti
void adc_ornekle(kart *k, int hangi, uint64_t t0, int n, const int *kanal, int nk, uint16_t *c);
double adc_dc(kart *k, int hangi, int kanal);
void besleme(kart *k);  // pil gerilimine göre 3.3 V'ları güncelle
double momenti(kart *k, int tx_n, const int kod[3], int eksen);

typedef struct {
    int kod[3], uc[3];  // en iyi ayar kodu, aralığın ucunda mı
    double hassas[3][2], gurultu[3][2], test[3][2];  // [eksen][yüksek, düşük kazanç]  V/(A/m), V/√Hz, V
} ozet_t;

void devre_ozet(kart *k, ozet_t *o);
double devre_test_v(kart *k, int eksen, int kod);
double devre_anten_v(kart *k, int tx_n, int kod, double *mon, double *akim);  // yayında anten gerilimi (V, tepe)
double rst(kart *k);  // 0..1
double nrm(kart *k);

// cevre.c
void cevre_kur(kart *k);
bool ekranda(const kart *k, const char *yazi);  // bu yazı ekranda okunuyor mu
void ekran_yaz(const kart *k, FILE *f);  // ASCII resim
bool ekran_pbm(const kart *k, const char *dosya);
int ekran_sayi(const kart *k, int x, int y, int olcek, char *c, int n);  // (x, y)'den başlayan yazıyı okur
double ekran_oku_acisi(const kart *k);
