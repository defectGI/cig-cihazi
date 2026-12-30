"""Fabrikaya giden dosyaları KiCad'deki şema ve karttan üretir:  elektronik/uretim/

1-gerber.zip            kartın kendisi (gerber + delik)
2-BOM.csv               dizilecek parçalar      (şemadaki MPN ve LCSC alanlarından)
3-CPL.csv               parçaların yeri, açılar JLCPCB'ye göre düzeltilmiş
3-CPL-duzeltmesiz.csv   aynı liste, ham KiCad açıları (başka firmalar için)
sema.pdf                KiCad şemasının çıktısı
yerlesim-cizimi.pdf     hangi parça nerede (kartın üstünde parça numarası yazmıyor)
"""

import csv
import math
import re
import subprocess
import tempfile
import zipfile
from pathlib import Path

import pcbnew

import dizgici
from kicad_oku import KICAD, PROJE, sema

CIKTI = KICAD.parent / "uretim"
KART = KICAD / f"{PROJE}.kicad_pcb"
KATMAN = "F.Cu,In1.Cu,In2.Cu,B.Cu,F.Mask,B.Mask,F.Paste,B.Paste,F.SilkS,B.SilkS,Edge.Cuts"

YONSUZ = re.compile(r"^[RC]_0\d{3}_")  # direnç ve kondansatör: ters dizilse de olur
# Bu ayak izlerinde KiCad'in orijini 1 numaralı bacakta; dizgi makinesi gövdenin ortasını ister.
ORTALA = ("TerminalBlock", "Button_Switch_THT", "Connector_PinSocket_2.54mm")


def calistir(*k):
    subprocess.run(k, check=True, capture_output=True)


def sira(ref):
    return re.sub(r"\d", "", ref), int(re.sub(r"\D", "", ref) or 0)


def gerber(k):
    calistir("kicad-cli", "pcb", "export", "gerbers", str(KART), "-o", f"{k}/", "-l", KATMAN, "--no-x2", "--subtract-soldermask")
    calistir("kicad-cli", "pcb", "export", "drill", str(KART), "-o", f"{k}/", "--format", "excellon", "--excellon-separate-th", "-u", "mm")
    with zipfile.ZipFile(CIKTI / "1-gerber.zip", "w", zipfile.ZIP_DEFLATED) as z:
        for f in sorted(Path(k).iterdir()):
            z.write(f, f.name)


def bom(parca):
    grup = {}
    for ref in sorted(parca, key=sira):
        p = parca[ref]
        if p["mpn"]:  # MPN'i boş olan (J7, SWD) dizilmez
            grup.setdefault((p["mpn"], p["ayakizi"].split(":")[1], p["lcsc"]), []).append((ref, p["deger"]))
    with open(CIKTI / "2-BOM.csv", "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["Comment", "Designator", "Footprint", "LCSC Part #", "MPN", "Qty"])
        for (mpn, iz, lcsc), l in grup.items():
            deger = {d for _, d in l}
            w.writerow([deger.pop() if len(deger) == 1 else mpn, ",".join(r for r, _ in l), iz, lcsc, mpn, len(l)])
    print(f"BOM: {len(grup)} çeşit, {sum(map(len, grup.values()))} parça")


def cpl(kart, parca, dosya, jlc):
    yonlu = 0
    with open(CIKTI / dosya, "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["Designator", "Mid X", "Mid Y", "Layer", "Rotation"])
        for q in sorted(kart.GetFootprints(), key=lambda q: sira(q.GetReference())):
            ref = q.GetReference()
            if not parca.get(ref, {}).get("mpn"):
                continue
            kut, iz = parca[ref]["ayakizi"].split(":")
            x, y = q.GetPosition()
            if kut in ORTALA:
                xs, ys = zip(*(p.GetPosition() for p in q.Pads()))
                x, y = (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2
            aci = q.GetOrientationDegrees()
            if jlc and not YONSUZ.match(iz):
                ox, oy = q.GetPosition()
                don = lambda x, y, a: (x * math.cos(a) + y * math.sin(a), y * math.cos(a) - x * math.sin(a))  # saatin tersine (y aşağı)
                a, ped = math.radians(aci), {}
                for p in q.Pads():
                    ped.setdefault(p.GetNumber(), []).append(don((p.GetPosition().x - ox) / 1e6, (p.GetPosition().y - oy) / 1e6, -a))
                try:
                    ek, kay = dizgici.otur(parca[ref]["lcsc"], ped)
                except ValueError as e:
                    raise SystemExit(f"{ref} ({parca[ref]['lcsc']} {parca[ref]['mpn']}): {e}")
                if math.hypot(*kay) > 0.3:  # daha azı iki kütüphanenin yuvarlaması
                    dx, dy = don(*kay, a)
                    x, y = ox + 1e6 * dx, oy + 1e6 * dy
                aci += ek
                yonlu += 1
            yuz = "Bottom" if q.IsFlipped() else "Top"
            w.writerow([ref, f"{x / 1e6:.3f}mm", f"{-y / 1e6:.3f}mm", yuz, f"{aci % 360:.0f}"])
    if jlc:
        print(f"dizgi: {yonlu} yönlü parça fabrikanın çizimiyle eşlendi")


def cizimler(kart, parca):
    calistir("kicad-cli", "sch", "export", "pdf", str(KICAD / f"{PROJE}.kicad_sch"), "-o", str(CIKTI / "sema.pdf"))

    import matplotlib

    matplotlib.use("pdf")
    import matplotlib.pyplot as plt
    from matplotlib.patches import Circle, Rectangle

    plt.rcParams["font.family"] = "DejaVu Sans"
    mm = lambda v: v / 1e6
    kenar = kart.GetBoardEdgesBoundingBox()
    gen, boy = mm(kenar.GetWidth()), mm(kenar.GetHeight())
    olcek = 180 / gen  # A4'e sığan en büyük ölçek
    fig = plt.figure(figsize=(210 / 25.4, 297 / 25.4))
    ax = fig.add_axes([15 / 210, 60 / 297, 180 / 210, boy * olcek / 297])
    ax.set_xlim(0, gen)
    ax.set_ylim(boy, 0)
    ax.axis("off")
    ax.add_patch(Rectangle((0, 0), gen, boy, fc="white", ec="black", lw=1.5))
    for f in kart.GetFootprints():
        ref = f.GetReference()
        xs, ys = [], []
        for p in f.Pads():
            k = p.GetBoundingBox()
            x, y, w, h = mm(k.GetLeft()), mm(k.GetTop()), mm(k.GetWidth()), mm(k.GetHeight())
            bir = p.GetNumber() in ("1", "A1") and (len(f.Pads()) > 2 or ref[0] == "D")
            ax.add_patch(Rectangle((x, y), w, h, fc="#e2574c" if bir else "#cfd6de", ec="none"))
            xs += [x, x + w]
            ys += [y, y + h]
        if ref.startswith("H"):
            ax.add_patch(Circle((sum(xs) / len(xs), sum(ys) / len(ys)), 1.35, fc="white", ec="black"))
            continue
        x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)
        ax.add_patch(Rectangle((x0, y0), x1 - x0, y1 - y0, fc="none", ec="#51606f", lw=0.5))
        # telin gireceği ağız ve USB'nin ağzı: firmanın önizlemesiyle karşılaştırmak için
        agiz = "tel" if "TerminalBlock" in f.GetFPID().GetUniStringLibId() else "fiş" if ref == "J1" else ""
        if agiz:
            yon = 1 if round(f.GetOrientationDegrees()) % 360 == 0 else -1  # +1: aşağı bakıyor
            ucu = (y1 + 2.2 if yon > 0 else y0 - 2.2) if agiz == "tel" else min(y1 + 1.6, boy - 0.2)
            ok = {"arrowstyle": "<|-", "color": "#0b6e4f", "lw": 2}
            ax.annotate("", ((x0 + x1) / 2, ucu), ((x0 + x1) / 2, (y0 + y1) / 2 + yon * 1.3), arrowprops=ok, zorder=9)
            ax.text((x0 + x1) / 2 + 0.8, ucu - yon * 0.5, agiz, fontsize=8, color="#0b6e4f", ha="left", va="center", fontweight="bold")
        dik = (y1 - y0) > 1.3 * (x1 - x0)
        uzun, kisa = max(x1 - x0, y1 - y0), min(x1 - x0, y1 - y0)
        punto = min(11, 0.9 * kisa * olcek * 2.83, 1.5 * uzun * olcek * 2.83 / len(ref))
        ax.text((x0 + x1) / 2, (y0 + y1) / 2, ref, fontsize=punto, ha="center", va="center", rotation=90 if dik else 0, fontweight="bold")
    rev = kart.GetTitleBlock().GetRevision()
    fig.text(15 / 210, 280 / 297, f"Yerleşim çizimi, kart sürümü {rev}", fontsize=15, fontweight="bold")
    fig.text(
        15 / 210,
        273 / 297,
        f"Üst yüz, {olcek:.1f} kat büyük. Kırmızı: 1 numaralı bacak (diyotta çizgili uç). Yeşil ok: telin ya da fişin girdiği ağız.",
        fontsize=9.5,
    )
    fig.savefig(CIKTI / "yerlesim-cizimi.pdf")


def main():
    CIKTI.mkdir(exist_ok=True)
    parca, _ = sema()
    kart = pcbnew.LoadBoard(str(KART))
    with tempfile.TemporaryDirectory() as k:
        gerber(k)
    bom(parca)
    cpl(kart, parca, "3-CPL.csv", True)
    cpl(kart, parca, "3-CPL-duzeltmesiz.csv", False)
    cizimler(kart, parca)
    print("yazıldı:", ", ".join(sorted(p.name for p in CIKTI.iterdir())))


if __name__ == "__main__":
    main()
