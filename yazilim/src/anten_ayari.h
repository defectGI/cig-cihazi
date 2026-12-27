// anten_ayari.h — açılışta doğru ayar kondansatörlerini bulur.
#pragma once

#define MON_ORAN (10.0f / 117.0f)  // C19/C20 bölücüsü: antendeki 10 V, ADC'de 0.85 V görünür

extern int rx_x, rx_y, rx_z, tx_x;  // bulunan kondansatör kodları
extern float ayar_v[3];  // ayar sırasında görülen gerilimler (0'a yakınsa anten bağlı değildir)
extern int tx_n;  // PWM darbe genişliği, yayın sırasında kendini düzeltir

void ayar_arama(void);  // üç alıcı anten için
void ayar_yayin(void);  // X anteni için, gerçek yayın akımıyla
float tx_hedef(void);  // istenen manyetik moment için antende olması gereken gerilim (V)
