// kirpma.h — iki testin (sim.c ve sanal/) ortak kullandığı iki gerçek kusur:
//   1) Yükselteç doyunca dalganın tepesini keser. Kesme ADC'den önceki filtreden (1k + 330 pF) ÖNCE olur; ADC kendi sınırına daha
//      varmadan sinyal bozulmuştur. Kesik dalgada 3. ve 5. harmonik doğar, örnekleme onları kendi bandımıza katlar.
//   2) ADC ölçüme ancak kendi saatinin (170/4 MHz) bir sonraki vuruşunda başlar. Tetik 465 saatte bir geldiği için gecikme
//      0, 3, 2, 1 saat diye döner. I ile Q arasında yaklaşık 1° hata: sinyalin -f'te 41 dB zayıf bir aynası oluşur.
#pragma once
#include <complex.h>
#include <math.h>

#define KIRP_V (1.65 - 0.03)  // OPA2365'in çıkışı ray'a yaklaşık 30 mV yaklaşır (bu yükte)

// z: doymasaydı ADC bacağında olacak dalganın karmaşık genliği (ya da o andaki değeri), C: aynı noktada kırpma genliği.
// ucuncu, besinci: harmoniklerin aynı cinsten genlikleri.  Dönüş: temel bileşen
static inline double complex kirp(double complex z, double C, double complex *ucuncu, double complex *besinci) {
    double A = cabs(z);
    *ucuncu = *besinci = 0;
    if (A <= C)
        return z;
    // Filtrenin 457 kHz'e göre 3. ve 5. harmonikteki geçirgenliği (fazı da temel bileşenin fazına göre)
    static double complex K3, K5;
    if (K3 == 0) {
        const double x = 2 * M_PI * 456989.0 * 1e3 * 330e-12;
        const double complex H1 = 1 / (1 + I * x), d = conj(H1) / cabs(H1);
        K5 = 1 / (1 + 5 * I * x) / cabs(H1) * d * d * d * d * d;
        K3 = -1 / (1 + 3 * I * x) / cabs(H1) * d * d * d;
    }
    // A sin(t), |t| < f iken aynen, sonrası C'de düz.  s = sin f, c = cos f; harmoniklerin Fourier katsayıları:
    double s = C / A, c = sqrt(1 - s * s), f = asin(s), c2 = 1 - 2 * s * s, s2 = 2 * s * c, s4 = 2 * s2 * c2,
           c3 = c * (4 * c * c - 3), s3 = s * (3 - 4 * s * s), s6 = 2 * s3 * c3,
           c5 = c * (c * c * (16 * c * c - 20) + 5);
    double b1 = 2 / M_PI * (A * f + C * c), b3 = 4 / M_PI * (A / 2 * (s2 / 2 - s4 / 4) + C * c3 / 3),
           b5 = 4 / M_PI * (A / 2 * (s4 / 4 - s6 / 6) + C * c5 / 5);
    double complex u = z / A, u3 = u * u * u;
    *ucuncu = b3 * K3 * u3;
    *besinci = b5 * K5 * u3 * u * u;
    return u * b1;
}

static inline int adc_gecikme(int faz, long ornek) { return (int)((faz + 3 * ornek) & 3); }  // saat darbesi (170 MHz)

// Örnek üretmeyen hızlı testler için: iki kusurun 1 ms'lik I/Q paketinde görünen hali (volt, ADC bacağında).
// Örnekler 90° arayla alındığı için 3. harmonik ters yönde dönüyormuş gibi, 5. harmonik düz görünür.
#define KIRP_ADC (KIRP_V * 0.7258)

static inline double complex iq_kusuru(double complex z) {
    double complex u3, u5, y = kirp(z, KIRP_ADC, &u3, &u5);
    y += conj(u3) + u5;
    return y + I * sin(M_PI / 372) * conj(y);
}
