"""`sanal cihaz.bin devre.txt uret N tohum` çıktısının özeti:  python3 test/sanal/ozet.py uret.txt

Parantez içindeki sayı %95 güven alt sınırıdır (Wilson): 400'de 400 başarı "hiç bozulmaz" demek değil, "en az %99" demektir.
"""

import sys

AD = "tohum anten darbe p0 p1 hz h0 h1 ilk Lx Ly Lz kat gercek ekran ok bul kare ihlal T Q cok".split()
D = [dict(zip(AD, map(float, s.split()[1:]))) for f in sys.argv[1:] for s in open(f) if s.startswith("U ")]


def alt(k, n, z=1.96):
    p = k / n
    return (p + z * z / 2 / n - z * ((p * (1 - p) + z * z / 4 / n) / n) ** 0.5) / (1 + z * z / n)


def oran(ad, secilen, tamam):
    s = [d for d in D if secilen(d)]
    k = sum(map(tamam, s))
    if s:
        print(f"{ad:66s} {k:4d} / {len(s):<4d} %{100 * k / len(s):5.1f}   (en az %{100 * alt(k, len(s)):.1f})")


def dagilim(ad, x, birim):
    x = sorted(x)
    if x:
        print(f"{ad:66s} ortanca {x[len(x) // 2]:.1f}{birim}, %90'ı {x[int(len(x) * 0.9)]:.1f}{birim}, en çok {x[-1]:.1f}{birim}")


print(f"{len(D)} rastgele üretilmiş cihaz")
oran("üç anteni de açılışta kendisi ayarladı", lambda d: True, lambda d: d["anten"] == 1)
oran("ilk 7,5 saniyedeki bütün darbeler standarda uygun", lambda d: True,
     lambda d: d["darbe"] >= 3 and d["p0"] > 0.7 and d["p1"] < 1.3 and abs(d["hz"]) <= 80 and 0.5 <= d["h0"] and d["h1"] <= 2.23)
dagilim("  10 m'deki alan, hedef 1,43'ten sapma", [100 * max(abs(d["h0"] / 1.43 - 1), abs(d["h1"] / 1.43 - 1)) for d in D if d["darbe"]], "%")
yok, var = (lambda d: d["gercek"] == 0), (lambda d: d["gercek"] > 0)
oran("verici yokken 10 saniyede hiç cihaz göstermedi", yok, lambda d: d["kare"] == 0)
for a, b in ((0, 20), (20, 25), (25, 30), (30, 40)):
    oran(f"{a}-{b} m'dekini 10 saniyede gösterdi", lambda d: var(d) and a <= d["gercek"] < b, lambda d: d["bul"] >= 0)
oran("tek verici varken ikinci bir cihaz göstermedi", lambda d: var(d) and "cok" in d, lambda d: d["cok"] == 0)
g = [d for d in D if var(d) and d["bul"] >= 0 and d["ekran"] > 0]
dagilim("  bulma süresi", [d["bul"] for d in g], " s")
dagilim("  mesafe hatası", [100 * abs(d["ekran"] / d["gercek"] - 1) for d in g], "%")
dagilim("  ok hatası, 3 m'den uzakta", [d["ok"] for d in g if d["ok"] >= 0 and d["gercek"] > 3.2], "°")
oran("  ok hatası 20°'den az", lambda d: d in g and d["ok"] >= 0 and d["gercek"] > 3.2, lambda d: d["ok"] < 20)
oran("çipin kurallarına aykırı iş, sıfırlanma ya da kaçan paket yok", lambda d: True, lambda d: d["ihlal"] == 0)
