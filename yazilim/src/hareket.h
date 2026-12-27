// hareket.h — ivme ve dönüş sensörü: "kıpırdıyor muyum?" ve "ne kadar döndüm?"
#pragma once
#include <stdbool.h>
#include <stdint.h>

extern float donus;  // toplam dönüş, derece (+ = sola)
extern float yatik;  // cihaz yataydan kaç derece eğik
extern uint32_t hareket;  // en son ne zaman kıpırdadık (ms)

void hareket_oku(void);  // döngülerden sık sık çağrılır, 20 ms'de bir gerçekten okur
float donus_o_an(float once_ms);  // once_ms önceki dönüş değeri
bool hareketsiz_mi(void);  // true: süre doldu, YAYIN'a dön
