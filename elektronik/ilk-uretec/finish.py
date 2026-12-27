import pcbnew, sys, re

FM = pcbnew.FromMM
b = pcbnew.LoadBoard("yerlesim.kicad_pcb")


def tok(s):
    return re.findall(r'"[^"]*"|[()]|[^\s()]+', s)


def parse(t, i=0):
    out = []
    while i < len(t):
        if t[i] == "(":
            x, i = parse(t, i + 1)
            out.append(x)
        elif t[i] == ")":
            return out, i + 1
        else:
            out.append(t[i].strip('"'))
            i += 1
    return out, i


S = parse(tok(open("kart.ses").read()))[0][0]


def find(n, k):
    return [x for x in n if isinstance(x, list) and x and x[0] == k]


R = find(S, "routes")[0]
res = find(R, "resolution")[0]
U = 1000.0 / float(res[2])  # um/res -> nm
LAY = {"F.Cu": pcbnew.F_Cu, "B.Cu": pcbnew.B_Cu, "GND_In1.Cu": pcbnew.In1_Cu, "PWR_In2.Cu": pcbnew.In2_Cu}
nt = nv = 0
have = {(v.GetPosition().x // 1000, v.GetPosition().y // 1000) for v in b.GetTracks() if v.GetClass() == "PCB_VIA"}
for n in find(find(R, "network_out")[0], "net"):
    N = b.FindNet(n[1])
    assert N, n[1]
    for w in find(n, "wire"):
        p = find(w, "path")[0]
        l = LAY[p[1]]
        wd = int(float(p[2]) * U)
        c = [int(float(v) * U) for v in p[3:]]
        pts = [(c[i], -c[i + 1]) for i in range(0, len(c), 2)]
        for a, z in zip(pts, pts[1:]):
            q = pcbnew.PCB_TRACK(b)
            q.SetStart(pcbnew.VECTOR2I(*a))
            q.SetEnd(pcbnew.VECTOR2I(*z))
            q.SetWidth(wd)
            q.SetLayer(l)
            q.SetNet(N)
            b.Add(q)
            nt += 1
    for v in find(n, "via"):
        x, y = int(float(v[2]) * U), -int(float(v[3]) * U)
        if any(abs(x // 1000 - hx) < 20 and abs(y // 1000 - hy) < 20 for hx, hy in have):
            continue
        q = pcbnew.PCB_VIA(b)
        q.SetPosition(pcbnew.VECTOR2I(x, y))
        q.SetWidth(FM(0.6))
        q.SetDrill(FM(0.3))
        q.SetNet(N)
        b.Add(q)
        nv += 1
print("iz", nt, "via", nv)


def zone(net_, layer, pts, prio=0, clr=0.2):
    z = pcbnew.ZONE(b)
    z.SetLayer(layer)
    z.SetNet(b.FindNet(net_))
    z.SetAssignedPriority(prio)
    z.SetLocalClearance(FM(clr))
    z.SetMinThickness(FM(0.2))
    z.SetThermalReliefGap(FM(0.25))
    z.SetThermalReliefSpokeWidth(FM(0.3))
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
    z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
    ch = pcbnew.SHAPE_LINE_CHAIN()
    [ch.Append(FM(x), FM(y)) for x, y in pts]
    ch.SetClosed(True)
    z.AddPolygon(ch)
    b.Add(z)


W, H = 62, 66
full = [(0.4, 0.4), (W - 0.4, 0.4), (W - 0.4, H - 0.4), (0.4, H - 0.4)]
zone("GND", pcbnew.F_Cu, full)
zone("GND", pcbnew.B_Cu, full)


def text(t, x, y, s=1.0, a=0, l=pcbnew.F_SilkS, j=None):
    q = pcbnew.PCB_TEXT(b)
    q.SetText(t)
    q.SetPosition(pcbnew.VECTOR2I(FM(x), FM(y)))
    q.SetTextSize(pcbnew.VECTOR2I(FM(s), FM(s)))
    q.SetTextThickness(FM(s * 0.16))
    q.SetLayer(l)
    q.SetTextAngle(pcbnew.EDA_ANGLE(a, pcbnew.DEGREES_T))
    if l == pcbnew.B_SilkS:
        q.SetMirrored(True)
    b.Add(q)


# referansları gizle (yoğun kart), sadece kullanıcının dokunacağı yerleri yaz
for f in b.GetFootprints():
    f.Reference().SetVisible(False)
text("457 kHz TX/RX v2", 47.5, 64.6, 1.0)
text("-", 10.0, 55.9, 1.0)
text("PIL", 12.6, 55.9, 1.0)
text("+", 15.1, 55.9, 1.0)
for t, x, y, a in (("X", 47.1, 4.0, 0), ("Y", 36.4, 4.0, 0), ("Z", 1.8, 4.0, 0)):
    text(t, x, y, 1.6, a)
text("OLED", 24.6, 33.7, 0.9)
text("BOOT", 48.6, 53.6, 0.9, 90)
text("SWD", 50.2, 58.6, 0.9, 90)
text("ARA", 2.6, 41.2, 0.8)
text("KAPALI", 3.2, 55.2, 0.8)
text("TUS", 5.6, 47.4, 0.8)
text("457 kHz v2", 47.5, 64.0, 1.2, l=pcbnew.B_SilkS)
# kart dış hattı: sağ kenara 1 mm pay (DRV yolu kenara yakındı)
W = 63.0
r = 2.0
for d in list(b.GetDrawings()):
    if d.GetLayer() == pcbnew.Edge_Cuts:
        b.Delete(d)


def V(x, y):
    return pcbnew.VECTOR2I(FM(x), FM(y))


for x1, y1, x2, y2 in ((r, 0, W - r, 0), (W, r, W, H - r), (W - r, H, r, H), (0, H - r, 0, r)):
    q = pcbnew.PCB_SHAPE(b)
    q.SetShape(pcbnew.SHAPE_T_SEGMENT)
    q.SetStart(V(x1, y1))
    q.SetEnd(V(x2, y2))
    q.SetLayer(pcbnew.Edge_Cuts)
    q.SetWidth(FM(0.1))
    b.Add(q)
for cx, cy, sx, sy in ((r, r, 0, r), (W - r, r, W - r, 0), (W - r, H - r, W, H - r), (r, H - r, r, H)):
    q = pcbnew.PCB_SHAPE(b)
    q.SetShape(pcbnew.SHAPE_T_ARC)
    q.SetCenter(V(cx, cy))
    q.SetStart(V(sx, sy))
    q.SetArcAngleAndEnd(pcbnew.EDA_ANGLE(90, pcbnew.DEGREES_T))
    q.SetLayer(pcbnew.Edge_Cuts)
    q.SetWidth(FM(0.1))
    b.Add(q)
pcbnew.ZONE_FILLER(b).Fill(b.Zones())
b.BuildConnectivity()
b.Save("cig-cihazi.kicad_pcb")
c = b.GetConnectivity()
print("bagsiz", c.GetUnconnectedCount(True) if c.GetUnconnectedCount.__doc__ and "bool" in c.GetUnconnectedCount.__doc__ else c.GetUnconnectedCount())
pcbnew.WriteDRCReport(b, "drc.rpt", pcbnew.EDA_UNITS_MILLIMETRES, True)
s = open("drc.rpt").read()
from collections import Counter

print(re.findall(r"\*\* Found.*", s))
print(Counter(re.findall(r"^\[(\w+)\]", s, re.M)))
