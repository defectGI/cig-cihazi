// ortak.h — modüllerin paylaştığı durum ve cihaz tanıma.
#pragma once
#include "ayarlar.h"
#include "donanim.h"

extern ayar_t ayar;  // kalıcı hafızadan okunan ayarlar: kalibrasyon + cihaz numarası
#define kal (ayar.kal)
extern bool imu_var, kristal;  // açılış testinin sonucu
extern float pil;  // volt, üç pilin toplamı (USB'den besleniyorsa 0'a yakın)

int kim(const verici_t *v);  // bizim cihazlardan biriyse numarası (1..12), değilse 0
const char *isim(const verici_t *v);  // ekrana yazılacak hali: "3" ya da "?"
const char *metre(float r);  // "7.4" ya da "23"
