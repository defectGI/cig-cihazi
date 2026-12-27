"""design.py'deki devreden yerel KiCad 7 şeması (.kicad_sch) çizer.

Sadece ilk sürümü üretmek için kullanıldı. Şema artık KiCad'de elle düzenlenir;
bu dosyayı yeniden çalıştırmak elle yapılan değişikliklerin ÜSTÜNE YAZAR.
"""

import math
import os
import re
import sys
import uuid

from design import P

KUTUPHANE = os.environ.get("KICAD_SYMBOL_DIR", "/usr/share/kicad/symbols")
PROJE = "cig-cihazi"
UZAY = uuid.UUID("5f3c457a-0457-4570-8457-000000000457")
PARCA = {p["ref"]: p for p in P}
G = 2.54


def uid(ad):
    return str(uuid.uuid5(UZAY, ad))  # her çalıştırmada aynı kimlik çıksın


KOK = uid("kok")


# ------------------------------------------------------------------ s-ifade okuma / yazma
def oku(metin):
    yigin = [[]]
    for t in re.findall(r'"(?:[^"\\]|\\.)*"|[()]|[^\s()]+', metin):
        if t == "(":
            yigin.append([])
        elif t == ")":
            x = yigin.pop()
            yigin[-1].append(x)
        else:
            yigin[-1].append(t)
    return yigin[0][0]


def yaz(x, g=0):
    """Öğelerin SIRASINI korur: KiCad bazı alanlarda sıraya duyarlı ve hata vermeden okumayı bırakıyor."""
    if not isinstance(x, list):
        return str(x)
    parca = [yaz(y, g + 1) for y in x]
    if sum(map(len, parca)) < 110 and not any("\n" in p for p in parca):
        return f"({' '.join(parca)})"
    b = "\n" + "  " * (g + 1)
    c = parca[0]
    for y, p in zip(x[1:], parca[1:]):
        c += (b if isinstance(y, list) else " ") + p
    return f"({c}{b[:-2]})"


def bul(x, ad):
    return [y for y in x if isinstance(y, list) and y and y[0] == ad]


_kut = {}


def sembol(kimlik):
    """Kütüphaneden sembolü alır, 'extends' ile türetilmişse tek parça haline getirir."""
    kut, ad = kimlik.split(":")
    if kut not in _kut:
        with open(f"{KUTUPHANE}/{kut}.kicad_sym", encoding="utf-8") as f:
            _kut[kut] = {x[1].strip('"'): x for x in bul(oku(f.read()), "symbol")}
    s = _kut[kut][ad]
    ata = bul(s, "extends")
    if ata:
        taban_ad = ata[0][1].strip('"')
        taban = _kut[kut][taban_ad]
        ozel = {p[1]: p for p in bul(s, "property")}
        yeni = [taban[0], f'"{ad}"']
        for y in taban[2:]:
            if isinstance(y, list) and y[0] == "property":
                yeni.append(ozel.pop(y[1], y))
            elif isinstance(y, list) and y[0] == "symbol":
                yeni.append([y[0], y[1].replace(f'"{taban_ad}_', f'"{ad}_')] + y[2:])
            else:
                yeni.append(y)
        s = yeni
    return [s[0], f'"{kimlik}"'] + s[2:]


def bacaklar(s):
    """[(birim, numara, x, y, açı, tür)]  — kütüphane koordinatı, y yukarı"""
    c = []
    for alt in bul(s, "symbol"):
        birim, stil = (int(v) for v in alt[1].strip('"').rsplit("_", 2)[1:])
        if stil > 1:
            continue
        for p in bul(alt, "pin"):
            at = [float(v) for v in bul(p, "at")[0][1:]]
            c.append((birim, bul(p, "number")[0][1].strip('"'), *at, p[1]))
    return c


def don(x, y, a):
    a = a % 360
    return {0: (x, y), 90: (-y, x), 180: (-x, -y), 270: (y, -x)}[a]


def arada(a, b, q):
    """q noktası a-b telinin üstünde mi (uçlar dahil)"""
    if a[0] == b[0] == q[0]:
        return min(a[1], b[1]) <= q[1] <= max(a[1], b[1])
    return a[1] == b[1] == q[1] and min(a[0], b[0]) <= q[0] <= max(a[0], b[0])


def r2(v):
    return round(v + 0.0, 4)


# ------------------------------------------------------------------ sayfa
class Sayfa:
    def __init__(self, ad, dosya, baslik, kagit="A4"):
        self.ad, self.dosya, self.baslik, self.kagit = ad, dosya, baslik, kagit
        self.kimlik = uid("sayfa" + dosya)
        self.yol = f"/{KOK}/{self.kimlik}"
        self.sem, self.nes, self.pin, self.tel_, self.baglandi = {}, [], {}, [], {}
        self.guc_no = 0

    # --- parça yerleştir
    def koy(self, ref, x, y, a=0, birim=1, ref_yer=None, deger_yer=None):
        p = PARCA[ref]
        s = self.sem.setdefault(p["sym"], sembol(p["sym"]))
        tum = [b for b in bacaklar(s) if b[0] in (0, birim)]
        for _, no, bx, by, ba, tur in tum:
            dx, dy = don(bx, by, a)
            yon = (ba + 180 + a) % 360  # telin dışarı çıktığı yön (matematik açısı, y yukarı)
            self.pin[ref, no] = (r2(x + dx), r2(y - dy), yon, tur)
        kucuk = p["sym"] in ("Device:R", "Device:C")
        dik = a % 180 == 0
        if kucuk and dik:
            d1, d2, yas = (2.286, -1.143), (2.286, 1.143), "right" if a % 360 == 180 else "left"
        elif kucuk:
            ust = -5.08 if p["sym"] == "Device:C" else -4.572
            d1, d2, yas = (0, ust), (0, ust + 1.778), None
        else:
            kutu = [abs(v) for b in tum for v in don(b[2], b[3], a)]
            d1, d2, yas = (0, -(max(kutu[1::2]) + 3.4)), (0, -(max(kutu[1::2]) + 1.4)), None
        d1, d2 = ref_yer or d1, d2 if deger_yer in (None, "gizli") else deger_yer
        yazi_a = 0 if dik else 90

        def alan(ad, deger, d, gizli=False):
            ef = ["effects", ["font", ["size", 1.27, 1.27]]]
            if yas and not gizli:
                ef.append(["justify", yas])
            if gizli or (ad == "Value" and deger_yer == "gizli"):
                ef.append("hide")
            return ["property", f'"{ad}"', f'"{deger}"', ["at", r2(x + d[0]), r2(y + d[1]), yazi_a], ef]

        kim = uid(f"{ref}#{birim}")
        n = ["symbol", ["lib_id", f'"{p["sym"]}"'], ["at", r2(x), r2(y), a], ["unit", birim]]
        dnp = not p["mpn"]
        n += [["in_bom", "no" if dnp else "yes"], ["on_board", "yes"], ["dnp", "yes" if dnp else "no"], ["uuid", kim]]
        n += [alan("Reference", ref, d1), alan("Value", p["val"], d2)]
        n += [alan("Footprint", p["fp"], (0, 0), True), alan("Datasheet", "~", (0, 0), True)]
        if p["mpn"]:
            n += [alan("MPN", p["mpn"], (0, 0), True), alan("LCSC", p["lcsc"], (0, 0), True)]
        for no in sorted({b[1] for b in tum}):
            n.append(["pin", f'"{no}"', ["uuid", uid(f"{ref}.{no}")]])
        n.append(["instances", ["project", f'"{PROJE}"', ["path", f'"{self.yol}"', ["reference", f'"{ref}"'], ["unit", birim]]]])
        self.nes.append(n)

    # --- tel / etiket / toprak
    def p(self, ref, no):
        return self.pin[ref, str(no)][:2]

    def tel(self, *nokta):
        for a, b in zip(nokta, nokta[1:]):
            a, b = tuple(map(r2, a)), tuple(map(r2, b))
            if a == b:
                continue
            assert a[0] == b[0] or a[1] == b[1], ("eğik tel", self.ad, a, b)
            self.tel_.append((a, b))

    def etiket(self, x, y, ag, yon=0):
        """yon: etiketin uzadığı yön (0 sağ, 90 yukarı, 180 sol, 270 aşağı)"""
        yas = "left" if yon in (0, 90) else "right"
        ad = f"{self.dosya}{ag}{x}{y}"
        self.nes.append(
            [
                "global_label",
                f'"{ag}"',
                ["shape", "passive"],
                ["at", r2(x), r2(y), yon],
                ["fields_autoplaced"],
                ["effects", ["font", ["size", 1.27, 1.27]], ["justify", yas]],
                ["uuid", uid("et" + ad)],
                ["property", '"Intersheetrefs"', '"${INTERSHEET_REFS}"', ["at", r2(x), r2(y), 0], ["effects", ["font", ["size", 1.27, 1.27]], "hide"]],
            ]
        )
        self.baglandi[r2(x), r2(y)] = ag

    def guc(self, x, y, sem="power:GND", a=0):
        self.sem.setdefault(sem, sembol(sem))
        self.guc_no += 1
        ref = f"#{'FLG' if 'FLAG' in sem else 'PWR'}{self.dosya[:1]}{self.guc_no:02d}"
        ad = sem.split(":")[1]
        gizli = ["effects", ["font", ["size", 1.27, 1.27]], "hide"]
        self.nes.append(
            [
                "symbol",
                ["lib_id", f'"{sem}"'],
                ["at", r2(x), r2(y), a],
                ["unit", 1],
                ["in_bom", "yes"],
                ["on_board", "yes"],
                ["dnp", "no"],
                ["uuid", uid(self.dosya + ref)],
                ["property", '"Reference"', f'"{ref}"', ["at", r2(x), r2(y), 0], gizli],
                [
                    "property",
                    '"Value"',
                    f'"{ad}"',
                    ["at", r2(x), r2(y + (3.81 if ad == "GND" else -3.81)), 0],
                    ["effects", ["font", ["size", 1.0, 1.0]]] + (["hide"] if a else []),
                ],
                ["property", '"Footprint"', '""', ["at", r2(x), r2(y), 0], gizli],
                ["property", '"Datasheet"', '""', ["at", r2(x), r2(y), 0], gizli],
                ["pin", '"1"', ["uuid", uid(self.dosya + ref + "p")]],
                ["instances", ["project", f'"{PROJE}"', ["path", f'"{self.yol}"', ["reference", f'"{ref}"'], ["unit", 1]]]],
            ]
        )
        self.baglandi[r2(x), r2(y)] = "GND" if ad == "GND" else None

    def metin(self, x, y, m, boy=1.5, kalin=False):
        f = ["font", ["size", boy, boy]] + (["bold"] if kalin else [])
        m = m.replace("\n", "\\n")
        self.nes.append(["text", f'"{m}"', ["at", r2(x), r2(y), 0], ["effects", f, ["justify", "left", "bottom"]], ["uuid", uid(f"m{self.dosya}{x}{y}")]])

    # --- telle bağlanmamış her bacağa kısa tel + etiket (ya da toprak / bağlantı yok işareti)
    def tamamla(self):
        uclar = {u for t in self.tel_ for u in t}
        icinde = lambda q: any(arada(a, b, q) for a, b in self.tel_)
        ayni = {}
        for (ref, no), (x, y, yon, tur) in self.pin.items():
            ayni.setdefault((x, y), []).append((ref, no, yon))
        for (x, y), liste in ayni.items():
            ref, no, yon = liste[0]
            ag = PARCA[ref]["pins"].get(no)
            if ag is None:
                if PARCA[ref]["sym"] and self.pin[ref, no][3] != "no_connect":
                    self.nes.append(["no_connect", ["at", x, y], ["uuid", uid(f"nc{ref}{no}")]])
                continue
            if (x, y) in uclar or icinde((x, y)) or (x, y) in self.baglandi or len({q[0] for q in liste}) > 1:
                continue
            dx, dy = {0: (1, 0), 90: (0, -1), 180: (-1, 0), 270: (0, 1)}[yon]
            u = (r2(x + dx * G), r2(y + dy * G))
            if ag == "GND":
                if yon == 270:
                    self.guc(x, y)
                else:
                    self.tel((x, y), u)
                    self.guc(*u, a={0: 90, 180: 270, 90: 180}[yon])
            else:
                self.tel((x, y), u)
                self.etiket(*u, ag, yon)

    def kaydet(self, klasor, sayfa_no):
        self.tamamla()
        # KiCad'de bir bacak telin ORTASINA değerse bağlanmaz: telleri değen her noktada böl
        nokta = {u for t in self.tel_ for u in t} | {q[:2] for q in self.pin.values()} | set(self.baglandi)
        parca = set()
        for a, b in self.tel_:
            ust = sorted(q for q in nokta if arada(a, b, q))
            parca |= {(u, v) for u, v in zip(ust, ust[1:])}
        # düğüm noktası: bir noktada üç ya da daha çok uç (tel parçası veya bacak) buluşuyorsa
        say = {}
        for t in parca:
            for u in t:
                say[u] = say.get(u, 0) + 1
        for q in {(k[0], v[:2]) for k, v in self.pin.items()}:
            if q[1] in say:
                say[q[1]] += 1
        govde = [["junction", ["at", *u], ["diameter", 0], ["color", 0, 0, 0, 0], ["uuid", uid(f"j{self.dosya}{u}")]] for u, n in sorted(say.items()) if n >= 3]
        for a, b in sorted(parca):
            govde.append(["wire", ["pts", ["xy", *a], ["xy", *b]], ["stroke", ["width", 0], ["type", "default"]], ["uuid", uid(f"w{self.dosya}{a}{b}")]])
        s = ["kicad_sch", ["version", 20230121], ["generator", "eeschema"], ["uuid", uid("dosya" + self.dosya)], ["paper", f'"{self.kagit}"']]
        s.append(["title_block", ["title", f'"{self.baslik}"'], ["date", '"2026-12-27"'], ["rev", '"2"'], ["company", '"457 kHz cihaz"']])
        s.append(["lib_symbols"] + list(self.sem.values()))
        s += govde + self.nes
        with open(f"{klasor}/{self.dosya}", "w", encoding="utf-8") as f:
            f.write(yaz(s) + "\n")


def kok_yaz(klasor, sayfalar):
    s = ["kicad_sch", ["version", 20230121], ["generator", "eeschema"], ["uuid", KOK], ["paper", '"A4"']]
    s.append(["title_block", ["title", '"457 kHz alıcı-verici: sayfa haritası"'], ["date", '"2026-12-27"'], ["rev", '"2"'], ["company", '"457 kHz cihaz"']])
    s.append(["lib_symbols"])
    ef = lambda b: ["effects", ["font", ["size", b, b]], ["justify", "left", "bottom"]]
    for i, sf in enumerate(sayfalar):
        x, y = 25.4 + (i % 4) * 63.5, 40.64 + (i // 4) * 48.26
        s.append(
            [
                "sheet",
                ["at", x, y],
                ["size", 53.34, 27.94],
                ["fields_autoplaced"],
                ["stroke", ["width", 0.1524], ["type", "solid"]],
                ["fill", ["color", 0, 0, 0, 0.0]],
                ["uuid", sf.kimlik],
                ["property", '"Sheetname"', f'"{sf.ad}"', ["at", x, r2(y - 0.71), 0], ef(1.8)],
                ["property", '"Sheetfile"', f'"{sf.dosya}"', ["at", x, r2(y + 27.94 + 2.4), 0], ef(1.1)],
                ["instances", ["project", f'"{PROJE}"', ["path", f'"/{KOK}"', ["page", f'"{i + 2}"']]]],
            ]
        )
        s.append(["text", '"' + sf.ozet.replace("\n", "\\n") + '"', ["at", r2(x + 2), r2(y + 22), 0], ef(1.4), ["uuid", uid("oz" + sf.dosya)]])
    s.append(
        [
            "text",
            '"Sayfalar arasındaki bağlantı genel etiketlerle (global label) yapılıyor: aynı adlı etiketler aynı teldir.\\nKartla birebir aynı olduğunu denetlemek için:  make -C elektronik denetle"',
            ["at", 25.4, 150, 0],
            ef(1.6),
            ["uuid", uid("not")],
        ]
    )
    s.append(["sheet_instances", ["path", '"/"', ["page", '"1"']]])
    with open(f"{klasor}/{PROJE}.kicad_sch", "w", encoding="utf-8") as f:
        f.write(yaz(s) + "\n")


# ================================================================== SAYFALAR
def guc_sayfasi():
    s = Sayfa("Güç ve USB", "guc-usb.kicad_sch", "Güç ve USB")
    s.ozet = "3 x AA -> VSYS -> 3V3 ve AVCC\nUSB-C: yazılım yükleme, besleme"
    s.metin(20, 22, "Güç", 2.5, True)
    s.metin(20, 26, "USB takılınca VBUS, Q1'in kapısını yukarı çeker ve pili ayırır. Pil USB'den şarj edilmez.")
    y = 45.72
    s.koy("J2", 25.4, y + G, 180, ref_yer=(0, 5.6), deger_yer=(3, 7.6))
    s.koy("Q1", 66.04, 48.26, 90, ref_yer=(6, 6), deger_yer=(6, 8))  # D solda, S sağda, G altta
    d, k, g = s.p("Q1", 3), s.p("Q1", 2), s.p("Q1", 1)
    # J2 bacak 1 = BAT+
    s.tel(s.p("J2", 1), (s.p("J2", 1)[0] + 5.08, s.p("J2", 1)[1]))
    s.etiket(s.p("J2", 1)[0] + 5.08, s.p("J2", 1)[1], "BAT+", 0)
    for ref, x, yy, a in (
        ("R1", 66.04, 63.5, 0),
        ("D1", 88.9, 60.96, 0),
        ("C1", 111.76, 50.8, 0),
        ("C3", 111.76, 81.28, 0),
        ("C2", 162.56, 50.8, 0),
        ("C4", 162.56, 81.28, 0),
        ("R2", 30.48, 73.66, 0),
        ("R3", 30.48, 86.36, 0),
        ("C5", 45.72, 86.36, 0),
    ):
        s.koy(ref, x, yy, a)
    s.koy("U6", 137.16, 48.26)
    s.koy("U7", 137.16, 78.74)
    s.tel(g, (g[0], s.p("R1", 1)[1]))
    s.etiket(g[0] - 7.62, g[1] + 2.54, "VBUS", 180)
    s.tel((g[0], g[1] + 2.54), (g[0] - 7.62, g[1] + 2.54))
    for u, c1, c2 in (("U6", "C1", "C2"), ("U7", "C3", "C4")):
        a = s.p(u, 1)
        s.tel((c1 and s.p(c1, 1)[0], a[1]), a)
        s.tel(s.p(c1, 1), (s.p(c1, 1)[0], a[1]))
        s.tel((s.p(c1, 1)[0], a[1]), (s.p(c1, 1)[0] - 5.08, a[1]))
        s.etiket(s.p(c1, 1)[0] - 5.08, a[1], "VSYS", 180)
        b = s.p(u, 5)
        s.tel(b, (s.p(c2, 1)[0] + 7.62, b[1]))
        s.tel(s.p(c2, 1), (s.p(c2, 1)[0], b[1]))
        s.etiket(s.p(c2, 1)[0] + 7.62, b[1], "3V3" if u == "U6" else "AVCC", 0)
    s.tel(s.p("R2", 2), s.p("R3", 1))
    m = s.p("R3", 1)
    s.tel(m, (45.72, m[1]), (53.34, m[1]))
    s.etiket(53.34, m[1], "VBATS", 0)
    s.metin(20, 100, "Pil ölçümü: 100k + 100k, işlemci pilin yarısını görür", 1.3)
    s.metin(125, 36, "3V3: işlemci, ekran, verici sürücüsü", 1.3)
    s.metin(125, 66.5, "AVCC: yükselteçler ve ADC (sayısal gürültüden ayrı)", 1.3)
    # güç bayrakları (ERC için)
    s.etiket(200.66, 45.72, "VSYS", 180)
    s.tel((200.66, 45.72), (208.28, 45.72))
    s.guc(208.28, 45.72, "power:PWR_FLAG")
    s.guc(208.28, 60.96, "power:PWR_FLAG")
    s.tel((208.28, 60.96), (208.28, 63.5))
    s.guc(208.28, 63.5)
    s.metin(198, 36, "PWR_FLAG: beslemenin pilden geldiğini\nERC'ye söyler, karta parça koymaz", 1.1)
    # USB
    s.metin(20, 113, "USB", 2.5, True)
    s.koy("J1", 40.64, 142.24, 0, ref_yer=(0, -20.5), deger_yer=(0, -18.5))
    s.koy("R4", 93.98, 132.08)
    s.koy("R5", 109.22, 132.08)
    s.koy("U8", 144.78, 142.24, 0, ref_yer=(9, -8), deger_yer=(13, -6))
    s.metin(88, 145, "5.1k: karşı tarafa\n'5 V isteyen cihaz' der", 1.1)
    return s


def islemci_sayfasi():
    s = Sayfa("İşlemci", "islemci.kicad_sch", "İşlemci (STM32G431CBT6)", "A3")
    s.ozet = "STM32G431, 24 MHz kristal,\nBOOT düğmesi, SWD"
    s.metin(20, 24, "İşlemci", 2.5, True)
    s.koy("U1", 200.66, 147.32, 0, ref_yer=(-22, -44), deger_yer=(-22, -42))
    s.metin(20, 40, "Kristal", 1.8, True)
    s.koy("Y1", 45.72, 58.42, 0, ref_yer=(8, -7), deger_yer=(16, -5))
    s.koy("C13", 30.48, 67.31)
    s.koy("C14", 60.96, 67.31)
    for no, c, yon, ag in ((1, "C13", 180, "OSC1"), (3, "C14", 0, "OSC2")):
        a, b = s.p("Y1", no), s.p(c, 1)
        s.tel(a, (b[0], a[1]), b)
        u = b[0] + (-5.08 if yon else 5.08)
        s.tel((b[0], a[1]), (u, a[1]))
        s.etiket(u, a[1], ag, yon)
    s.metin(20, 95, "Beslemenin yanındaki kondansatörler", 1.8, True)
    for i, c in enumerate(("C6", "C7", "C8", "C9", "C10", "C11")):
        s.koy(c, 30.48 + i * 17.78, 114.3)
    s.metin(20, 134, "C6-C9: 3V3    C10, C11: AVCC (VDDA, VREF+)", 1.2)
    s.metin(20, 150, "Sıfırlama ve USB'den yükleme (BOOT)", 1.8, True)
    s.koy("C12", 30.48, 167.64)
    s.koy("SW4", 60.96, 162.56, 0, ref_yer=(0, -6.2), deger_yer=(0, -4.4))
    s.koy("R6", 83.82, 162.56, 90)
    s.koy("R7", 101.6, 170.18)
    s.tel(s.p("SW4", 2), s.p("R6", 1))
    s.etiket(73.66, 162.56, "BOOTB", 90)
    s.tel(s.p("R6", 2), (101.6, 162.56), s.p("R7", 1))
    s.tel((101.6, 162.56), (109.22, 162.56))
    s.etiket(109.22, 162.56, "TX3", 0)
    s.metin(52, 184, "PB8 iki iş yapar: açılışta BOOT0, çalışırken X anteninin\n330 pF anahtarı (TX3). R7 açılışta 0'da tutar.", 1.2)
    s.metin(20, 205, "SWD (parça takılmaz, hata ayıklama için delikler)", 1.8, True)
    s.koy("J7", 60.96, 220.98, 0)
    s.metin(270, 40, "Bacakların görevi:  belgeler/6-arayuzler.md", 1.6)
    return s


def arayuz_sayfasi():
    s = Sayfa("Kullanıcı arayüzü", "arayuz.kicad_sch", "Ekran, hareket sensörü, yan kol, tuş, buzzer")
    s.ozet = "OLED, IMU, mıknatıs sensörleri,\ntuş, buzzer, LED"
    s.metin(20, 22, "Yan kol: kutunun dışındaki mıknatısı duvarın arkasından okur", 1.8, True)
    s.koy("U10", 40.64, 45.72, 0, ref_yer=(10, -9), deger_yer=(17, -7))
    s.koy("U11", 40.64, 83.82, 0, ref_yer=(10, -9), deger_yer=(17, -7))
    s.koy("R41", 63.5, 41.91, 180)
    s.koy("C57", 78.74, 45.72)
    s.koy("C58", 78.74, 83.82)
    o = s.p("U10", 2)
    s.tel(o, s.p("R41", 1), (68.58, o[1]))
    s.etiket(68.58, o[1], "EN", 0)
    s.metin(20, 62, "KAPALI: EN = 0, iki regülatör de durur", 1.2)
    s.metin(20, 100, "ARA: MODE = 0.  Mıknatıs ikisinden de uzaksa YAYIN", 1.2)
    s.metin(20, 116, "Tuş, LED, buzzer", 1.8, True)
    s.koy("SW3", 40.64, 127, 0, ref_yer=(0, -6.2), deger_yer=(0, -4.4))
    s.koy("R11", 40.64, 147.32, 90)
    s.koy("D3", 60.96, 147.32, 180, ref_yer=(0, -6.2), deger_yer=(0, -4.4))
    s.tel(s.p("R11", 2), s.p("D3", 2))
    s.etiket(50.8, 147.32, "LEDA", 270)
    s.koy("Q3", 109.22, 157.48, 0, ref_yer=(8, -1), deger_yer=(9, 1))
    s.koy("R10", 93.98, 165.1)
    s.koy("BZ1", 127, 135.89, 0, ref_yer=(8, -2), deger_yer=(10, 0))
    s.koy("D2", 111.76, 135.89, 270, ref_yer=(-7, -1), deger_yer=(-8, 1))
    g, dr = s.p("Q3", 1), s.p("Q3", 3)
    s.tel(g, (93.98, g[1]), s.p("R10", 1))
    s.tel((93.98, g[1]), (86.36, g[1]))
    s.etiket(86.36, g[1], "BUZ", 180)
    s.tel(dr, s.p("D2", 2))
    s.tel((dr[0], 142.24), (s.p("BZ1", 2)[0], 142.24), s.p("BZ1", 2))
    s.tel(s.p("D2", 1), (dr[0], 129.54), (s.p("BZ1", 1)[0], 129.54), s.p("BZ1", 1))
    s.tel((dr[0], 129.54), (dr[0], 125.73))
    s.etiket(dr[0], 125.73, "3V3", 90)
    s.etiket(dr[0], 146.05, "BZD", 180)
    s.metin(150, 22, "I2C: ekran 0x3C, hareket sensörü 0x6A", 1.8, True)
    s.koy("J6", 190.5, 40.64)
    s.koy("R8", 215.9, 40.64)
    s.koy("R9", 231.14, 40.64)
    s.koy("C15", 248.92, 40.64)
    s.koy("U5", 200.66, 88.9, 0, ref_yer=(-14, -14), deger_yer=(-14, -12))
    s.koy("C16", 248.92, 88.9)
    s.metin(150, 112, "CS = 3V3: I2C modu.  SA0 = GND: adres 0x6A.  Kesme bacakları kullanılmıyor, yazılım 20 ms'de bir okur.", 1.1)
    return s


def verici_sayfasi():
    s = Sayfa("Verici", "verici.kicad_sch", "Verici: sürücü, alıcı anahtarı, yayın izleme")
    s.ozet = "74AC04 yarım köprü, X anteni,\nyayın gerilimi ölçümü, VMID"
    s.metin(20, 22, "Sürücü: 6 kapı paralel. X antenini seri rezonansta iter", 1.8, True)
    ys = [35.56 + i * 12.7 for i in range(6)]
    for i, y in enumerate(ys):
        s.koy("U9", 83.82, y, 0, birim=i + 1, ref_yer=(0, -5.4), deger_yer=(0, 5.2) if i == 5 else "gizli")
        a, b = s.pin["U9", str((1, 3, 5, 9, 11, 13)[i])][:2], s.pin["U9", str((2, 4, 6, 8, 10, 12)[i])][:2]
        s.tel((68.58, y), a)
        s.tel(b, (101.6, y))
    s.tel((68.58, ys[0]), (68.58, ys[-1]))
    s.tel((101.6, ys[0]), (101.6, ys[-1]))
    s.tel((68.58, ys[2]), (45.72, ys[2]))
    s.etiket(45.72, ys[2], "TXPWM", 180)
    s.koy("R12", 53.34, ys[2] - 3.81, 180, ref_yer=(2.286, -1.143), deger_yer=(2.286, 1.143))
    s.tel((101.6, ys[2]), (127, ys[2]))
    s.etiket(127, ys[2], "DRV", 0)
    s.koy("Q2", 114.3, ys[2] + 12.7, 0, ref_yer=(8, -1), deger_yer=(9, 1))
    s.tel(s.p("Q2", 3), (s.p("Q2", 3)[0], ys[2]))
    s.koy("R13", 107.95, ys[2] + 25.4)
    s.tel(s.p("Q2", 1), (107.95, s.p("Q2", 1)[1]), s.p("R13", 1))
    s.etiket(107.95, ys[2] + 19.05, "HOLD", 180)
    s.metin(122, 88, "Aramada Q2 iletir: X bobininin alt ucu GND'ye\nbağlanır ve aynı anten alıcı olur.", 1.2)
    s.metin(150, 22, "U9 beslemesi", 1.8, True)
    s.koy("U9", 165.1, 45.72, 0, birim=7, ref_yer=(8, -1), deger_yer=(8, 1))
    s.koy("C17", 185.42, 45.72)
    s.koy("C18", 203.2, 45.72)
    s.metin(20, 125, "Yayın izleme: antendeki gerilimi 10p / 100p ile böler", 1.8, True)
    y = 142.24
    s.koy("C19", 45.72, y, 90)
    s.koy("C20", 60.96, y + 3.81)
    s.koy("R14", 76.2, y + 3.81)
    s.tel(s.p("C19", 2), (91.44, y))
    s.etiket(91.44, y, "TXMON", 0)
    s.metin(150, 125, "Orta gerilim (yükselteçlerin sıfır noktası)", 1.8, True)
    s.koy("R15", 165.1, 139.7)
    s.koy("R16", 165.1, 154.94)
    s.koy("C21", 180.34, 154.94)
    s.tel(s.p("R15", 2), s.p("R16", 1))
    m = s.p("R16", 1)
    s.tel(m, (180.34, m[1]), (193.04, m[1]))
    s.etiket(193.04, m[1], "VMID", 0)
    s.metin(165, 73, "Yükselteç beslemesi anahtarı", 1.8, True)
    s.metin(165, 118, "HOLD = 1 (arama): Q25 iletir, Q24 açılır, AVOP = AVCC.\nHOLD = 0 (yayın): U2, U3, U4 beslemesiz. 27,6 mA'lik tüketim kalkar.", 1.2)
    oy = 90.17
    s.koy("Q25", 185.42, oy + 10.16, 0, ref_yer=(8, -1), deger_yer=(9, 1))
    s.koy("Q24", 220.98, oy, 0, ref_yer=(8, -1), deger_yer=(9, 1))
    s.koy("R42", 203.2, oy - 3.81, 180)
    d = s.p("Q25", 3)
    s.tel(d, (d[0], oy), s.p("Q24", 1))
    s.etiket(d[0], oy, "OPG", 180)
    return s


def alici_sayfasi(ax, J, taban, kond, q, bag, D, rb, rt, U, f1, g1, c1, f2, g2, c2, o1, co1, o2, co2, cd, aciklama):
    s = Sayfa(f"Alıcı {ax}", f"alici-{ax.lower()}.kicad_sch", f"{ax} anteni, ayar kondansatörleri ve alıcı")
    s.ozet = aciklama
    y = 50.8
    s.metin(20, 24, f"{ax} anteni ve otomatik ayar", 2, True)
    s.metin(20, 28, "Her BSS138 bir kondansatörü devreye sokar. Yazılım açılışta bütün birleşimleri dener, en yüksek gerilimi vereni seçer.", 1.2)
    s.koy(J, 25.4, y + G, 180, ref_yer=(-2, 5.5), deger_yer=(-2, 7.5))
    s.koy(taban, 45.72, y + 3.81)
    son = 45.72
    for i, (c, t) in enumerate(zip(kond, q)):
        x = 68.58 + i * 25.4
        s.koy(c, x, y + 3.81)
        s.koy(t, x - G, y + 12.7, 0, ref_yer=(9, -1), deger_yer=(9, 1))
        s.etiket(x, y + 7.62, PARCA[c]["pins"]["2"], 0)
        son = x
    xt = 203.2
    s.koy(rt, xt, y - 3.81)
    s.tel(s.p(J, 2), (xt + 12.7, y))
    s.etiket(xt + 12.7, y, "M" + ax, 0)
    s.metin(20, 88, "İki kademeli yükselteç", 2, True)
    s.metin(
        20, 92, "1. kat 1 + 2200/220 = 11 (düşük kazanç çıkışı).   2. kat 1 + 2200/100 = 23 (yüksek kazanç çıkışı).   1k + 330p: 480 kHz alçak geçiren.", 1.2
    )
    yi = 121.92
    s.koy(bag, 40.64, yi, 90)
    s.koy(D, 60.96, yi - 5.08, 0, ref_yer=(0, -5.5), deger_yer=(0, -3.5))
    s.koy(rb, 78.74, yi + 3.81)
    A = (111.76, yi + G)
    s.koy(U, *A, 0, birim=1, ref_yer=(1, -7), deger_yer=(3, -5))
    s.tel(s.p(bag, 2), s.p(U, 3))
    s.etiket(91.44, yi, "I" + ax, 90)

    def geri(cikis, eksi, rf, rg, cg, fb, gg):
        yb = eksi[1] + 7.62
        xk, xs = eksi[0] - G, cikis[0] + 5.08
        s.koy(rf, (xk + xs) / 2 // 1.27 * 1.27 + 2.54, yb, 270, ref_yer=(0, 2.6), deger_yer=(0, 4.4))
        s.tel(cikis, (xs, cikis[1]), (xs, yb), s.p(rf, 1))
        s.tel(s.p(rf, 2), (xk, yb), (xk, eksi[1]), eksi)
        s.koy(rg, xk, yb + 3.81)
        s.koy(cg, xk, yb + 11.43)
        s.etiket(xk, yb, fb, 180)
        s.etiket(xk, yb + 7.62, gg, 180)
        return xs

    ox = geri(s.p(U, 1), s.p(U, 2), f1, g1, c1, "F1" + ax, "G1" + ax)
    ya = s.p(U, 1)[1]
    s.koy(o1, 135.89, 101.6, 90)
    s.koy(co1, 147.32, 105.41)
    s.tel((ox, ya), (ox, 101.6), s.p(o1, 1))
    s.tel(s.p(o1, 2), (157.48, 101.6))
    s.etiket(157.48, 101.6, ax + "LO", 0)
    B = (177.8, ya + G)
    s.koy(U, *B, 0, birim=2, ref_yer=(1, -7), deger_yer=(3, -5))
    s.tel((ox, ya), s.p(U, 5))
    s.etiket(144.78, ya, "O1" + ax, 270)
    px = geri(s.p(U, 7), s.p(U, 6), f2, g2, c2, "F2" + ax, "G2" + ax)
    yb = s.p(U, 7)[1]
    s.koy(o2, 200.66, yb, 90)
    s.koy(co2, 212.09, yb + 3.81)
    s.tel((px, yb), s.p(o2, 1))
    s.tel(s.p(o2, 2), (220.98, yb))
    s.etiket(220.98, yb, ax + "HI", 0)
    s.etiket(px, yb + 5.08, "O2" + ax, 0)
    s.koy(U, 248.92, yi, 0, birim=3, ref_yer=(4, -1), deger_yer=(5, 1))
    s.koy(cd, 264.16, yi)
    return s


def dizi(p, a, n):
    return [f"{p}{i}" for i in range(a, a + n)]


def hepsi():
    al = [
        (
            "X",
            "J3",
            "C22",
            dizi("C", 23, 5),
            dizi("Q", 10, 5),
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
            "Çubuk 10 x 100 mm, 25 sarım\nHem yayın hem alış",
        ),
        (
            "Y",
            "J4",
            "C34",
            dizi("C", 35, 5),
            dizi("Q", 15, 5),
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
            "Çubuk 10 x 50 mm, 62 sarım\nSadece alış",
        ),
        (
            "Z",
            "J5",
            "C46",
            dizi("C", 47, 4),
            dizi("Q", 20, 4),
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
            "Çubuk 10 x 30 mm, 52 sarım\nSadece alış, dik durur",
        ),
    ]
    return [guc_sayfasi(), islemci_sayfasi(), arayuz_sayfasi(), verici_sayfasi()] + [alici_sayfasi(*a) for a in al]


if __name__ == "__main__":
    klasor = sys.argv[1] if len(sys.argv) > 1 else "../kicad"
    sayfalar = hepsi()
    konan = [n for sf in sayfalar for n in {r for r, _ in sf.pin}]
    eksik = set(PARCA) - set(konan)
    assert not eksik, f"şemaya konmayan parça: {eksik}"
    for i, sf in enumerate(sayfalar):
        sf.kaydet(klasor, i + 2)
    kok_yaz(klasor, sayfalar)
    print(len(sayfalar) + 1, "sayfa,", len(PARCA), "parça")
