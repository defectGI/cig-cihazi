"""Kutu denetimi. Bir şey tutmazsa çıkış kodu 1.

1) parçalar geçerli katı mı         3) yan kol: üç konum, kilit, dönüş yokuşu
2) birbirine giriyor mu             4) pil kapağının mandalları
                                    5) kapalı kutuya, bir de pil kapağı açıkken su giriyor mu (geometrik, contanın gerçek ezilmesi hesapta yok)
"""

import itertools
import math
import sys

import cv2
import numpy as np
import trimesh
from scipy import ndimage

from kutu import *

hata = []


def hacim(s):
    return sum(k.Volume() for k in s.solids().vals())


def bak(kosul, mesaj):
    print(("  tamam  " if kosul else "  HATA   ") + mesaj)
    if not kosul:
        hata.append(mesaj)


# Kart modeli köşeleri düz bir kutu; gerçek kartın köşesi 2 mm yuvarlak olduğu için bu 0.23 mm3 gerçek değil.
KABUL = {("govde", "pcb"): 0.3}


def kati():
    print("1) katılar")
    for ad, p in PARCA.items():
        bak(p.val().isValid() and p.solids().size() == 1, ad)


def cakisma():
    print("2) çakışma")
    hepsi = {**PARCA, **{k: v for k, v in D.items() if k != "sargi"}}
    bulunan = {(a, b): hacim(hepsi[a].intersect(hepsi[b])) for a, b in itertools.combinations(hepsi, 2)}
    kotu = {k: round(v, 2) for k, v in bulunan.items() if v > KABUL.get(k, 0.01)}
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
ADIM, ALT, UST = 0.4, (-18, -14, -14), (94, 142, 46)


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
        "USB fitili": yhalka(ux, uz - 0.2, 18.0, 12.4, 4.5, FG, YY0 - 0.02, YY0 + FD + 0.01),
    }
    takili = {
        "gövde": govde,
        "kapak": kapak,
        "pil kapağı": pil,
        "USB kapağı": usbk,
        "film": box(FX0, FX1, FY0, FY1, IH + KT - 0.01, IH + KT + 0.6),
        "kapak membranı": cyl(VX, VY, IH - 0.6, IH + 0.01, 12.9),
        "oda membranı": cyl(WX, WY, BT + 1.59, BT + 2.2, 12.5),
        "kablo silikonu": xc(BX1 - 0.2, BX1 + 5.0, KBY, KBZ, 8.8),
        **fitil,
    }
    ic = [(40, 75, 34), (75, 60, 30), (30, 30, 25), (50, 112, 20), (31, 3, 24.3)]  # elektroniğin olduğu yer
    oda = [(30, 30, 10), (5, 12, 15)]
    siz = lambda eksik, nokta: su_girer_mi([v for k, v in takili.items() if k not in eksik], nokta)
    bak(not any(siz((), ic + oda)), "her şey kapalı: içerisi de pil odası da kuru")
    r = siz(("pil kapağı", "pil fitili"), ic + oda)
    bak(all(r[len(ic) :]) and not any(r[: len(ic)]), "PİL KAPAĞI AÇIK, cihaz suyun içinde: oda doluyor, elektronik kuru")
    for eksik in ("film", "USB kapağı", "kapak membranı"):  # test gerçekten sızıntı yakalıyor mu
        bak(all(siz((eksik,), ic[:2])), f"{eksik} takılmazsa sızıyor (testin kendisi çalışıyor)")
    for eksik in ("oda membranı", "kablo silikonu"):
        bak(all(siz((eksik, "pil kapağı"), ic[:2])), f"{eksik} yoksa pil kapağı açıkken sızıyor (testin kendisi çalışıyor)")


if __name__ == "__main__":
    kati()
    cakisma()
    kol()
    mandallar()
    su()
    print(f"\n{len(hata)} hata" if hata else "\nTAMAM")
    sys.exit(1 if hata else 0)
