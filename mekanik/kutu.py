"""Kutunun bütün parçaları (CadQuery). Tek kaynak burası: STL ve STEP bundan üretilir.

Eksenler: x genişlik (sol duvar = yan kol), y arkadan (USB) öne (antenler), z yukarı.
          Orijin iç hacmin sol-arka-alt köşesi. Birim mm.
PARCA: basılacak parçalar.   D: kart, pil, ferrit gibi içeridekiler (çakışma denetimi ve resim için).

Bir ölçüyü değiştirince:  make -C mekanik     (denetler, sonra stl/ ve step/ dosyalarını yeniler)
"""

import itertools
import json
import math
import re
from pathlib import Path

import cadquery as cq

# Karttaki parçaların yeri KiCad'den gelir, burada elle yazılmaz:  make -C elektronik konum
KART = json.loads((Path(__file__).parent / "kart_konumlari.json").read_text(encoding="utf-8"))

# ---- iç hacim. x: genişlik, y: arkadan (USB) öne (antenler), z: yukarı.  İç köşe (0,0,0), iç taban z=0
IW, IL, IH = 79.0, 128.0, 38.0
T = 2.0  # 0,4 mm uçla 4-5 duvar: baştan sona dolu basılır, arada dolgu kalmaz
R = 5.0
PX, PY, PZ = 0.5, 0.5, 21.0  # kartın sol-arka köşesi ve alt yüzü
PCBW, PCBL, PCBT = KART["boyut"]


def kx(x):
    return PX + x


def ky(y):
    return PY + PCBL - y  # kart çizimindeki y (önden) -> kutu y (arkadan)


PT = PZ + PCBT
box = lambda x0, x1, y0, y1, z0, z1: cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))
cyl = lambda x, y, z0, z1, d: cq.Workplane("XY").circle(d / 2).extrude(z1 - z0).translate((x, y, z0))
# ---- sızdırmazlık ölçüleri
F = 3.4  # kapak oturma yüzeyinin duvardan dışarı taşması
FZ = IH - 3.4 - F  # oturma yüzeyinin altındaki 45 derecelik pahın başladığı yükseklik
KO = -2.6  # fitil kanalının orta çizgisi (iç duvardan dışarı)
FC, FG, FD = 3.0, 3.3, 2.1  # silikon SÜNGER fitil çapı, kanal genişliği, kanal derinliği -> 0.9 mm (%30) ezilir. Üç kapakta da aynı fitil
KT = 2.6  # kapak kenarının kalınlığı


def halka(x0, x1, y0, y1, r, w, z0, z1):  # köşeleri yuvarlak kapalı kanal
    a = box(x0 - w / 2, x1 + w / 2, y0 - w / 2, y1 + w / 2, z0, z1).edges("|Z").fillet(r + w / 2)
    return a.cut(box(x0 + w / 2, x1 - w / 2, y0 + w / 2, y1 - w / 2, z0 - 1, z1 + 1).edges("|Z").fillet(max(r - w / 2, 0.3)))


# ---- antenlerin yeri. Rastgele değil: birbirlerini etkilememeleri için (elektronik/simulasyon/yakinlik.py, denetle.py bölüm 6)
#   Y, X'in tam ortasının hizasında: X'in iki yarısı Y'yi eşit ve ters etkiler, toplam sıfır.   Z, Y'nin tam ortasının hizasında.
XC, XZ, X0 = 71.1, 22.0, 27.4  # X çubuğu (100 mm, y boyunca): ekseni ve arka ucu
YY, YZ, Y0 = 78.0, 7.8, 6.0  # Y çubuğu (50 mm, x boyunca): ekseni ve sol ucu
ZX, ZY, ZZ = 31.0, 97.0, 7.0  # Z çubuğu (30 mm, dik): ekseni ve alt ucu
X1, Y1 = X0 + 100, Y0 + 50
XM, YM = (X0 + X1) / 2, (Y0 + Y1) / 2  # bobinlerin ortası = çubuğun ortası
SAR = {"X": (25, 12.9), "Y": (62, 31.6), "Z": (52, 26.6)}  # sarım, flanş arası (mm): 0.5 mm dış çaplı tel + küçük pay
MF = 1.6  # makara flanşının kalınlığı
XB, YB = SAR["X"][1] / 2 + MF, SAR["Y"][1] / 2 + MF  # makaraların yarı boyu


# ================= GÖVDE
PAH_ON, PAH_SAG = 18.0, 12.0  # alt kenarlarda boş kalan köşeler 45 derece kesik: hafifletir, desteksiz basılır


def pahla(s, t):
    """gövdenin dışını (t = 0) ya da içini (t = T) alttaki iki kenardan 45 derece keser; duvar her yerde T kalır"""
    k = t * math.sqrt(2)
    a = IL + 2 * T - PAH_ON - k  # y - z = a
    b = IW + 2 * T - PAH_SAG - k  # x - z = b
    s = s.cut(cq.Workplane("YZ").workplane(offset=-30).polyline([(a - 30, -30), (a + 60, 60), (a + 60, -30)]).close().extrude(150))
    return s.cut(cq.Workplane("XZ").workplane(offset=30).polyline([(b - 30, -30), (b + 60, 60), (b + 60, -30)]).close().extrude(-200))


DIS = pahla(box(-T, IW + T, -T, IL + T, -T, IH).edges("|Z").fillet(R), 0)
g = DIS
fl = box(-T - F, IW + T + F, -T - F, IL + T + F, FZ, IH).edges("|Z").fillet(R + F).faces("<Z").edges().chamfer(F - 0.01)  # 45 derece: desteksiz
g = g.union(fl)
# kapak vidaları: hepsi fitilin DIŞINDA, vida deliğinden su girse de kutunun içine ulaşmaz.  M3x12, 11 mm kör delik
KV = [(-6.7, 64), (IW + 6.7, 64), (56.0, -6.7), (IW / 2, IL + 6.7), (-3.9, -3.9), (IW + 3.9, IL + 3.9), (IW + 3.9, -3.9), (-3.9, IL + 3.9)]
KR = 3.8  # vida kulağının yarıçapı.  KV sıkma sırasıdır; numaralar kapağın üstünde de yazar


def kulak(x, y, z0, z1, r=KR):
    k = cyl(x, y, z0, z1, 2 * r)
    hx = min(max(x, 1.2), IW - 1.2)
    hy = min(max(y, 1.2), IL - 1.2)
    L = math.hypot(hx - x, hy - y) + r - 0.8
    return k.union(cq.Workplane("XY").workplane(offset=z0 - L).center(hx, hy).circle(0.8).workplane(offset=L).center(x - hx, y - hy).circle(r).loft())


for x, y in KV:
    g = g.union(kulak(x, y, IH - 12.5, IH))
# USB çıkıntısı (arka duvar)
ux = kx(KART["J1"][0])
uz = PT + 1.65
YY0 = -5.4  # USB kapağının oturduğu yüz
ped = (
    cq.Workplane("YZ")
    .workplane(offset=ux - 17)
    .polyline([(-T + 0.5, uz - 9.8 - 4.2), (YY0, uz - 9.8), (YY0, uz + 9.4), (-T + 0.5, uz + 9.4)])
    .close()
    .extrude(34)
)
g = g.union(ped)
g = g.cut(pahla(box(0, IW, 0, IL, 0, IH + 1).edges("|Z").fillet(R - T), T))
g = g.cut(halka(KO, IW - KO, KO, IL - KO, 5.2, FG, IH - FD, IH + 1))  # kapak fitili kanalı
for x, y in KV:
    g = g.cut(cyl(x, y, IH - 11.5, IH + 1, 2.6))
KD = list(KART["delikler"].values())  # kart vidaları (M2.5x6)
# ---- pil odası: kendi duvarları ve tavanı var. Kapağı kar altında açılsa bile kar ve su karta geçemez.  Pil yatağı en çok 61 x 48 x 17
BX0, BX1, BY0, BY1 = 0.0, 61.2, 8.2, 58.4  # sol duvarı kutunun kendi duvarı: pil X anteninden olabildiğince uzak
OD = 1.2  # odanın iç duvarları ve tavanı
BT = 17.6  # tavanın alt yüzü; üstü BT + OD, kartın altında 2.2 mm kalır (soket bacakları oraya sığar)
ODA = box(BX0, BX1, BY0, BY1, -T - 1, BT)
g = g.union(box(0, BX1 + OD, BY0 - OD, BY1 + OD, 0, BT + OD))
for x, y in KD:  # kart direkleri yerden değil odanın duvarından çıkar: altları 45 derece
    x, y, dv = kx(x), ky(y), (BY0 - 0.6 if ky(y) < 30 else BY1 + 0.6)
    n = abs(y - dv) + 2.4
    g = g.union(cyl(x, y, PZ - 9.5, PZ, 6.2)).union(
        cq.Workplane("XY").workplane(offset=PZ - 9.5 - n).center(x, dv).circle(0.7).workplane(offset=n).center(0, y - dv).circle(3.1).loft()
    )
g = g.union(box(28.0, 54.0, BY0 - 4.4, BY0, 0, 4.6))  # kapağın kancası bunun içindeki cebe girer
# pil kablosu: odanın sağ duvarında iki dar delik ve dışında bir çanak. Kablo geçince çanak silikonla doldurulur
KBY, KBZ = 10.5, 13.0
xc = lambda x0, x1, y, z, d: cq.Workplane("YZ").workplane(offset=x0).center(y, z).circle(d / 2).extrude(x1 - x0)
g = g.union(xc(BX1 + OD - 0.6, BX1 + 4.6, KBY, KBZ, 10.6)).cut(xc(BX1 + OD, BX1 + 6.0, KBY, KBZ, 8.6))
# pil kapağının oturduğu düz taban: sol duvardan dışarı taşar (fitile yer açmak için)
g = g.union(
    cq.Workplane("XZ").workplane(offset=-66.4).polyline([(-6.7, -T), (0.5, -T), (0.5, 1.4), (-T, 1.4), (-6.7, -1.0)]).close().extrude(66.4 + 0.6)
)
LV = [(-0.5, 74.2), (60.7, 74.2)]  # pil kapağı mandallarının ekseni: kör delik, içeri açılmaz.  Y çubuğunun iki ucunun dışında
for x, y in LV:
    g = g.union(cyl(x, y, -T, 7.0, 7.6))


# ---- anten yatakları.  Her çubuk sadece kendi yerine sığar: X 100, Y 50 mm; makara da iki çıkıntının arasına oturur
def baski(s):  # x-z düzleminde çizilen parçayı y boyunca kaldır
    return lambda y0, y1: cq.Workplane("XZ").workplane(offset=-y1).polyline(s).close().extrude(y1 - y0)


CR = 5.2  # yatağın yarıçapı (çubuk Ø 10)
# X: sağ duvardan çıkan iki konsol, altları 45 derece.  Kablo bağı iki perdenin arasından, köprünün altından geçer
konsol = baski([(XC - 7.0, XZ + 2.5), (XC - 7.0, XZ - 3.0), (IW + 0.5, XZ - 3.0 - (IW + 0.5 - XC + 7.0)), (IW + 0.5, XZ + 2.5)])
for y in (XM - 34, XM + 34):
    k = konsol(y - 2.9, y - 1.7).union(konsol(y + 1.7, y + 2.9)).union(box(XC - 3.0, XC + 3.0, y - 2, y + 2, XZ - CR - 1.5, XZ - 3))
    k = k.cut(cq.Workplane("XZ").circle(CR).extrude(200, both=True).translate((XC, 0, XZ))).cut(box(XC - CR, XC + CR, y - 5, y + 5, XZ, XZ + 9))
    g = g.union(k.intersect(DIS))
dur = baski([(XC - 1.0, XZ + 3.0), (XC - 1.0, XZ - 3.0), (IW + 0.5, XZ - 3.0 - (IW + 0.5 - XC + 1.0)), (IW + 0.5, XZ + 3.0)])
g = g.union(dur(X0 - 1.9, X0 - 0.7).intersect(DIS))  # arka uç buraya, ön uç duvara dayanır
tut = baski([(IW - 2.6, XZ + 3.0), (IW - 2.6, XZ - 3.0), (IW + 0.5, XZ - 6.1), (IW + 0.5, XZ + 3.0)])
for y0 in (XM - XB - 0.3 - 1.4, XM + XB + 0.3):  # makaranın iki yanındaki çıkıntı: bobin çubuğun ortasında kalsın
    g = g.union(tut(y0, y0 + 1.4).intersect(DIS))
# Y: tabandan çıkan iki çift perde; içteki perdeler makaranın flanşlarına dayanır
for i in (-1, 1):
    a = YM + i * (YB + 0.3)
    k = (
        box(0, 1.2, YY - 7.6, YY + 7.6, -0.5, YZ + 2.5)
        .union(box(4.6, 5.8, YY - 7.6, YY + 7.6, -0.5, YZ + 2.5))
        .union(box(1, 5, YY - 3, YY + 3, 1.5, YZ - 3))
    )
    k = k if i > 0 else k.mirror("YZ")
    k = (
        k.translate((a, 0, 0))
        .cut(cq.Workplane("YZ").circle(CR).extrude(200, both=True).translate((0, YY, YZ)))
        .cut(box(a - 9, a + 9, YY - CR, YY + CR, YZ, YZ + 9))
    )
    g = g.union(k)
    u = YM + i * 25.7
    g = g.union(box(min(u, u + i * 1.2), max(u, u + i * 1.2), YY - 3.5, YY + 3.5, -0.5, YZ + 2.0))  # çubuğun ucu
# Z: makaranın kare tabanı dört köşeye oturur
for i, j in itertools.product((-1, 1), (-1, 1)):
    k = box(4.5, 10.4, 4.5, 10.4, -0.5, ZZ + 3.4).cut(box(0, 9.2, 0, 9.2, ZZ, ZZ + 9)).cut(box(0, 7.8, 0, 7.8, -1, ZZ + 9))
    k = k if i > 0 else k.mirror("YZ")
    k = k if j > 0 else k.mirror("XZ")
    g = g.union(k.translate((ZX, ZY, 0)))
# ---- ince duvarı sertleştiren kaburgalar: iç yüze paralel, KG kadar yüksek.  Sağda X çubuğuna yer kalsın diye daha alçak
KG, KE = 3.6, 2.0
IC = lambda p: pahla(box(p, IW - p, 0, IL - p, p, IH + 1), T + p)  # iç hacmin p kadar küçültülmüşü
for y in (87.4, 97.0, 109.0):  # taban ve iki duvar boyunca U
    k = box(-0.5, IW + 0.5, y, y + KE, -0.5, FZ - 0.5)
    k = k.cut(IC(KG).intersect(box(-1, IW - 2.2, 0, IL, -1, 60))).cut(IC(2.2))
    g = g.union(k.intersect(DIS))
for y in (12.0, 57.0):  # sağ duvar, pil odasının yanı
    g = g.union(box(IW - 2.2, IW + 0.5, y, y + KE, 0, FZ - 0.5).union(box(66, IW, y, y + KE, -0.5, 14)).cut(IC(2.2)).intersect(DIS))
# kablo bağı köprüsü (kabloları toplamak için)
g = g.union(box(8, 16, 91, 94.5, 0, 3.6).cut(box(10, 14, 90, 96, 0.8, 2.4)))


def kabart(t, x, y, s, z=0.0, h=0.6):  # tabandan yükselen yazı
    global g
    g = g.union(cq.Workplane("XY").text(t, s, h + 0.3, combine=False, font="Liberation Sans", kind="bold").translate((x, y, z - 0.3)))


kabart("X 100", 56.5, 104, 5.0)
kabart("Y 50", 64.2, 83, 4.0)
kabart("Z 30", 11.5, 104, 5.0)
# ---- askı kulpları (20 mm kayış). Öndeki, pahın altındaki boşlukta: boyu uzatmaz
KULP = [(58.0, -T - 8, -T + 1, -T - 5.4), (IW / 2, IL + T - PAH_ON - 1, IL + T - 5.5, IL + T - 9.7)]  # x, y0, y1, yarığın ortası
for x, y0, y1, yy in KULP:
    k = box(x - 13.6, x + 13.6, y0, y1, -T, 1.6).edges("|Z").fillet(2.5)
    g = g.union(k).cut(box(x - 10.75, x + 10.75, yy - 1.6, yy + 1.6, -T - 1, 3))
g = g.cut(pahla(box(20, 60, IL - 25, IL - 1, 0, 10), T).intersect(box(0, IW, 100, IL, 0, 10)))  # kulpun kutunun içine taşan ucu
# ================= KESİMLER
for x, y in KD:
    g = g.cut(cyl(kx(x), ky(y), PZ - 9, PZ + 1, 2.15))
for x, y in LV:
    g = g.cut(cyl(x, y, -T - 1, 5.2, 2.6))
g = g.cut(ODA).cut(box(29.5, 52.5, BY0 - 2.8, BY0 + 1, 0, 3.0))  # oda ve kanca cebi
for i in (-1, 1):
    g = g.cut(xc(BX1 - 1, BX1 + 2, KBY + i * 1.6, KBZ, 1.9))
# odanın havası içeriye, oradan kapaktaki membrandan dışarı: yükseklik değişince kapak zorlanmaz.  Üstüne ikinci membran yapışır
WX, WY = 48.0, 42.0
for i in range(3):
    g = g.cut(cyl(WX + 1.5 * math.cos(i * 2.0944), WY + 1.5 * math.sin(i * 2.0944), BT - 1, BT + 3, 1.4))
g = g.union(cyl(WX, WY, BT + OD - 0.1, BT + OD + 0.8, 15.0).cut(cyl(WX, WY, BT, BT + 3, 13.2)))  # membranı ortalayan halka
# USB-C: dışarıdan contalı kapakla kapanır.  Vida delikleri kör
g = g.cut(box(ux - 5.0, ux + 5.0, -T - 4, 1, uz - 2.1, uz + 2.1).edges("|Y").fillet(1.9)).cut(
    box(ux - 7, ux + 7, -T - 4, -1.1, uz - 4.2, uz + 4.2).edges("|Y").fillet(2)
)


def yhalka(cx, cz, w, h, r, gen, y0, y1):
    return (
        halka(cx - w / 2, cx + w / 2, cz - h / 2, cz + h / 2, r, gen, 0, abs(y1 - y0)).rotate((0, 0, 0), (1, 0, 0), 90).translate((0, max(y0, y1), 0))
    )


UH = (19.2, 13.6, 4.8)  # USB fitilinin orta çizgisi: en, boy, köşe
g = g.cut(yhalka(ux, uz - 0.2, *UH, FG, YY0 - 1, YY0 + FD))
UV = [(ux - 14.2, uz - 0.2), (ux + 14.2, uz - 0.2)]
for x, z in UV:
    g = g.cut(cq.Workplane("XZ").workplane(offset=-(YY0 + 4.6)).center(x, z).circle(1.05).extrude(8))
# ---- yan düğme (mıknatıslı kol). Duvarda delik YOK, sadece dıştan 0.8 mm inceltme
# kolun ekseni iki sensörün tam ortasında; mıknatısın yarıçapı aralarının yarısı. Böylece OFF ve ARA'da mıknatıs sensörün tam karşısına gelir
DY = (ky(KART["U10"][1]) + ky(KART["U11"][1])) / 2
DZ = PT + 0.6  # sensörün kart üstündeki yüksekliği
DR = abs(KART["U10"][1] - KART["U11"][1]) / 2
KOL_R = 14.2  # inceltilmiş dairenin yarıçapı: kolun iç kısmı burada döner
DX = -1.6  # inceltilmiş duvarın dış yüzü: mıknatısla sensör arasında 1.6 mm plastik kalır
g = g.cut(cq.Workplane("YZ").workplane(offset=DX - 20).center(DY, DZ).circle(KOL_R).extrude(20).intersect(box(-30, 0, -30, 60, 5, FZ - 0.1)))
yc = lambda x0, x1, y, z, d: cq.Workplane("YZ").workplane(offset=x0).center(y, z).circle(d / 2).extrude(x1 - x0)
# KİLİT: kolu çelik yay duvara bastırır. Göbeğin altındaki tırnak YAYIN'da kolun yuvasına girer.
# Kol ancak ucundan dışarı çekilince döner. OFF ya da ARA'dan YAYIN'a dönerken yokuştan kendiliğinden çıkıp yuvaya düşer.
DK0, KILIT, YAY = 4.0, 1.7, 7.4  # kolun taban kalınlığı, yuvanın derinliği, takılı yayın boyu (yay: tel 1.0, dış çap 11, boy 10)
GU = DX - 0.25 - DK0 - YAY  # göbeğin ucu
g = g.union(yc(GU, DX + 0.5, DY, DZ, 8.0))
tir = [
    (r * math.sin(math.radians(t)), -r * math.cos(math.radians(t))) for r, t in ((3.0, -15), (7.4, -15), (7.4, -5), (7.4, 5), (7.4, 15), (3.0, 15))
]
g = g.union(cq.Workplane("YZ").workplane(offset=DX - 0.25 - KILIT + 0.15).polyline(tir).close().extrude(KILIT + 0.4).translate((0, DY, DZ)))
g = g.cut(yc(GU - 1, DX - 0.4, DY, DZ, 2.6))  # M3x12 kör delik
for s_ in (-1, 1):  # kol yukarı dönmesin: iki durdurucu
    y = DY + s_ * 12.2
    g = g.union(
        cq.Workplane("XZ")
        .workplane(offset=-(y + 1.6))
        .polyline([(DX + 0.4, DZ + 3.9), (DX - 3.0, DZ + 7.3), (DX - 3.0, FZ + 3.2), (DX + 0.4, FZ + 3.2)])
        .close()
        .extrude(3.2)
    )


def yanyazi(t, y, z, s, d=0.5):  # sol duvara, dışarıdan bakınca düz okunur
    global g
    pl = cq.Plane(origin=(-T - 0.3, y, z), xDir=(0, -1, 0), normal=(-1, 0, 0))
    w = cq.Workplane(pl).text(t, s, -(d + 0.3), combine=False, font="Liberation Sans", kind="bold")
    for q in w.solids().vals():
        g = g.cut(cq.Workplane(obj=q))


yanyazi("OFF", 6.4, 8.0, 3.8)
yanyazi("YAYIN", 19.5, 3.3, 3.2)
yanyazi("ARA", 39.0, DZ, 4.6)
for y in (IL - 22.0,):  # sol duvarda, kapak yüzeyinde küçük ok: fitilin iki ucu burada buluşsun (düz kenar, vidadan uzak)
    g = g.cut(
        cq.Workplane("XY")
        .workplane(offset=IH - 0.8)
        .polyline([(-T - F - 0.1, y - 1.4), (-T - F - 0.1, y + 1.4), (-T - F + 0.8, y)])
        .close()
        .extrude(2)
    )
govde = g
# ================= KAPAK  (düz oturur, fitili ezer).  İçi oyuk: kenarı KT, aradaki yüz KY kalınlığında; sertliği ince derin kirişler verir
KY = 1.6  # aradaki yüzün kalınlığı
KL, KLB, KLH = 1.4, 5.0, 7.2  # çevre kirişinin eni ve boyu (iki vida arasında kenar bükülmesin), iç kirişlerin boyu
k = box(-T - F, IW + T + F, -T - F, IL + T + F, IH, IH + KT).edges("|Z").fillet(R + F)
k = k.faces(">Z").edges().chamfer(0.8)
for x, y in KV:
    k = k.union(cyl(x, y, IH, IH + KT, 2 * KR).faces(">Z").edges().chamfer(0.8))
lip = box(0.35, IW - 0.35, 0.35, IL - 0.35, IH - KLB, IH + 0.1).edges("|Z").fillet(R - T - 0.35)
lip = lip.cut(box(0.35 + KL, IW - 0.35 - KL, 0.35 + KL, IL - 0.35 - KL, IH - KLB - 1, IH + 1).edges("|Z").fillet(1.2))
lip = lip.cut(box(5.5, 20, -1, 4, IH - KLB - 1, IH)).cut(box(-1, 4, 11, 19, IH - KLB - 1, IH - 3.0))  # pil klemensine ve tuşa yer
k = k.union(lip)
for x, y in KV:
    k = k.cut(cyl(x, y, IH - 1, IH + KT + 1, 3.4)).cut(cyl(x, y, IH + KT - 1.2, IH + KT + 1, 6.2))
# ---- film alanı: ekran, tuş, LED ve buzzer tek parça PET filmin altında
FX0, FX1, FY0, FY1 = -3.7, 68.0, 5.0, 40.5
FT = 0.0  # film düz yüzeye yapışır: bu yüz tablada basılır, en pürüzsüz yüz odur
OX = kx(KART["J6"][0])
OT = ky(KART["J6"][1]) + 1.6
OY = OT - 12.9
bx, by = kx(KART["BZ1"][0]), ky(KART["BZ1"][1])
TX, TY = kx(KART["SW3"][0]), ky(KART["SW3"][1])  # tuş
VX, VY = 55.0, 117.5  # basınç membranı
oyuk = box(2.2, IW - 2.2, 2.2, IL - 2.2, IH - 1, IH + KT - KY).edges("|Z").fillet(1.5)
for x, y, r in (
    (TX, TY, 7.6),
    (bx, by, 9.0),
    (kx(KART["D3"][0]), ky(KART["D3"][1]), 2.8),
    (ZX, ZY, 7.0),
    (VX, VY, 9.0),
):  # Z: çubuğu üstten tutan düz yer, arasına köpük bant
    oyuk = oyuk.cut(cyl(x, y, IH - 2, IH + KT, 2 * r))  # deliklerin çevresi dolu kalsın
oyuk = oyuk.cut(box(OX - 13.8, OX + 13.8, OY - 8.4, OY + 8.4, IH - 2, IH + KT))
k = k.cut(oyuk)
KIRIS = [  # ince ve derin: ekranın, klemenslerin ve Z anteninin arasından geçer.  x0, x1, y0, y1
    (1, IW - 1, 42.0, 43.4),
    (1, IW - 1, 67.4, 69.6),
    (1, IW - 1, 87.2, 89.0),
    (1, IW - 1, 107.0, 108.3),
    (43.4, 44.7, 42.0, IL - 1),
    (18.6, 19.9, 42.0, IL - 1),
    (64.6, 65.9, 1, 43),
    (46.6, 47.8, 1, 43),
]
for x0, x1, y0, y1 in KIRIS:
    k = k.union(box(x0, x1, y0, y1, IH - KLH, IH + KT - KY + 0.2))
k = k.cut(cyl(bx, by, IH - KLH - 1, IH + 0.01, 16.4)).cut(cyl(VX, VY, IH - KLH - 1, IH - 0.01, 16.4))
k = k.cut(box(OX - 12.2, OX + 12.2, OY - 6.8, OY + 6.8, IH - 1, IH + KT + 1).edges("|Z").fillet(1.2))
k = k.cut(box(OX - 14.2, OX + 14.2, OY - 11, OY + 13.4, IH - 0.01, IH + 1.0))  # ekran modülüne yer
k = k.cut(cyl(kx(KART["D3"][0]), ky(KART["D3"][1]), IH - 1, IH + KT + 1, 3.2))  # LED
k = k.cut(cyl(bx, by, IH - 1, IH + KT + 1, 15.0))  # buzzer: film burada davul derisi gibi titrer
k = k.union(cyl(TX, TY, PT + 5.5, IH + 0.5, 12.0)).cut(cyl(TX, TY, PT, IH + KT + 1, 9.0)).cut(cyl(TX, TY, IH + KT - FT - 1.4, IH + KT + 1, 12.4))
# ---- basınç dengeleme: 3 küçük delik + İÇERİDEN yapışan 12,5 mm ePTFE membran (havayı geçirir, suyu geçirmez)
for i in range(3):
    k = k.cut(cyl(VX + 1.5 * math.cos(i * 2.0944), VY + 1.5 * math.sin(i * 2.0944), IH - 1, IH + KT + 1, 1.4))
k = k.union(cyl(VX, VY, IH - 0.8, IH + 0.3, 16.6).cut(cyl(VX, VY, IH - 1, IH + 0.31, 13.4)))  # membranı ortalayan alçak halka


kazi = []  # kapağın üstüne kazılacak yazılar ve logo: hepsi en sonda bir kerede çıkarılır


def yaz(t, x, y, s, d=0.6):
    global kazi
    kazi += cq.Workplane("XY").text(t, s, d + 0.5, combine=False, font="Liberation Sans", kind="bold").translate((x, y, IH + KT - d)).solids().vals()


ok = (
    cq.Workplane("XY")
    .polyline([(-2.2, -13), (2.2, -13), (2.2, 2), (7.5, 2), (0, 13), (-7.5, 2), (-2.2, 2)])
    .close()
    .extrude(1.5)
    .translate((63.5, 97, IH + KT - 0.7))
)
k = k.cut(ok)
yaz("457 kHz", 62, 75.5, 8)
yaz("MENU", TX + 3.2, TY + 28.5, 3.6)
# ---- sol ön köşe: Bilkent DOST logosu (çap 44), altında künye.  Bu yüz tablada basılır: çizgi 0,4 mm'den ince, harf 3,4'ten küçük olursa dolar
KUNYE = ("PROTOTİP", "ARALIK 2026", "TEST AMAÇLI")
LX, LY, LD = 25.0, 99.0, 0.4  # logonun ortası ve derinliği
cizgi = lambda n: cq.Workplane("XY").polyline([(LX + x, LY - y) for x, y in n]).close().extrude(LD + 0.5).translate((0, 0, IH + KT - LD))
for yol in re.findall(r' d="([^"]+)"', (Path(__file__).parent / "logo-dost.svg").read_text(encoding="utf-8")):
    dis, *ic = [[tuple(map(float, n.split(","))) for n in re.findall(r"[-.\d]+,[-.\d]+", p)] for p in yol.split("Z")[:-1]]
    w = cizgi(dis)
    for n in ic:
        w = w.cut(cizgi(n))
    kazi += w.solids().vals()
for i, t in enumerate(KUNYE):
    yaz(t, LX, LY - 26.4 - 4.4 * i, 3.4, 0.4)
for i, (x, y) in enumerate(KV):  # sıkma sırası: önce ortalar, sonra köşeler çapraz
    a, b_ = IW / 2 - x, IL / 2 - y
    if i < 4:
        a, b_ = (a, 0) if abs(a) > 30 and i < 2 else (0, b_)
    n = math.hypot(a, b_)
    yaz(str(i + 1), x + a / n * 6.4, y + b_ / n * 6.4, 3.4, 0.4)
for x, i in ((FX0 - 0.3, 1), (FX1 + 0.3, -1)):  # filmin dört köşesi: L çizgilerin içine yapıştırılır
    for y, j in ((FY0 - 0.3, 1), (FY1 + 0.3, -1)):
        q = box(0, 5, -0.5, 0, IH + KT - 0.3, IH + KT + 1).union(box(-0.5, 0, -0.5, 5, IH + KT - 0.3, IH + KT + 1))
        q = q if i > 0 else q.mirror("YZ")
        k = k.cut((q if j > 0 else q.mirror("XZ")).translate((x, y, 0)))
kapak_yazisiz = k  # denetim ve dayanım hesabı bununla: yüzlerce harf kenarı onları dakikalarca yavaşlatıyor
kapak = cq.Workplane(obj=k.val().cut(*kazi)) if kazi else k
# ---- tuş çubuğu: karttaki tuşun üstünde durur, film üstünden basılır
CB = PT + 1.5 + 0.1
CU = IH + KT - FT - 0.1
cubuk = cyl(TX, TY, CB + 1.5, CU - 2.0, 8.5).union(cyl(TX, TY, CU - 2.0, CU, 7.0)).union(cyl(TX, TY, CB, CB + 1.5, 3.2))
# ================= PİL KAPAĞI  (aletsiz: arkada kanca, önde eldivenle çevrilen iki mandal)
# Contası yumuşak: Ø 3 mm silikon SÜNGER fitil. Kapak gövdeye değmez, 0.4 mm açıkta fitilin üstünde durur; fitil 0.9 mm (%30) ezilir
PFC, PFG, PFD, PA = FC, FG, 1.7, 0.4  # fitil çapı, kanal genişliği, kanal derinliği, açıklık
PT_ = 3.6
PU, PD = -T - PA, -T - PA - PT_  # kapağın üst ve dış yüzü (kapalıyken)
PK = (BX0 - 3.0, BX1 + 3.0, BY0 - 3.0, BY1 + 3.0)  # fitil orta çizgisi
p = box(PK[0] - 3.4, PK[1] + 3.4, PK[2] - 3.4, PK[3] + 3.4, PD, PU).edges("|Z").fillet(4.0)
p = p.union(box(64.0, 75.0, 8.0, 18.0, PD, PU).edges("|Z and >X").fillet(3.0))  # ip kulağı: kapak düşmesin
p = p.faces("<Z").edges().chamfer(0.8)
p = p.cut(cyl(71.0, 13.0, PD - 1, PU + 1, 3.6))
p = p.cut(halka(PK[0], PK[1], PK[2], PK[3], 3.0, PFG, PU - PFD, PU + 1))
p = p.union(box(BX0 + 0.5, BX1 - 0.5, BY0 + 0.4, BY1 - 0.5, PU - 0.2, -0.15))  # açıklığa giren göbek: ortalar ve pili tutar
gz = [BX0 + 1.0, 21.0, 40.4, BX1 - 1.0]  # içi petek: kapağın sertliği kirişlerden gelir, pil kirişlerin üstünde durur
gy = [BY0 + 1.2, 25.0, 41.6, BY1 - 1.0]
for x0, x1 in zip(gz, gz[1:]):
    for y0, y1 in zip(gy, gy[1:]):
        p = p.cut(box(x0 + 0.7, x1 - 0.7, y0 + 0.7, y1 - 0.7, PD + 1.8, 1).edges("|Z").fillet(1.5))
p = p.union(box(30.2, 51.8, BY0 + 0.4, BY0 + 1.9, PU - 0.2, 2.4)).union(box(30.2, 51.8, BY0 - 2.4, BY0 + 1.9, 0.02, 2.4))  # kanca
AW, AH = 9.0, 5.0  # mandal kolunun genişliği ve kalınlığı


def oluk(x, pay=0.0):  # mandalın sırtı bu sığ oluğa düşer: tık diye oturur, kendiliğinden dönmez
    return (
        cq.Workplane("XZ")
        .workplane(offset=-(PK[3] + 5))
        .polyline([(x - 2.8, PD - 0.01), (x - 1.5, PD + 0.4), (x + 1.5, PD + 0.4), (x + 2.8, PD - 0.01)])
        .close()
        .extrude(14)
    )


for x, y in LV:
    p = p.cut(oluk(x))
w = cq.Workplane("XY").text("3 x AA", 8, 1.0, combine=False, font="Liberation Sans", kind="bold").rotate((0, 0, 0), (0, 1, 0), 180)
for q in w.translate((30.6, 33.3, PD + 0.5)).solids().vals():
    p = p.cut(cq.Workplane(obj=q))
pil = p
# ---- mandal: kolu kapağın kenarına biner. Sırtı çatı gibi: kenarları 1.2 mm alçak, çevrildikçe kapağı fitile bastırır
ZS = PD + 0.38  # sırtın tepesi (kapalıyken oluğun içinde)
MB = ZS - AH  # dış yüz


def mandal(x, y):
    kol_ = (
        cq.Workplane("XZ")
        .polyline(
            [
                (-1.2, ZS),
                (1.2, ZS),
                (AW / 2, ZS - 1.2),
                (AW / 2, MB + 0.8),
                (AW / 2 - 0.8, MB),
                (-AW / 2 + 0.8, MB),
                (-AW / 2, MB + 0.8),
                (-AW / 2, ZS - 1.2),
            ]
        )
        .close()
        .extrude(17.4, both=True)
    )
    kol_ = kol_.intersect(cyl(0, 0, MB - 1, ZS + 1, 34.8))
    m = kol_.union(cyl(0, 0, MB, -T - 0.2, 17.0).faces("<Z").edges().chamfer(0.8))
    m = m.cut(cyl(0, 0, MB - 1, 0, 9.5)).cut(cyl(0, 0, MB - 1, MB + 1.8, 13.6))
    return m.translate((x, y, 0))


def burc(x, y):  # mandal bunun etrafında döner; vida burcu sıkar, mandalı sıkmaz.  M3x12
    b_ = cyl(0, 0, MB, -T, 9.0).union(cyl(0, 0, MB, MB + 1.6, 13.0)).cut(cyl(0, 0, MB - 1, 0, 3.4)).cut(cyl(0, 0, MB - 1, MB + 3.2, 6.4))
    return b_.translate((x, y, 0))


# ================= USB KAPAĞI
u = cq.Workplane("XZ").workplane(offset=-YY0).center(ux, uz - 0.2).rect(34, 18.8).extrude(2.6).edges("|Y").fillet(3).faces("<Y").edges().chamfer(0.6)
for x, z in UV:
    u = u.cut(cq.Workplane("XZ").workplane(offset=-(YY0 + 1)).center(x, z).circle(1.4).extrude(8)).cut(
        cq.Workplane("XZ").workplane(offset=-(YY0 - 1.4)).center(x, z).circle(2.7).extrude(8)
    )
usbk = u
# ================= YAN KOL  (dış yüzü tablada basılır; model YAYIN konumunda, kol aşağıda)
DX0 = DX - 0.25
DX1 = DX0 - DK0 - (YAY - 2.4)  # kolun dış yüzü: kapakçığa kadar 2.4 mm kalkabilir
KU = 17.6  # kolun ucunun eksene uzaklığı
kol = yc(DX1, DX0, DY, DZ, 15.4)
kol = kol.union(box(DX1, DX0, DY - 3.7, DY + 3.7, DZ - 13.3, DZ))
# uç: duvardan ayrık, altı eğimli. Eldivenli parmak altına girip kolu dışarı çeker
kol = kol.union(
    cq.Workplane("XZ")
    .workplane(offset=-(DY + 5.0))
    .polyline([(DX1, DZ - 9.5), (-5.0, DZ - 9.5), (-5.0, DZ - 13.6), (-7.2, DZ - KU), (DX1, DZ - KU)])
    .close()
    .extrude(10.0)
    .edges("|X")
    .fillet(1.8)
)
kol = kol.faces("<X").edges().chamfer(0.5)
kol = kol.cut(yc(DX1 - 1, DX0 + 1, DY, DZ, 8.5)).cut(yc(DX1 - 1, DX0 - DK0, DY, DZ, 11.9))  # göbek deliği, yay yuvası
for a, b_ in ((DX0 + 0.01, DX0 - 1.0), (DX0 - DK0 - 0.01, DX0 - DK0 + 1.0)):  # deliğin iki ağzı havşalı: kol ucundan çekilince yatabilsin
    kol = kol.cut(cq.Workplane("YZ").workplane(offset=a).center(DY, DZ).circle(5.25).workplane(offset=b_ - a).circle(4.25).loft())


def yokus(a):
    """Kolun tabanındaki yolun derinliği. a: tırnağın kola göre açısı (0 = YAYIN yuvası, +-90 = OFF ve ARA)"""
    a = abs(a)
    if a < 17.5:
        return KILIT  # yuva, iki yanı dik: kilit
    if a < 36:
        return 0.0  # düzlük: kol burada kalkık
    if a < 66:
        return (KILIT - 0.6) * (a - 36) / 30
    if a < 74:
        return KILIT - 0.6 + 0.6 * (a - 66) / 8  # son 0.6 mm dikçe: OFF ve ARA'da yerinde dursun
    return KILIT


def dilim(a0, a1, der):  # tabandan 'der' kadar derin bir halka dilimi keser.  a: aşağıdan (kolun yönü) itibaren
    n = max(2, int(abs(a1 - a0) / 6) + 1)
    u = [math.radians(-90 + a0 + (a1 - a0) * i / n) for i in range(n + 1)]
    r0, r1 = 3.9, 8.6
    q = [(r1 * math.cos(t), r1 * math.sin(t)) for t in u] + [(r0 * math.cos(t), r0 * math.sin(t)) for t in reversed(u)]
    return cq.Workplane("YZ").workplane(offset=DX0 - der).polyline(q).close().extrude(der + 0.5).translate((0, DY, DZ))


w = cq.Workplane(cq.Plane(origin=(DX1 - 0.3, DY, DZ - 13.6), xDir=(0, -1, 0), normal=(-1, 0, 0))).text(
    "ÇEK", 3.0, -0.7, combine=False, font="Liberation Sans", kind="bold"
)
for q in w.solids().vals():
    kol = kol.cut(cq.Workplane(obj=q))
yol = dilim(-17.5, 17.5, KILIT)
for i in (-1, 1):
    yol = yol.union(dilim(i * 74, i * 125, KILIT))
    for a in range(36, 74, 2):  # yokuş: 2 derecelik basamaklar, her biri katman kalınlığından ince
        yol = yol.union(dilim(i * a, i * (a + 2), max(yokus(a + 1), 0.02)))
kol = kol.cut(yol)
MZ_ = DZ - DR  # mıknatıs: 6x3, ekseni kolun dönüş yönünde
kol = kol.cut(cq.Workplane("XZ").workplane(offset=-(DY + 1.55)).center(DX0 - 0.8 - 3.05, MZ_).circle(3.05).extrude(20))
kolk = kol
# kolu ve yayı tutan kapakçık (M3x12 ile göbeğin ucuna vidalanır, kolu sıkmaz)
kpk = yc(GU - 2.4, GU, DY, DZ, 15.0).faces("<X").edges().chamfer(0.8).cut(yc(GU - 5, GU + 1, DY, DZ, 3.4)).cut(yc(GU - 5, GU - 1.2, DY, DZ, 6.4))


# ================= MAKARALAR (çubuğa geçer, kablo aradaki boşluğu DOLDURUNCA sarım sayısı tamam)
def makara(ad):
    sarim, bosluk = SAR[ad]
    f, d_ic, d_dis = MF, 10.45, 12.2
    m = cq.Workplane("XY").circle(d_dis / 2).extrude(bosluk + 2 * f)
    for z in (0, bosluk + f):
        if ad == "Z" and z == 0:  # kare taban: dik durur, sadece Z'nin yerine oturur
            u = cq.Workplane("XY").rect(18, 18).extrude(f)
        else:
            u = cq.Workplane("XY").circle(7.6).extrude(f)
            if z == 0:  # adı ve sarım sayısı yazan dil
                u = u.union(box(-4.4, 4.4, 5.0, 14.0, 0, f).edges("|Z and >Y").fillet(1.2))
        m = m.union(u.translate((0, 0, z)))
    m = m.cut(cq.Workplane("XY").circle(d_ic / 2).extrude(bosluk + 2 * f))
    for z in (0, bosluk + f):  # kablo giriş/çıkış çentikleri
        m = m.cut(box(6.0, 12, -0.5, 0.5, z - 0.1, z + f + 0.1))
    ustte = cq.Plane(origin=(0, 0, f), xDir=(1, 0, 0), normal=(0, 0, 1))
    yazi = ((ad, 6.6, -6.6, 3.4), (str(sarim), -6.3, 6.9, 2.8)) if ad == "Z" else ((ad, 0, 9.4, 3.0),)
    if ad == "Z":
        for t, x, y, b in yazi:
            for q in cq.Workplane(ustte).center(x, y).text(t, b, -0.5, combine=False, font="Liberation Sans", kind="bold").solids().vals():
                m = m.cut(cq.Workplane(obj=q))
    else:  # dilin dış yüzünde: tablada basılan düz yüz
        alt = cq.Plane(origin=(0, 0, 0), xDir=(-1, 0, 0), normal=(0, 0, -1))
        for t, y, b in ((ad, 11.7, 3.4), (str(sarim), 8.4, 2.9)):
            for q in cq.Workplane(alt).center(0, y).text(t, b, -0.5, combine=False, font="Liberation Sans", kind="bold").solids().vals():
                m = m.cut(cq.Workplane(obj=q))
    return m


mx, my, mz = makara("X"), makara("Y"), makara("Z")


# ================= YARDIMCILAR (ekipte birer tane yeter, cihaza girmez)
def oy(p, t, x, y, z, s_, d=0.6):
    for q in cq.Workplane("XY").text(t, s_, d + 0.3, combine=False, font="Liberation Sans", kind="bold").translate((x, y, z - d)).solids().vals():
        p = p.cut(cq.Workplane(obj=q))
    return p


# ferrit kesme kalıbı: çubuğu arkaya daya, yarıktan eğeyle çepeçevre çiz, elle kır.  Boy ölçmek gerekmez
kalip = box(0, 66, -9, 9, 0, 12.5).edges("|Z").fillet(2)
kalip = kalip.cut(cq.Workplane("YZ").workplane(offset=4).circle(5.25).extrude(80).translate((0, 0, 7.5))).cut(box(4, 90, -5.25, 5.25, 7.5, 20))
for b_, t in ((30, "Z 30"), (50, "Y 50")):
    kalip = kalip.cut(box(4 + b_ - 0.7, 4 + b_ + 0.7, -20, 20, 2.6, 20))
    kalip = oy(kalip, t.split()[0], 4 + b_ - 4.5, 7.1, 12.5, 3.0)
    kalip = oy(kalip, t.split()[1], 4 + b_ - 4.5, -7.1, 12.5, 2.8)
kalip = oy(kalip, "DAYA", 11.0, 7.1, 12.5, 2.8)
# sarma mili: makara buna takılır, sap elde ya da matkapta döner.  Altıgen uç 1/4 inç matkap ucuna uyar
mil = cq.Workplane("XY").polygon(6, 6.35 / math.cos(math.pi / 6)).extrude(18)
mil = mil.union(cyl(0, 0, 17.9, 21, 20)).union(cyl(0, 0, 20.9, 62, 10.1))
mil = mil.cut(box(-0.8, 0.8, -20, 20, 26, 80)).union(cyl(0, 0, 20.9, 26, 10.35))  # yarık: uç esner, makara sıkı geçer
mil = mil.cut(box(6.5, 11, -0.6, 0.6, 15, 25))  # telin başı bu çentiğe sıkışır
YARDIMCI = {"yardimci-ferrit-kalibi": kalip, "yardimci-sarma-mili": mil}
# ================= İÇ PARÇALAR (sadece görmek ve çakışma denetimi için)
D = {}
D["pcb"] = box(PX, PX + PCBW, PY, PY + PCBL, PZ, PT).edges("|Z").fillet(2.0)
D["pil"] = box((BX0 + BX1) / 2 - 30.5, (BX0 + BX1) / 2 + 30.5, BY1 - 48.2, BY1 - 0.2, 0.2, 17.2)
# KF301-5.0-2P (veri sayfası): tel ağzı pimden 3,6 önde, sırtı 4,0 arkada, bir yanda 0,67'lik tırnak, 10 yüksek.  Dördünün de ağzı öne bakar
klemens = lambda n: box(kx(KART[n][0]) - 5.67, kx(KART[n][0]) + 5.0, ky(KART[n][1]) - 4.0, ky(KART[n][1]) + 3.6, PT, PT + 10.0)
D["klemens"] = klemens("J5").union(klemens("J4")).union(klemens("J3")).union(klemens("J2"))
D["ekran"] = (
    box(OX - 13.65, OX + 13.65, OT - 27.8, OT, PT + 11, PT + 12.2)
    .union(box(OX - 13.2, OX + 13.2, OT - 24.2, OT - 4.9, PT + 12.2, PT + 13.9))
    .union(box(OX - 5.2, OX + 5.2, ky(KART["J6"][1]) - 1.25, ky(KART["J6"][1]) + 1.25, PT, PT + 11))
)
D["usb"] = box(ux - 4.5, ux + 4.5, PY - 0.35, PY + 7, PT, PT + 3.26)
sensor = lambda n: box(kx(KART[n][0]) - 0.7, kx(KART[n][0]) + 0.7, ky(KART[n][1]) - 1.5, ky(KART[n][1]) + 1.5, PT, PT + 1.1)
D["anahtar"] = box(TX - 2.6, TX + 2.6, TY - 2.6, TY + 2.6, PT, PT + 1.5).union(sensor("U10")).union(sensor("U11"))
D["miknatis"] = cq.Workplane("XZ").workplane(offset=-(DY + 1.5)).center(DX0 - 0.8 - 3.05, MZ_).circle(3.0).extrude(3.0)
D["buzzer"] = box(bx - 4.25, bx + 4.25, by - 4.25, by + 4.25, PT, PT + 3.3)
D["yay"] = yc(GU + 0.05, GU + YAY - 0.05, DY, DZ, 11.0).cut(yc(GU - 1, GU + 20, DY, DZ, 9.0))
bacak = lambda n, l, dz, boy: [cyl(kx(KART[n][0]) + o, ky(KART[n][1]), PZ - boy, PZ, dz) for o in l]
D["bacaklar"] = bacak("J2", (-2.54,), 1.3, 2.3)[0]
for q in sum((bacak(n, (-2.54, 2.54), 1.3, 2.3) for n in ("J2", "J3", "J4", "J5")), []) + bacak("J6", (-3.81, -1.27, 1.27, 3.81), 0.9, 1.5):
    D["bacaklar"] = D["bacaklar"].union(q)
D["ferritX"] = cq.Workplane("XZ").circle(5).extrude(-(X1 - X0)).translate((XC, X0, XZ))
D["ferritY"] = cq.Workplane("YZ").circle(5).extrude(Y1 - Y0).translate((Y0, YY, YZ))
D["ferritZ"] = cyl(ZX, ZY, ZZ + 0.1, ZZ + 30.1, 10)
MX = mx.rotate((0, 0, 0), (1, 0, 0), -90).translate((XC, XM - XB, XZ))
MY = my.rotate((0, 0, 0), (0, 1, 0), 90).rotate((0, 0, 0), (1, 0, 0), 90).translate((YM - YB, YY, YZ))
MZ = mz.translate((ZX, ZY, ZZ + 0.1))


def tel(b, d=13.2):
    return cq.Workplane("XY").circle(d / 2).circle(6.1).extrude(b).translate((0, 0, MF))


D["sargi"] = (
    tel(SAR["X"][1])
    .rotate((0, 0, 0), (1, 0, 0), -90)
    .translate((XC, XM - XB, XZ))
    .union(tel(SAR["Y"][1]).rotate((0, 0, 0), (0, 1, 0), 90).translate((YM - YB, YY, YZ)))
    .union(tel(SAR["Z"][1]).translate((ZX, ZY, ZZ + 0.1)))
)
PARCA = {
    "govde": govde,
    "kapak": kapak,
    "pil-kapagi": pil,
    "usb-kapagi": usbk,
    "yan-kol": kolk,
    "kol-kapagi": kpk,
    "tus-cubugu": cubuk,
    "mandal1": mandal(*LV[0]),
    "mandal2": mandal(*LV[1]),
    "burc1": burc(*LV[0]),
    "burc2": burc(*LV[1]),
    "makaraX": MX,
    "makaraY": MY,
    "makaraZ": MZ,
}
