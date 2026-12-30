"""Fabrikanın (LCSC / JLCPCB) kütüphanesinde parçalar 0 derecede nasıl duruyor.  uretim_dosyalari.py dizgi açılarını buradan hesaplar.

Fabrika parçayı kendi çizimine göre döndürür ve o çizim kılıfa değil parçaya bağlıdır: SOT-23-6'ların kiminde 1. bacak sağ altta,
kiminde sol altta.  Bu yüzden her LCSC numarasının çizimine tek tek bakıldı (30 Aralık 2026):
    lcsc.com/product-image/<numara>.html -> Footprint        ya da  jlcpcb.com/partdetail/<numara>
Parça değiştirirsen yenisinin çizimindeki bacak yerlerini buraya yaz (mm, x sağa, y AŞAĞI artar, numaralar KiCad'deki gibi).
Yazmazsan ya da çizim karttaki ayak izine oturmazsa dosya üretimi durur.
"""

import math


def iki_sira(n, adim, aralik):  # 1. bacak sol altta: altta soldan sağa 1..n, üstte sağdan sola n+1..2n
    x = [(i - (n - 1) / 2) * adim for i in range(n)]
    return {str(i + 1): p for i, p in enumerate([(a, aralik / 2) for a in x] + [(-a, -aralik / 2) for a in x])}


def dort_kenar(n, adim, aralik):  # 1. bacak sol altta, saat yönünün tersine
    r, k, d = [], (n - 1) * adim / 2, aralik / 2
    for x, y, dx, dy in ((-k, d, 1, 0), (d, k, 0, -1), (k, -d, -1, 0), (-d, -k, 0, 1)):
        r += [(x + i * adim * dx, y + i * adim * dy) for i in range(n)]
    return {str(i + 1): p for i, p in enumerate(r)}


SOT23_6 = iki_sira(3, 0.95, 2.4)
SOT23 = {"1": (1.05, 0.95), "2": (1.05, -0.95), "3": (-1.05, 0)}  # 1. bacak sağ altta
DIYOT = {"1": (-1.65, 0), "2": (1.65, 0)}  # katot (1) solda

CIZIM = {
    "C529355": dort_kenar(12, 0.5, 8.4),  # STM32G431CBT6
    "C130011": iki_sira(4, 1.27, 5.2),  # OPA2365AIDR
    "C352940": iki_sira(7, 1.27, 5.2),  # SN74AC04DR
    "C51118": {k: SOT23_6[v] for k, v in (("1", "1"), ("2", "2"), ("3", "3"), ("4", "4"), ("5", "6"))},  # AP2112K-3.3
    "C7519": SOT23_6,  # USBLC6-2SC6
    "C967633": {  # LSM6DS3TR-C: 1. bacak sol üstte
        **{str(i + 1): (-1.17, (i - 1.5) * 0.5) for i in range(4)},
        **{str(i + 5): ((i - 1) * 0.5, 0.92) for i in range(3)},
        **{str(i + 8): (1.17, (1.5 - i) * 0.5) for i in range(4)},
        **{str(i + 12): ((1 - i) * 0.5, -0.92) for i in range(3)},
    },
    "C15127": SOT23,  # AO3401A
    "C20917": SOT23,  # AO3400A
    "C52895": SOT23,  # BSS138
    "C2500": SOT23,  # BAV99
    "C266120": SOT23,  # DRV5032AJDBZR
    "C8598": DIYOT,  # B5819W
    "C2286": {"1": (-0.75, 0), "2": (0.75, 0)},  # LED, katot solda (fabrikanın çiziminde numaralar ters: 2 = K)
    "C700764": {"1": (-1.1, 0.85), "2": (1.1, 0.85), "3": (1.1, -0.85), "4": (-1.1, -0.85)},  # kristal
    "C165948": {  # USB-C: bacaklar üstte, ağzı aşağıda.  Çizimin ortası KiCad'inkinden 1,57 mm yukarıda
        k: (x, -2.47) for k, x in (("B8", -1.75), ("A5", -1.25), ("B7", -0.75), ("A6", -0.25), ("A7", 0.25), ("B6", 0.75), ("A8", 1.25), ("B5", 1.75))
    },
    "C474881": {"1": (-2.5, 0), "2": (2.5, 0)},  # KF301-5.0-2P: telin girdiği ağız AŞAĞIDA
    "C2718488": {str(i + 1): ((i - 1.5) * 2.54, 0) for i in range(4)},  # ekran soketi, yatay
    "C318884": None,  # tuş: yatay çizilmiş, iki yöne de simetrik
    "C94599": None,  # buzzer: çapraz pedler aynı telde, yönü fark etmez
}


def otur(lcsc, ped):
    """ped: {numara: [(x, y), ...]} KiCad ayak izinin kendi ekseninde.  Dönüş: açıya eklenecek derece, çizimin ortasının KiCad orijinine göre yeri"""
    if lcsc not in CIZIM:
        raise ValueError("fabrikanın çizimindeki bacak yerleri dizgici.py'de yok")
    c = CIZIM[lcsc]
    if c is None:
        return 0, (0.0, 0.0)
    if set(c) - set(ped):
        raise ValueError(f"çizimdeki {sorted(set(c) - set(ped))} numaralı bacak kartta yok")
    k = {n: ped[n][0] for n in c}  # çizimi olan parçalarda her numaradan tek ped var
    ort = lambda d: (sum(p[0] for p in d.values()) / len(d), sum(p[1] for p in d.values()) / len(d))
    s = []
    for aci in (0, 90, 180, 270):
        co, si = round(math.cos(math.radians(aci))), round(math.sin(math.radians(aci)))
        d = {n: (x * co + y * si, y * co - x * si) for n, (x, y) in c.items()}  # saatin tersine (y aşağı)
        (kx, ky), (dx, dy) = ort(k), ort(d)
        s.append((max(math.dist((k[n][0] - kx, k[n][1] - ky), (d[n][0] - dx, d[n][1] - dy)) for n in c), aci, (kx - dx, ky - dy)))
    s.sort()
    if s[0][0] > 0.6 or s[1][0] < s[0][0] + 0.5:
        raise ValueError(f"çizim ayak izine oturmuyor (en uzak bacak {s[0][0]:.2f} mm)")
    return s[0][1], s[0][2]
