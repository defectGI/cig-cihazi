"""Cihazın ağırlığı, kalem kalem.  Plastik kutu.py'nin hacminden (duvarlar dolu basıldığı için dilimleyicinin verdiğiyle aynı, ±%2)."""

from kutu import *

MALZEME = {"ASA": 1.07, "PETG": 1.27}  # g/cm3
FERRIT = 4.8


def cm3(p):
    return sum(k.Volume() for k in p.solids().vals()) / 1000


def fitil_boyu(x0, x1, y0, y1, r):  # köşesi yuvarlak halkanın çevresi: fitil bu boyda kesilir
    return 2 * (x1 - x0 + y1 - y0) - (8 - 2 * math.pi) * r


FITIL = {
    "kapak": fitil_boyu(KO, IW - KO, KO, IL - KO, 5.2),
    "pil kapağı": fitil_boyu(*PK, 3.0),
    "USB kapağı": fitil_boyu(0, UH[0], 0, UH[1], UH[2]),
}
TEL = {a: SAR[a][0] * math.pi * 12.7 / 1000 + 0.3 for a in "XYZ"}  # m, iki ucunda 15 cm

DIGER = {  # g, tartılmadı: veri sayfası ya da hacimden
    "ferrit çubuklar": sum(cm3(D[f"ferrit{a}"]) for a in "XYZ") * FERRIT,
    "3 lityum AA": 45,
    "dizilmiş kart": 22,
    "pil yatağı": 12,
    "vidalar (11 M3x12, 6 M2,5x6)": 11 * 0.87 + 6 * 0.35,
    "ekran": 5,
    "tel, kablo bağı, fitil, film, bant, silikon, yay, mıknatıs": 14,
}

if __name__ == "__main__":
    plastik = sum(cm3(p) for p in PARCA.values())
    for ad, p in PARCA.items():
        print(f"   {ad:14s} {cm3(p):5.1f} cm3")
    print(f"plastik {plastik:.0f} cm3")
    for ad, v in DIGER.items():
        print(f"   {ad:60s} {v:4.0f} g")
    for ad, y in MALZEME.items():
        print(f"TOPLAM, {ad} ile: {plastik * y:.0f} g plastik + {sum(DIGER.values()):.0f} g = {plastik * y + sum(DIGER.values()):.0f} g")
    print("fitil boyları (mm): " + ", ".join(f"{a} {v:.0f}" for a, v in FITIL.items()))
    print("tel boyları (m): " + ", ".join(f"{a} {v:.1f}" for a, v in TEL.items()))
