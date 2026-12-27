import pcbnew, math
from build import b, FM, W, H, HOLES, planes, net

PL = {"GND", "3V3", "AVCC", "AVOP"}
VD, DR, CL, TW = 0.6, 0.3, 0.16, 0.3
mm = lambda v: v / 1e6
pads = []
for f in b.GetFootprints():
    for p in f.Pads():
        pos = p.GetPosition()
        sz = p.GetBoundingBox()
        pads.append((p, mm(sz.GetLeft()), mm(sz.GetTop()), mm(sz.GetRight()), mm(sz.GetBottom()), p.GetNetname(), mm(pos.x), mm(pos.y), f.GetReference()))
vias = []
segs = []


def drect(x, y, l, t, r, bt):
    return math.hypot(max(l - x, 0, x - r), max(t - y, 0, y - bt))


def segpt(x1, y1, x2, y2, px, py):
    dx, dy = x2 - x1, y2 - y1
    L = dx * dx + dy * dy
    t = 0 if L == 0 else max(0, min(1, ((px - x1) * dx + (py - y1) * dy) / L))
    return math.hypot(x1 + t * dx - px, y1 + t * dy - py)


def segseg(a, c):
    return min(min(segpt(*a, *c[:2]), segpt(*a, *c[2:])), min(segpt(*c, *a[:2]), segpt(*c, *a[2:])))


# AVOP_ALAN'ın dikdörtgenlere bölünmüş hali
KUTU_AVOP = [(9.6, 18.8, 13.0, 33.2), (9.6, 18.8, 14.6, 31.2), (9.6, 26, 49.9, 31.2), (27.2, 18.8, 32.2, 31.2), (44.9, 18.8, 49.9, 31.2)]


def inavop(x, y, pay):  # pay > 0: kenardan en az bu kadar içeride,  pay < 0: bu kadar dışarısı da dahil
    return any(a + pay < x < c - pay and t + pay < y < d - pay for a, t, c, d in KUTU_AVOP)


def inavcc(x, y):
    return ((x < 53.0 and y < 31.4) or (x < 8.8 and y < 35.8) or (9.3 < x < 26.9 and y < 44.3) or (19.7 < x < 26.9 and y < 47.7)) and not inavop(x, y, -0.3)


def ok(x, y, px, py, n, w, me):
    if not (0.9 < x < W - 0.9 and 0.9 < y < H - 0.9):
        return False
    if n == "AVCC" and not inavcc(x - 0.4, y + 0.4):
        return False
    if n == "AVCC" and not inavcc(x + 0.4, y + 0.4):
        return False
    if n == "AVOP" and not inavop(x, y, 0.35):
        return False
    if n == "3V3" and (inavcc(x - 0.6, y - 0.6) or inavcc(x + 0.6, y - 0.6)):
        return False
    for hx, hy in HOLES:
        if math.hypot(x - hx, y - hy) < 2.0:
            return False
    for q in pads:
        d = drect(x, y, q[1], q[2], q[3], q[4])
        if q[0] is me:
            if d < VD / 2 - 0.05:
                return False
            continue
        if q[5] == n and d < VD / 2 + 0.02 and q[0].GetAttribute() == pcbnew.PAD_ATTRIB_SMD:
            return False
        if q[5] != n:
            if d < VD / 2 + CL:
                return False
            N = 14
            for k in range(N + 1):
                if drect(px + (x - px) * k / N, py + (y - py) * k / N, q[1], q[2], q[3], q[4]) < w / 2 + CL:
                    return False
    for vx, vy, vn in vias:
        d = math.hypot(x - vx, y - vy)
        if d < (VD + CL if vn != n else 0.56):
            return False
        if vn != n and segpt(px, py, x, y, vx, vy) < VD / 2 + w / 2 + CL:
            return False
    for s in segs:
        if s[4] != n and (segpt(*s[:4], x, y) < VD / 2 + s[5] / 2 + CL or segseg(s[:4], (px, py, x, y)) < w / 2 + s[5] / 2 + CL):
            return False
    return True


fail = []
order = sorted([q for q in pads if q[5] in PL and q[0].GetAttribute() == pcbnew.PAD_ATTRIB_SMD], key=lambda q: (q[8] != "U1", q[8] != "U5", q[8] != "J1", q[8]))
for q in order:
    p, l, t, r, bt, n, px, py, ref = q
    w = min(TW, (min(r - l, bt - t)))
    w = max(0.2, min(w, 0.3)) if min(r - l, bt - t) >= 0.28 else 0.2
    done = False
    for dist in [x / 100 for x in range(45, 260, 10)]:
        cand = []
        for k in range(16):
            a = k * math.pi / 8
            cand.append((px + math.cos(a) * (dist + abs(math.cos(a)) * (r - l) / 2), py + math.sin(a) * (dist + abs(math.sin(a)) * (bt - t) / 2)))
        cand = [c for c in cand if ok(c[0], c[1], px, py, n, w, p)]
        if cand:
            x, y = min(cand, key=lambda c: math.hypot(c[0] - px, c[1] - py))
            vias.append((x, y, n))
            segs.append((px, py, x, y, n, w))
            done = True
            break
    if not done:
        fail.append((ref, p.GetNumber(), n))
for x, y, n in vias:
    v = pcbnew.PCB_VIA(b)
    v.SetPosition(pcbnew.VECTOR2I(FM(x), FM(y)))
    v.SetWidth(FM(VD))
    v.SetDrill(FM(DR))
    v.SetNet(net(n))
    v.SetLocked(True)
    b.Add(v)
for x1, y1, x2, y2, n, w in segs:
    s = pcbnew.PCB_TRACK(b)
    s.SetStart(pcbnew.VECTOR2I(FM(x1), FM(y1)))
    s.SetEnd(pcbnew.VECTOR2I(FM(x2), FM(y2)))
    s.SetWidth(FM(w))
    s.SetLayer(pcbnew.F_Cu)
    s.SetNet(net(n))
    s.SetLocked(True)
    b.Add(s)
print("via", len(vias), "yerleşmeyen", fail)
planes()
b.BuildConnectivity()
b.Save("yerlesim.kicad_pcb")
print(pcbnew.ExportSpecctraDSN(b, "kart.dsn"))
import re

s = open("kart.dsn").read()
for l in ("GND_In1.Cu", "PWR_In2.Cu"):
    s = re.sub(r"(\(layer %s\s*\(type )signal" % re.escape(l), r"\1power", s)
i = s.index("(class kicad_default")
j = s.index("(circuit", i)
cls = s[i:j]


def pull(names):
    global cls
    out = []
    for n in names:
        for tok in (f'"{n}"', n):
            c2 = re.sub(r"(?<=[\s])" + re.escape(tok) + r"(?=[\s])", "", cls, count=1)
            if c2 != cls:
                cls = c2
                out.append(tok)
                break
        else:
            print("bulunamadı", n)
    return " ".join(out)


a = pull(["BAT+", "VSYS", "DRV"])
m = pull(["MX", "MY", "MZ", "VBUS"])
s = (
    s[:i]
    + f"(class guc {a} (circuit (use_via Via[0-3]_600:300_um)) (rule (width 450) (clearance 160.1)))\n    (class anten {m} (circuit (use_via Via[0-3]_600:300_um)) (rule (width 300) (clearance 200.1)))\n    "
    + cls
    + s[j:]
)


# kenar payı: yönlendirici kart kenarına 0.3 mm'den fazla yaklaşmasın
def icer(mt):
    v = [float(x) for x in mt.group(2).split()]
    xs, ys = v[::2], v[1::2]
    cx, cy = (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2
    return mt.group(1) + " ".join(f"{x+(0 if x>cx else 200):.1f}  {y-(200 if y>cy else -200):.1f}" for x, y in zip(xs, ys)) + ")"


s = re.sub(r"(\(boundary\s*\(path pcb 0\s+)([-\d.\s]+)\)", icer, s, count=1)
open("kart.dsn", "w").write(s)
