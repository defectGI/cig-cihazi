#include "hareket.h"
#include "ayarlar.h"
#include "kullanici.h"
#include "ortak.h"
#include <math.h>
#include <stdio.h>

// ---------------------------------------------------------------------------------------------
// HAREKET SENSÖRÜ.  İki işe yarıyor:
//   1) "Kıpırdıyor muyum?"  -> 2 dakika hareketsizlik = sen de gömüldün say, yayına dön
//   2) "Ne kadar döndüm?"   -> darbeler saniyede bir geliyor. Arada sen dönersen ok eski yönde kalır.
//      Gyro dönüşünü ölçüp oku her an düzeltiyoruz.
// Dönüş açısı: gyro'nun yer çekimi doğrultusundaki bileşeni  (w · a)/|a|.  Sensörün karta hangi yönde dizildiği böylece fark etmiyor.
// ---------------------------------------------------------------------------------------------
float donus;  // toplam dönüş, derece (+ = sola)
static float donus_gecmis[64];
static uint16_t dg_ms[64];
static int dg_i;  // son 64 ölçüm (en az 1 saniye): "darbe geldiği anda neredeydim?"
float yatik;  // cihaz yataydan kaç derece eğik
uint32_t hareket;  // en son ne zaman kıpırdadık

void hareket_oku(void) {
    static uint32_t t, dene;
    static int okunmadi;
    static float e[3], sapma, sakin, w_once;
    uint32_t s = ms();
    if (!imu_var) {  // sensör ekranla aynı telleri kullanıyor, anlık bir temassızlıkta susabilir: 3 saniyede bir yeniden dene
        if (s - dene < 3000)
            return;
        dene = t = s;
        okunmadi = 0;
        imu_var = imu_baslat();
        return;
    }
    if (s - t < 15)
        return;
    float dt = (s - t) * 0.001f;
    t = s;
    imu_t o;
    if (!imu_oku(&o)) {
        if (++okunmadi > 20)
            imu_var = false;  // sensör sustu: oksuz devam et, cihazı yavaşlatma
        return;
    }
    okunmadi = 0;
    float g = sqrtf(o.a[0] * o.a[0] + o.a[1] * o.a[1] + o.a[2] * o.a[2]);
    if (g < 0.3f)
        g = 0.3f;
    float w = (o.w[0] * o.a[0] + o.w[1] * o.a[1] + o.w[2] * o.a[2]) / g, fark = 0;
    for (int i = 0; i < 3; i++) {
        fark += fabsf(o.a[i] - e[i]);
        e[i] += 0.2f * (o.a[i] - e[i]);
    }
    if (fark > 0.06f) {
        hareket = s;
        sakin = 0;
    } else
        sakin += dt < 0.2f ? dt : 0.02f;
    if (sakin > 1 && fabsf(w) < 5)
        sapma += 0.02f * (w - sapma);  // duruyorken gyro'nun gösterdiği şey hatasıdır: öğren ve çıkar
    // Anten ayarı ve "İŞARETLİ" gibi ekranlar sürerken bir saniyeye kadar bakamıyoruz: arada hız düz değişti say. Daha uzunsa bilemeyiz.
    if (dt < 1.2f)
        donus += (0.5f * (w + w_once) - sapma) * dt;
    w_once = w;
    donus_gecmis[dg_i = (dg_i + 1) & 63] = donus;
    dg_ms[dg_i] = (uint16_t)s;
    float c = fabsf(o.a[2]) / g;
    yatik = acosf(c > 1 ? 1 : c) * 57.3f;
}

float donus_o_an(float once_ms) {
    uint16_t simdi = (uint16_t)ms();
    int k = 0;
    while (k < 63 && (uint16_t)(simdi - dg_ms[(dg_i - k) & 63]) < (uint16_t)once_ms)
        k++;
    return donus_gecmis[(dg_i - k) & 63];
}

// Hareketsizlik nöbetçisi. true: süre doldu, YAYIN'a dön.
// Sensör yoksa kıpırdayıp kıpırdamadığını bilemeyiz: o zaman son tuşa basıştan sayılır. Arayan kişi iki dakikada bir tuşa basmak
// zorunda kalır ama gömülen kişinin cihazı sonsuza kadar ARA'da takılmaz.
bool hareketsiz_mi(void) {
    if (ms() - hareket < HAREKETSIZ_SN * 1000u)
        return false;
    uint32_t b = ms(), son = 0;
    bool oter = false, basiliydi = tus();
    while (ms() - b < GERI_SAYIM_SN * 1000u) {
        hareket_oku();
        bool ot = (ms() - b) % 500 < 120;  // bekletmeden öttür ki kısa bir tuş basışı kaçmasın
        if (ot != oter)
            buzzer((oter = ot) ? 3200 : 0);
        bool basili = tus(),
             basti = basili && !basiliydi;  // takılı kalmış tuş "buradayım" demek değildir, yeni basış arıyoruz
        basiliydi = basili;
        if (hareket >= b || basti) {
            buzzer(0);
            tus_birak();
            hareket = ms();
            return false;
        }
        if (ms() - son > 500) {
            son = ms();
            char s[24];
            snprintf(s, sizeof s, "%d SN SONRA", GERI_SAYIM_SN - (int)((ms() - b) / 1000));
            mesaj(imu_var ? "HAREKET?" : "TUŞA BAS", s, "YAYINA DÖNÜYOR");
        }
        UYU();
    }
    buzzer(0);
    return true;
}
