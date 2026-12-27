"""Şema ile kart aynı mı, kart kurallara uyuyor mu?   Hata varsa çıkış kodu 1.

Kart ya da şema her değiştiğinde çalıştır:  make -C elektronik denetle
"""

import re
import sys
import tempfile
from collections import Counter
from pathlib import Path

import pcbnew

from kicad_oku import KICAD, PROJE, sema

# DRC'de bilerek kabul edilenler. Gerekçeleri belgeler/3-elektronik.md'de.
KABUL = {"lib_footprint_issues", "lib_footprint_mismatch", "silk_overlap", "silk_edge_clearance", "via_dangling"}


def main():
    hata = []
    parca, sema_ag = sema()
    kart = pcbnew.LoadBoard(str(KICAD / f"{PROJE}.kicad_pcb"))
    kart_ag, kart_parca = {}, {}
    for f in kart.GetFootprints():
        ref = f.GetReference()
        if re.fullmatch(r"H\d+", ref):  # vida delikleri şemada yok
            continue
        kart_parca[ref] = (f.GetValue(), f.GetFPIDAsString())
        for p in f.Pads():
            if p.GetNetname():
                kart_ag[ref, p.GetNumber()] = p.GetNetname()
    for ref in sorted(set(parca) ^ set(kart_parca)):
        hata.append(f"{ref}: sadece {'şemada' if ref in parca else 'kartta'} var")
    for ref in sorted(set(parca) & set(kart_parca)):
        d, a = kart_parca[ref]
        if d != parca[ref]["deger"]:
            hata.append(f"{ref}: değer şemada {parca[ref]['deger']}, kartta {d}")
        if a != parca[ref]["ayakizi"]:
            hata.append(f"{ref}: ayak izi şemada {parca[ref]['ayakizi']}, kartta {a}")
    bagsiz = lambda n: n is None or n.startswith("unconnected-")
    for k in sorted(set(sema_ag) | set(kart_ag)):
        a, b = sema_ag.get(k), kart_ag.get(k)
        if a != b and not (bagsiz(a) and bagsiz(b)):
            hata.append(f"{k[0]} bacak {k[1]}: şemada {a}, kartta {b}")
    say = Counter(sema_ag.values())
    hata += [f"{n}: ağın tek ucu var" for n, s in say.items() if s < 2 and not bagsiz(n)]
    print(f"şema: {len(parca)} parça, {len([n for n in say if not bagsiz(n)])} ağ   kart: {len(kart_parca)} parça, {len(set(kart_ag.values()))} ağ")

    with tempfile.TemporaryDirectory() as k:
        rapor = Path(k) / "drc.rpt"
        pcbnew.WriteDRCReport(kart, str(rapor), pcbnew.EDA_UNITS_MILLIMETRES, True)
        m = rapor.read_text(encoding="utf-8")
    bagsiz_say = int(re.search(r"Found (\d+) unconnected", m).group(1))
    turler = Counter(re.findall(r"^\[(\w+)\]", m, re.M))
    print("DRC:", dict(turler), " bağlanmamış uç:", bagsiz_say)
    if bagsiz_say:
        hata.append(f"{bagsiz_say} bağlanmamış uç")
    hata += [f"DRC {t}: {n}" for t, n in turler.items() if t not in KABUL]

    print("\n".join(["HATA:"] + hata) if hata else "TAMAM: şema ve kart birebir aynı, kabul edilmeyen DRC hatası yok")
    return 1 if hata else 0


if __name__ == "__main__":
    sys.exit(main())
