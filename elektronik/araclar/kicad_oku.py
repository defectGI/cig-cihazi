"""KiCad netlist dosyasını okur (denetle.py ve uretim_dosyalari.py kullanır)."""

import re
import subprocess
import tempfile
from pathlib import Path

KICAD = Path(__file__).resolve().parent.parent / "kicad"
PROJE = "cig-cihazi"


def s_ifade(metin):
    yigin = [[]]
    for t in re.findall(r'"(?:[^"\\]|\\.)*"|[()]|[^\s()]+', metin):
        if t == "(":
            yigin.append([])
        elif t == ")":
            x = yigin.pop()
            yigin[-1].append(x)
        else:
            yigin[-1].append(t.strip('"'))
    return yigin[0][0]


def bul(x, ad):
    return [y for y in x if isinstance(y, list) and y and y[0] == ad]


def sema():
    """Şemadan (parçalar, {(ref, bacak): ağ}) döndürür."""
    with tempfile.TemporaryDirectory() as k:
        f = Path(k) / "n.net"
        subprocess.run(["kicad-cli", "sch", "export", "netlist", str(KICAD / f"{PROJE}.kicad_sch"), "-o", str(f)], check=True, capture_output=True)
        n = s_ifade(f.read_text(encoding="utf-8"))
    parca = {}
    for c in bul(bul(n, "components")[0], "comp"):
        ozel = {p[1][1]: p[2][1] for p in bul(c, "property") if len(p) > 2 and len(p[2]) > 1}
        for f in bul(c, "fields"):
            for q in bul(f, "field"):
                ozel[q[1][1]] = q[2] if len(q) > 2 else ""
        parca[bul(c, "ref")[0][1]] = {
            "deger": bul(c, "value")[0][1],
            "ayakizi": bul(c, "footprint")[0][1],
            "mpn": ozel.get("MPN", ""),
            "lcsc": ozel.get("LCSC", ""),
            "kimlik": bul(c, "tstamps")[0][1],
            "yol": bul(c, "sheetpath")[0][2][1],
        }
    ag = {}
    for q in bul(bul(n, "nets")[0], "net"):
        ad = bul(q, "name")[0][1]
        for d in bul(q, "node"):
            ag[bul(d, "ref")[0][1], bul(d, "pin")[0][1]] = ad
    return parca, ag
