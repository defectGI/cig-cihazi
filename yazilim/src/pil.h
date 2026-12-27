// pil.h — pilin durumu ve uyarıları. Kural: az öt, ama son saatlerde mutlaka haber ver.
#pragma once
#include <stdbool.h>

typedef enum { PIL_USB, PIL_IYI, PIL_AZALDI, PIL_BITIYOR, PIL_SON } pil_t;

extern pil_t pil_durum;

void pil_bas(float volt);  // açılışta bir kez
void pil_olc(float volt);  // yayında yaklaşık 10 saniyede bir
bool pil_uyari(void);  // ötme zamanı geldiyse öter, true döner
const char *pil_yazi(void);  // ekran için kısa söz
