"""Yayın devresinin ngspice simülasyonu: darbe genişliği -> antendeki gerilim, akım ve 10 metredeki alan.

Devre: 74AC04 (2 ohm) -> X bobini -> ayar kondansatörü. Alıcı girişi ve yayın izleme yolu da bağlı.
"""

import math
import re
import subprocess
import tempfile

F = 170e6 / 372
L = 54e-6  # H, X bobini (anten.py)
Q = 80  # ferrit + tel, tahmin. Gerçek çubukla ölçülünce düzelt
SURUCU = 2.0  # ohm, 6 paralel kapı
ALAN = 0.0926  # m², X anteninin etkin alanı (anten.py)


def calistir(c, n):
    """c: toplam ayar kondansatörü (F), n: darbe genişliği (170 MHz saat darbesi). Dönüş: ölçülenler"""
    s = f"""tx
VP p 0 PULSE(0 3.3 0 2n 2n {n / 170e6} {1 / F})
Rd p drv {SURUCU}
L1 drv a {L}
Rl a mx {2 * math.pi * F * L / Q}
C1 mx 0 {c}
* alici girisi: C28, D4 (BAV99), R17
Cc mx ix 47p
D1 0 ix DB
D2 ix av DB
VA av 0 3.3
Rb ix vm 1meg
VM vm 0 1.65
Cin ix 0 8p
* yayin izleme: C19, C20, R14
C19 mx tm 10p
C20 tm 0 105p
R14 tm vm 100k
.model DB D(IS=2.5n RS=.6 N=1.75 CJO=1.5p TT=4n)
.tran 20n 400u 300u 20n
.meas tran vmx PP v(mx)
.meas tran vtm PP v(tm)
.meas tran vix MAX v(ix)
.meas tran vin MIN v(ix)
.meas tran il PP i(L1)
.end
"""
    with tempfile.NamedTemporaryFile("w", suffix=".cir") as f:
        f.write(s)
        f.flush()
        o = subprocess.run(["ngspice", "-b", f.name], capture_output=True, text=True).stdout
    return {k: float(v) for k, v in re.findall(r"^(vmx|vtm|vix|vin|il)\s*=\s*([-\d.e+]+)", o, re.M)}


if __name__ == "__main__":
    c = max((x * 1e-12 for x in range(2050, 2350, 25)), key=lambda c: calistir(c, 3)["il"])
    print(f"yayın rezonansı: {c * 1e12:.0f} pF  (sadece L'den hesap: {1e12 / ((2 * math.pi * F) ** 2 * L):.0f} pF)")
    for n in (3, 8, 14, 20, 27, 30, 40):
        r = calistir(c, n)
        i = r["il"] / 2
        print(
            f"darbe {n:2d}: anten {r['vmx'] / 2:4.1f} V, {i * 1e3:3.0f} mA   TXMON {r['vtm'] / 2:.2f} V   alıcı girişi {r['vin']:.2f}..{r['vix']:.2f} V"
            f"   moment {i * ALAN * 1e3:4.1f} mA.m2   10 m'de {i * ALAN / (2 * math.pi * 1000) * 1e6:.2f} uA/m"
        )
