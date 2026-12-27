"""Antenler birbirine, karta ve pillere ne kadar yakın olabilir?

İki soruya cevap verir (kart kararı K26, kutu denetimi bölüm 6):
  * kuplaj k: iki anten birbirini ne kadar duyuyor. Üçü de 457 kHz'e ayarlı olduğu için k·Q > 0,5 olunca
    birbirlerinin ayarını bozar ve yönü karıştırırlar. Hedef |k| < 0,006.
  * kayıp: pil kovanı, bakır ve klemens antenin Q'sunu ne kadar düşürüyor.

Yöntem: yüzey yükü (BEM). Ferrit çubuk eş potansiyel, metal alanı içeri almayan yüzey; metalin kaybı yüzey direncinden.
Karşılaştırma için iyi, mutlak değer için ±%20. Bobin telinin ve ferritin kendi kaybı burada yok.
Yerler elle yazılmaz, mekanik/kutu.py'den gelir:  python3 yakinlik.py
"""

import math
import sys
from pathlib import Path

import numpy as np
from scipy.special import ellipe, ellipk

F = 170e6 / 372
W = 2 * math.pi * F
MU0 = 4e-7 * math.pi
# yüzey direnci, ohm/kare: ince bakır katman; çelik (mu 200, 7 MS/m) pil kovanı, klemens kafesi, buzzer
RS = {"kart": 1.0e-3, "celik": math.sqrt(W * 200 * MU0 / (2 * 7e6))}


def govde(merkez, boy, eksen, adim):
    """dikdörtgen prizmanın yüzey panelleri: (merkez, u, v, normal, yarı en, yarı boy). Kenarlara doğru sıklaşır"""

    def bol(L):
        n = max(1, round(L / adim))
        return L * (1 - np.cos(np.linspace(0, math.pi, n + 1))) / 2 - L / 2 if n > 6 else np.linspace(-L / 2, L / 2, n + 1)

    p = []
    for e, a, c in ((0, 1, 2), (1, 2, 0), (2, 0, 1)):
        ga, gc = bol(boy[a]), bol(boy[c])
        for s in (-1, 1):
            for a0, a1 in zip(ga, ga[1:]):
                for c0, c1 in zip(gc, gc[1:]):
                    m = merkez + eksen[e] * s * boy[e] / 2 + eksen[a] * (a0 + a1) / 2 + eksen[c] * (c0 + c1) / 2
                    p.append((m, eksen[a], eksen[c], s * eksen[e], (a1 - a0) / 2, (c1 - c0) / 2))
    return p


def etki(p, nokta, potansiyel=False):
    """her panelin birim yükünün noktalardaki potansiyeli ya da alanı (kapalı formül)"""
    C, U, V = (np.array([q[i] for q in p]) for i in range(3))
    a, b = (np.array([q[i] for q in p]) for i in (4, 5))
    n = np.cross(U, V)
    d = nokta[:, None, :] - C[None]
    x, y, z = (np.einsum("ijk,jk->ij", d, e) for e in (U, V, n))
    z = np.where(abs(z) < 1e-9, 1e-9, z)
    o = np.zeros_like(x) if potansiyel else [np.zeros_like(x) for _ in range(3)]
    for si in (-1, 1):
        for sj in (-1, 1):
            u, v, s = si * a - x, sj * b - y, si * sj
            r = np.sqrt(u * u + v * v + z * z)
            lv, lu, t = np.log(np.maximum(v + r, 1e-12)), np.log(np.maximum(u + r, 1e-12)), np.arctan(u * v / (z * r))
            if potansiyel:
                o += s * (u * lv + v * lu - z * t)
            else:
                o[0] += s * lv
                o[1] += s * lu
                o[2] += s * t
    if potansiyel:
        return o / (4 * math.pi)
    return np.stack([o[0] * U[None, :, i] + o[1] * V[None, :, i] + o[2] * n[None, :, i] for i in range(3)]) / (4 * math.pi)


def sarim_alani(nokta, merkez, eksen, r=6.4):
    """1 A'lik tek sarımın alanı"""
    d = nokta - merkez
    z = d @ eksen
    q_ = d - np.outer(z, eksen)
    q = np.linalg.norm(q_, axis=1) + 1e-9
    k2 = 4 * r * q / ((r + q) ** 2 + z * z)
    K, E = ellipk(k2), ellipe(k2)
    s, g = np.sqrt((r + q) ** 2 + z * z), (r - q) ** 2 + z * z
    hz = (K + (r * r - q * q - z * z) / g * E) / (2 * math.pi * s)
    hr = z / (q * 2 * math.pi * s) * (-K + (r * r + q * q + z * z) / g * E)
    return (np.outer(hz, eksen) + q_ / q[:, None] * hr[:, None]).T


def coz(cubuklar, celik, kart, adim=(3.4, 5.5, 5.0)):
    """cubuklar: {ad: (merkez, eksen, boy, çap, sarım, bobin boyu, bobinin kayması)} mm.  celik, kart: [(merkez, boy)]
    Dönüş: L (3x3, H), çevre kaybı R (ohm), etkin alan (m2, sütun = anten)"""
    adlar, p, grup = list(cubuklar), [], []
    C3 = {a: (np.array(t[0], float), np.array(t[1], float), *t[2:]) for a, t in cubuklar.items()}
    for a, (m, e, boy, cap, *_) in C3.items():
        f = np.cross([0, 0, 1.0] if abs(e[2]) < 0.9 else [1.0, 0, 0], e)
        en = math.sqrt(math.pi * cap * cap / 4)  # aynı kesitli kare çubuk
        q = govde(m, (boy, en, en), np.array([e, f, np.cross(e, f)]), adim[0])
        p += q
        grup += [a] * len(q)
    for ad, liste, h in (("celik", celik, adim[1]), ("kart", kart, adim[2])):
        for m, b in liste:
            q = govde(np.array(m, float), b, np.eye(3), h)
            p += q
            grup += [ad] * len(q)
    grup = np.array(grup)
    n = len(p)
    C, N, alan = np.array([q[0] for q in p]), np.array([q[3] for q in p]), np.array([4 * q[4] * q[5] for q in p])
    ferrit = np.isin(grup, adlar)
    metal = np.where(~ferrit)[0]
    M, sag = np.zeros((n, n)), np.zeros((n, 3))
    M[ferrit] = etki(p, C[ferrit], True)
    Hm = etki(p, C[metal])
    M[metal] = -np.einsum("eij,ie->ij", Hm, N[metal])
    M[metal, metal] = -0.5
    H0 = []
    for q, a in enumerate(adlar):
        m, e, boy, cap, sarim, bb, kay = C3[a]
        yer = np.linspace(kay - bb / 2, kay + bb / 2, 40)
        H0.append(sum(sarim_alani(C[metal], m + e * b, e) for b in yer) * sarim / 40)
        sag[metal, q] = (H0[-1].T * N[metal]).sum(1)
        for a2 in adlar:
            m2, e2, boy2 = C3[a2][:3]
            k = grup == a2
            s = (C[k] - m2) @ e2
            if a2 == a:
                z = s[:, None] - np.linspace(yer[0], yer[-1], 200)[None]
                sag[k, q] = sarim / 2 * np.mean(z / np.sqrt(z * z + 6.4**2), axis=1)
            else:
                ss = np.linspace(-boy2 / 2, boy2 / 2, 201)
                h = sum(sarim_alani(m2 + np.outer(ss, e2), m + e * b, e).T @ e2 for b in yer) * sarim / 40
                sag[k, q] = np.interp(s, ss, np.concatenate([[0], np.cumsum((h[1:] + h[:-1]) / 2 * np.diff(ss))]))
    # her ferritin (ve kartın) toplam yükü sıfır; karşılığında potansiyeli bilinmiyor
    kisit = adlar + (["kart"] if len(kart) else [])
    satir, sutun = np.array([(grup == a) * alan for a in kisit]), np.array([(grup == a) * 1.0 for a in kisit]).T
    B = np.block([[M, sutun], [satir, np.zeros((len(kisit),) * 2)]])
    S = np.linalg.solve(B, np.vstack([sag, np.zeros((len(kisit), 3))]))[:n]
    L = np.zeros((3, 3))
    for r, a in enumerate(adlar):
        m, e, boy, cap, sarim, bb, kay = C3[a]
        k = grup == a
        s, yuk = (C[k] - m) @ e, S[k] * alan[k][:, None]
        L[r] = MU0 * sarim * 1e-3 * np.mean([yuk[s > x].sum(0) for x in np.linspace(kay - bb / 2, kay + bb / 2, 25)], axis=0)
    L = (L + L.T) / 2
    Ht = np.einsum("eij,jq->eiq", Hm, S) + np.stack(H0, 2)
    Ht -= np.einsum("eiq,ie->iq", Ht, N[metal])[None] * N[metal].T[:, :, None]
    direnc = np.array([RS[g] for g in grup[metal]])
    R = np.einsum("eiq,eip,i->qp", Ht, Ht, alan[metal] * direnc)
    return L, R, (S * alan[:, None]).T @ C * 1e-6


def ozet(L, R):
    k = {a + b: L[i, j] / math.sqrt(L[i, i] * L[j, j]) for a, b, i, j in (("X", "Y", 0, 1), ("X", "Z", 0, 2), ("Y", "Z", 1, 2))}
    return k, [W * L[i, i] / R[i, i] for i in range(3)]


def kutudan(K):
    """mekanik/kutu.py'deki yerler -> coz() girdisi"""
    cubuk = {
        "X": ((K.XC, K.XM, K.XZ), (0, 1, 0), 100, 10, K.SAR["X"][0], K.SAR["X"][1], 0),
        "Y": ((K.YM, K.YY, K.YZ), (1, 0, 0), 50, 10, K.SAR["Y"][0], K.SAR["Y"][1], 0),
        "Z": ((K.ZX, K.ZY, K.ZZ + 15), (0, 0, 1), 30, 10, K.SAR["Z"][0], K.SAR["Z"][1], 0),
    }
    x = (K.BX0 + K.BX1) / 2
    pil = [((x, K.BY1 - 0.2 - 9.0 - 15.2 * i, 8.4), (50, 12.85, 12.85)) for i in range(3)]  # Ø14,5 silindir = aynı kesitli kare
    kafes = [((K.kx(K.KART[n][0]), K.ky(K.KART[n][1]), K.PT + 5.4), (8, 5, 7)) for n in ("J2", "J3", "J4", "J5")]
    buz = [((K.bx, K.by, K.PT + 1.8), (8, 8, 3))]
    kart = [((K.PX + K.PCBW / 2, K.PY + K.PCBL / 2, K.PZ + 0.8), (K.PCBW, K.PCBL, 1.6))]
    return cubuk, pil + kafes + buz, kart


# Kutu 2'deki yerleşim. Karşılaştırma ve "neden taşındı" sorusu için duruyor
KUTU2 = (
    {
        "X": ((71.4, 66.5, 9.2), (0, 1, 0), 100, 10, 25, 12.9, 2.55),
        "Y": ((31, 111, 9.2), (1, 0, 0), 50, 10, 62, 31.6, 0),
        "Z": ((31, 88, 15.1), (0, 0, 1), 30, 10, 52, 26.6, 0),
    },
    [((32.6, 18.2 + 15.2 * i, 8.4), (50, 12.85, 12.85)) for i in range(3)]
    + [((x, y, 28), (8, 5, 7)) for x, y in ((55.2, 62.2), (29.2, 62.2), (8.8, 62.2), (13.1, 5.9))]
    + [((56, 28.5, 24.4), (8, 8, 3))],
    [((32, 33.5, 21.8), (63, 66, 1.6))],
)


def gelen(L, R, A, q0=80):
    """antenler yazılımın yaptığı gibi tek tek ayarlanınca, x / y / z yönlü 1 pT'nin üç girişteki gerilimi (uV)"""
    r = np.diag([W * L[i, i] / q0 for i in range(3)]) + R
    c0 = [1 / (W * W * L[i, i]) for i in range(3)]
    c = list(c0)
    for _ in range(2):
        for i in range(3):

            def kendi(x):
                d = list(c)
                d[i] = x
                return abs(np.linalg.inv(np.linalg.inv(r + 1j * W * L) + np.diag([1j * W * q for q in d]))[i, i])

            c[i] = max((c0[i] * f for f in np.linspace(0.75, 1.25, 401)), key=kendi)
    I = np.linalg.solve(r + 1j * W * L + np.diag([1 / (1j * W * q) for q in c]), -1j * W * A.T * 1e-12)
    return abs(np.array([I[i] / (1j * W * c[i]) for i in range(3)])) * 1e6


if __name__ == "__main__":
    sys.path.insert(0, str(Path(__file__).parents[2] / "mekanik"))
    import kutu

    for ad, girdi in (("Kutu 2 (eski yerleşim)", KUTU2), ("Şimdiki kutu", kutudan(kutu))):
        L, R, A = coz(*girdi)
        k, q = ozet(L, R)
        print(f"{ad}\n   kuplaj  " + "   ".join(f"{a[0]}-{a[1]} {v:+.4f}" for a, v in k.items()))
        print(
            "   L (uH)  "
            + "  ".join(f"{L[i, i] * 1e6:.0f}" for i in range(3))
            + "    çevre kaybının tek başına izin verdiği Q  "
            + "  ".join(f"{x:.0f}" for x in q)
        )
        for a, v in zip("XYZ", gelen(L, R, A)):
            print(f"   {a} girişi, 1 pT alan x, y, z yönünden: " + "  ".join(f"{x:5.1f}" for x in v) + " uV")
