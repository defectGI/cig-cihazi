"""Yan koldaki mıknatısın, kart üstündeki U10 (OFF) ve U11 (ARA) sensörlerinde yarattığı alan.

Mıknatıs iki yüklü disk gibi hesaplanır. Ölçüler mekanik/kutu.py ile aynı olmalı.
Sensör DRV5032AJ: kılıfın üstüne DİK (z) alanı ölçer; kesin açılır >= 9.5 mT, kesin bırakır <= 3 mT.
"""

import math

CAP, KALINLIK = 6.0, 3.0  # mm
KOL = (-5.7, 18.5, 23.2)  # kolun dönme ekseni üstünde, mıknatısın x'i (kutu koordinatı, mm)
YARICAP = 10.0  # mıknatısın eksene uzaklığı
SENSOR = {"U10 (OFF)": (2.45, 8.5, 23.2), "U11 (ARA)": (2.45, 28.5, 23.2)}


def alan(nokta, merkez, eksen, br):
    """T cinsinden alan vektörü. eksen: birim vektör (N yönü)."""
    # diske dik iki birim vektör
    a = (1.0, 0.0, 0.0)
    b = (0.0, eksen[2], -eksen[1])
    B = [0.0, 0.0, 0.0]
    nr, na = 24, 48
    for yuz in (1, -1):
        for i in range(nr):
            r = (i + 0.5) * CAP / 2 / nr
            dA = r * (CAP / 2 / nr) * (2 * math.pi / na)
            for j in range(na):
                f = 2 * math.pi * j / na
                q = [merkez[k] + yuz * KALINLIK / 2 * eksen[k] + r * (math.cos(f) * a[k] + math.sin(f) * b[k]) for k in range(3)]
                d = [nokta[k] - q[k] for k in range(3)]
                u = math.sqrt(sum(v * v for v in d)) ** 3
                for k in range(3):
                    B[k] += yuz * br * dA * d[k] / u / (4 * math.pi)
    return B


if __name__ == "__main__":
    for br, ad in ((1.17, "N35"), (1.45, "N52")):
        print(ad)
        for konum, aci in (("OFF", 90), ("YAYIN", 0), ("ARA", -90)):
            t = math.radians(aci)
            merkez = (KOL[0], KOL[1] - YARICAP * math.sin(t), KOL[2] - YARICAP * math.cos(t))
            eksen = (0.0, math.cos(t), -math.sin(t))
            for ek in (0.0, 1.0):
                m = (merkez[0] - ek, merkez[1], merkez[2])
                s = "   ".join(f"{n}: {abs(alan(p, m, eksen, br)[2]) * 1e3:5.1f} mT" for n, p in SENSOR.items())
                print(f"  kol {konum:5s}  fazladan boşluk {ek:.0f} mm   {s}")
