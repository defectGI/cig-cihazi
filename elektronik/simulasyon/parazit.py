"""Cihaz kendi kendini ne kadar rahatsız ediyor?

Karttaki her akım halkası küçük bir vericidir. Bir halkadan geçen 457 kHz'lik 1 A'lik akımın üç antende kaç A/m'lik alan gibi
göründüğünü karşılıklılıktan bulur: antene 1 A verip alanını (ferritiyle birlikte) hesapla, halkanın içinden geçen akıyı topla.
Çıkan sayılar sanal kartın (yazilim/test/sanal) girdisidir; yerler ve değerler KiCad'deki karttan okunur.

Halkalar: işlemcinin besleme akımı iki iç katman arasından (GND ile 3V3, 1,065 mm) kondansatörlere döner, buzzer'ınki de öyle.
Ekran hattı J6 soketinin 11 mm yüksekliğindeki bacaklarından geçer.
"""

import math
import sys
from pathlib import Path

import numpy as np
import scipy.sparse as sp
import scipy.sparse.linalg as spl
from scipy.interpolate import RegularGridInterpolator

import anten_bagi as ab

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "araclar"))
from kicad_oku import KICAD, PROJE, bul, s_ifade

W = 2 * math.pi * 170e6 / 372
KUTUDA = (0.5, 0.5, 21.0)  # kartın köşesi, mekanik/kutu.py
UST, GND, GUC = 1.6, 1.6 - 0.035 - 0.21, 1.6 - 0.035 - 0.21 - 1.065  # katman yükseklikleri, mm
SIGA = {"22u": 15e-6, "10u": 6e-6, "1u": 0.8e-6, "100n": 0.1e-6}  # 3,3 V altında kalan sığa (X5R/X7R)


def kart():
    k = s_ifade((KICAD / f"{PROJE}.kicad_pcb").read_text(encoding="utf-8"))
    ped, parca = {}, {}
    for f in bul(k, "footprint"):
        ad = {q[1]: q[2] for q in bul(f, "fp_text")}
        at = [float(v) for v in bul(f, "at")[0][1:]]
        a = math.radians(at[2] if len(at) > 2 else 0)
        parca[ad["reference"]] = (ad["value"], at[0], at[1], {bul(p, "net")[0][2] for p in bul(f, "pad") if bul(p, "net")})
        for p in bul(f, "pad"):
            x, y = (float(v) for v in bul(p, "at")[0][1:3])
            ped.setdefault((ad["reference"], p[1]), (at[0] + x * math.cos(a) + y * math.sin(a), at[1] - x * math.sin(a) + y * math.cos(a)))
    boy = max(float(bul(q, u)[0][2]) for q in bul(k, "gr_line") + bul(k, "gr_arc") if bul(q, "layer")[0][1] == "Edge.Cuts" for u in ("start", "end"))
    return ped, parca, boy


def alan_haritasi(boy, N, c, bl, mur=1000, h=0.5):
    """1 A akan bobinin (ferritiyle) çevresindeki manyetik potansiyel (A); anten_bagi.eksenel ile aynı denklem"""
    gr, gz = ab._eksen(0, 8, h, iki=False), ab._eksen(-boy / 2 - 4, boy / 2 + 4, h)
    dr, dz = np.diff(gr), np.diff(gz)
    n = (len(dr), len(dz))
    fr = lambda R: np.clip((np.minimum(gr[1:], R) - gr[:-1]) / dr, 0, 1)[:, None]
    fz = lambda a, b: (np.clip(np.minimum(gz[1:], b) - np.maximum(gz[:-1], a), 0, None) / dz)[None, :]
    mu = 1 + (mur - 1) * fr(ab.YARICAP) * fz(-boy / 2, boy / 2)
    T = (N / (bl * 1e-3)) * fr(ab.SARGI_R) * fz(c - bl / 2, c + bl / 2)
    Az = np.pi * (gr[1:] ** 2 - gr[:-1] ** 2)[:, None] * np.ones(n)
    Rz = dz[None, :-1] / (2 * mu[:, :-1]) + dz[None, 1:] / (2 * mu[:, 1:])
    wz = Az[:, 1:] / Rz
    wr = 2 * np.pi * gr[1:-1][:, None] * dz[None, :] / (dr[:-1, None] / (2 * mu[:-1]) + dr[1:, None] / (2 * mu[1:]))
    d = np.zeros(n)
    d[:, :-1] += wz
    d[:, 1:] += wz
    d[:-1] += wr
    d[1:] += wr
    d[:, 0] += Az[:, 0] * mu[:, 0] * 2 / dz[0]
    d[:, -1] += Az[:, -1] * mu[:, -1] * 2 / dz[-1]
    d[-1] += 2 * np.pi * gr[-1] * dz * 2 / dr[-1]
    i = np.arange(n[0] * n[1]).reshape(n)
    sat = np.concatenate([i[:, 1:].ravel(), i[:, :-1].ravel(), i[1:].ravel(), i[:-1].ravel(), i.ravel()])
    sut = np.concatenate([i[:, :-1].ravel(), i[:, 1:].ravel(), i[:-1].ravel(), i[1:].ravel(), i.ravel()])
    K = sp.csc_matrix((np.concatenate([-wz.ravel()] * 2 + [-wr.ravel()] * 2 + [d.ravel()]), (sat, sut)), shape=(i.size,) * 2)
    f = (T[:, :-1] * dz[None, :-1] + T[:, 1:] * dz[None, 1:]) / 2 / Rz * Az[:, 1:]
    b = np.zeros(n)
    b[:, :-1] -= f
    b[:, 1:] += f
    p = spl.splu(K).solve(b.ravel()).reshape(n)
    r, z = (gr[1:] + gr[:-1]) / 2, (gz[1:] + gz[:-1]) / 2
    return r[0], RegularGridInterpolator((r, z), p, bounds_error=False, fill_value=0.0)


HARITA, ALAN = {}, {}
for _e, (_c, _ax, _b, _N, _k, _bl) in ab.KUTU.items():
    HARITA[_e] = alan_haritasi(_b, _N, _k, _bl)
    ALAN[_e] = ab.eksenel(_b, [(_N, _k, _bl)], h=0.5)[1][0]


def anten_alani(e, P):
    """e anteninde 1 A varken P noktalarındaki alan (A/m), kutu koordinatlarında"""
    m, ax = ab.KUTU[e][:2]
    r0, f = HARITA[e]

    def pot(Q):
        d = Q - np.array(m)
        o = [i for i in range(3) if i != ax]
        return f(np.c_[np.maximum(np.hypot(d[:, o[0]], d[:, o[1]]), r0), d[:, ax]])

    G = np.zeros_like(P)
    for i in range(3):
        q = np.zeros(3)
        q[i] = 0.5
        G[:, i] = -(pot(P + q) - pot(P - q))
    return G


def halka(p, q, z1, z2, boy, n=40):
    """p'den q'ya giden, z1 ve z2 yükseklikleri arasında kalan halkadaki 1 A: üç antende eş değer alan (A/m)"""
    yer = lambda x, y: np.array([KUTUDA[0] + x, KUTUDA[1] + boy - y, KUTUDA[2] + (z1 + z2) / 2])
    a, b = yer(*p), yer(*q)
    P = a + (b - a) * ((np.arange(n) + 0.5) / n)[:, None]
    dA = np.cross((b - a) / n, [0, 0, 1.0]) * (z1 - z2) * 1e-6
    return np.array([np.sum(anten_alani(e, P) @ dA) / ALAN[e] for e in "XYZ"])


def besleme(ped, parca, boy, bacaklar, deger=None):
    """işlemcinin 3V3 akımı kondansatörlere empedanslarına göre bölünür (via + düzlemin yayılma endüktansı)"""
    pin = np.mean(bacaklar, 0)
    Y, H = [], []
    for ad, (d, x, y, ag) in parca.items():
        d = (deger or {}).get(ad, d)
        if ad[0] != "C" or ag != {"3V3", "GND"} or d not in SIGA:
            continue
        L = 1.2e-9 + 0.214e-9 * math.log(max(math.dist((x, y), pin), 1) ** 2 / 0.04)
        Y.append(1 / (0.006 + 1j * W * L + 1 / (1j * W * SIGA[d])))
        H.append(np.mean([halka((x, y), b, GND, GUC, boy) for b in bacaklar], 0))
    Y = np.array(Y)
    return abs(np.sum((Y / Y.sum())[:, None] * np.array(H), 0))


if __name__ == "__main__":
    ped, parca, boy = kart()
    mcu = [ped["U1", b] for b in ("24", "36", "48")]
    cpu = besleme(ped, parca, boy, mcu)
    eski = besleme(ped, parca, boy, mcu, {"C6": "100n", "C7": "100n", "C8": "100n"})
    bz, q3 = ped["BZ1", "1"], ped["Q3", "2"]
    depo = [(SIGA[parca[c][0]], parca[c][1:3]) for c in ("C2", "C9", "C18", "C15")]
    bip = abs(sum(s * halka(y, bz, GND, GUC, boy) for s, y in depo) / sum(s for s, _ in depo) + halka(bz, q3, UST, GND, boy))
    soket = abs(halka(ped["J6", "1"], ped["J6", "3"], UST + 11, UST, boy, 20))
    yol = abs(halka(ped["U1", "31"], ped["J6", "3"], UST, GND, boy))
    print("1 A'lik 457 kHz akım, antenlerde kaç A/m'lik alan gibi görünür        X         Y         Z")
    for ad, h in (("işlemcinin besleme akımı (cpu)", cpu), ("  C6-C8 100n kalsaydı (kart 2)", eski), ("buzzer (bip)", bip), ("ekran hattı, soket + kart (hat)", soket + yol)):
        print(f"  {ad:58s} {h[0]:.2e}  {h[1]:.2e}  {h[2]:.2e}")
