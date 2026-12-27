"""Kutunun bilmesi gereken kart ölçülerini KiCad'den çıkarır:  mekanik/kart_konumlari.json

Kartta bir vida deliği, tuş, USB ya da sensör yer değiştirirse kutu bunu buradan öğrenir.
    make -C elektronik konum      yazar
    ... --denetle                 yazmaz, dosya eskimişse çıkış kodu 1
"""
import json
import sys

import pcbnew

from kicad_oku import KICAD, PROJE

DOSYA = KICAD.parent.parent / "mekanik" / "kart_konumlari.json"
LAZIM = ("J1", "J2", "J3", "J4", "J5", "J6", "SW3", "BZ1", "D3", "U10", "U11")


def konumlar():
    kart = pcbnew.LoadBoard(str(KICAD / f"{PROJE}.kicad_pcb"))
    kenar = kart.GetBoardEdgesBoundingBox()
    cizgi = 0.1  # kart dış çizgisinin kalınlığı
    mm = lambda v: round(v / 1e6, 3)
    s = {"boyut": [round(mm(kenar.GetWidth()) - cizgi, 2), round(mm(kenar.GetHeight()) - cizgi, 2), mm(kart.GetDesignSettings().GetBoardThickness())]}
    s["delikler"] = {}
    for f in sorted(kart.GetFootprints(), key=lambda f: f.GetReference()):
        ref, p = f.GetReference(), f.GetPosition()
        if ref.startswith("H"):
            s["delikler"][ref] = [mm(p.x), mm(p.y)]
        elif ref in LAZIM:
            if ref in ("J2", "J3", "J4", "J5", "J6"):  # delikli konnektör: bacakların ortası
                xs, ys = zip(*(q.GetPosition() for q in f.Pads()))
                s[ref] = [mm((min(xs) + max(xs)) / 2), mm((min(ys) + max(ys)) / 2)]
            else:
                s[ref] = [mm(p.x), mm(p.y)]
    return s


if __name__ == "__main__":
    yeni = json.dumps(konumlar(), indent=2, ensure_ascii=False) + "\n"
    if "--denetle" in sys.argv:
        ayni = DOSYA.exists() and DOSYA.read_text(encoding="utf-8") == yeni
        print("kart konumları kutuyla aynı" if ayni else "HATA: kart değişmiş. Çalıştır: make -C elektronik konum && make -C mekanik")
        sys.exit(0 if ayni else 1)
    DOSYA.write_text(yeni, encoding="utf-8")
    print("yazıldı:", DOSYA.name)
