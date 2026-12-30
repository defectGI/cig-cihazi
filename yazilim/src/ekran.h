// ekran.h — 0.96" 128x64 OLED (SSD1306). Önce belleğe çizeriz, ekran_gonder() hepsini ekrana yollar.
#pragma once
#include <stdint.h>
#include <stdbool.h>
extern uint8_t ekran_bellek[1024];  // 128 sütun x 8 satır, her byte dikey 8 piksel
extern bool ekran_var;  // ekran cevap veriyor mu
bool ekran_baslat(void);
void ekran_ac(bool ac);
void ekran_saat(
    int kod);  // ekranın iç saati, 0-15 (8: fabrika ayarı). Harmonikleri 457 kHz'e denk gelirse başka bir kod sessizdir
void ekran_sil(void);
void ekran_gonder(void);
void nokta(int x, int y, bool dolu);
void cizgi(int x0, int y0, int x1, int y1);
void kutu(int x, int y, int w, int h);
void ters(int x, int y, int w, int h);  // siyahı beyaz, beyazı siyah yapar (seçili satır için)
int yazi(int x, int y, int olcek, const char *s);  // dönüş: bittiği x.  Türkçe büyük harf destekli
int yazi_genislik(int olcek, const char *s);
void yazi_orta(int y, int olcek, const char *s);
void ok_ciz(int cx, int cy, int r, float derece);  // 0 = yukarı (ileri), + = sağ
