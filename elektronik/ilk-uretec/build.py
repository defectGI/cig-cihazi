import pcbnew, sys
from design import P

FM = pcbnew.FromMM
W, H = 62.0, 66.0
b = pcbnew.CreateEmptyBoard()
b.SetCopperLayerCount(4)
ds = b.GetDesignSettings()
ds.m_TrackMinWidth = FM(0.127)
ds.m_ViasMinSize = FM(0.45)
ds.m_MinThroughDrill = FM(0.2)
ds.m_CopperEdgeClearance = FM(0.3)
ds.m_HoleClearance = FM(0.2)
ds.m_HoleToHoleMin = FM(0.25)
b.GetLayerID
b.SetLayerName(pcbnew.In1_Cu, "GND_In1.Cu")
b.SetLayerName(pcbnew.In2_Cu, "PWR_In2.Cu")
nc = ds.m_NetSettings.m_DefaultNetClass
nc.SetClearance(FM(0.15))
nc.SetTrackWidth(FM(0.2))
nc.SetViaDiameter(FM(0.6))
nc.SetViaDrill(FM(0.3))
# ---- yerleşim (x,y,açı) mm
pl = {}


def axis(ox, ids):  # ids: J,base,caps[],qs[],coup,D,Rbias,Rtest,U,Rf1,Rg1,Cg1,Rf2,Rg2,Cg2,Ro1,Co1,Ro2,Co2,Cd ; jx
    J, base, caps, qs, coup, D, Rb, Rt, U, Rf1, Rg1, Cg1, Rf2, Rg2, Cg2, Ro1, Co1, Ro2, Co2, Cd, jx = ids
    pl[J] = (jx, 4.3, 180)
    pl[base] = (ox + 4.0, 9.4, 0)
    pl[Rt] = (ox + 8.6, 9.4, 0)
    pl[coup] = (ox + 13.2, 9.4, 0)
    for i, (c, q) in enumerate(zip(caps, qs)):
        x = ox + 1.9 + 3.45 * i
        pl[c] = (x, 12.3, 270)
        pl[q] = (x, 16.1, 90)
    pl[D] = (ox + 2.6, 20.4, 0)
    pl[Rb] = (ox + 7.2, 20.0, 0)
    pl[Cd] = (ox + 11.6, 20.0, 0)
    pl[U] = (ox + 8.75, 24.6, 0)
    for r, y in ((Rf1, 23.0), (Rg1, 24.7), (Cg1, 26.4)):
        pl[r] = (ox + 2.5, y, 0)
    for r, y in ((Rf2, 23.0), (Rg2, 24.7), (Cg2, 26.4)):
        pl[r] = (ox + 15.0, y, 180)
    for r, x in ((Ro1, 2.3), (Co1, 5.9), (Ro2, 11.6), (Co2, 15.2)):
        pl[r] = (ox + x, 29.0, 0)


def rng(p, a, n):
    return [f"{p}{i}" for i in range(a, a + n)]


axis(
    35.6,
    [
        "J3",
        "C22",
        rng("C", 23, 5),
        rng("Q", 10, 5),
        "C28",
        "D4",
        "R17",
        "R18",
        "U2",
        "R19",
        "R20",
        "C29",
        "R21",
        "R22",
        "C30",
        "R23",
        "C31",
        "R24",
        "C32",
        "C33",
        57.2,
    ],
)
axis(
    17.9,
    [
        "J4",
        "C34",
        rng("C", 35, 5),
        rng("Q", 15, 5),
        "C40",
        "D5",
        "R25",
        "R26",
        "U3",
        "R27",
        "R28",
        "C41",
        "R29",
        "R30",
        "C42",
        "R31",
        "C43",
        "R32",
        "C44",
        "C45",
        31.2,
    ],
)
axis(
    0.3,
    [
        "J5",
        "C46",
        rng("C", 47, 4),
        rng("Q", 20, 4),
        "C51",
        "D6",
        "R33",
        "R34",
        "U4",
        "R35",
        "R36",
        "C52",
        "R37",
        "R38",
        "C53",
        "R39",
        "C54",
        "R40",
        "C55",
        "C56",
        10.8,
    ],
)
pl.update(
    {
        "U9": (57.6, 17.5, 0),
        "Q2": (57.6, 10.3, 90),
        "C17": (56.0, 23.3, 0),
        "C18": (59.8, 23.3, 0),
        "R12": (56.0, 25.0, 0),
        "R13": (59.8, 25.0, 0),
        "C19": (56.0, 26.7, 0),
        "C20": (59.8, 26.7, 0),
        "R14": (56.0, 28.4, 0),
        "R15": (12.0, 34.2, 0),
        "R16": (15.6, 34.2, 0),
        "C21": (19.2, 34.2, 0),
    }
)
pl.update({"Q24": (8.0, 32.6, 0), "Q25": (3.6, 33.4, 0), "R42": (8.0, 35.4, 0)})  # yükselteç besleme anahtarı
pl.update({"U10": (1.95, 58.0, 90), "U11": (1.95, 38.0, 90), "SW3": (5.6, 51.0, 0), "R41": (5.6, 59.2, 0), "C57": (5.6, 57.4, 0), "C58": (5.8, 38.4, 0)})
pl.update(
    {
        "J2": (15.1, 60.6, 180),
        "Q1": (11.5, 53.8, 0),
        "R1": (15.6, 54.6, 0),
        "D1": (20.6, 54.6, 0),
        "R2": (11.5, 50.4, 0),
        "R3": (15.1, 50.4, 0),
        "C5": (18.7, 50.4, 0),
        "U6": (12.0, 46.6, 0),
        "C1": (16.2, 45.6, 0),
        "C2": (16.6, 47.9, 0),
        "U7": (12.0, 41.2, 0),
        "C3": (16.2, 40.2, 0),
        "C4": (16.6, 42.5, 0),
    }
)
pl.update({"J1": (30.5, 62.7, 0), "R4": (26.4, 55.9, 0), "R5": (33.6, 55.9, 0), "U8": (30.0, 55.2, 90)})
pl.update(
    {
        "J6": (28.19, 33.6, 90),
        "U1": (31.0, 46.0, 270),
        "Y1": (31.4, 37.7, 0),
        "C13": (35.0, 37.2, 90),
        "C14": (27.8, 37.2, 90),
        "C12": (24.6, 38.4, 0),
        "C10": (22.8, 46.5, 180),
        "C11": (22.8, 44.8, 180),
        "C6": (22.8, 49.4, 180),
        "C9": (22.8, 51.1, 180),
        "C7": (38.6, 49.6, 90),
        "C8": (38.6, 42.0, 90),
        "R8": (39.4, 33.0, 0),
        "R9": (39.4, 34.7, 0),
        "C15": (39.4, 36.4, 0),
        "SW4": (44.0, 53.6, 0),
        "R6": (43.0, 48.4, 0),
        "R7": (43.0, 46.7, 0),
        "J7": (41.0, 58.6, 90),
        "BZ1": (55.5, 38.0, 0),
        "Q3": (48.0, 36.0, 0),
        "R10": (48.0, 33.2, 0),
        "D2": (48.0, 39.0, 0),
        "U5": (47.5, 43.4, 270),
        "C16": (51.4, 45.2, 0),
        "R11": (53.0, 48.0, 0),
        "D3": (57.6, 48.0, 0),
    }
)
nets = {}


def net(n):
    if n not in nets:
        x = pcbnew.NETINFO_ITEM(b, n)
        b.Add(x)
        nets[n] = x
    return nets[n]


FP = "/usr/share/kicad/footprints/"
for p in P:
    lib, name = p["fp"].split(":")
    f = pcbnew.FootprintLoad(FP + lib + ".pretty", name)
    f.SetReference(p["ref"])
    f.SetValue(p["val"])
    f.SetFPID(pcbnew.LIB_ID(lib, name))
    for pad in f.Pads():
        n = p["pins"].get(pad.GetNumber())
        if n:
            pad.SetNet(net(n))
    x, y, a = pl[p["ref"]]
    b.Add(f)
    f.SetPosition(pcbnew.VECTOR2I(FM(x), FM(y)))
    f.SetOrientationDegrees(a)
    f.Reference().SetTextSize(pcbnew.VECTOR2I(FM(0.7), FM(0.7)))
    f.Reference().SetTextThickness(FM(0.11))
    f.Value().SetVisible(False)
    if p["ref"] == "J7":
        f.SetAttributes(f.GetAttributes() | pcbnew.FP_EXCLUDE_FROM_BOM | pcbnew.FP_EXCLUDE_FROM_POS_FILES)


def line(x1, y1, x2, y2, l=pcbnew.Edge_Cuts, w=0.1):
    s = pcbnew.PCB_SHAPE(b)
    s.SetShape(pcbnew.SHAPE_T_SEGMENT)
    s.SetStart(pcbnew.VECTOR2I(FM(x1), FM(y1)))
    s.SetEnd(pcbnew.VECTOR2I(FM(x2), FM(y2)))
    s.SetLayer(l)
    s.SetWidth(FM(w))
    b.Add(s)


r = 2.0
for a in ((r, 0, W - r, 0), (W, r, W, H - r), (W - r, H, r, H), (0, H - r, 0, r)):
    line(*a)
import math

for cx, cy, sx, sy, ex, ey in ((r, r, 0, r, r, 0), (W - r, r, W - r, 0, W, r), (W - r, H - r, W, H - r, W - r, H), (r, H - r, r, H, 0, H - r)):
    s = pcbnew.PCB_SHAPE(b)
    s.SetShape(pcbnew.SHAPE_T_ARC)
    s.SetCenter(pcbnew.VECTOR2I(FM(cx), FM(cy)))
    s.SetStart(pcbnew.VECTOR2I(FM(sx), FM(sy)))
    s.SetArcAngleAndEnd(pcbnew.EDA_ANGLE(90, pcbnew.DEGREES_T))
    s.SetLayer(pcbnew.Edge_Cuts)
    s.SetWidth(FM(0.1))
    b.Add(s)
HOLES = [(16.6, 4.0), (41.5, 4.0), (22.0, 62.3), (58.3, 62.3)]
for i, (x, y) in enumerate(HOLES):
    f = pcbnew.FootprintLoad(FP + "MountingHole.pretty", "MountingHole_2.7mm_M2.5")
    f.SetReference(f"H{i+1}")
    f.Reference().SetVisible(False)
    f.Value().SetVisible(False)
    b.Add(f)
    f.SetPosition(pcbnew.VECTOR2I(FM(x), FM(y)))
    f.SetAttributes(pcbnew.FP_EXCLUDE_FROM_BOM | pcbnew.FP_EXCLUDE_FROM_POS_FILES)


def text(t, x, y, s=1.0, a=0, l=pcbnew.F_SilkS):
    q = pcbnew.PCB_TEXT(b)
    q.SetText(t)
    q.SetPosition(pcbnew.VECTOR2I(FM(x), FM(y)))
    q.SetTextSize(pcbnew.VECTOR2I(FM(s), FM(s)))
    q.SetTextThickness(FM(s * 0.15))
    q.SetLayer(l)
    q.SetTextAngle(pcbnew.EDA_ANGLE(a, pcbnew.DEGREES_T))
    if l == pcbnew.B_SilkS:
        q.SetMirrored(True)
    b.Add(q)


def zone(net_, layer, pts, prio=0, clr=0.25):
    z = pcbnew.ZONE(b)
    z.SetLayer(layer)
    z.SetNet(net(net_))
    z.SetAssignedPriority(prio)
    z.SetLocalClearance(FM(clr))
    z.SetMinThickness(FM(0.2))
    z.SetThermalReliefGap(FM(0.25))
    z.SetThermalReliefSpokeWidth(FM(0.3))
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
    ch = pcbnew.SHAPE_LINE_CHAIN()
    for x, y in pts:
        ch.Append(FM(x), FM(y))
    ch.SetClosed(True)
    z.AddPolygon(ch)
    b.Add(z)
    return z


full = [(0.4, 0.4), (W - 0.4, 0.4), (W - 0.4, H - 0.4), (0.4, H - 0.4)]


AVOP_ALAN = [(9.6, 33.2), (9.6, 18.8), (14.6, 18.8), (14.6, 26), (27.2, 26), (27.2, 18.8), (32.2, 18.8), (32.2, 26), (44.9, 26), (44.9, 18.8), (49.9, 18.8), (49.9, 31.2), (13, 31.2), (13, 33.2)]


def planes():
    zone("GND", pcbnew.In1_Cu, full)
    zone("3V3", pcbnew.In2_Cu, full)
    zone(
        "AVCC",
        pcbnew.In2_Cu,
        [(0.4, 0.4), (53.2, 0.4), (53.2, 31.6), (27.2, 31.6), (27.2, 48.0), (19.4, 48.0), (19.4, 44.6), (9, 44.6), (9, 36), (0.4, 36)],
        prio=2,
    )
    # yükselteçlerin anahtarlı beslemesi: kanalların altında bir şerit, her yükseltecin yanına bir kol, sol altta Q24'e uzantı
    zone("AVOP", pcbnew.In2_Cu, AVOP_ALAN, prio=3)


if __name__ == "__main__":
    planes()
    b.BuildConnectivity()
    # çakışma denetimi (courtyard kutuları)
    boxes = []
    for f in b.GetFootprints():
        c = f.GetCourtyard(pcbnew.F_CrtYd)
        if c.OutlineCount() == 0:
            bb = f.GetBoundingBox(False, False)
            B = (bb.GetLeft(), bb.GetTop(), bb.GetRight(), bb.GetBottom())
        else:
            bb = c.BBox()
            B = (bb.GetLeft(), bb.GetTop(), bb.GetRight(), bb.GetBottom())
        boxes.append((f.GetReference(), [v / 1e6 for v in B]))
    n = 0
    for i, (r1, a) in enumerate(boxes):
        for r2, c in boxes[i + 1 :]:
            ox = min(a[2], c[2]) - max(a[0], c[0])
            oy = min(a[3], c[3]) - max(a[1], c[1])
            if ox > 0.02 and oy > 0.02:
                n += 1
                print("ÇAKIŞMA", r1, r2, round(ox, 2), round(oy, 2))
        if a[0] < -0.05 or a[1] < 0 or a[2] > W + 0.05 or a[3] > H + 0.05:
            print("KENAR", r1, [round(v, 2) for v in a])
    print("çakışma", n)
    b.Save("yerlesim.kicad_pcb")
