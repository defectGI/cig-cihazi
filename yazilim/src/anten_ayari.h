// anten_ayari.h — açılışta doğru ayar kondansatörlerini bulur, alıcının hassaslığını ve yayının gücünü kendi kendine ayarlar.
#pragma once
#include <stdbool.h>

#define MON_ORAN (10.0f / 116.0f)  // C19/C20 bölücüsü: antendeki 10 V, ADC'de 0.86 V görünür

typedef enum {
    ANTEN_IYI,
    ANTEN_YOK,  // test sinyali görünmüyor: tel kopuk, kısa devre ya da klemens gevşek
    ANTEN_SARIM_COK,  // en küçük kondansatörde bile frekans düşük kalıyor: bir sarım sök
    ANTEN_SARIM_AZ,  // en büyük kondansatör yetmiyor: bir sarım ekle
    ANTEN_KALITE  // çalışıyor ama kayıpları çok: yakında metal, ince tel ya da kötü ferrit
} anten_hal_t;

typedef struct {
    int kod;  // seçilen kondansatör kodu
    float v;  // test sinyalinin bu antende yarattığı gerilim (yükselteç girişinde)
    float q;  // kalite (yaklaşık): 30-100 beklenir
    anten_hal_t hal;
} anten_t;

extern anten_t anten[3];
extern int tx_x, tx_n;  // yayındaki kondansatör kodu ve PWM darbe genişliği

void ayar_arama(void);  // üç alıcı anten: kondansatör kodları ve "kaç volt kaç metre" (kal)
void ayar_yayin(void);  // X anteni: kod ve güç
bool guc_ayarla(float volt);  // antendeki gerilime göre tx_n'i düzeltir.  true: zaten hedefte
