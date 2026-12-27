"""Kapağın ve gövdenin dayanımı (sonlu elemanlar: gmsh + CalculiX).  make dayanim   (birkaç dakika)

Baskı dolu ve her yönde aynı sayılır: E = 2000 MPa, nu = 0,38. Gerçekte katmanlar arası daha zayıf.
Bir sınır değeri yok; iki sürümü karşılaştırmak için. Kutu 2 ve 3'ün sonuçları: belgeler/5-mekanik.md
"""

import os
import re
import subprocess
import tempfile
from pathlib import Path

import gmsh
import numpy as np

# yazılar ağı gereksiz büyütür: kutu.py'yi yazısız çalıştır
kaynak = (Path(__file__).parent / "kutu.py").read_text(encoding="utf-8")
for ad in ("yaz", "yanyazi", "kabart"):
    kaynak = re.sub(rf"(def {ad}\([^\n]*\n    global \w+\n)", r"\1    return\n", kaynak)
K = {"__file__": str(Path(__file__).parent / "kutu.py")}
exec(compile(kaynak, "kutu.py", "exec"), K)
IW, IL, IH, T, KT, KO, KV = (K[a] for a in ("IW", "IL", "IH", "T", "KT", "KO", "KV"))


def ag(parca, boy, en_kucuk):
    with tempfile.TemporaryDirectory() as k:
        K["cq"].exporters.export(parca, f"{k}/p.step")
        gmsh.initialize()
        gmsh.option.setNumber("General.Terminal", 0)
        gmsh.model.occ.importShapes(f"{k}/p.step")
    gmsh.model.occ.synchronize()
    for a, v in (("MeshSizeMax", boy), ("MeshSizeMin", en_kucuk), ("MeshSizeFromCurvature", 8), ("ElementOrder", 2), ("SecondOrderLinear", 1)):
        gmsh.option.setNumber("Mesh." + a, v)
    gmsh.model.mesh.generate(3)
    no, x, _ = gmsh.model.mesh.getNodes()
    sira = np.zeros(int(no.max()) + 1, int)
    sira[no.astype(int)] = np.arange(len(no))
    tur, _, e = gmsh.model.mesh.getElements(3)
    e = sira[e[list(tur).index(11)].astype(int)].reshape(-1, 10)
    yuz = []
    for _, y in gmsh.model.getEntities(2):
        for t, _, c in zip(*gmsh.model.mesh.getElements(2, y)):
            if t == 9:
                yuz.append(sira[c.astype(int)].reshape(-1, 6))
    gmsh.finalize()
    return x.reshape(-1, 3), e, np.vstack(yuz)


def coz(x, e, sabit, F):
    """sabit: {düğüm: eksenler}, F: düğüm kuvvetleri (N).  Dönüş: yer değiştirme (mm), eleman başına en büyük von Mises (MPa)"""
    with tempfile.TemporaryDirectory() as k:
        with open(f"{k}/j.inp", "w") as f:
            f.write("*NODE,NSET=N\n" + "".join(f"{i + 1},{a:.6g},{b:.6g},{c:.6g}\n" for i, (a, b, c) in enumerate(x)))
            f.write("*ELEMENT,TYPE=C3D10,ELSET=E\n")
            f.write("".join(f"{i + 1}," + ",".join(map(str, r)) + "\n" for i, r in enumerate(e[:, [0, 1, 2, 3, 4, 5, 6, 7, 9, 8]] + 1)))
            f.write("*MATERIAL,NAME=M\n*ELASTIC\n2000,.38\n*SOLID SECTION,ELSET=E,MATERIAL=M\n*BOUNDARY\n")
            f.write("".join(f"{n + 1},{q},{q}\n" for n, qs in sabit.items() for q in qs))
            f.write("*STEP\n*STATIC,SOLVER=SPOOLES\n*CLOAD\n")
            f.write("".join(f"{n + 1},{q + 1},{F[n, q]:.6g}\n" for n in np.where(abs(F).sum(1) > 0)[0] for q in range(3) if F[n, q]))
            f.write("*NODE PRINT,NSET=N\nU\n*EL PRINT,ELSET=E\nS\n*END STEP\n")
        subprocess.run(["ccx", "j"], cwd=k, capture_output=True, env={**os.environ, "OMP_NUM_THREADS": str(os.cpu_count())}, check=True)
        u, vm, bolum = np.zeros((len(x), 3)), np.zeros(len(e)), ""
        for s in open(f"{k}/j.dat"):
            q = s.split()
            if "displacements" in s or "stresses" in s:
                bolum = "u" if "displacements" in s else "s"
            elif bolum == "u" and len(q) == 4:
                u[int(q[0]) - 1] = [float(v) for v in q[1:]]
            elif bolum == "s" and len(q) == 8:
                a, b, c, d, g, h = (float(v) for v in q[2:])
                vm[int(q[0]) - 1] = max(vm[int(q[0]) - 1], (0.5 * ((a - b) ** 2 + (b - c) ** 2 + (c - a) ** 2) + 3 * (d * d + g * g + h * h)) ** 0.5)
    return u, vm


def rapor(ad, x, e, sabit, F):
    u, vm = coz(x, e, sabit, F)
    g = x[e[:, :4]]
    V = abs(np.einsum("ij,ij->i", np.cross(g[:, 1] - g[:, 0], g[:, 2] - g[:, 0]), g[:, 3] - g[:, 0])) / 6
    o = np.argsort(-vm)
    en = vm[o][np.searchsorted(np.cumsum(V[o]), 20)]  # tek noktadaki sivri değer değil, en zorlanan 20 mm3
    print(f"   {ad:28s} en çok {np.linalg.norm(u, axis=1).max():.2f} mm, gerilme {en:.0f} MPa", flush=True)
    return u


def alanlar(x, yuz):  # her düğüme düşen yüzey, eksen bileşenleriyle
    a = np.zeros((len(x), 3))
    for t in yuz:
        a[t[3:]] += abs(np.cross(x[t[1]] - x[t[0]], x[t[2]] - x[t[0]])) / 6
    return a


def yay(x, maske, agirlik, eksen, N):
    F, w = np.zeros_like(x), np.where(maske, agirlik, 0)
    F[:, eksen] = N * w / w.sum()
    return F


def kapak():
    x, e, yuz = ag(K["kapak_yazisiz"], 7, 1.4)
    print(f"kapak, yazısız ({len(e)} eleman)")
    vida = {}
    for a, b in KV:
        for n in np.where((np.hypot(x[:, 0] - a, x[:, 1] - b) < 3.5) & (abs(x[:, 2] - (IH + KT - 1.2)) < 0.05))[0]:
            vida[n] = (1, 2, 3)
    # fitilin itmesi: vidalar arasında kenar ne kadar kalkıyor.  Sünger fitil 0,1-0,2 N/mm
    kose = (KO, IW - KO, KO, IL - KO)
    d = np.minimum(np.minimum(abs(x[:, 0] - kose[0]), abs(x[:, 0] - kose[1])), np.minimum(abs(x[:, 1] - kose[2]), abs(x[:, 1] - kose[3])))
    h = (abs(x[:, 2] - IH) < 0.01) & (d < 1.2) & (x[:, 0] > KO - 1.2) & (x[:, 0] < IW - KO + 1.2) & (x[:, 1] > KO - 1.2) & (x[:, 1] < IL - KO + 1.2)
    al = alanlar(x, yuz)
    u = rapor("fitil 0,2 N/mm", x, e, vida, yay(x, h, al[:, 2], 2, 0.2 * 2 * (IW + IL - 4 * KO)))
    print(f"      fitilin üstünde kenar en çok {u[h, 2].max():.2f} mm kalkıyor (fitil {K['FC'] - K['FD']:.1f} mm ezik)")
    oturan = dict(vida)
    for n in np.where((abs(x[:, 2] - IH) < 0.01) & ((x[:, 0] < -1) | (x[:, 0] > IW + 1) | (x[:, 1] < -1) | (x[:, 1] > IL + 1)))[0]:
        oturan.setdefault(n, (3,))
    ust = abs(x[:, 2] - IH - KT) < 0.01
    rapor("1 m su (10 kPa)", x, e, oturan, yay(x, ust, al[:, 2], 2, -0.01 * al[ust, 2].sum()))
    for ad, b in (("ortaya 300 N, Ø40 mm", IL / 2 + 8), ("öne 300 N, Ø40 mm", IL - 25)):
        rapor(ad, x, e, oturan, yay(x, ust & (np.hypot(x[:, 0] - IW / 2, x[:, 1] - b) < 20), al[:, 2], 2, -300))


def govde():
    x, e, yuz = ag(K["govde"], 8, 1.6)
    print(f"gövde ({len(e)} eleman), kapağa vidalı")
    s = {n: (3,) for n in np.where(abs(x[:, 2] - IH) < 0.01)[0]}
    for a, b in KV:
        s.update({n: (1, 2, 3) for n in np.where((np.hypot(x[:, 0] - a, x[:, 1] - b) < 1.6) & (x[:, 2] > IH - 6))[0]})
    al = alanlar(x, yuz)
    for y in (95, 40):
        yan = lambda d: (abs(x[:, 0] - d) < 0.01) & (np.hypot(x[:, 1] - y, x[:, 2] - 20) < 14)
        rapor(f"yanlardan 300 N, y = {y}", x, e, s, yay(x, yan(-T), al[:, 0], 0, 300) + yay(x, yan(IW + T), al[:, 0], 0, -300))
    rapor("tabanın önüne 300 N", x, e, s, yay(x, (abs(x[:, 2] + T) < 0.01) & (np.hypot(x[:, 0] - 36, x[:, 1] - 92) < 18), al[:, 2], 2, 300))
    rapor("önden 300 N", x, e, s, yay(x, (abs(x[:, 1] - IL - T) < 0.01) & (np.hypot(x[:, 0] - 39, x[:, 2] - 25) < 9), al[:, 1], 1, -300))


if __name__ == "__main__":
    kapak()
    govde()
