"""Alıcı devresinin ngspice simülasyonu: ayar noktası, kazançlar ve girişe indirgenmiş gürültü.

Çıkan "katlanmış gürültü" değerleri test/sim.c içindeki GN[] sabitleridir.
"""

import math
import re
import subprocess
import tempfile
from pathlib import Path

import numpy as np

F = 170e6 / 372
FS = 170e6 / 465  # örnekleme hızı
W = 2 * math.pi * F


def devre(L, rs, c, cc, cikti):
    return f"""rx
Vemf e 0 AC 1
Rl e a {rs}
L1 a m {L}
C1 m 0 {c}
Rt m 0 1meg
Cc m ix {cc}
Rb ix vm 1meg
Vm vm 0 0
Cin ix 0 9p
* OPA2365 modeli: GBW 50 MHz, 4.5 nV/rtHz
.subckt oa p n o
Rn nn 0 1220
En pi p nn 0 1
Gm 0 x pi n 3.14159e-2
Rx x 0 10meg
Cx x 0 100p
Eo oo 0 x 0 1
Ro oo o 20
.ends
X1 ix f1 o1 oa
Rf1 o1 f1 2200
Rg1 f1 g1 220
Cg1 g1 0 100n
X2 o1 f2 o2 oa
Rf2 o2 f2 2200
Rg2 f2 g2 100
Cg2 g2 0 100n
Rl1 o1 lo 1k
Cl1 lo 0 330p
Rl2 o2 hi 1k
Cl2 hi 0 330p
.control
ac lin 1 {F} {F}
print vm(m) vm(ix) vm(lo) vm(hi)
noise v(hi) Vemf lin 401 100k 5meg
setplot noise1
wrdata {cikti} onoise_spectrum
.endc
.end
"""


def calistir(ad, L, Q, cc, r_ek=0.0):
    """L: bobin, Q: tahmini kalite, cc: kuplaj kondansatörü, r_ek: sürücü/anahtar direnci"""
    rs = W * L / Q + r_ek
    with tempfile.TemporaryDirectory() as k:
        cir, gur = Path(k) / "r.cir", Path(k) / "gurultu.txt"

        def coz(c):
            cir.write_text(devre(L, rs, c, cc, gur))
            o = subprocess.run(["ngspice", "-b", str(cir)], capture_output=True, text=True).stdout
            return {a: float(b) for a, b in re.findall(r"vm\((\w+)\) = ([-\d.e+]+)", o)}

        adaylar = [(0.94 + 0.0015 * i) / (W * W * L) for i in range(61)]
        c = max(adaylar, key=lambda c: coz(c).get("ix", 0))
        g = coz(c)
        n = np.loadtxt(gur)
    n = n[np.isfinite(n[:, 1])]
    # ADC'nin örnekleme hızı 365.6 kHz: katlanıp taşıyıcının üstüne düşen bütün gürültü kopyalarını topla
    kopya = [abs(m * FS + s * (F - FS)) for m in range(14) for s in (1, -1)]
    top = math.sqrt(sum(np.interp(a, n[:, 0], n[:, 1]) ** 2 for a in kopya if 1e5 < a < 5e6))
    hi = g["hi"] / g["ix"]
    print(
        f"{ad}: C = {c * 1e12:4.0f} pF   anten {g['m']:.1f} kat   giriş/anten {g['ix'] / g['m']:.2f}   "
        f"düşük kazanç {g['lo'] / g['ix']:.2f}   yüksek {hi:.1f}   katlanmış gürültü {top / hi * 1e9:.1f} nV/rtHz"
    )


if __name__ == "__main__":
    calistir("X", 54e-6, 60, "47p", 0.03)
    calistir("Y", 173e-6, 60, "1n")
    calistir("Z", 111e-6, 60, "1n")
