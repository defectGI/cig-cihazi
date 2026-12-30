// ortak.h — modüllerin paylaştığı durum ve cihaz tanıma.
#pragma once
#include "ayarlar.h"
#include "donanim.h"

extern ayar_t ayar;  // kalıcı hafızadan okunan ayarlar: ok yönü + cihaz numarası
extern kalib_t kal;  // 5 metredeki gerilimler (anten_ayari.c ölçer) + Y ekseninin işareti (menüden bir kez)
extern bool imu_var, kristal;  // açılış testinin sonucu
extern float pil;  // volt, üç pilin toplamı (USB'den besleniyorsa 0'a yakın)

int kim(const verici_t *v);  // bizim cihazlardan biriyse numarası (1..12), değilse 0
const char *isim(const verici_t *v);  // ekrana yazılacak hali: "3" ya da "?"
bool cift_mi(const verici_t *v);  // aynı numarada iki cihazın üst üste binen darbeleri olabilir mi
const char *yon_yazi(void);  // okun sağı solu biliniyor mu
const char *metre(float r);  // "7.4" ya da "23"
