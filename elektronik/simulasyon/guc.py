"""Güç bütçesi: yayında, aramada ve kapalıyken çekilen akım, buna göre pil ömrü.

Akımlar veri sayfalarındaki TİPİK değerler, süre oranları yazılımın simülasyonundan (make -C yazilim test, 1c).
Verici darbesinin akımını ngspice hesaplar. Hiçbiri ölçülmedi: ilk kartta ampermetreyle düzelt.
"""

import math
import re
import subprocess
import tempfile

from verici import F, L, SURUCU

V3 = 3.3
Q = 60  # X anteni, tahmin


def verici_akimi(c=1 / ((2 * math.pi * F) ** 2 * L), n=30):  # rezonansta, verici.py'nin bulduğu darbe genişliği
    """yayın sürerken 74AC04'ün beslemeden çektiği ortalama akım (A).  Sürücü 3.3 V ya da 0 V'a 2 ohm'la bağlı."""
    s = f"""guc
VP p 0 PULSE(0 1 0 2n 2n {n / 170e6} {1 / F})
VDD vdd 0 {V3}
S1 vdd drv p 0 AC
S2 drv 0 p 0 KA
.model AC SW(VT=0.5 RON={SURUCU} ROFF=1e6)
.model KA SW(VT=0.5 RON=1e6 ROFF={SURUCU})
L1 drv a {L}
Rl a mx {2 * math.pi * F * L / Q}
C1 mx 0 {c}
.tran 5n 400u 300u 5n
.meas tran i AVG i(VDD) from=300u to=400u
.end
"""
    with tempfile.NamedTemporaryFile("w", suffix=".cir") as f:
        f.write(s)
        f.flush()
        o = subprocess.run(["ngspice", "-b", f.name], capture_output=True, text=True).stdout
    return -float(re.search(r"^i\s*=\s*([-\d.e+]+)", o, re.M).group(1))


# ---- akımlar (mA)
YUKSELTEC = 6 * 4.6  # OPA2365, kat başına 4.6 mA tipik
UYKU_24 = 1.15  # STM32G431, 24 MHz, uyku, tipik 25 °C
UYKU_170 = 7.4  # 170 MHz, uyku
KOS_170 = 25.0  # 170 MHz, çalışıyor
ADC = 3.0  # iki ADC birden, tahmin
CEVRE_24, CEVRE_170 = 0.4, 3.0  # açık kalan çevre birimleri, tahmin
LED = (3.3 - 2.0) / 1.0  # 1 kohm
IMU_IVME, IMU_IKISI = 0.05, 0.45  # LSM6DS3TR-C, düşük güçte 104 Hz, yaklaşık
SABIT = 2 * 0.055 + 0.022 + 0.016 + 0.01  # iki regülatör, pil bölücüsü, VMID, ekran uykuda + sensör
EKRAN = 12.0  # yazı ekranı, yaklaşık


def yayin(yeni=True):
    d = 0.10  # darbenin zamandaki payı
    tx = verici_akimi() * 1e3
    if yeni:  # kart 2 ve 3
        k = {
            "işlemci, darbe arası (24 MHz)": (1 - d) * (UYKU_24 + CEVRE_24),
            "işlemci, darbe sırasında (170 MHz)": d * (UYKU_170 + 0.2 * (KOS_170 - UYKU_170) + CEVRE_170),
            "ADC": 0.05 * ADC,
            "yükselteçler": 0.0,
        }
    else:  # kart sürüm 1, yazılım 0.1.0: yükselteçler ve ADC hep açık, saat hep 170 MHz
        k = {
            "işlemci (170 MHz)": UYKU_170 + 0.2 * (KOS_170 - UYKU_170) + CEVRE_170,
            "ADC": ADC,
            "yükselteçler": YUKSELTEC,
        }
    k["verici"] = d * tx
    k["LED"] = (0.05 if yeni else d) * LED
    k["hareket sensörü"] = IMU_IVME
    k["sabit (regülatör, bölücüler)"] = SABIT + (0 if yeni else 0.149)
    return k


def arama():
    return {
        "işlemci": KOS_170 + CEVRE_170,  # 0.3.0'dan beri dinlerken hiç uyumuyor (donanim.c, "sessiz dinleme")
        "ADC": ADC,
        "yükselteçler": YUKSELTEC,
        "ekran": EKRAN,
        "hareket sensörü": IMU_IKISI,
        "sabit": SABIT + 0.033,
    }


# ---- pil: 3 AA seri, kapasite tek pilinki (mAh). Soğuk değerleri temkinli seçildi.
PIL = {
    "lityum AA, +20 °C": 3000,
    "lityum AA, -20 °C": 2500,
    "alkalin AA, +20 °C": 2000,
    "alkalin AA, -20 °C": 250,
}

if __name__ == "__main__":
    sure = {}
    for ad, k in (("YAYIN, kart 1", yayin(False)), ("YAYIN, kart 3", yayin()), ("ARA", arama())):
        t = sum(k.values())
        sure[ad] = t
        print(f"{ad}: {t:.1f} mA")
        for a, v in k.items():
            print(f"    {a:36s} {v:6.2f}")
    print(f"\n{'':22s}" + "".join(f"{a:>16s}" for a in sure))
    for p, c in PIL.items():
        print(f"{p:22s}" + "".join(f"{c / i:9.0f} saat  " for i in sure.values()))
    en_cok = PIL["lityum AA, -20 °C"] / 72
    print(f"\n-20 °C'de lityumla 3 gün için sınır: {en_cok:.0f} mA.  Bütçe {sure['YAYIN, kart 3']:.1f} mA, yani {en_cok / sure['YAYIN, kart 3']:.1f} kat pay var")
