// donanim.h — işlemcinin bacakları ve çevre birimleri. main.c sadece buradaki basit fonksiyonları kullanır.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "dsp.h"

#ifdef BILGISAYAR
#define UYU() pc_uyu()  // bilgisayardaki testte zamanı 1 ms ilerletir (test/arayuz.c)
void pc_uyu(void);
#else
#define UYU() uyu()  // bir sonraki kesmeye kadar uyu, pil harcama
void uyu(void);
#endif

/*  BACAK TABLOSU (şemayla aynı)
 *  PA0 X yüksek kazanç   PA1 Y yüksek     PA2 Z yüksek       (ADC1)
 *  PA4 X düşük  kazanç   PA5 Y düşük      PA6 Z düşük        (ADC2)
 *  PA3 yayın izleme      PA7 pil          PB0 yayın PWM      PB1 test sinyali   PB2 ARAMA: anteni toprağa sabitle + yükselteçleri aç
 *  PB10 buzzer           PB11 LED         PA10 yan kol (ARA)   PA15 tuş           PA8/PA9 I2C (ekran + hareket sensörü)
 *  X kond.: PB5 PB6 PB7 PB8 PB9    Y kond.: PC13 PC14 PC15 PB4 PB3    Z kond.: PB12 PB13 PB14 PB15             */

bool hw_baslat(void);  // false: 24 MHz kristal çalışmadı
void nobetci_baslat(void);  // program 8 saniye takılırsa cihaz kendini yeniden başlatır (kol YAYIN'daysa yayına döner)
uint32_t ms(void);
void bekle(uint32_t m);

// Yayın
void tx_guc(int n);  // 0 = kapalı, 1..80 = darbe genişliği (saat darbesi). Büyüdükçe antendeki akım artar
void tx_frekans(int hz);  // yayını 457 000 + hz'e kaydırır (cihazlar birbirinden ayrılsın diye)
void tx_frekans_sabit(void);
void test_sinyali(bool ac);  // çok zayıf 457 kHz'i 1 MΩ üzerinden üç antene de verir (kendi kendine ayar için)
void anten_alici(
    bool ac);  // true: X anteninin alt ucunu toprağa sabitler, anten alıcı olur ve yükselteçlerin beslemesi açılır
void kod_yaz(int x, int y, int z);  // ayar kondansatörü anahtarları

// Örnekleme
typedef enum { ADC_YAYIN, ADC_ARAMA } adc_mod_t;

void adc_baslat(adc_mod_t m);
void adc_durdur(void);
// n paketin ortalamasını alır (paket ≈ 1 ms).  lo: üç antenin I ve Q'su, düşük kazançtan (V, yükselteç girişinde),
// mon: yayın izlemenin genliği (V, bacakta).  Gerekmeyene 0 ver
void adc_ortala(int n, float lo[3][2], float *mon);
int vericiler(verici_t l[EN_COK_VERICI]);  // ARAMA modunda duyulan cihazlar, en yakın başta
void isaretle(int no, bool isaret);
void listeyi_unut(void);
float pil_volt(void);
void guc_tasarruf(
    bool ac);  // true: 170 MHz -> 24 MHz. O sırada yayın, ADC, I2C ve buzzer ÇALIŞMAZ, sadece zaman, tuş ve kol

// Küçük şeyler
void buzzer(int hz);  // 0 = sus
extern bool ses_kirletir;  // true: buzzer öterken gelen paketler zayıf sinyal aramada sayılmaz (ANALOG SES'te false)
void led(bool y);
bool sw_arama(void);  // yan kol ARA konumunda mı (U11 mıknatıs sensörü)
bool tus(void);
bool i2c_yaz(uint8_t adr, const uint8_t *v, int n);
bool i2c_oku(uint8_t adr, uint8_t reg, uint8_t *v, int n);

typedef struct {
    float a[3], w[3];
} imu_t;  // a: ivme (g),  w: dönüş hızı (°/s)

bool imu_baslat(void);
void imu_gyro(bool ac);
bool imu_oku(imu_t *o);
uint32_t cip_no(void);

typedef struct {
    float y_isaret;  // Y anteninin sarım yönü: +1 ya da -1
    int yon_var, no;  // o işaret biliniyor mu (0 hayır, 1 test edildi, 2 aramada öğrenildi),  cihaz numarası
    int saat;  // ekranın en sessiz iç saati (kendini test seçer)
} ayar_t;  // kalıcı hafızada duranlar

bool ayar_oku(ayar_t *a);
bool ayar_yaz(const ayar_t *a);
void dfu_atla(void);  // USB'den yazılım yükleme moduna geç
void yeniden_baslat(void);
