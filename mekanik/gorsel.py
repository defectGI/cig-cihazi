"""Belgelerdeki kutu resimleri: ../belgeler/gorseller/kutu-*.png"""

from pathlib import Path

CIKTI = Path(__file__).parent.parent / "belgeler" / "gorseller"
import vtk, cadquery as cq, sys, math


def actor(s, color, op=1.0):
    v = s.val() if s.size() == 1 else cq.Compound.makeCompound(s.vals())
    vs, fs = v.tessellate(0.08, 0.15)
    P = vtk.vtkPoints()
    [P.InsertNextPoint(p.x, p.y, p.z) for p in vs]
    C = vtk.vtkCellArray()
    for f in fs:
        C.InsertNextCell(3)
        [C.InsertCellPoint(i) for i in f]
    pd = vtk.vtkPolyData()
    pd.SetPoints(P)
    pd.SetPolys(C)
    n = vtk.vtkPolyDataNormals()
    n.SetInputData(pd)
    n.SetFeatureAngle(30)
    n.SplittingOn()
    m = vtk.vtkPolyDataMapper()
    m.SetInputConnection(n.GetOutputPort())
    a = vtk.vtkActor()
    a.SetMapper(m)
    p = a.GetProperty()
    p.SetColor(*color)
    p.SetOpacity(op)
    p.SetSpecular(0.15)
    p.SetAmbient(0.28)
    p.SetDiffuse(0.75)
    return a


def cek(acts, fn, pos, foc, up=(0, 0, 1), w=1300, h=900, scale=75, persp=True, zemin=(0.96, 0.97, 0.98)):
    """fn: ad (belgeler/gorseller/kutu-<ad>) ya da tam yol"""
    r = vtk.vtkRenderer()
    r.SetBackground(*zemin)
    [r.AddActor(a) for a in acts]
    W = vtk.vtkRenderWindow()
    W.SetOffScreenRendering(1)
    W.SetSize(w, h)
    W.SetMultiSamples(8)
    W.AddRenderer(r)
    c = r.GetActiveCamera()
    c.SetPosition(*pos)
    c.SetFocalPoint(*foc)
    c.SetViewUp(*up)
    if not persp:
        c.ParallelProjectionOn()
        c.SetParallelScale(scale)
    else:
        c.SetViewAngle(28)
    k = vtk.vtkLightKit()
    k.AddLightsToRenderer(r)
    r.ResetCameraClippingRange()
    W.Render()
    i = vtk.vtkWindowToImageFilter()
    i.SetInput(W)
    i.Update()
    q = vtk.vtkPNGWriter()
    q.SetFileName(str(fn if isinstance(fn, Path) else CIKTI / f"kutu-{fn}"))
    q.SetInputConnection(i.GetOutputPort())
    q.Write()


if __name__ == "__main__":
    from kutu import *

    TU = (0.93, 0.42, 0.13)
    GR = (0.22, 0.25, 0.29)
    YE = (0.10, 0.42, 0.25)
    FE = (0.25, 0.25, 0.27)
    CU = (0.80, 0.45, 0.20)
    SI = (0.75, 0.77, 0.8)
    MA = (0.15, 0.45, 0.75)
    FI = (0.75, 0.1, 0.12)
    KO_ = (0.1, 0.12, 0.2)
    P = PARCA
    fit = halka(KO, IW - KO, KO, IL - KO, 5.2, FC, IH - FD, IH + 0.4)
    fit2 = halka(PK[0], PK[1], PK[2], PK[3], 3.0, PFC, PU - PFD, -T)
    film = box(FX0 + 0.2, FX1 - 0.2, FY0 + 0.2, FY1 - 0.2, IH + KT, IH + KT + 0.4)
    ic = [
        actor(P["govde"], GR),
        actor(P["yan-kol"], TU),
        actor(D["pcb"], YE),
        actor(D["klemens"], MA),
        actor(D["ekran"], KO_),
        actor(D["usb"], SI),
        actor(D["anahtar"], SI),
        actor(D["buzzer"], (0.1, 0.1, 0.1)),
        actor(D["ferritX"], FE),
        actor(D["ferritY"], FE),
        actor(D["ferritZ"], FE),
        actor(D["sargi"], CU),
        actor(P["makaraX"], TU),
        actor(P["makaraY"], TU),
        actor(P["makaraZ"], TU),
        actor(fit, FI),
        actor(P["tus-cubugu"], SI),
    ]
    cek(ic, "ic.png", (170, -90, 330), (40, 60, 8))
    dis = [
        actor(P["govde"], GR),
        actor(P["kapak"], TU),
        actor(P["yan-kol"], TU),
        actor(P["usb-kapagi"], TU),
        actor(P["pil-kapagi"], TU),
        actor(P["kol-kapagi"], GR),
        actor(D["ekran"], KO_),
        actor(film, (0.7, 0.85, 0.95), 0.25),
    ]
    cek(dis, "dis.png", (-230, -210, 190), (38, 60, 12))
    cek(dis, "sol.png", (-300, 20, 60), (0, 22, 15), scale=30, persp=False)
    cek(
        [actor(P["kapak"], TU), actor(D["ekran"], KO_)],
        "ust.png",
        (39.5, 62, 420),
        (39.5, 62, 20),
        up=(0, 1, 0),
        w=900,
        h=1200,
        scale=82,
        persp=False,
    )
    SA = (0.98, 0.78, 0.2)
    BU = (0.55, 0.57, 0.6)
    man = [actor(P[a], c) for a, c in (("mandal1", SA), ("mandal2", SA), ("burc1", BU), ("burc2", BU))]
    cek(
        [actor(P["govde"], GR), actor(P["pil-kapagi"], TU), actor(P["usb-kapagi"], TU), *man],
        "alt.png",
        (120, -130, -270),
        (39.5, 58, 0),
        up=(0, 1, 0),
    )
    # pil değiştirme: mandallar çevrilmiş, kapak açık, üç pil görünüyor
    acik = lambda n: P[f"mandal{n}"].rotate((*LV[n - 1], 0), (*LV[n - 1], 1), 90)
    kapak_acik = P["pil-kapagi"].rotate((0, 5.0, 0), (1, 5.0, 0), -115).translate((0, -14, -6))
    pil3 = [
        cyl(0, 0, 0, 49.5, 14.3)
        .union(cyl(0, 0, 49.5, 50.5, 5.4))
        .rotate((0, 0, 0), (0, 1, 0), 90)
        .translate(((BX0 + BX1) / 2 - 25.2, 18.6 + 15.2 * i, 8.0))
        for i in range(3)
    ]
    yatak_ = D["pil"].cut(box((BX0 + BX1) / 2 - 27.1, (BX0 + BX1) / 2 + 27.1, BY1 - 46.6, BY1 - 1.8, -1, 15.4))
    cek(
        [
            actor(P["govde"], GR),
            actor(kapak_acik, TU),
            actor(P["usb-kapagi"], TU),
            actor(yatak_, (0.08, 0.08, 0.09)),
            actor(acik(1), SA),
            actor(acik(2), SA),
            actor(P["burc1"], BU),
            actor(P["burc2"], BU),
        ]
        + [actor(q, (0.85, 0.87, 0.9) if i != 1 else (0.75, 0.8, 0.85)) for i, q in enumerate(pil3)],
        "pil.png",
        (150, -100, -270),
        (39.5, 44, 0),
        up=(0, 1, 0),
    )

    def kes(s, x=None, y=None):  # kesit: düzlemin arkasında kalan
        b = box(-60, 200, y, 300, -60, 120).val() if y is not None else box(x, 200, -60, 300, -60, 120).val()
        o = []
        for v in s.solids().vals():
            bb = v.BoundingBox()
            if (y is not None and bb.ymax <= y + 0.01) or (x is not None and bb.xmax <= x + 0.01):
                continue
            try:
                o += v.intersect(b).Solids()
            except Exception as e:
                print("atlandi", e)
        return cq.Workplane(obj=cq.Compound.makeCompound(o)) if o else cq.Workplane("XY").box(0.01, 0.01, 0.01).translate((0, 0, 500))

    ks = lambda y: [
        actor(kes(s, y=y), c)
        for s, c in (
            (P["govde"], GR),
            (P["kapak"], TU),
            (P["pil-kapagi"], (0.95, 0.6, 0.2)),
            (P["yan-kol"], (0.95, 0.6, 0.2)),
            (P["kol-kapagi"], (0.5, 0.52, 0.56)),
            (D["yay"], SI),
            (P["tus-cubugu"], SI),
            (D["pcb"], YE),
            (D["ekran"], KO_),
            (D["pil"], (0.3, 0.3, 0.3)),
            (fit, FI),
            (fit2, FI),
            (D["ferritX"], FE),
            (D["sargi"], CU),
            (D["klemens"], MA),
        )
    ]
    cek(ks(18.5), "kesit.png", (39, -300, 18), (39, 15, 18), scale=34, persp=False, w=1700, h=1000)
    # kol: solda takılı, sağda duvara bakan yüzü (kilit yuvası ve yokuş)
    ters_ = lambda q: q.rotate((0, DY, DZ), (0, DY, DZ + 1), 180).translate((-6, -32, 0))
    cek(
        [actor(P["yan-kol"], TU), actor(P["kol-kapagi"], GR), actor(D["yay"], SI), actor(ters_(P["yan-kol"]), TU), actor(ters_(D["miknatis"]), SI)],
        "kol.png",
        (-95, -25, 62),
        (-6, 2, 20),
        w=1200,
        h=800,
    )
