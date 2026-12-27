"""Baskı dosyaları (stl/, tablaya konacak yönde) ve montaj (step/montaj.step)."""

from pathlib import Path

import trimesh

from kutu import *

BURA = Path(__file__).parent
STL, STEP = BURA / "stl", BURA / "step"
STL.mkdir(exist_ok=True)
STEP.mkdir(exist_ok=True)

X, Y = (1, 0, 0), (0, 1, 0)
don = lambda ad, eksen=X, aci=0: PARCA[ad].rotate((0, 0, 0), eksen, aci)
BASKI = {
    "govde": don("govde"),
    "kapak": don("kapak", X, 180),  # yazılı yüz tablada: film en düz yüze yapışır
    "pil-kapagi": don("pil-kapagi"),
    "usb-kapagi": don("usb-kapagi", X, -90),
    "yan-kol": don("yan-kol", Y, -90),
    "kol-kapagi": don("kol-kapagi", Y, -90),
    "tus-cubugu": don("tus-cubugu", X, 180),
    "pil-mandali-2adet": don("mandal1"),
    "mandal-burcu-2adet": don("burc1"),
    "makara-X-25sarim": mx,
    "makara-Y-62sarim": my,
    "makara-Z-52sarim": mz,
    "yardimci-ferrit-kalibi": YARDIMCI["yardimci-ferrit-kalibi"],
    "yardimci-sarma-mili": YARDIMCI["yardimci-sarma-mili"],
}
TURUNCU, KOYU = (0.93, 0.42, 0.13), (0.22, 0.25, 0.29)
RENK = {
    "govde": KOYU,
    "tus-cubugu": (0.8, 0.8, 0.82),
    "miknatis": (0.75, 0.77, 0.8),
    "yay": (0.75, 0.77, 0.8),
    "mandal1": (0.98, 0.78, 0.2),
    "mandal2": (0.98, 0.78, 0.2),
    "burc1": (0.55, 0.57, 0.6),
    "burc2": (0.55, 0.57, 0.6),
    "kol-kapagi": (0.22, 0.25, 0.29),
    "bacaklar": (0.75, 0.77, 0.8),
    "pcb": (0.1, 0.42, 0.25),
    "pil": (0.2, 0.2, 0.2),
    "klemens": (0.15, 0.45, 0.75),
    "ekran": (0.1, 0.12, 0.2),
    "usb": (0.75, 0.77, 0.8),
    "anahtar": (0.75, 0.77, 0.8),
    "buzzer": (0.1, 0.1, 0.1),
    "sargi": (0.8, 0.45, 0.2),
    "ferritX": (0.25, 0.25, 0.27),
    "ferritY": (0.25, 0.25, 0.27),
    "ferritZ": (0.25, 0.25, 0.27),
}

if __name__ == "__main__":
    for ad, s in BASKI.items():
        k = s.val().BoundingBox()
        dosya = str(STL / f"{ad}.stl")
        cq.exporters.export(s.translate((-k.xmin, -k.ymin, -k.zmin)), dosya, tolerance=0.03, angularTolerance=0.12)
        m = trimesh.load(dosya)
        assert m.is_watertight, f"{ad}.stl kapalı değil"
        b = " x ".join(f"{v:.1f}" for v in m.extents)
        print(f"{ad:18s} {b:24s} mm   {m.volume / 1000:5.1f} cm3   ASA {m.volume / 1000 * 1.07:.0f} g, PETG {m.volume / 1000 * 1.27:.0f} g")
    a = cq.Assembly(name="cig-cihazi")
    for ad, s in {**PARCA, **D}.items():
        a.add(s, name=ad, color=cq.Color(*RENK.get(ad, TURUNCU)))
    a.export(str(STEP / "montaj.step"), write_pcurves=False)  # pcurve olmadan dosya üçte bire iner
