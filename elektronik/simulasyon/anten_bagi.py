"""Üç ferrit antenin kutudaki yerleriyle birlikte manyetik modeli.

Üç şey hesaplar:
  * endüktans ve etkin alan (tek çubuk, ince ağlı eksenel çözüm)        -> test/sanal/devre.c bu sayılardan cihaz üretir
  * alan / endüktans oranı, ferritin geçirgenliği değişirken             -> ayarlar.h içindeki AL_X, AL_Y, AL_Z (kendi kendine mesafe ayarı)
  * antenlerin birbirini ne kadar etkilediği (k), disk yöntemiyle        -> yakinlik.py'nin bambaşka yöntemle bulduğunu doğrulamak için

k ne demek: 0 = birbirini görmüyor.  Rezonanslı iki anten için k·Q < 0,3 olmalı. Q = 60 iken bu k < 0,005 demek.
"""

import math

import numpy as np
import scipy.sparse as sp
import scipy.sparse.linalg as spl

MU0 = 4e-7 * math.pi
YARICAP, SARGI_R = 5.0, 6.3  # mm: çubuk, sarımın ortası

# ad: (merkez mm, eksen, çubuk boyu, sarım, bobinin çubuk ortasına göre yeri, bobin boyu).  Yerler mekanik/kutu.py'den (kutu 3)
KUTU = {
    "X": ((71.1, 77.4, 22.0), 1, 100, 25, 0.0, 12.9),
    "Y": ((31.0, 78.0, 7.8), 0, 50, 62, 0.0, 31.6),
    "Z": ((31.0, 97.0, 22.0), 2, 30, 52, 0.0, 26.6),
}

# ------------------------------------------------------------------ eksenel çözüm (tek çubuk, ince ağ)
def _eksen(lo, hi, h, n=30, q=1.25, iki=True):
    c = lo + np.arange(int(round((hi - lo) / h)) + 1) * h
    s = np.cumsum(h * q ** np.arange(1, n + 1))
    return np.concatenate([(lo - s)[::-1], c, hi + s]) if iki else np.concatenate([c, hi + s])


def eksenel(boy, bobinler, mur=1000, h=0.25):
    """bobinler: [(sarım, çubuk ortasına göre yeri mm, boyu mm)].  Dönüş: L matrisi (µH), etkin alanlar (m²)"""
    gr, gz = _eksen(0, 8, h, iki=False), _eksen(-boy / 2 - 4, boy / 2 + 4, h)
    dr, dz = np.diff(gr), np.diff(gz)
    n = (len(dr), len(dz))
    fr = lambda R: np.clip((np.minimum(gr[1:], R) - gr[:-1]) / dr, 0, 1)[:, None]
    fz = lambda a, b: (np.clip(np.minimum(gz[1:], b) - np.maximum(gz[:-1], a), 0, None) / dz)[None, :]
    mu = 1 + (mur - 1) * fr(YARICAP) * fz(-boy / 2, boy / 2)
    T = [(N / (b * 1e-3)) * fr(SARGI_R) * fz(c - b / 2, c + b / 2) for N, c, b in bobinler]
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
    lu, dV = spl.splu(K), Az * dz[None, :] * 1e-9

    def aki(Hs, uniform):
        f = (Hs[:, :-1] * dz[None, :-1] + Hs[:, 1:] * dz[None, 1:]) / 2 / Rz * Az[:, 1:]
        b = np.zeros(n)
        b[:, :-1] -= f
        b[:, 1:] += f
        if uniform:
            b[:, 0] += mu[:, 0] * Az[:, 0]
            b[:, -1] -= mu[:, -1] * Az[:, -1]
        p = lu.solve(b.ravel()).reshape(n)
        q = (f - wz * (p[:, 1:] - p[:, :-1])) / Az[:, 1:]
        B = np.zeros(n)
        B[:, :-1] += q / 2
        B[:, 1:] += q / 2
        return [np.sum(B * t * dV) for t in T]

    L = np.array([aki(t, False) for t in T]).T * MU0 * 1e6
    return L, np.array(aki(np.ones(n), True))


# ------------------------------------------------------------------ bağ: çubuklar ince disklere bölünür, her disk ötekileri mıknatıslar
def _disk_tablosu():
    """yüzeyi yüklü bir diskin, aynı eksende z uzaktaki kesitteki ortalama alanı"""
    a = YARICAP
    z = np.concatenate([[0], np.geomspace(1e-3, 60, 400)]) * a
    r, t = (np.arange(40) + 0.5) / 40 * a, (np.arange(60) + 0.5) / 60 * 2 * np.pi
    R, S = np.meshgrid(r, t, indexing="ij")
    x, y, w = (R * np.cos(S)).ravel(), (R * np.sin(S)).ravel(), (R * (a / 40) * (2 * np.pi / 60)).ravel()
    ro = (np.arange(12) + 0.5) / 12 * a
    f = [0.5]
    for q in z[1:]:
        f.append(min(0.5, sum(np.sum(w * q / ((x - p) ** 2 + y**2 + q * q) ** 1.5) / (4 * np.pi) * p for p in ro) / ro.sum()))
    return z, np.array(f)


def disk(yer=KUTU, mur=1000):
    zt, ht = _disk_tablosu()
    A = np.pi * YARICAP**2
    dH = lambda z: np.where(np.abs(z) <= zt[-1], np.sign(z) * np.interp(np.abs(z), zt, ht), np.sign(z) * A / (4 * np.pi * np.maximum(z * z, 1e-9)))
    P, U, S, E, ad = [], [], [], [], []
    for k, (c, ax, L, *_r) in yer.items():
        m = max(24, int(L * 0.8))
        h, u = L / m, np.eye(3)[ax]
        s = (np.arange(m) + 0.5) * h - L / 2
        P += list(np.array(c) + np.outer(s, u))
        U += [u] * m
        S += [h] * m
        E += list(s)
        ad += [k] * m
    P, U, S, E, ad = map(np.array, (P, U, S, E, ad))
    M = len(S)
    D = np.zeros((M, M))
    for j in range(M):
        ayni = ad == ad[j]
        D[ayni, j] = dH(E[ayni] - E[j] - S[j] / 2) - dH(E[ayni] - E[j] + S[j] / 2)
        r1, r2 = P[~ayni] - P[j] - U[j] * S[j] / 2, P[~ayni] - P[j] + U[j] * S[j] / 2
        g = lambda r: np.sum(r * U[~ayni], 1) / np.linalg.norm(r, axis=1) ** 3
        D[~ayni, j] = A / (4 * np.pi) * (g(r1) - g(r2))
    coz = lambda H: np.linalg.solve(np.eye(M) / (mur - 1) - D, H)

    def bobin(k):
        c, ax, L, N, b, bl = yer[k]
        b += c[ax]
        u, H = np.eye(3)[ax], np.zeros(M)
        s = ad == k
        z = E[s] + c[ax] - b
        H[s] = N / bl / 2 * ((z + bl / 2) / np.hypot(z + bl / 2, SARGI_R) - (z - bl / 2) / np.hypot(z - bl / 2, SARGI_R))
        for q in np.linspace(-bl / 2, bl / 2, 41):
            r = P[~s] - (np.array(c) + u * (b - c[ax] + q))
            d, m = np.linalg.norm(r, axis=1), N / 41 * math.pi * SARGI_R**2 * u
            H[~s] += np.sum((3 * (r @ m)[:, None] * r / d[:, None] ** 2 - m) / (4 * np.pi * d[:, None] ** 3) * U[~s], 1)
        return H

    def aki(k, H, m):
        c, ax, L, N, b, bl = yer[k]
        b += c[ax]
        s = ad == k
        return N * A * np.mean(np.interp(np.linspace(b - bl / 2, b + bl / 2, 60), E[s] + c[ax], (H + D @ m + m)[s]))

    Lm = np.zeros((3, 3))
    for j, k in enumerate(yer):
        H = bobin(k)
        m = coz(H)
        for i, q in enumerate(yer):
            Lm[i, j] = aki(q, H, m)
    return Lm / np.sqrt(np.outer(np.diag(Lm), np.diag(Lm)))


if __name__ == "__main__":
    print("Tek çubuk")
    print("      malzeme mu      L (uH)   etkin alan (m2)   alan / L (m2/H)")
    for ad, (c, ax, boy, N, b, bl) in KUTU.items():
        for mur in (400, 1000, 2000):
            L, A = eksenel(boy, [(N, b, bl)], mur)
            print(f"  {ad}   {mur:6d}         {L[0, 0]:6.1f}      {A[0]:.4f}           {A[0] / L[0, 0] * 1e6:5.0f}")
    k = disk()
    print(f"Antenler arası bağ: k_XY = {k[0, 1]:+.4f}   k_XZ = {k[0, 2]:+.4f}   k_YZ = {k[1, 2]:+.4f}")
