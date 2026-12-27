"""Kutunun bütün parçaları (CadQuery). Tek kaynak burası: STL ve STEP bundan üretilir.

Eksenler: x genişlik (sol duvar = yan kol), y arkadan (USB) öne (antenler), z yukarı.
          Orijin iç hacmin sol-arka-alt köşesi. Birim mm.
PARCA: basılacak parçalar.   D: kart, pil, ferrit gibi içeridekiler (çakışma denetimi ve resim için).

Bir ölçüyü değiştirince:  make -C mekanik     (denetler, sonra stl/ ve step/ dosyalarını yeniler)
"""

import json
import math
from pathlib import Path

import cadquery as cq

# Karttaki parçaların yeri KiCad'den gelir, burada elle yazılmaz:  make -C elektronik konum
KART = json.loads((Path(__file__).parent / "kart_konumlari.json").read_text(encoding="utf-8"))

# ---- iç hacim. x: genişlik, y: arkadan (USB) öne (antenler), z: yukarı.  İç köşe (0,0,0), iç taban z=0
IW, IL, IH = 79.0, 125.0, 38.0
T = 2.4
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
F = 3.0  # kapak oturma yüzeyinin duvardan dışarı taşması
KO = -2.6  # fitil kanalının orta çizgisi (iç duvardan dışarı)
FC, FG, FD = 2.0, 2.2, 1.6  # silikon fitil çapı, kanal genişliği, kanal derinliği -> 0.4 mm (%20) ezilir
KT = 3.2  # kapak kalınlığı


def halka(x0, x1, y0, y1, r, w, z0, z1):  # köşeleri yuvarlak kapalı kanal
    a = box(x0 - w / 2, x1 + w / 2, y0 - w / 2, y1 + w / 2, z0, z1).edges("|Z").fillet(r + w / 2)
    return a.cut(box(x0 + w / 2, x1 - w / 2, y0 + w / 2, y1 - w / 2, z0 - 1, z1 + 1).edges("|Z").fillet(max(r - w / 2, 0.3)))


# ================= GÖVDE
g = box(-T, IW + T, -T, IL + T, -T, IH).edges("|Z").fillet(R).faces("<Z").edges().chamfer(1.0)
fl = (
    box(-T - F, IW + T + F, -T - F, IL + T + F, IH - 4 - F, IH).edges("|Z").fillet(R + F).faces("<Z").edges().chamfer(F - 0.01)
)  # 45 derece: desteksiz basılır
g = g.union(fl)
# kapak vidaları: hepsi fitilin DIŞINDA, vida deliğinden su girse de kutunun içine ulaşmaz.  M3x12, 11 mm kör delik
KV = [(-3.6, -3.6), (IW + 3.6, -3.6), (-3.6, IL + 3.6), (IW + 3.6, IL + 3.6), (-6.9, 62.5), (IW + 6.9, 62.5), (56.0, -6.9), (IW / 2, IL + 6.9)]


def kulak(x, y, z0, z1, r=4.2):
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
ped = (
    cq.Workplane("YZ")
    .workplane(offset=ux - 17)
    .polyline([(-T + 0.5, uz - 9 - 3.6), (-T - 3.0, uz - 9), (-T - 3.0, uz + 8.2), (-T + 0.5, uz + 8.2)])
    .close()
    .extrude(34)
)
g = g.union(ped)
g = g.cut(box(0, IW, 0, IL, 0, IH + 1).edges("|Z").fillet(R - T))
g = g.cut(halka(KO, IW - KO, KO, IL - KO, 5.2, FG, IH - FD, IH + 1))  # kapak fitili kanalı
for x, y in KV:
    g = g.cut(cyl(x, y, IH - 11.5, IH + 1, 2.6))
# kart direkleri (M2.5x6)
KD = list(KART["delikler"].values())
for x, y in KD:
    g = g.union(cyl(kx(x), ky(y), 0, PZ, 6.6)).union(cyl(kx(x), ky(y), 0, 3, 9.5) if y < 30 else cyl(kx(x), ky(y), 0, 3, 8.0))
# ---- pil odası: kendi duvarları ve tavanı var. Kapağı kar altında açılsa bile kar ve su karta geçemez.  Pil yatağı en çok 61 x 48 x 17
BX0, BX1, BY0, BY1 = 2.0, 63.2, 8.2, 58.4
BT = 17.6  # tavanın alt yüzü; üstü BT + 1.6, kartın altında 1.8 mm kalır (soket bacakları oraya sığar)
ODA = box(BX0, BX1, BY0, BY1, -T - 1, BT)
g = g.union(box(0, BX1 + 1.6, BY0 - 1.6, BY1 + 1.6, 0, BT + 1.6))
g = g.union(box(28.0, 54.0, BY0 - 4.4, BY0, 0, 4.6))  # kapağın kancası bunun içindeki cebe girer
# pil kablosu: odanın sağ duvarında iki dar delik ve dışında bir çanak. Kablo geçince çanak silikonla doldurulur
KBY, KBZ = 10.5, 13.0
xc = lambda x0, x1, y, z, d: cq.Workplane("YZ").workplane(offset=x0).center(y, z).circle(d / 2).extrude(x1 - x0)
g = g.union(xc(BX1 + 1.0, BX1 + 5.0, KBY, KBZ, 10.6)).cut(xc(BX1 + 1.6, BX1 + 6.0, KBY, KBZ, 8.6))
# pil kapağının oturduğu düz taban: sol duvardan 4 mm dışarı taşar (fitile yer açmak için)
g = g.union(
    cq.Workplane("XZ").workplane(offset=-68.6).polyline([(-6.4, -T), (1.6, -T), (1.6, 1.5), (-T, 1.5), (-6.4, -2.0)]).close().extrude(68.6 + 2.0)
)
LV = [(14.0, 74.2), (52.0, 74.2)]  # pil kapağı mandallarının ekseni: kör delik, içeri açılmaz
for x, y in LV:
    g = g.union(cyl(x, y, -1, 8.0, 8.0))
# ---- anten yatakları
XC, XZ = 71.4, 9.2
X0, X1 = 16.5, 116.5


def yatak(cx, cy, z, ekseny, w=6):
    s = box(cx - 8, cx + 8, cy - w / 2, cy + w / 2, 0, z + 1) if ekseny else box(cx - w / 2, cx + w / 2, cy - 8, cy + 8, 0, z + 1)
    c = cq.Workplane("XZ" if ekseny else "YZ").circle(5.15).extrude(200, both=True).translate((cx, 0, z) if ekseny else (0, cy, z))
    s = s.cut(c)
    # kablo bağı kanalı (çubuğun altından geçer)
    k = box(cx - 7.4, cx + 7.4, cy - 1.6, cy + 1.6, 1.0, 2.8) if ekseny else box(cx - 1.6, cx + 1.6, cy - 7.4, cy + 7.4, 1.0, 2.8)
    s = s.cut(k)
    for i in (-1, 1):  # iki uçta yukarı açılan bacalar: bağ buradan girip çubuğun altından geçer
        o = i * 6.6
        s = s.cut(
            box(cx + o - 0.8, cx + o + 0.8, cy - 1.6, cy + 1.6, 1.0, z + 2)
            if ekseny
            else box(cx - 1.6, cx + 1.6, cy + o - 0.8, cy + o + 0.8, 1.0, z + 2)
        )
    return s


for y in (X0 + 4.5, X1 - 4.5):
    g = g.union(yatak(XC, y, XZ, True).intersect(box(0, IW, 0, IL, 0, IH)))
YY = 111.0
Y0, Y1 = 6.0, 56.0
for x in (Y0 + 3.6, Y1 - 3.6):
    g = g.union(yatak(x, YY, XZ, False, 5.4))
ZX, ZY = 31.0, 88.0
g = g.union(box(ZX - 10.9, ZX + 10.9, ZY - 10.9, ZY + 10.9, 0, 4).cut(box(ZX - 9.2, ZX + 9.2, ZY - 9.2, ZY + 9.2, 0, 5)))
# kablo bağı köprüleri (kablo toplamak için)
for x, y in ((33, 70), (52, 92)):
    g = g.union(box(x - 4, x + 4, y - 2, y + 2, 0, 4).cut(box(x - 2, x + 2, y - 3, y + 3, 0.8, 2.6)))
# ---- askı kulpları (20 mm kayış)
for y0, y1, x in ((-T - 8, -T + 1, 58), (IL + T - 1, IL + T + 8, IW / 2)):
    k = box(x - 14, x + 14, y0, y1, -T, 1.6).edges("|Z").fillet(3.0)
    yy = (y0 + 0.8 + 1.8) if y0 < 0 else (y1 - 2.6)
    g = g.union(k).cut(box(x - 10.75, x + 10.75, yy - 1.6, yy + 1.6, -T - 1, 3))
# ================= KESİMLER
for x, y in KD:
    g = g.cut(cyl(kx(x), ky(y), PZ - 9, PZ + 1, 2.15))
for x, y in LV:
    g = g.cut(cyl(x, y, -T - 1, 5.4, 2.6))
g = g.cut(ODA).cut(box(29.5, 52.5, BY0 - 2.8, BY0 + 1, 0, 3.0))  # oda ve kanca cebi
for i in (-1, 1):
    g = g.cut(xc(BX1 - 1, BX1 + 2, KBY + i * 1.6, KBZ, 1.9))
# odanın havası içeriye, oradan kapaktaki membrandan dışarı: yükseklik değişince kapak zorlanmaz.  Üstüne ikinci membran yapışır
WX, WY = 48.0, 42.0
for i in range(3):
    g = g.cut(cyl(WX + 1.5 * math.cos(i * 2.0944), WY + 1.5 * math.sin(i * 2.0944), BT - 1, BT + 3, 1.4))
# USB-C: dışarıdan contalı kapakla kapanır.  Vida delikleri kör
g = g.cut(box(ux - 5.0, ux + 5.0, -T - 4, 1, uz - 2.1, uz + 2.1).edges("|Y").fillet(1.9)).cut(
    box(ux - 7, ux + 7, -T - 4, -T + 1.3, uz - 4.2, uz + 4.2).edges("|Y").fillet(2)
)


def yhalka(cx, cz, w, h, r, gen, y0, y1):
    return (
        halka(cx - w / 2, cx + w / 2, cz - h / 2, cz + h / 2, r, gen, 0, abs(y1 - y0)).rotate((0, 0, 0), (1, 0, 0), 90).translate((0, max(y0, y1), 0))
    )


YY0 = -T - 3.0
g = g.cut(yhalka(ux, uz - 0.2, 18.0, 12.4, 4.5, FG, YY0 - 1, YY0 + FD))
UV = [(ux - 13.6, uz - 0.2), (ux + 13.6, uz - 0.2)]
for x, z in UV:
    g = g.cut(cq.Workplane("XZ").workplane(offset=-(YY0 + 4.6)).center(x, z).circle(1.05).extrude(8))
# ---- yan düğme (mıknatıslı kol). Duvarda delik YOK, sadece dıştan 0.8 mm inceltme
# kolun ekseni iki sensörün tam ortasında; mıknatısın yarıçapı aralarının yarısı. Böylece OFF ve ARA'da mıknatıs sensörün tam karşısına gelir
DY = (ky(KART["U10"][1]) + ky(KART["U11"][1])) / 2
DZ = PT + 0.6  # sensörün kart üstündeki yüksekliği
DR = abs(KART["U10"][1] - KART["U11"][1]) / 2
KOL_R = 14.2  # inceltilmiş dairenin yarıçapı: kolun iç kısmı burada döner
g = g.cut(
    cq.Workplane("YZ").workplane(offset=-T - 20).center(DY, DZ).circle(KOL_R).extrude(20.8).intersect(box(-30, 0, -30, 60, 5, IH - 4 - F - 0.1))
)
DX = -T + 0.8  # inceltilmiş duvarın dış yüzü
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
g = g.cut(yc(GU - 1, DX - 0.4, DY, DZ, 2.6))  # M3x8 kör delik
for s_ in (-1, 1):  # kol yukarı dönmesin: iki durdurucu
    y = DY + s_ * 12.2
    g = g.union(
        cq.Workplane("XZ")
        .workplane(offset=-(y + 1.6))
        .polyline([(DX + 0.4, DZ + 3.9), (DX - 3.0, DZ + 7.3), (DX - 3.0, IH - 4 - F + 3.2), (DX + 0.4, IH - 4 - F + 3.2)])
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
govde = g
# ================= KAPAK  (düz oturur, fitili ezer)
k = box(-T - F, IW + T + F, -T - F, IL + T + F, IH, IH + KT).edges("|Z").fillet(R + F)
k = k.faces(">Z").edges().chamfer(0.8)
for x, y in KV:
    k = k.union(cyl(x, y, IH, IH + KT, 8.4).faces(">Z").edges().chamfer(0.8))
lip = (
    box(0.3, IW - 0.3, 0.3, IL - 0.3, IH - 5, IH)
    .edges("|Z")
    .fillet(R - T - 0.3)
    .cut(box(2.5, IW - 2.5, 2.5, IL - 2.5, IH - 6, IH + 1).edges("|Z").fillet(1.0))
)  # kaburga: kapağı sertleştirir
lip = lip.cut(box(5.5, 20, -1, 4, IH - 6, IH))  # pil klemensine yer
k = k.union(lip)
for x, y in KV:
    k = k.cut(cyl(x, y, IH - 1, IH + KT + 1, 3.4)).cut(cyl(x, y, IH + KT - 1.4, IH + KT + 1, 6.6))
# ---- film alanı: ekran, tuş, LED ve buzzer tek parça PET filmin altında
FX0, FX1, FY0, FY1 = -3.7, 68.0, 5.0, 40.5
FT = 0.0  # film düz yüzeye yapışır: bu yüz tablada basılır, en pürüzsüz yüz odur
OX = kx(KART["J6"][0])
OT = ky(KART["J6"][1]) + 1.6
OY = OT - 12.9
k = k.cut(box(OX - 12.2, OX + 12.2, OY - 6.8, OY + 6.8, IH - 1, IH + KT + 1).edges("|Z").fillet(1.2))
k = k.cut(box(OX - 14.2, OX + 14.2, OY - 11, OY + 13.4, IH - 0.01, IH + 1.0))  # ekran modülüne yer
k = k.cut(cyl(kx(KART["D3"][0]), ky(KART["D3"][1]), IH - 1, IH + KT + 1, 3.2))  # LED
bx, by = kx(KART["BZ1"][0]), ky(KART["BZ1"][1])
k = k.cut(cyl(bx, by, IH - 1, IH + KT + 1, 15.0))  # buzzer: film burada davul derisi gibi titrer
TX, TY = kx(KART["SW3"][0]), ky(KART["SW3"][1])  # tuş
k = k.union(cyl(TX, TY, PT + 5.5, IH + 0.5, 12.0)).cut(cyl(TX, TY, PT, IH + KT + 1, 9.0)).cut(cyl(TX, TY, IH + KT - FT - 1.4, IH + KT + 1, 12.4))
k = k.union(cyl(ZX, ZY, 30.6, IH + 0.5, 12).cut(cyl(ZX, ZY, 30, IH - 1.5, 7)))  # Z antenini bastıran ayak
# ---- basınç dengeleme: 3 küçük delik + İÇERİDEN yapışan 12,5 mm ePTFE membran (havayı geçirir, suyu geçirmez)
VX, VY = 64.0, 102.0
for i in range(3):
    k = k.cut(cyl(VX + 1.5 * math.cos(i * 2.0944), VY + 1.5 * math.sin(i * 2.0944), IH - 1, IH + KT + 1, 1.4))
k = k.union(
    cyl(VX, VY, IH - 0.8, IH + 0.3, 16.6).cut(cyl(VX, VY, IH - 1, IH, 13.4)).cut(cyl(VX, VY, IH - 1, IH + 1, 13.4))
)  # membranı ortalayan alçak halka


def yaz(t, x, y, s, d=0.6):
    global k
    w = cq.Workplane("XY").text(t, s, d + 0.5, combine=False, font="Liberation Sans", kind="bold").translate((x, y, IH + KT - d))
    for q in w.solids().vals():
        k = k.cut(cq.Workplane(obj=q))


ok = (
    cq.Workplane("XY")
    .polyline([(-2.2, -13), (2.2, -13), (2.2, 2), (7.5, 2), (0, 13), (-7.5, 2), (-2.2, 2)])
    .close()
    .extrude(1.5)
    .translate((IW / 2, IL - 24, IH + KT - 0.7))
)
k = k.cut(ok)
yaz("457 kHz", IW / 2, IL - 47, 8)
yaz("MENU", TX + 3.2, TY + 28.5, 3.6)
kapak = k
# ---- tuş çubuğu: karttaki tuşun üstünde durur, film üstünden basılır
CB = PT + 1.5 + 0.1
CU = IH + KT - FT - 0.1
cubuk = cyl(TX, TY, CB + 1.5, CU - 2.0, 8.5).union(cyl(TX, TY, CU - 2.0, CU, 7.0)).union(cyl(TX, TY, CB, CB + 1.5, 3.2))
# ================= PİL KAPAĞI  (aletsiz: arkada kanca, önde eldivenle çevrilen iki mandal)
# Contası yumuşak: Ø 3 mm silikon SÜNGER fitil. Kapak gövdeye değmez, 0.4 mm açıkta fitilin üstünde durur; fitil 0.9 mm (%30) ezilir
PFC, PFG, PFD, PA = 3.0, 3.4, 1.7, 0.4  # fitil çapı, kanal genişliği, kanal derinliği, açıklık
PT_ = 4.2
PU, PD = -T - PA, -T - PA - PT_  # kapağın üst ve dış yüzü (kapalıyken)
PK = (-1.0, 66.2, 5.2, 61.4)  # fitil orta çizgisi
p = box(PK[0] - 3.4, PK[1] + 3.4, PK[2] - 3.4, PK[3] + 3.4, PD, PU).edges("|Z").fillet(4.0)
p = p.union(box(66.0, 77.0, 8.0, 18.0, PD, PU).edges("|Z and >X").fillet(3.0))  # ip kulağı: kapak düşmesin
p = p.faces("<Z").edges().chamfer(0.8)
p = p.cut(cyl(73.0, 13.0, PD - 1, PU + 1, 3.6))
p = p.cut(halka(PK[0], PK[1], PK[2], PK[3], 3.0, PFG, PU - PFD, PU + 1))
p = p.union(box(BX0 + 0.5, BX1 - 0.5, BY0 + 0.4, BY1 - 0.5, PU - 0.2, -0.15))  # açıklığa giren göbek: ortalar ve pili tutar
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
for q in w.translate((32.6, 30, PD + 0.5)).solids().vals():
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
u = cq.Workplane("XZ").workplane(offset=-YY0).center(ux, uz - 0.2).rect(34, 16.8).extrude(2.6).edges("|Y").fillet(3).faces("<Y").edges().chamfer(0.6)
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


yol = dilim(-17.5, 17.5, KILIT)
for i in (-1, 1):
    yol = yol.union(dilim(i * 74, i * 125, KILIT))
    for a in range(36, 74, 2):  # yokuş: 2 derecelik basamaklar, her biri katman kalınlığından ince
        yol = yol.union(dilim(i * a, i * (a + 2), max(yokus(a + 1), 0.02)))
kol = kol.cut(yol)
MZ_ = DZ - DR  # mıknatıs: 6x3, ekseni kolun dönüş yönünde
kol = kol.cut(cq.Workplane("XZ").workplane(offset=-(DY + 1.55)).center(DX0 - 0.8 - 3.05, MZ_).circle(3.05).extrude(20))
kolk = kol
# kolu ve yayı tutan kapakçık (M3x8 ile göbeğin ucuna vidalanır, kolu sıkmaz)
kpk = yc(GU - 2.4, GU, DY, DZ, 15.0).faces("<X").edges().chamfer(0.8).cut(yc(GU - 5, GU + 1, DY, DZ, 3.4)).cut(yc(GU - 5, GU - 1.2, DY, DZ, 6.4))


# ================= MAKARALAR (çubuğa geçer, kablo aradaki boşluğu DOLDURUNCA sarım sayısı tamam)
def makara(bosluk, kare=False):
    f = 1.6
    d_ic = 10.45
    d_dis = 12.2
    m = cq.Workplane("XY").circle(d_dis / 2).extrude(bosluk + 2 * f)
    for z in (0, bosluk + f):
        m = m.union((cq.Workplane("XY").rect(18, 18) if (kare and z == 0) else cq.Workplane("XY").circle(7.6)).extrude(f).translate((0, 0, z)))
    m = m.cut(cq.Workplane("XY").circle(d_ic / 2).extrude(bosluk + 2 * f))
    # kablo giriş/çıkış çentikleri
    for z in (0, bosluk + f):
        m = m.cut(box(6.0, 12, -0.5, 0.5, z - 0.1, z + f + 0.1))
    return m


SAR = {"X": (25, 12.9), "Y": (62, 31.6), "Z": (52, 26.6)}  # sarım, flanş arası (mm): 0.5 mm dış çaplı tel + küçük pay
mx, my, mz = makara(SAR["X"][1]), makara(SAR["Y"][1]), makara(SAR["Z"][1], True)
# ================= İÇ PARÇALAR (sadece görmek ve çakışma denetimi için)
D = {}
D["pcb"] = box(PX, PX + PCBW, PY, PY + PCBL, PZ, PT)
D["pil"] = box((BX0 + BX1) / 2 - 30.5, (BX0 + BX1) / 2 + 30.5, BY1 - 48.2, BY1 - 0.2, 0.2, 17.2)
klemens = lambda n: box(kx(KART[n][0]) - 5.05, kx(KART[n][0]) + 5.05, ky(KART[n][1]) - 3.75, ky(KART[n][1]) + 3.75, PT, PT + 14.1)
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
D["bacaklar"] = bacak("J2", (-2.54, 2.54), 1.3, 1.9)[0]
for q in bacak("J2", (2.54,), 1.3, 1.9) + bacak("J6", (-3.81, -1.27, 1.27, 3.81), 0.9, 1.5):
    D["bacaklar"] = D["bacaklar"].union(q)
D["ferritX"] = cq.Workplane("XZ").circle(5).extrude(-(X1 - X0)).translate((XC, X0, XZ))
D["ferritY"] = cq.Workplane("YZ").circle(5).extrude(Y1 - Y0).translate((Y0, YY, XZ))
D["ferritZ"] = cyl(ZX, ZY, 0.1, 30.1, 10)
MX = mx.rotate((0, 0, 0), (1, 0, 0), -90).translate((XC, (X0 + X1) / 2 - 5.5, XZ))
MY = my.rotate((0, 0, 0), (0, 1, 0), 90).translate(((Y0 + Y1) / 2 - 17.4, YY, XZ))
MZ = mz.translate((ZX, ZY, 0.1))


def tel(b, n, d=13.2):
    return cq.Workplane("XY").circle(d / 2).circle(6.1).extrude(b).translate((0, 0, 1.6))


D["sargi"] = (
    tel(SAR["X"][1], 0)
    .rotate((0, 0, 0), (1, 0, 0), -90)
    .translate((XC, (X0 + X1) / 2 - 5.5, XZ))
    .union(tel(SAR["Y"][1], 0).rotate((0, 0, 0), (0, 1, 0), 90).translate(((Y0 + Y1) / 2 - 17.4, YY, XZ)))
    .union(tel(SAR["Z"][1], 0).translate((ZX, ZY, 0.1)))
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
