"""5 metredeki beklenen gerilim: ayarlar.h içindeki KAL_X, KAL_Y, KAL_Z."""

import math

W = 2 * math.pi * 170e6 / 372
MU0 = 4e-7 * math.pi
H = 0.009 / (2 * math.pi * 5**3)  # TX_MOMENT = 0.009 A·m², karşılıklı duruş

# eksen: etkin alan (anten.py), devredeki Q (tahmin), kuplaj kondansatörü ve anahtar kaybı (alici.py)
for ad, alan, q, k in (("X", 0.0926, 42, 0.76 * 0.95), ("Y", 0.0893, 50, 0.97), ("Z", 0.0464, 50, 0.97)):
    print(f"KAL_{ad} = {W * MU0 * alan * H * q * k * 1e6:.0f} uV")
