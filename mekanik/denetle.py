"""Kutu denetimi. Bir şey tutmazsa çıkış kodu 1.

1) parçalar geçerli katı mı         3) yan kol: üç konum, kilit, dönüş yokuşu
2) birbirine giriyor mu             4) pil kapağının mandalları
5) kapalı kutuya, bir de pil kapağı açıkken su giriyor mu (geometrik, contanın gerçek ezilmesi hesapta yok)
6) antenler birbirine ve metale yeterince uzak mı (elektronik/simulasyon/yakinlik.py)
7) montaj: her şey üstten düz inip yerine oturuyor mu, yanlış parça yanlış yere girebiliyor mu, tek boy vida her deliğe uyuyor mu
"""

import itertools
import math
import sys
from pathlib import Path

import cv2
import numpy as np
import trimesh
from scipy import ndimage

sys.path.insert(0, str(Path(__file__).parents[1] / "elektronik" / "simulasyon"))
import kutu
import yakinlik
from kutu import *

hata = []
kapak = kapak_yazisiz  # yazılar sadece dış yüzden 0,4-0,7 mm eksiltir, çakışma sonucunu değiştirmez


def hacim(s):
    return sum(k.Volume() for k in s.solids().vals())


def bak(kosul, mesaj):
    print(("  tamam  " if kosul else "  HATA   ") + mesaj)
    if not kosul:
        hata.append(mesaj)


def kati():
    print("1) katılar")
    for ad, p in PARCA.items():
        bak(p.val().isValid() and p.solids().size() == 1, ad)


def cakisma():
    print("2) çakışma")
    hepsi = {**PARCA, "kapak": kapak, **{k: v for k, v in D.items() if k != "sargi"}}
    bulunan = {(a, b): hacim(hepsi[a].intersect(hepsi[b])) for a, b in itertools.combinations(hepsi, 2)}
    kotu = {k: round(v, 2) for k, v in bulunan.items() if v > 0.01}
    bak(not kotu, f"{len(bulunan)} çift denendi" + (f", çakışan: {kotu}" if kotu else ", çakışan yok"))


don = lambda s, a: s.rotate((0, DY, DZ), (-1, DY, DZ), a)  # yan kolu çevir
cek = lambda s, k: s.translate((-k, 0, 0))  # yan kolu dışarı çek


def kol():
    print("3) yan kol ve kilidi")
    digerleri = (govde, kapak, pil, usbk, kpk)
    v_ = lambda a, k: sum(hacim(cek(don(PARCA["yan-kol"], a), k).intersect(p)) for p in digerleri)
    for ad, aci in (("OFF", 90), ("YAYIN", 0), ("ARA", -90)):
        bak(v_(aci, 0) < 0.01, f"{ad}: kol yerinde, sürtünme {v_(aci, 0):.2f} mm3")
    for aci in (12, -12, 20, -20):
        bak(v_(aci, 0) > 1, f"kilitliyken {aci} derece dönmüyor: tırnak {v_(aci, 0):.1f} mm3 karşı koyuyor")
    kotu = [a for a in range(-90, 91, 6) if v_(a, 1.9) > 0.01]
    bak(not kotu, "1.9 mm dışarı çekilince baştan sona serbest dönüyor" + (f", takıldığı açılar {kotu}" if kotu else ""))
    kalkma = []  # OFF'tan YAYIN'a dönerken kol kendiliğinden ne kadar kalkıyor
    for a in range(90, -1, -5):
        kalkma.append(next(k / 10 for k in range(0, 24) if v_(a, k / 10) < 0.02))
    adim = max(b - a for a, b in zip(kalkma, kalkma[1:]))
    bak(
        max(kalkma) <= 2.0 and adim <= 0.6 and kalkma[-1] == 0,
        f"YAYIN'a dönüş çekmeden: yokuş en çok {max(kalkma)} mm, bir seferde en çok {adim:.1f} mm, sonunda yuvaya düşüyor",
    )


def mandallar():
    print("4) pil kapağı mandalları")
    for no in (1, 2):
        m, (x, y) = PARCA[f"mandal{no}"], LV[no - 1]
        cevir = lambda a: m.rotate((x, y, 0), (x, y, 1), a)
        v = {a: hacim(cevir(a).intersect(pil)) for a in (0, 20, 90)}
        bak(v[0] < 0.01 and v[90] < 0.01, f"mandal {no}: kapalıyken oturuyor, açıkken kapaktan ayrı")
        # 0.4 mm açıklık kadar kapağı bastırınca sırt oluktan çıkabilmeli
        v = max(hacim(cevir(a).intersect(pil.translate((0, 0, PA)))) for a in range(5, 90, 10))
        bak(v < 0.01, f"mandal {no}: kapağa {PA} mm bastırınca oluktan çıkıp dönüyor")
        bak(sum(hacim(cevir(a).intersect(govde)) for a in range(0, 181, 30)) < 0.01, f"mandal {no}: gövdeye çarpmadan dönüyor")
    # kapağın takılışı: kanca cebe girerken kapak önden açık durur
    v = [hacim(pil.translate((0, 1.0, 0)).rotate((0, BY0 + 1.0, 0), (1, BY0 + 1.0, 0), -a).intersect(govde)) for a in (4, 8)]
    bak(min(v) < 40, f"kapak önden aşağı eğikken kancası cebe giriyor (kalan sürtünme {min(v):.0f} mm3)")


# ---- su testi: kapalı kutuyu 0.4 mm'lik küplere böl, köşeden su doldur, içeri ulaşıyor mu bak
ADIM, ALT, UST = 0.4, (-18, -14, -14), (94, 146, 46)


def su_girer_mi(parcalar, noktalar):
    boy = [int((b - a) / ADIM) for a, b in zip(ALT, UST)]
    dolu = np.zeros(boy[::-1], np.uint8)
    aglar = []
    for p in parcalar:
        v = p.val() if p.size() == 1 else cq.Compound.makeCompound(p.vals())
        n, u = v.tessellate(0.05, 0.2)
        aglar.append(trimesh.Trimesh([(q.x, q.y, q.z) for q in n], u, process=True))
    for k in range(boy[2]):
        z = ALT[2] + (k + 0.5) * ADIM + 1e-3
        for m in aglar:
            if not m.bounds[0][2] < z < m.bounds[1][2]:
                continue
            c = trimesh.intersections.mesh_plane(m, (0, 0, 1), (0, 0, z))
            if len(c) == 0:
                continue
            kesit = np.zeros((boy[1], boy[0]), np.uint8)
            for d in trimesh.load_path(c[:, :, :2]).discrete:
                if len(d) > 3:
                    bir = np.zeros_like(kesit)
                    cv2.fillPoly(bir, [((d - np.array(ALT[:2])) / ADIM * 16 - 8).round().astype(np.int32)], 1, shift=4)
                    kesit ^= bir  # iç içe çizgilerde delikler boş kalsın
            dolu[k] |= kesit
    bolge, _ = ndimage.label(dolu == 0)
    yer = lambda q: bolge[tuple(int((q[i] - ALT[i]) / ADIM) for i in (2, 1, 0))]
    return [yer(q) == yer((-17, -13, -13)) for q in noktalar]


def su():
    print("5) su testi")
    fitil = {
        "kapak fitili": halka(KO, IW - KO, KO, IL - KO, 5.2, FG, IH - FD - 0.01, IH + 0.02),
        "pil fitili": halka(PK[0], PK[1], PK[2], PK[3], 3.0, PFG, PU - PFD - 0.01, -T + 0.02),
        "USB fitili": yhalka(ux, uz - 0.2, *UH, FG, YY0 - 0.02, YY0 + FD + 0.01),
    }
    takili = {
        "gövde": govde,
        "kapak": PARCA["kapak"],
        "pil kapağı": pil,
        "USB kapağı": usbk,
        "film": box(FX0, FX1, FY0, FY1, IH + KT - 0.01, IH + KT + 0.6),
        "kapak membranı": cyl(VX, VY, IH - 0.6, IH + 0.01, 12.9),
        "oda membranı": cyl(WX, WY, BT + OD - 0.01, BT + OD + 0.6, 12.5),
        "kablo silikonu": xc(BX1 - 0.2, BX1 + 5.0, KBY, KBZ, 8.8),
        **fitil,
    }
    ic = [(40, 70, 34), (66, 60, 33), (30, 30, 25), (50, 118, 20), (31, 3, 24.3)]  # elektroniğin olduğu yer
    oda = [(30, 30, 10), (5, 12, 15)]
    siz = lambda eksik, nokta: su_girer_mi([v for k, v in takili.items() if k not in eksik], nokta)
    bak(not any(siz((), ic + oda)), "her şey kapalı: içerisi de pil odası da kuru")
    r = siz(("pil kapağı", "pil fitili"), ic + oda)
    bak(all(r[len(ic) :]) and not any(r[: len(ic)]), "PİL KAPAĞI AÇIK, cihaz suyun içinde: oda doluyor, elektronik kuru")
    for eksik in ("film", "USB kapağı", "kapak membranı"):  # test gerçekten sızıntı yakalıyor mu
        bak(all(siz((eksik,), ic[:2])), f"{eksik} takılmazsa sızıyor (testin kendisi çalışıyor)")
    for eksik in ("oda membranı", "kablo silikonu"):
        bak(all(siz((eksik, "pil kapağı"), ic[:2])), f"{eksik} yoksa pil kapağı açıkken sızıyor (testin kendisi çalışıyor)")


def anten():
    print("6) antenlerin birbirine ve metale uzaklığı")
    L, R, A = yakinlik.coz(*yakinlik.kutudan(kutu))
    k, q = yakinlik.ozet(L, R)
    bak(max(abs(v) for v in k.values()) < 0.006, "kuplaj " + "  ".join(f"{a[0]}-{a[1]} {v:+.4f}" for a, v in k.items()) + "  (sınır 0,006)")
    bak(min(q) > 80, "metalin yaptığı kaybın izin verdiği Q: " + ", ".join(f"{x:.0f}" for x in q) + "  (sınır 80)")
    v = yakinlik.gelen(L, R, A)
    ana = (1, 0, 2)  # X anteni y yönünü, Y anteni x yönünü, Z anteni z yönünü dinler
    oran = [v[i][ana[i]] / max(v[i][j] for j in range(3) if j != ana[i]) for i in range(3)]
    bak(min(oran) > 3, "her anten kendi yönünü ötekilerden en az " + f"{min(oran):.1f} kat güçlü duyuyor  (sınır 3)")


def montaj():
    print("7) montaj")
    grup = {
        "X anteni": ("ferritX", "makaraX"),
        "Y anteni": ("ferritY", "makaraY"),
        "Z anteni": ("ferritZ", "makaraZ"),
        "kart": ("pcb", "klemens", "usb", "anahtar", "buzzer", "bacaklar"),
    }
    hepsi = {**PARCA, **D}
    for ad, l in grup.items():
        v = max(hacim(hepsi[p].translate((0, 0, z)).intersect(govde)) for p in l for z in (0.3, 1, 2, 3, 5, 8, 12, 16, 20, 26, 32, 38))
        bak(v < 0.01, f"{ad}: üstten düz inip yerine oturuyor")
    tas = lambda p, a, b: p.translate(tuple(q - w for q, w in zip(b, a)))
    x, y, z = (XC, XM, XZ), (YM, YY, YZ), (ZX, ZY, ZZ + 15)
    cevir = lambda p, m: p.rotate(m, (m[0], m[1], m[2] + 1), 90)
    girmez = {
        "100 mm çubuk Y'nin yerine": tas(cevir(D["ferritX"], x), x, y),
        "Y makarası X'in yerine": tas(cevir(MY, y), y, x),
        "Z makarası Y'nin yerine": tas(MZ.rotate(z, (z[0], z[1] + 1, z[2]), 90), z, y),
        "Y anteni Z'nin yerine (kapak kapanmaz)": tas(D["ferritY"].rotate(y, (y[0], y[1] + 1, y[2]), 90), y, (ZX, ZY, ZZ + 25)),
    }
    for ad, p in girmez.items():
        v = hacim(p.intersect(govde)) + hacim(p.intersect(kapak))
        bak(v > 5, f"{ad} girmiyor ({v:.0f} mm3 çakışıyor)")
    # delik düzeni çevrilince ya da ters yüz edilince tutmamalı
    c = (PCBW / 2, PCBL / 2)
    delik = list(KART["delikler"].values())

    def kacma(donus, n):  # çevrilmiş düzende, bir vidanın en yakın deliğe uzaklığının en büyüğü
        return max(min(math.dist(donus(p), q) for q in n) for p in n)

    v = min(
        kacma(f, delik) for f in (lambda p: (2 * c[0] - p[0], 2 * c[1] - p[1]), lambda p: (2 * c[0] - p[0], p[1]), lambda p: (p[0], 2 * c[1] - p[1]))
    )
    bak(v > 3, f"kart ters ya da baş aşağı takılamıyor (delikler {v:.0f} mm kaçıyor)")
    v = kacma(lambda p: (IW - p[0], IL - p[1]), KV)
    bak(v > 3, f"kapak ters takılamıyor (vidalar {v:.0f} mm kaçıyor)")
    # tek boy: M3x12 her yerde.  (baş yüzeyinden deliğin dibine kalan yol)
    for ad, yol in (("kapak", KT - 1.2 + 11.5), ("mandal", -T - (MB + 3.2) + 5.2 + T), ("yan kol", 1.2 + (DX - 0.4) - GU)):
        bak(yol >= 12.2, f"M3 x 12 {ad} deliğinin dibine dayanmıyor ({yol:.1f} mm)")
        bak(yol <= 16, f"M3 x 12 {ad} deliğinde yeterince diş tutuyor")


if __name__ == "__main__":
    kati()
    cakisma()
    kol()
    mandallar()
    su()
    anten()
    montaj()
    print(f"\n{len(hata)} hata" if hata else "\nTAMAM")
    sys.exit(1 if hata else 0)
