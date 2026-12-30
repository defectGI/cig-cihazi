"""2-4. sayfalar: devrenin anlatım için sadeleştirilmiş çizimi. Asıl şema ../kicad; devre değişirse burayı da elle güncelle."""

import matplotlib

matplotlib.use("pdf")
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, Polygon, Circle, Arc

plt.rcParams["font.family"] = "DejaVu Sans"
plt.rcParams["pdf.fonttype"] = 42
K = "#14181f"
M = "#0b4f8a"


class S:
    def __init__(s, no, baslik, alt):
        s.f = plt.figure(figsize=(16.5, 11.7))
        s.a = s.f.add_axes([0, 0, 1, 1])
        s.a.set_xlim(0, 165)
        s.a.set_ylim(0, 117)
        s.a.axis("off")
        s.t(6, 110, baslik, 17, ha="left", fontweight="bold")
        s.t(6, 105, alt, 10, ha="left", color="#4a5260")
        s.t(159, 110, f"{no} / 4", 12, ha="right", color="#4a5260")
        s.no = no

    def t(s, x, y, m, z=9, **k):
        s.a.text(x, y, m, fontsize=z, **{**dict(ha="center", va="center", color=K), **k})

    def l(s, *p, **k):
        s.a.plot([q[0] for q in p], [q[1] for q in p], color=K, lw=1.3, solid_capstyle="round", **k)

    def d(s, x, y):
        s.a.add_patch(Circle((x, y), 0.45, fc=K, ec=K, zorder=5))

    def o(s, x, y):
        s.a.add_patch(Circle((x, y), 0.6, fc="white", ec=K, lw=1.3, zorder=5))

    def gnd(s, x, y):
        for i, w in enumerate((1.6, 1.0, 0.4)):
            s.l((x - w, y - i * 0.7), (x + w, y - i * 0.7))

    def v(s, x, y, m):
        s.l((x - 1.5, y), (x + 1.5, y))
        s.t(x, y + 1.7, m, 8.5, color="#a3231f", fontweight="bold")

    def R(s, x, y, x2, y2, m, yan="s"):
        dik = x == x2
        c = ((x + x2) / 2, (y + y2) / 2)
        h = 2.6
        if dik:
            a, b = sorted((y, y2))
            s.l((x, a), (x, c[1] - h))
            s.l((x, c[1] + h), (x, b))
            s.a.add_patch(Rectangle((x - 1, c[1] - h), 2, 2 * h, fc="white", ec=K, lw=1.3))
            s.t(x + (1.8 if yan == "s" else -1.8), c[1], m, 8.5, ha="left" if yan == "s" else "right")
        else:
            a, b = sorted((x, x2))
            s.l((a, y), (c[0] - h, y))
            s.l((c[0] + h, y), (b, y))
            s.a.add_patch(Rectangle((c[0] - h, y - 1), 2 * h, 2, fc="white", ec=K, lw=1.3))
            s.t(c[0], y + 2.4, m, 8.5)

    def C(s, x, y, x2, y2, m, yan="s"):
        dik = x == x2
        c = ((x + x2) / 2, (y + y2) / 2)
        g = 0.6
        if dik:
            a, b = sorted((y, y2))
            s.l((x, a), (x, c[1] - g))
            s.l((x, c[1] + g), (x, b))
            s.l((x - 1.8, c[1] - g), (x + 1.8, c[1] - g))
            s.l((x - 1.8, c[1] + g), (x + 1.8, c[1] + g))
            s.t(x + (2.5 if yan == "s" else -2.5), c[1], m, 8.5, ha="left" if yan == "s" else "right")
        else:
            a, b = sorted((x, x2))
            s.l((a, y), (c[0] - g, y))
            s.l((c[0] + g, y), (b, y))
            s.l((c[0] - g, y - 1.8), (c[0] - g, y + 1.8))
            s.l((c[0] + g, y - 1.8), (c[0] + g, y + 1.8))
            s.t(c[0], y + 3.2, m, 8.5)

    def L(s, x, y, x2, y2, m, n=5):
        r = 1.3
        dik = x == x2
        if dik:
            c = (y + y2) / 2
            s.l((x, min(y, y2)), (x, c - n * r))
            s.l((x, c + n * r), (x, max(y, y2)))
            for i in range(n):
                s.a.add_patch(Arc((x, c - n * r + r + 2 * r * i), 2.4, 2 * r, theta1=-90, theta2=90, color=K, lw=1.5))
            s.l((x - 1.4, c - n * r), (x - 1.4, c + n * r))
            s.l((x - 2, c - n * r), (x - 2, c + n * r))
            s.t(x - 3.2, c, m, 8.5, ha="right")
        else:
            c = (x + x2) / 2
            s.l((min(x, x2), y), (c - n * r, y))
            s.l((c + n * r, y), (max(x, x2), y))
            for i in range(n):
                s.a.add_patch(Arc((c - n * r + r + 2 * r * i, y), 2 * r, 2.6, theta1=0, theta2=180, color=K, lw=1.5))
            s.l((c - n * r, y + 2.0), (c + n * r, y + 2.0))
            s.l((c - n * r, y + 2.6), (c + n * r, y + 2.6))
            s.t(c, y + 5.6, m, 9)

    def fet(s, x, y, m, g=None, boy=6):  # drain (x,y) üstte, source altta GND, kapı solda. Dönüş: kapı noktası
        ym = y - boy / 2
        s.l((x, y), (x, ym + 1.3), (x - 1.6, ym + 1.3))
        s.l((x - 1.6, ym - 1.3), (x, ym - 1.3), (x, y - boy))
        s.l((x - 1.6, ym - 1.9), (x - 1.6, ym + 1.9))
        s.l((x - 2.3, ym - 1.6), (x - 2.3, ym + 1.6))
        s.l((x - 2.3, ym), (x - 3.6, ym))
        s.t(x + 0.9, ym, m, 7.5, ha="left")
        if g:
            s.t(x - 4.0, ym, g, 7.5, ha="right", color=M)
        return x - 3.6, ym

    def D(s, x, y, x2, y2, m, sch=False):  # anot (x,y) -> katot (x2,y2), dikey yukarı
        c = (y + y2) / 2
        s.l((x, y), (x, c - 1))
        s.l((x, c + 1), (x, y2))
        s.a.add_patch(Polygon([(x - 1.4, c - 1), (x + 1.4, c - 1), (x, c + 1)], fc="white", ec=K, lw=1.3))
        s.l((x - 1.4, c + 1), (x + 1.4, c + 1))
        s.t(x + 2.2, c, m, 8.5, ha="left")

    def net(s, x, y, m, yon="r"):
        w = len(m) * 0.98 + 3
        X = (
            [(x, y), (x + 1.3, y + 1.5), (x + w, y + 1.5), (x + w, y - 1.5), (x + 1.3, y - 1.5)]
            if yon == "r"
            else [(x, y), (x - 1.3, y + 1.5), (x - w, y + 1.5), (x - w, y - 1.5), (x - 1.3, y - 1.5)]
        )
        s.a.add_patch(Polygon(X, fc="#eaf2fa", ec=M, lw=1.1))
        s.t(x + (w / 2 + 0.4 if yon == "r" else -w / 2 - 0.4), y, m, 8, color=M)

    def ic(s, x, y, w, h, m, pins, z=9):  # pins: (yan,konum,ad,no)
        s.a.add_patch(Rectangle((x, y), w, h, fc="#f6f7f9", ec=K, lw=1.6))
        s.t(x + w / 2, y + h / 2, m, z, fontweight="bold")
        for yan, k, ad, no in pins:
            if yan == "l":
                s.t(x + 0.8, y + k, ad, 8, ha="left")
                s.t(x - 0.5, y + k + 1.0, no, 6.5, ha="right", color="#667")
            if yan == "r":
                s.t(x + w - 0.8, y + k, ad, 8, ha="right")
                s.t(x + w + 0.5, y + k + 1.0, no, 6.5, ha="left", color="#667")
            if yan == "t":
                s.t(x + k, y + h - 1.3, ad, 8)
                s.t(x + k + 0.6, y + h + 0.9, no, 6.5, ha="left", color="#667")
            if yan == "b":
                s.t(x + k, y + 1.3, ad, 8)
                s.t(x + k + 0.6, y - 0.9, no, 6.5, ha="left", color="#667")

    def op(s, x, y, m):  # + girişi (x,y+3), - girişi (x,y-3), çıkış (x+12,y)
        s.a.add_patch(Polygon([(x, y + 6), (x, y - 6), (x + 12, y)], fc="#f6f7f9", ec=K, lw=1.6))
        s.t(x + 1.6, y + 3, "+", 11)
        s.t(x + 1.6, y - 3, "−", 11)
        s.t(x + 4.9, y, m, 8, fontweight="bold")

    def son(s):
        s.f.savefig(f"{s.no}.pdf")
        plt.close(s.f)


# ------------------------------------------------------------------ 2: yayın
s = S(
    2,
    "Yayın katı ve X anteni",
    "Yayında PB0 kısa darbelerle bobin-kondansatör salıncağını iter. Aramada Q2 bobinin alt ucunu GND’ye sabitler ve aynı anten alıcı olur.",
)
y = 76
s.net(22, y, "TXPWM  PB0", "l")
s.l((22, y), (31, y))
s.d(26, y)
s.R(26, y, 26, y + 12, "R12 10k", "l")
s.v(26, y + 12, "3V3")
s.ic(31, y - 6, 17, 12, "U9\n74AC04", [("l", 6, "", "1,3,5,9,11,13"), ("r", 6, "", "2,4,6,8,10,12"), ("t", 8.5, "", "14"), ("b", 8.5, "", "7")])
s.l((39.5, y + 6), (39.5, y + 10))
s.v(39.5, y + 10, "3V3")
s.l((39.5, y - 6), (39.5, y - 7.5))
s.gnd(39.5, y - 7.5)
s.t(32, y - 8.6, "6 kapı\nparalel", 8)
s.t(44.5, y + 12.5, "C17 100n, C18 10µ", 8, ha="left")
s.l((48, y), (66, y))
s.d(58, y)
s.t(61, y + 1.8, "DRV", 8.5, fontweight="bold")
g = s.fet(58, y - 11, "Q2 AO3400A")
s.l((58, y), (58, y - 11))
s.gnd(58, y - 17)
s.l(g, (50, g[1]))
s.d(52, g[1])
s.net(50, g[1], "HOLD  PB2", "l")
s.R(52, g[1], 52, g[1] - 8, "R13\n100k", "l")
s.gnd(52, g[1] - 8)
s.o(66, y)
s.t(66, y - 2.3, "J3-1", 8)
s.L(66.6, y, 87.4, y, "X ANTENİ   25 sarım ≈ 68 µH")
s.o(88, y)
s.t(88, y - 2.3, "J3-2", 8)
s.l((88.6, y), (152, y))
s.d(94, y)
s.t(94.5, y + 1.8, "MX  (yayında ≈ 15 V)", 8.5, ha="left", fontweight="bold")
s.C(94, y, 94, y - 14, "C22\n1n", "l")
s.gnd(94, y - 14)
for i, (c, q, p) in enumerate(
    (("C23\n47p", "Q10", "PB5"), ("C24\n100p", "Q11", "PB6"), ("C25\n180p", "Q12", "PB7"), ("C26\n330p", "Q13", "PB8"), ("C27\n680p", "Q14", "PB9"))
):
    x = 103 + i * 10
    s.d(x, y)
    s.C(x, y, x, y - 8, c)
    s.fet(x, y - 8, q, p)
    s.gnd(x, y - 14)
s.t(123, y - 20, "BSS138 × 5: işlemci hangi kondansatörün devrede olacağını seçer (otomatik ayar). C22–C27: C0G", 8.5)
s.d(120, y)
s.R(120, y, 120, y + 12, "R18 1M")
s.l((120, y + 12), (120, y + 14))
s.net(120, y + 15.5, "TEST  PB1")
s.l((120, y + 14), (120, y + 15.5))
s.l((152, y), (152, y + 15.5))
s.d(152, y)
s.net(152, y + 15.5, "ALICIYA", "l")
y = 30
s.net(22, y, "MX", "l")
s.C(22, y, 34, y, "C19 10p")
s.l((34, y), (52, y))
s.d(36, y)
s.C(36, y, 36, y - 11, "C20 100p")
s.gnd(36, y - 11)
s.d(46, y)
s.R(46, y, 46, y + 11, "R14 100k")
s.l((46, y + 11), (48, y + 11))
s.net(48, y + 11, "VMID")
s.net(52, y, "TXMON  PA3")
s.t(22, y + 17, "Yayın izleme: antendeki gerilimi ≈ 1/12 küçültür", 9, ha="left", fontweight="bold")
s.t(92, y + 17, "Orta gerilim (yükselteçlerin sıfır noktası)", 9, ha="left", fontweight="bold")
s.v(98, y + 12, "AVCC")
s.R(98, y + 12, 98, y, "R15 100k")
s.R(98, y, 98, y - 11, "R16 100k")
s.gnd(98, y - 11)
s.d(98, y)
s.l((98, y), (120, y))
s.d(114, y)
s.C(114, y, 114, y - 11, "C21 1µ")
s.gnd(114, y - 11)
s.net(120, y, "VMID  1.65 V")
s.son()
# ------------------------------------------------------------------ 3: alıcı
s = S(3, "Alıcı (aynı devre X, Y ve Z için üç kere var)", "İki çıkış da sürekli ölçülür: uzakta yüksek kazanç, yakında (doyunca) düşük kazanç kullanılır.")
y = 76
s.net(20, y, "MX / MY / MZ", "l")
s.C(20, y, 32, y, "X: C28 47p\nY, Z: C40, C51 1n")
s.l((32, y), (52, y))
s.d(35, y)
s.D(35, y, 35, y + 9, "D4 / D5 / D6")
s.v(35, y + 9, "AVCC")
s.D(35, y - 9, 35, y, "BAV99")
s.gnd(35, y - 9)
s.d(46, y)
s.R(46, y, 46, y - 12, "1M", "l")
s.l((46, y - 12), (46, y - 14))
s.net(46, y - 15.5, "VMID", "l")
s.l((46, y - 14), (46, y - 15.5))


def kat(x, y, rg, ad):
    s.op(x, y, ad)
    s.l((x, y - 3), (x - 3, y - 3), (x - 3, y - 11))
    s.d(x - 3, y - 11)
    s.R(x - 3, y - 11, x + 15, y - 11, "2.2k")
    s.l((x + 15, y - 11), (x + 15, y))
    s.d(x + 15, y)
    s.R(x - 3, y - 11, x - 3, y - 22, rg)
    s.C(x - 3, y - 22, x - 3, y - 30, "100n")
    s.gnd(x - 3, y - 30)
    s.l((x + 12, y), (x + 15, y))


kat(52, y - 3, "220", "A")
s.t(58, y + 6, "OPA2365  (U2 = X, U3 = Y, U4 = Z)", 8.5)
s.t(58, y - 38.5, "kazanç 1 + 2200/220 = 11", 9)
s.l((67, y - 3), (88, y - 3))
s.d(74, y - 3)
s.l((74, y - 3), (74, y + 14))
s.R(74, y + 14, 90, y + 14, "1k")
s.d(92, y + 14)
s.l((90, y + 14), (100, y + 14))
s.C(92, y + 14, 92, y + 4, "330p")
s.gnd(92, y + 4)
s.net(100, y + 14, "DÜŞÜK KAZANÇ  PA4 / PA5 / PA6")
kat(88, y - 6, "100", "B")
s.t(94, y - 41.5, "kazanç 1 + 2200/100 = 23", 9)
s.R(103, y - 6, 119, y - 6, "1k")
s.d(121, y - 6)
s.l((119, y - 6), (127, y - 6))
s.C(121, y - 6, 121, y - 16, "330p")
s.gnd(121, y - 16)
s.net(127, y - 6, "YÜKSEK KAZANÇ  PA0 / PA1 / PA2")
y = 26
s.t(6, y + 7, "Y ve Z antenlerinin girişi (X’inki 2. sayfada)", 10, ha="left", fontweight="bold")
for x, a, j, t, c, bl in (
    (24, "Y", "J4", "62 sarım\n≈ 199 µH", "C34 330p", (("15p", "PC13"), ("33p", "PC14"), ("47p", "PC15"), ("100p", "PB4"), ("180p", "PB3"))),
    (106, "Z", "J5", "52 sarım\n≈ 94 µH", "C46 820p", (("47p", "PB12"), ("100p", "PB13"), ("180p", "PB14"), ("330p", "PB15"))),
):
    s.L(x, y - 16, x, y, f"{a} ANTENİ\n{t}\n({j})", 4)
    s.gnd(x, y - 16)
    s.l((x, y), (x + 8 + len(bl) * 8.6 + 3, y))
    s.d(x + 5, y)
    s.t(x + 2.5, y + 1.8, "M" + a, 8.5, fontweight="bold")
    s.C(x + 5, y, x + 5, y - 14, c.replace(" ", "\n"))
    s.gnd(x + 5, y - 14)
    for i, (v, p) in enumerate(bl):
        X = x + 16 + i * 8.6
        s.d(X, y)
        s.C(X, y, X, y - 8, v)
        s.fet(X, y - 8, "", p)
        s.gnd(X, y - 14)
    s.net(x + 11 + len(bl) * 8.6, y, "ALICI " + a)
s.son()
# ------------------------------------------------------------------ 4: besleme
s = S(
    4, "Besleme, USB, işlemci ve kullanıcı parçaları", "USB takılınca Q1 pili ayırır, kart USB’den beslenir (kol KAPALI’da olmamalı). Pil USB’den şarj edilmez."
)
y = 90
s.net(18, y, "J2-1  PİL +", "l")
s.l((18, y), (42, y))
s.d(33, y)
s.t(33, y + 1.8, "BAT+", 8.5, fontweight="bold")
s.ic(42, y - 3, 12, 6, "Q1\nAO3401A", [("l", 3, "", "D"), ("r", 3, "", "S"), ("b", 6, "", "G")], 8)
s.l((54, y), (76, y))
s.d(62, y)
s.t(62, y + 1.8, "VSYS", 8.5, fontweight="bold")
s.l((48, y - 3), (48, y - 10))
s.d(48, y - 10)
s.net(42, y - 10, "VBUS", "l")
s.l((42, y - 10), (62, y - 10))
s.D(62, y - 10, 62, y, "D1\nB5819W")
s.R(48, y - 10, 48, y - 20, "R1 5k1")
s.gnd(48, y - 20)
s.R(33, y, 33, y - 10, "R2 100k", "l")
s.d(33, y - 10)
s.l((33, y - 10), (27, y - 10))
s.net(24, y - 14.5, "VBATS  PA7", "l")
s.l((27, y - 10), (24, y - 14.5))
s.R(33, y - 10, 33, y - 20, "R3 100k\n+ C5 100n")
s.gnd(33, y - 20)
for yy, u, o, a, b in ((y, "U6", "3V3  işlemci, ekran, sürücü", "C1\n10µ", "C2\n22µ"), (y - 18, "U7", "AVCC  yükselteçler, ADC", "C3\n10µ", "C4\n22µ")):
    s.l((76, yy), (88, yy))
    s.d(80, yy)
    s.C(80, yy, 80, yy - 9, a)
    s.gnd(80, yy - 9)
    s.ic(88, yy - 4, 18, 8, u + "\nAP2112K-3.3", [("l", 4, "", "1"), ("r", 4, "", "5"), ("b", 9, "", "2"), ("l", 1.3, "", "3")], 8.5)
    s.l((86, yy - 2.7), (88, yy - 2.7))
    s.t(85.2, yy - 2.7, "EN" if u == "U6" else "3V3", 7.5, ha="right")  # AVCC ancak 3V3 kalkınca açılır
    s.l((97, yy - 4), (97, yy - 7))
    s.gnd(97, yy - 7)
    s.l((106, yy), (118, yy))
    s.d(112, yy)
    s.C(112, yy, 112, yy - 9, b)
    s.gnd(112, yy - 9)
    s.net(118, yy, o)
s.d(76, y)
s.l((76, y), (76, y - 18))
y = 30
s.ic(8, y, 15, 26, "J1\nUSB-C", [("r", 23, "VBUS", ""), ("r", 18, "D+", ""), ("r", 13, "D−", ""), ("r", 8, "CC1", ""), ("r", 3, "CC2", "")])
s.l((23, y + 23), (28, y + 23))
s.net(28, y + 23, "VBUS")
s.ic(33, y + 10.5, 13, 10, "U8\nUSBLC6", [("l", 7.5, "", "3"), ("l", 2.5, "", "1"), ("r", 7.5, "", "4"), ("r", 2.5, "", "6")], 8)
s.l((23, y + 18), (33, y + 18))
s.l((23, y + 13), (33, y + 13))
s.l((46, y + 18), (49, y + 18))
s.net(49, y + 18, "USB_DP  PA12")
s.l((46, y + 13), (49, y + 13))
s.net(49, y + 13, "USB_DM  PA11")
s.R(23, y + 8, 37, y + 8, "")
s.t(30, y + 5.8, "R4 5.1k", 8)
s.gnd(39, y + 7)
s.l((37, y + 8), (39, y + 8), (39, y + 7))
s.R(23, y + 3, 37, y + 3, "")
s.t(30, y + 0.8, "R5 5.1k", 8)
s.gnd(39, y + 2)
s.l((37, y + 3), (39, y + 3), (39, y + 2))
x = 78
s.t(x, 57.5, "İşlemci U1 (STM32G431CBT6) çevresi", 10, ha="left", fontweight="bold")
sat = (
    ("PF0 / PF1", "Y1 24 MHz kristal, C13 C14 10p"),
    ("NRST", "C12 100n → GND"),
    ("PB8 (BOOT0)", "R7 10k → GND,  SW4 BOOT tuşu + R6 1k → 3V3"),
    ("EN  (U6)", "U10 mıknatıs sensörü: kol KAPALI’dayken GND,  R41 100k → VSYS"),
    ("MODE  PA10", "U11 mıknatıs sensörü: kol ARA’dayken GND"),
    ("BTN  PA15", "SW3 menü tuşu: basınca GND"),
    ("LED  PB11", "R11 1k → D3 → GND"),
    ("BUZ  PB10", "Q3 AO3400A → BZ1 → 3V3  (D2 ters diyot, R10 100k)"),
    ("SCL PA9  SDA PA8", "J6 ekran, U5 LSM6DS3TR-C (adres 0x6A),  R8 R9 5.1k → 3V3"),
    ("PA13 / PA14", "J7 SWD (boş)"),
    ("VDD, VBAT", "3V3,  C6–C9 10µ"),
    ("VDDA, VREF+", "AVCC,  C10 100n, C11 1µ"),
)
for i, (a, b) in enumerate(sat):
    yy = 53 - i * 4.1
    s.net(x + 22, yy, a, "l")
    s.t(x + 24, yy, b, 9, ha="left")
s.son()
