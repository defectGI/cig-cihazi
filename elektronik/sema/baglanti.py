"""1. sayfa: kabloların ve parçaların resimli bağlantısı (montaj için). Kartı KiCad dosyasından çizer."""

from pathlib import Path as Yol
import pcbnew, matplotlib

matplotlib.use("pdf")
import matplotlib.pyplot as plt, numpy as np
from matplotlib.patches import FancyBboxPatch, Rectangle, Circle, Polygon, PathPatch
from matplotlib.path import Path

plt.rcParams["font.family"] = "DejaVu Sans"
plt.rcParams["pdf.fonttype"] = 42
b = pcbnew.LoadBoard(str(Yol(__file__).resolve().parent.parent / "kicad" / "cig-cihazi.kicad_pcb"))
mp = {f.GetReference() for f in b.GetFootprints() if f.GetReference()[0] != "H"}
fig = plt.figure(figsize=(16.5, 11.7))
ax = fig.add_axes([0, 0, 1, 1])
ax.set_xlim(0, 165)
ax.set_ylim(0, 117)
ax.axis("off")
ax.set_aspect("equal")
X0, Y0 = 50, 21
S = 1.03


def tx(x, y):
    return X0 + x * S, Y0 + (66 - y) * S


ax.add_patch(FancyBboxPatch((X0, Y0), 63 * S, 66 * S, boxstyle="round,pad=0,rounding_size=2", fc="#1f6b45", ec="#0f3d27", lw=1.5, zorder=2))
KOY = "#26282c"
for f in b.GetFootprints():
    r = f.GetReference()
    a = None
    for d in f.GraphicalItems():
        if d.GetLayer() == pcbnew.F_Fab and hasattr(d, "GetStart") and d.GetClass() != "MTEXT":
            q = d.GetBoundingBox()
            q = (q.GetLeft() / 1e6, q.GetTop() / 1e6, q.GetRight() / 1e6, q.GetBottom() / 1e6)
            a = q if a is None else (min(a[0], q[0]), min(a[1], q[1]), max(a[2], q[2]), max(a[3], q[3]))
    for p in f.Pads():
        q = p.GetBoundingBox()
        x, y = tx(q.GetLeft() / 1e6, q.GetBottom() / 1e6)
        ax.add_patch(Rectangle((x, y), q.GetWidth() / 1e6 * S, q.GetHeight() / 1e6 * S, fc="#d9b45b" if r[0] != "H" else "white", ec="none", zorder=3))
    if r[0] == "H":
        q = f.GetPosition()
        x, y = tx(q.x / 1e6, q.y / 1e6)
        ax.add_patch(Circle((x, y), 1.5, fc="white", ec="#0f3d27", zorder=4))
        continue
    if a and r in mp:
        x, y = tx(a[0], a[3])
        w, h = (a[2] - a[0]) * S, (a[3] - a[1]) * S
        k = r[0]
        c = {"R": KOY, "C": "#b08d5c", "U": KOY, "Q": KOY, "D": KOY, "J": "#2f6db3", "S": "#c9ccd1", "B": KOY, "Y": "#c9ccd1"}.get(k, KOY)
        if r in ("J1",):
            c = "#c9ccd1"
        if r in ("J6", "J7"):
            c = "#1a1a1a"
        ax.add_patch(Rectangle((x, y), w, h, fc=c, ec="#0a0a0a", lw=0.3, zorder=5))


def pad(ref, n):
    for f in b.GetFootprints():
        if f.GetReference() == ref:
            for p in f.Pads():
                if p.GetNumber() == str(n):
                    q = p.GetPosition()
                    return tx(q.x / 1e6, q.y / 1e6)


for ref in ("J2", "J3", "J4", "J5"):
    for n in (1, 2):
        x, y = pad(ref, n)
        ax.add_patch(Circle((x, y), 1.35, fc="#cfd4da", ec="#555", lw=0.6, zorder=7))
        ax.plot([x - 0.9, x + 0.9], [y - 0.5, y + 0.5], c="#555", lw=1.1, zorder=8)


def tel(p0, p1, p2, p3, c, lw=3.2):
    pa = Path([p0, p1, p2, p3], [1, 4, 4, 4])
    ax.add_patch(PathPatch(pa, fc="none", ec="#222", lw=lw + 1.2, zorder=9, capstyle="round"))
    ax.add_patch(PathPatch(pa, fc="none", ec=c, lw=lw, zorder=10, capstyle="round"))


T = lambda x, y, s, z=9, **k: ax.text(x, y, s, fontsize=z, zorder=20, **{**dict(ha="center", va="center", color="#1c2430"), **k})
W = lambda x, y, s, z=6.5, **k: ax.text(x, y, s, fontsize=z, zorder=20, color="white", ha="center", va="center", fontweight="bold", **k)
# kart üzeri yazılar
for t, (x, y) in {"İŞLEMCİ": tx(31, 46), "X": tx(44.4, 24.6), "Y": tx(26.7, 24.6), "Z": tx(9.05, 24.6)}.items():
    W(x, y, t, 5 if len(t) > 3 else 6)
W(*tx(57.6, 17.5), "YAYIN\nSÜRÜCÜ", 4.6)
W(*tx(55.5, 38), "BUZZER", 5.5)
for r, t in (("J5", "Z"), ("J4", "Y"), ("J3", "X")):
    x = (pad(r, 1)[0] + pad(r, 2)[0]) / 2
    W(x, pad(r, 1)[1] - 2.6, "ANTEN " + t, 5)
W((pad("J2", 1)[0] + pad("J2", 2)[0]) / 2, pad("J2", 1)[1] + 2.7, "PİL", 5.5)


# ---- antenler
def bobin(cx, cy, L, sar, yatay=True, ad="", c="#c9742c", alt=""):
    w, h = (L, 5) if yatay else (5, L)
    ax.add_patch(FancyBboxPatch((cx - w / 2, cy - h / 2), w, h, boxstyle="round,pad=0,rounding_size=1", fc="#4a4a4e", ec="#222", lw=1, zorder=5))
    bw = sar
    n = int(sar / 1.05)
    for i in range(n):
        o = -bw / 2 + (i + 0.5) * bw / n
        ax.add_patch(
            FancyBboxPatch(
                (cx + o - 0.42, cy - 3.3) if yatay else (cx - 3.3, cy + o - 0.42),
                0.84 if yatay else 6.6,
                6.6 if yatay else 0.84,
                boxstyle="round,pad=0,rounding_size=.4",
                fc=c,
                ec="#6b3a10",
                lw=0.4,
                zorder=6,
            )
        )
    for s in (-1, 1):
        o = s * (bw / 2 + 0.8)
        ax.add_patch(
            Rectangle(
                (cx + o - 0.6, cy - 4.1) if yatay else (cx - 4.1, cy + o - 0.6),
                1.2 if yatay else 8.2,
                8.2 if yatay else 1.2,
                fc="#e8651a",
                ec="#7a3208",
                lw=0.5,
                zorder=7,
            )
        )


bobin(142, 80, 46, 13, False)
T(142, 109.5, "X ANTENİ", 12, fontweight="bold")
T(142, 106.4, "çubuk 10 × 100 mm, 25 sarım", 8.5)
bobin(82, 104, 30, 18)
T(82, 111, "Y ANTENİ", 12, fontweight="bold")
T(82, 98.3, "çubuk 10 × 50 mm, 62 sarım", 8.5)
bobin(24, 97, 17, 13, False)
T(24, 111.5, "Z ANTENİ (dik durur)", 12, fontweight="bold")
T(24, 108.6, "çubuk 10 × 30 mm, 52 sarım", 8.5)
A, B = "#f2b705", "#2a9d8f"
x1, x2 = pad("J3", 1), pad("J3", 2)
tel((138.6, 73), (122, 73), (x1[0] + 3, 99), x1, A)
tel((138.6, 87), (124, 90), (x2[0], 103), x2, B)
y1, y2 = pad("J4", 1), pad("J4", 2)
tel((91.4, 100.6), (91.4, 95), (y1[0], 96), y1, A)
tel((72.6, 100.6), (72.6, 95), (y2[0], 96), y2, B)
z1, z2 = pad("J5", 1), pad("J5", 2)
tel((27.4, 103.8), (40, 104), (z1[0], 101), z1, A)
tel((27.4, 90), (42, 90), (z2[0], 97), z2, B)


# ---- pil
def pil(x, y):
    ax.add_patch(FancyBboxPatch((x, y), 34, 27, boxstyle="round,pad=0,rounding_size=1.2", fc="#33363b", ec="#111", lw=1.2, zorder=5))
    for i in range(3):
        yy = y + 2.4 + i * 7.9
        ax.add_patch(Rectangle((x + 2, yy), 28.5, 6.6, fc="#3f77c9" if i % 2 else "#4c86dc", ec="#1d3f75", lw=0.6, zorder=6))
        ax.add_patch(Rectangle((x + 2 + (28.5 if i % 2 == 0 else -1.2), yy + 2.1), 1.2, 2.4, fc="#c9ccd1", ec="#555", lw=0.4, zorder=6))
        T(x + 16, yy + 3.3, "AA 1.5 V", 7, color="white")


pil(1.5, 12)
T(18.5, 41.6, "3 × AA PİL YATAĞI", 12, fontweight="bold")
T(18.5, 9.4, "kablolu, seri (4.5 V)", 8.5)
p, m = pad("J2", 1), pad("J2", 2)
tel((35.5, 15), (56, 13), (p[0] + 1, 17), p, "#d62828")
tel((35.5, 20), (48, 19), (m[0], 19), m, "#3a3d42")
# ---- OLED
ox, oy = tx(31, 33.6)
ax.add_patch(FancyBboxPatch((118, 17), 30, 30, boxstyle="round,pad=0,rounding_size=1", fc="#1d4fa3", ec="#0c2550", lw=1.2, zorder=5))
ax.add_patch(Rectangle((119.5, 22), 27, 17, fc="#0b0d12", ec="#333", zorder=6))
T(133, 31, "14 M  ↗", 13, color="white", fontweight="bold")
pins = ["GND", "VCC", "SCL", "SDA"]
for i, n in enumerate(pins):
    ax.add_patch(Rectangle((128.1 + i * 2.6, 43.3), 1.4, 2.2, fc="#d9b45b", ec="#555", lw=0.4, zorder=7))
    ax.text(128.8 + i * 2.6, 41.4, n, fontsize=4.6, color="white", ha="center", va="center", zorder=20)
T(133, 50.4, '0.96" OLED (4 bacak)', 12, fontweight="bold")
T(133, 13.6, "kablosuz: karttaki sokete düz takılır\nbacak sırası GND-VCC-SCL-SDA olmalı", 8.5)
hx, hy = pad("J6", 4)
ax.annotate("", xy=(hx + 1.4, hy), xytext=(127.4, 44.4), arrowprops=dict(arrowstyle="-|>", lw=2.2, color="white", connectionstyle="arc3,rad=-.12"), zorder=12)
ax.annotate("", xy=(hx + 1.4, hy), xytext=(127.4, 44.4), arrowprops=dict(arrowstyle="-|>", lw=1.2, color="#1d4fa3", connectionstyle="arc3,rad=-.12"), zorder=13)
W((pad("J6", 1)[0] + pad("J6", 4)[0]) / 2, hy + 2.2, "EKRAN SOKETİ", 5)
# ---- yan kol: duvarın dışındaki mıknatıs, karttaki U10 / U11 sensörlerini duvarın arkasından etkiler
ax.plot([47.6, 47.6], [23, 60], c="#6b7280", lw=2.2, zorder=4)
T(47.6, 61.6, "kutu duvarı (delik yok)", 7.5, color="#6b7280", ha="right")
for r_, ad in (("U11", "kol ARA’da"), ("U10", "kol\nKAPALI’da")):
    y = tx(0, 58 if r_ == "U10" else 38)[1]
    ax.add_patch(Rectangle((43.6, y - 1.6), 3.0, 3.2, fc="#c62f35", ec="#5e1013", lw=0.8, zorder=6))
    T(45.1, y, "N", 6, color="white", fontweight="bold")
    T(42.9, y, ad, 8, ha="right")
    a_, b_ = tx(1.95, 58 if r_ == "U10" else 38)
    ax.annotate("", xy=(a_ - 1.2, y), xytext=(46.8, y), arrowprops=dict(arrowstyle="->", lw=1.1, color="#c62f35", ls="--"), zorder=9)
T(42.9, tx(0, 43.5)[1], "kol YAYIN’da: mıknatıs\nikisinden de uzak", 7.5, ha="right", color="#4b5563")
mx_, my_ = tx(5.6, 51)
T(mx_, my_, "TUŞ", 5.5, fontweight="bold")
ux, uy = tx(30.5, 66.3)
T(ux, uy - 3.2, "USB-C: yazılım yükleme (kartı besler, pil şarj etmez)", 8.5)
T(
    82.5,
    5.6,
    "Vidalanacak toplam 8 kablo ucu var: pil (2) + üç anten (2 + 2 + 2). Lehim yok.   Anten uçlarının hangi vidaya geldiği önemli değil; cihaz yönünü ilk aramada kendi öğrenir.",
    9.5,
)
T(82.5, 2.6, "Tek önemli yön pilde: KIRMIZI = +", 9.5, color="#b3181c", fontweight="bold")
fig.savefig("1.pdf")
