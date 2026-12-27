"""Kutu hava geçirmez olsaydı ne olurdu?  Basınç membranı kararının hesabı (belgeler/kararlar.md, K13)."""

import math

E, KALINLIK, NU = 4.0e9, 0.2e-3, 0.38  # PET film
SERTLIK = E * KALINLIK**3 / (12 * (1 - NU**2))
TUS, BUZZER = 6.2e-3, 7.5e-3  # film altındaki deliklerin yarıçapı, m


def hava(h):
    return 101325 * (1 - 2.2558e-5 * h) ** 5.2559


if __name__ == "__main__":
    print("TS-1187A'nın basma kuvveti modeline göre yaklaşık 1.6-2.5 N\n")
    for ad, h1, t1, h2, t2 in (
        ("3000 m, 5 C'de kapat, 900 m'ye in", 3000, 5, 900, 5),
        ("900 m, 22 C'de kapat, 3700 m -15 C'ye çık", 900, 22, 3700, -15),
        ("2500 m, 15 C'de kapat, aynı yer -15 C", 2500, 15, 2500, -15),
    ):
        fark = hava(h2) - hava(h1) * (273 + t2) / (273 + t1)
        cok = fark * TUS**4 / (64 * SERTLIK) * 1e3
        print(f"{ad:42s} fark {fark / 1e3:+6.1f} kPa   tuşa {fark * math.pi * TUS**2:+.1f} N   film {cok:+.2f} mm")
