"""Ön filmin ve bandının 1:1 kesim şablonu: stl/on-film-sablonu.pdf"""

from pathlib import Path
import matplotlib

matplotlib.use("pdf")
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch, Rectangle, Circle
from kutu import *

plt.rcParams["font.family"] = "DejaVu Sans"
f = plt.figure(figsize=(210 / 25.4, 297 / 25.4))
ax = f.add_axes([0, 0, 1, 1])
ax.set_xlim(0, 210)
ax.set_ylim(0, 297)
ax.axis("off")
ax.set_aspect("equal")
w, h = FX1 - FX0 - 0.4, FY1 - FY0 - 0.4


def ciz(X, Y, bant):
    dx, dy = X - FX0 - 0.2, Y - FY0 - 0.2
    ax.add_patch(FancyBboxPatch((X, Y), w, h, boxstyle="round,pad=0,rounding_size=2.8", fc="#fbe3c8" if bant else "#e6f0f8", ec="k", lw=0.8))
    d = dict(fc="white", ec="#b3181c" if bant else "#7a8592", lw=0.8, ls="-" if bant else "--")
    ax.add_patch(Circle((TX + dx, TY + dy), 6.4, **d))
    ax.add_patch(Circle((bx + dx, by + dy), 7.7, **d))
    ax.add_patch(Rectangle((OX - 12.6 + dx, OY - 7.2 + dy), 25.2, 14.4, **d))
    ax.add_patch(Circle((kx(KART["D3"][0]) + dx, ky(KART["D3"][1]) + dy), 1.9, **d))


t = lambda x, y, s, z=10, **k: ax.text(x, y, s, fontsize=z, va="center", **k)
t(20, 275, "Ön film şablonu, 1:1", 16, fontweight="bold")
t(20, 266, "Yazdırırken ölçek %100 olsun. Kontrol: alttaki çizgi tam 50 mm olmalı.", 9.5)
ax.plot([20, 70], [257, 257], c="k", lw=1)
[ax.plot([x, x], [255.5, 258.5], c="k", lw=1) for x in (20, 70)]
t(72, 257, "50 mm", 9)
ciz(20, 205, False)
t(100, 232, "1) Şeffaf PET film, 0,2 mm", 11, fontweight="bold")
t(100, 225, "Sadece dış çizgiden kes. İçinde delik AÇMA.", 9.5)
t(100, 219, "Kesikli çizgiler alttaki deliklerin yeri.", 9.5)
ciz(20, 150, True)
t(100, 177, "2) Çift taraflı ince bant (0,1–0,2 mm)", 11, fontweight="bold")
t(100, 170, "Kırmızı şekillerin içini kesip çıkar.", 9.5)
t(100, 164, "Turuncu kalan yer kapağa yapışır, boşluk kalmasın.", 9.5)
f.savefig(Path(__file__).parent / "stl" / "on-film-sablonu.pdf")
