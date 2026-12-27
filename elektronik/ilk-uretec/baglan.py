"""finish.py'nin çizdiği kartı şemaya bağlar (parça kimlikleri, başlık bloğu). Şema ve kart ../kicad'e kopyalandıktan sonra bir kez."""

import sys

import pcbnew

sys.path.insert(0, "../araclar")
from kicad_oku import KICAD, PROJE, sema

parca, _ = sema()
yol = str(KICAD / f"{PROJE}.kicad_pcb")
b = pcbnew.LoadBoard(yol)
for f in b.GetFootprints():
    p = parca.get(f.GetReference())
    if p:
        f.SetPath(pcbnew.KIID_PATH(p["yol"] + p["kimlik"].split()[0]))
t = b.GetTitleBlock()
t.SetTitle("457 kHz alıcı-verici kartı")
t.SetDate("2026-12-27")
t.SetRevision("2")
t.SetCompany("457 kHz cihaz")
b.SetTitleBlock(t)
b.Save(yol)
print(len(parca), "parça bağlandı")
