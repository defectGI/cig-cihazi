"""Yayın devresinin zaman simülasyonu (ngspice): anten gerilimi, akım, 10 metredeki alan ve parçaların gördüğü en yüksek gerilimler.

Devre: 74AC04 (2 ohm) -> X bobini -> ayar kondansatörleri ve anahtarları. Alıcı girişi, yayın izleme yolu ve Q2 de bağlı.
Kapalı anahtarın (BSS138) gövde diyotu eksi yarıda ilettiği için savağı 0 ile anten geriliminin iki katı arasında salınır.
"""

import math
import re
import subprocess
import tempfile

F = 170e6 / 372
L = 68.5e-6  # H, X bobini (anten_bagi.py)
ALAN = 0.1206  # m², X anteninin etkin alanı (anten_bagi.py)
HEDEF = 14.7  # V, yazılımın tuttuğu anten gerilimi (ayarlar.h, TX_GERILIM)
SURUCU = 2.0  # ohm, 6 paralel kapı
SABIT = 1000e-12  # C22
AYAR = [47e-12, 100e-12, 180e-12, 330e-12, 680e-12]  # C23-C27, kodun 1, 2, 4, 8, 16'lık basamakları


def calistir(kod, n, q, l=L):
    """kod: hangi anahtarlar açık, n: darbe genişliği (170 MHz saat darbesi), q: antenin Q'su. Dönüş: ölçülenler"""
    anahtar = "".join(f"CA{i} mx s{i} {c}\nMA{i} s{i} g{i} 0 0 NM W=1 L=1\nVG{i} g{i} 0 {3.3 if kod >> i & 1 else 0}\nDA{i} 0 s{i} DG\n" for i, c in enumerate(AYAR))
    kapali = [i for i in range(5) if not kod >> i & 1]
    olc = "".join(f".meas tran s{i}x MAX v(s{i}) FROM=20u TO=400u\n.meas tran s{i}n MIN v(s{i}) FROM=20u TO=400u\n" for i in kapali)
    s = f"""tx
VP p 0 PULSE(0 3.3 0 2n 2n {n / 170e6} {1 / F})
Rd p drv {SURUCU}
* Q2 (AO3400A) kapalı
Dq2 0 drv DQ
L1 drv a {l}
Rl a mx {2 * math.pi * F * l / q}
C22 mx 0 {SABIT}
{anahtar}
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
.model NM NMOS(LEVEL=1 VTO=1.3 KP=0.35 LAMBDA=0.01)
.model DG D(IS=1n RS=.4 N=1.3 CJO=45p VJ=.6 M=.33 TT=20n)
.model DQ D(IS=1n RS=.05 N=1.2 CJO=200p VJ=.6 M=.35 TT=10n)
.model DB D(IS=2.5n RS=.6 N=1.75 CJO=1.5p TT=4n)
.tran 20n 400u 0 20n uic
.meas tran vmx PP v(mx) FROM=300u TO=400u
.meas tran vtm PP v(tm) FROM=300u TO=400u
.meas tran vix MAX v(ix) FROM=300u TO=400u
.meas tran vin MIN v(ix) FROM=300u TO=400u
.meas tran il PP i(L1) FROM=300u TO=400u
{olc}.end
"""
    with tempfile.NamedTemporaryFile("w", suffix=".cir") as f:
        f.write(s)
        f.flush()
        o = subprocess.run(["ngspice", "-b", f.name], capture_output=True, text=True).stdout
    r = {k: float(v) for k, v in re.findall(r"^(vmx|vtm|vix|vin|il|s\d[xn])\s*=\s*([-\d.e+]+)", o, re.M)}
    r["savak"] = max((r.get(f"s{i}x", 0) for i in kapali), default=0)
    return r


def ayarla(q, volt, l=L):
    """Cihazın yaptığı gibi: en iyi kodu bul, sonra istenen gerilime getiren darbe genişliğini seç"""
    kod = max(range(32), key=lambda k: calistir(k, 6, q, l)["vmx"])
    a, b = 1, 80
    while b - a > 1:
        m = (a + b) // 2
        if calistir(kod, m, q, l)["vmx"] / 2 < volt:
            a = m
        else:
            b = m
    return kod, b


if __name__ == "__main__":
    print(f"X bobini {L * 1e6:.1f} uH, hedef {HEDEF} V")
    for q in (40, 60, 90):
        kod, n = ayarla(q, HEDEF)
        r = calistir(kod, n, q)
        i = r["il"] / 2
        print(
            f"Q {q}: kod {kod}, darbe {n:2d}/372: anten {r['vmx'] / 2:4.1f} V, {i * 1e3:3.0f} mA, 10 m'de {i * ALAN / (2 * math.pi * 1000) * 1e6:.2f} uA/m"
            f"   TXMON {r['vtm'] / 2:.2f} V   alıcı girişi {r['vin']:.2f}..{r['vix']:.2f} V   kapalı anahtar en çok {r['savak']:.0f} V (sınır 50)"
        )
    print("En kötü an (güç ayarlanırken gerilim bir an hedefin iki katına çıkabilir):")
    kod, n = ayarla(60, 2 * HEDEF)
    r = calistir(kod, n, 60)
    print(f"  darbe {n}: anten {r['vmx'] / 2:.1f} V, alıcı girişi {r['vin']:.2f}..{r['vix']:.2f} V, kapalı anahtar en çok {r['savak']:.0f} V")
