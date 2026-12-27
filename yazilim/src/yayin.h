// yayin.h — YAYIN durumu ve onun menüsünden açılanlar.
#pragma once
#include <stdbool.h>

void yayin(bool zorla);  // yan kol ARA'ya alınınca döner. zorla: hareketsizlikten gelindi, kol hâlâ ARA'da
void bekleme(void);  // ne yayın ne arama (kazan ekip için)
extern bool ilk_acilis;  // ilk 5 saniyede "TUŞ: GRUP TESTİ" önerilsin mi
