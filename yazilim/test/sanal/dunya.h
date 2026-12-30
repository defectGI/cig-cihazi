// dunya.h — karın içi: cihazların yerleri, birbirlerine ulaşan manyetik alan, dışarıdan ve cihazın kendisinden gelen parazit.
#pragma once
#include "kart.h"

typedef struct {
    kart *k;  // sanal kart. 0: yapay verici (başka marka cihaz)
    double yer[3];  // metre: doğu, kuzey, yukarı
    double ek[3][3];  // ek[i]: cihazın i ekseninin (X ön, Y sağ, Z yukarı) dünyadaki yönü
    double mom, f, periyot, sure, bas;  // yapay verici: A·m², Hz, s, s, s
    bool sus;  // geçici olarak duyulmaz
} cisim;

typedef struct {
    double f, H[3];  // sabit ton (radyo, kaynak makinesi...): Hz, dünyadaki alan A/m
    double t0, t1;  // ne zaman var (s)
} dis_ton;

typedef struct {
    cisim c[16];
    int n;
    dis_ton d[8];
    int nd;
    uint64_t t;
} dunya;

void dunya_kur(dunya *d);
int dunya_ekle(dunya *d, kart *k, double x, double y, double z);
void yonelt(cisim *c, double bakis, double egim,
            double yuvarla);  // derece: pusula yönü (0 = kuzey), burun yukarı, sağa yatık
void dunya_calis(dunya *d, uint64_t hedef);  // bütün kartları birlikte ilerlet
void gercek(const dunya *d, int alici, int verici, double *mesafe,
            double *yon);  // çığ cihazının göstermesi gereken mesafe ve ok açısı
