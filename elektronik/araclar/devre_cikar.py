"""Çizilmiş karttan (cig-cihazi.kicad_pcb) bağlantı listesini çıkarır: elektronik/simulasyon/devre.txt

Sanal kart (yazilim/test/sanal) devreyi elle yazılmış bir modelden değil bu listeden kurar. Yani şemada ya da kartta bir hata
varsa (ters bağlanmış bacak, yanlış değer) sanal cihaz da çalışmaz. KiCad kurulu olması gerekmez.
"""

import sys
from pathlib import Path

from kicad_oku import KICAD, PROJE, bul, s_ifade


def kart(dosya=KICAD / f"{PROJE}.kicad_pcb"):
    """{ref: (değer, {bacak: ağ})}"""
    k = s_ifade(Path(dosya).read_text(encoding="utf-8"))
    p = {}
    for f in bul(k, "footprint"):
        oz = {q[1].capitalize(): q[2] for t in ("fp_text", "property") for q in bul(f, t) if len(q) > 2}  # KiCad 7 ve 8+
        ag = {}
        for d in bul(f, "pad"):
            n = bul(d, "net")
            if n and d[1]:
                ag[d[1]] = n[0][-1]
        p[oz["Reference"]] = (oz["Value"], ag)
    return p


if __name__ == "__main__":
    hedef = Path(sys.argv[1]) if len(sys.argv) > 1 else KICAD.parent / "simulasyon" / "devre.txt"
    s = ["# devre_cikar.py çıkardı, elle değiştirme.  parça | değer | bacak=ağ ..."]
    for ref, (d, ag) in sorted(kart().items()):
        if ag:
            s.append(f"{ref} | {d} | " + " ".join(f"{b}={a.replace(' ', '_')}" for b, a in ag.items() if not a.startswith("unconnected")))
    hedef.write_text("\n".join(s) + "\n", encoding="utf-8")
    print(f"{hedef.name}: {len(s) - 1} parça")
