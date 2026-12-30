// kullanici.h — kullanıcıyla konuşan küçük parçalar: ekran mesajı, sesler, tuş, menü.
#pragma once
#include <stdbool.h>
#include <stdint.h>

const char *ond(float v, int basamak);  // 12.34 -> "12.3" ya da "12.34"
void mesaj(const char *a, const char *b, const char *c);

void bip(int hz, int sure);  // bekleterek çalar
void ses_ekle(int hz, int sure);  // sıraya koyar, ses_isle() arka planda çalar
void ses_isle(void);
bool ses_bos(void);
void ses_sustur(void);

uint32_t simdi(void);  // ms(), ama hiç 0 olmaz: 0'ı "yok" diye kullanan süreler için
int tus_olay(void);  // 0 = yok, 1 = kısa basış, 2 = uzun basış
void tus_birak(void);  // bırakılmasını bekler (en çok 2.5 sn)
extern bool uzun;  // true: şu anki basış işlendi, bırakılana kadar yok say

int menu(const char *baslik, const char *const *satir, int n);  // seçilen satır, -1 = vazgeçildi
