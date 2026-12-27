"""Ferrit çubuk antenlerin endüktansı ve etkin alanı (kaba hesap, ±%20).

Sonuçlar iki yerde kullanılıyor:
  * elektronik: ayar kondansatörlerinin hangi aralığı kapsaması gerektiği
  * yazılım: ayarlar.h içindeki NAMU_X, KAL_X, KAL_Y, KAL_Z (kalibrasyona kadar geçerli tahminler)
"""

import math

F = 170e6 / 372  # Hz, bkz. ayarlar.h
W = 2 * math.pi * F
MU0 = 4e-7 * math.pi
CAP = 0.010  # m, çubuk çapı
A = math.pi * (CAP / 2) ** 2

# ad: sarım, çubuk boyu, bobin boyu (m), karttaki kondansatörler (pF): sabit + anahtarlı
ANTEN = {
    "X": (25, 0.100, 0.0129, 1500, (47, 100, 180, 330, 680)),
    "Y": (62, 0.050, 0.0316, 470, (15, 33, 47, 100, 180)),
    "Z": (52, 0.030, 0.0266, 820, (47, 100, 180, 330)),
}
KACAK = 40  # pF, hatlar + BSS138'lerin kapalı kapasitesi (tahmin)


def cubuk(n, boy, bobin, mur):
    """mıknatıslığı giderme katsayısından çubuğun etkin geçirgenliği ve bobinin endüktansı"""
    m = boy / CAP
    nd = (math.log(2 * m) - 1) / m**2
    mu = mur / (1 + nd * (mur - 1))
    return mu, MU0 * mu * n**2 * A / boy * (boy / bobin) ** (1 / 3)


if __name__ == "__main__":
    for ad, (n, boy, bobin, sabit, anahtar) in ANTEN.items():
        for mur in (400, 2000):  # Mn-Zn çubukların tipik aralığı
            mu, L = cubuk(n, boy, bobin, mur)
            print(
                f"{ad}  malzeme mu {mur:4d}: çubuk mu {mu:4.1f}, L = {L * 1e6:5.1f} uH, rezonans için C = {1e12 / (W * W * L):4.0f} pF, etkin alan = {mu * n * A:.4f} m2"
            )
        enaz, encok = sabit + KACAK, sabit + KACAK + sum(anahtar)
        l1, l2 = (1e6 / (W * W * c * 1e-12) for c in (encok, enaz))
        print(f"   kartın ayar aralığı {enaz}-{encok} pF  ->  L {l1:.0f}-{l2:.0f} uH arası ayarlanabilir\n")
