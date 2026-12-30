"""Resimli montaj rehberi: ../belgeler/montaj-rehberi.pdf.  Resimler kutu.py'den çizilir, ölçüler oradan gelir."""

import tempfile
from pathlib import Path

import matplotlib

matplotlib.use("pdf")
import matplotlib.pyplot as plt
import numpy as np
from matplotlib.backends.backend_pdf import PdfPages

from agirlik import FITIL, TEL
from gorsel import actor, cek
from kutu import *

GR, TU, YE, FE, CU = (0.50, 0.54, 0.59), (0.93, 0.42, 0.13), (0.10, 0.42, 0.25), (0.2, 0.2, 0.22), (0.80, 0.45, 0.20)
MA, KIR, SA, BEY, SIY = (0.15, 0.45, 0.75), (0.80, 0.10, 0.12), (0.98, 0.78, 0.2), (0.88, 0.9, 0.93), (0.1, 0.12, 0.16)
P = PARCA
v = lambda x: f"{x:.1f}".replace(".", ",")
tmp = Path(tempfile.mkdtemp())


def ciz(no, parcalar, goz, bak, **k):
    f = tmp / f"{no}.png"
    cek([actor(s, r, *o) for s, r, *o in parcalar], f, goz, bak, w=1500, h=1000, zemin=(1, 1, 1), **k)
    r = plt.imread(f)[:, :, :3]  # boş kenarları at, resim sayfaya büyük sığsın
    y, x = np.where(r.min(axis=2) < 0.985)
    return r[max(y.min() - 15, 0) : y.max() + 15, max(x.min() - 15, 0) : x.max() + 15]


G = (P["govde"], GR)
fitil = lambda a, z0, z1: halka(KO, IW - KO, KO, IL - KO, 5.2, a, z0, z1)
ic_anten = [(D["ferritX"], FE), (D["ferritY"], FE), (D["ferritZ"], FE), (D["sargi"], CU), (P["makaraX"], TU), (P["makaraY"], TU), (P["makaraZ"], TU)]
kart = [(D["pcb"], YE), (D["klemens"], MA), (D["usb"], BEY), (D["anahtar"], BEY), (D["buzzer"], SIY)]
silikon = xc(BX1 + 0.5, BX1 + 4.4, KBY, KBZ, 8.4)
kablo = lambda i: xc(BX1 - 14, BX1 + 16, KBY + i * 1.6, KBZ, 1.6)
membran = lambda x, y, z: cyl(x, y, z, z + 0.5, 12.5)
film = box(FX0, FX1, FY0, FY1, IH + KT, IH + KT + 0.3).edges("|Z").fillet(2.5)
cubuk100 = cyl(0, 0, 0, 100, 10).rotate((0, 0, 0), (0, 1, 0), 90).translate((4, 0, 7.5))
kaldir = lambda s, z: s.translate((0, 0, z))

ADIM = [
    (
        "Ferrit çubuğu kes",
        ciz(1, [(YARDIMCI["yardimci-ferrit-kalibi"], TU), (cubuk100, FE)], (30, -150, 130), (48, 0, 5)),
        [
            "İki çubuktan biri bütün kalır (X). Diğerini kalıba koy, ucunu DAYA yazan tarafa daya.",
            "Y 50 yarığından eğeyle çepeçevre çiz, çiziğin iki yanından tutup elle kır. Kalanı Z 30 yarığında aynı şekilde kes.",
            "Boy ölçme: kalıbın yarıkları tam 50 ve 30 mm'de. Ferrit cam gibi kırılır, düşürme.",
        ],
    ),
    (
        "Üç makarayı sar",
        ciz(
            2,
            [
                (YARDIMCI["yardimci-sarma-mili"], (0.55, 0.57, 0.6)),
                (mx.translate((0, 0, 21.2)), TU),
                (tel(SAR["X"][1]).translate((0, 0, 21.2)), CU),
                (my.translate((38, 0, 0)), TU),
                (tel(SAR["Y"][1]).translate((38, 0, 0)), CU),
                (mz.translate((70, 0, 0)), TU),
                (tel(SAR["Z"][1]).translate((70, 0, 0)), CU),
            ],
            (60, -190, 70),
            (34, 0, 26),
        ),
        [
            f"Teli önceden kes: X {v(TEL['X'])} m, Y {v(TEL['Y'])} m, Z {v(TEL['Z'])} m. Makarayı mile tak, telin başını çentiğe sıkıştır, 15 cm uç bırak.",
            f"Tek kat, yan yana sar: X {SAR['X'][0]}, Y {SAR['Y'][0]}, Z {SAR['Z'][0]} tur. Sayı makaranın dilinde yazıyor. Makara tam dolunca sayı da tamamdır.",
            "Sonunu bantla sabitle, makarayı çubuğuna geçir: X 100 mm'ye, Y 50 mm'ye, Z 30 mm'ye.",
        ],
    ),
    (
        "Yan kolu tak",
        ciz(
            3,
            [
                G,
                (P["yan-kol"].translate((-14, 0, 0)), TU),
                (D["miknatis"].translate((-14, 9, 0)), BEY),
                (D["yay"].translate((-24, 0, 0)), BEY),
                (P["kol-kapagi"].translate((-32, 0, 0)), SIY),
            ],
            (-170, -95, 95),
            (-16, 24, 18),
        ),
        [
            "Mıknatısı kolun yandaki yuvasına yapıştır (yönü fark etmez). Kolu göbeğe geçir, yayı içine koy, kapakçığı M3 × 12 ile vidala.",
            "Dene: kol YAYIN'da yandan itince dönmemeli, ÇEK yazan ucundan dışarı çekince dönmeli.",
        ],
    ),
    (
        "Pil odasını hazırla",
        ciz(
            4,
            [G, (silikon, BEY), (kablo(1), KIR), (kablo(-1), SIY), (membran(WX, WY, BT + OD + 1.5), BEY)],
            (118, 105, 150),
            (56, 26, 12),
        ),
        [
            "Pil yatağının iki kablosunu odanın içinden sağdaki iki deliğe geçir, 15 cm bırak. Dıştaki çanağı silikonla doldur, bir gece kurut.",
            "Odanın tavanındaki halkanın içine membran yapıştır, kenarına ince silikon çek. Ortasına değmesin.",
            "Yatağı köpük bantla odanın tavanına yapıştır (alttaki açıklıktan).",
        ],
    ),
    (
        "Fitilleri yerleştir",
        ciz(
            5,
            [
                G,
                (fitil(2.8, IH - FD, IH + 0.9), KIR),
                (P["pil-kapagi"].translate((110, 20, 0)), TU),
                (halka(*PK, 3.0, 2.8, PU - PFD, PU + 1.2).translate((110, 20, 0)), KIR),
            ],
            (110, -190, 230),
            (78, 55, 5),
        ),
        [
            f"Üç yerde de aynı fitil: Ø 3 mm silikon sünger. Kesim boyu: kapak {FITIL['kapak']:.0f} mm, pil kapağı {FITIL['pil kapağı']:.0f} mm, USB kapağı {FITIL['USB kapağı']:.0f} mm.",
            "Uçları dik kes. Kapak fitilinin iki ucu gövdenin sol kenarındaki küçük çentiğin hizasında buluşsun. Çekiştirme, birleşime bir damla silikon sür.",
        ],
    ),
    (
        "Kapağı hazırla",
        ciz(6, [(P["kapak"], TU), (kaldir(film, 6), (0.35, 0.65, 0.9), 0.45), (kaldir(P["tus-cubugu"], -14), BEY)], (-60, -190, 230), (38, 58, 36)),
        [
            "on-film-sablonu.pdf dosyasını %100 yazdır, filmi ve bandı ona göre kes. Kapağı alkolle sil, filmi dört köşedeki L çizgilerin içine yapıştır.",
            "Tuş çubuğunun geniş ucunu içeriden bantla filme yapıştır. Kapağın içindeki halkaya membran yapıştır.",
        ],
    ),
    (
        "Boş kutuyu suda dene",
        ciz(
            7,
            [G, (kaldir(P["kapak"], 24), TU), (P["yan-kol"], TU), (P["kol-kapagi"], SIY), (P["usb-kapagi"].translate((0, -14, 0)), TU)],
            (-200, -200, 230),
            (38, 60, 24),
        ),
        [
            "İçine ve pil odasına birer kâğıt peçete koy. Kapağı 8 vidayla kapat: sıra kapakta 1'den 8'e yazıyor. Kapak gövdeye değince dur.",
            "USB kapağını 2 küçük vidayla, pil kapağını mandallarla kapat. 30 dakika suyun altında tut. İki peçete de kuruysa devam.",
        ],
    ),
    (
        "Kartı ve antenleri tak",
        ciz(8, [G, *kart, *[(kaldir(s, 0), r) for s, r in ic_anten]], (165, 250, 260), (40, 66, 8)),
        [
            "Kartı 4 küçük vidayla (M2,5) tak. Tel uçlarını 4 cm soy, üç kere ikiye katla (kalın uç sıkı tutar), kartta aynı harf yazan klemense vidala: X, Y, Z. İki ucun yeri fark etmez.",
            "Pil: kırmızı +, siyah −. Sonra antenleri yerlerine bırak, yanlış yere girmezler. X ve Y'yi ikişer kablo bağıyla sık. Z'nin üstüne bir parça köpük bant yapıştır.",
        ],
    ),
    (
        "Ekranı tak, yükle, kapat",
        ciz(9, [G, *kart, (kaldir(D["ekran"], 10), SIY), *ic_anten, (P["yan-kol"], TU), (P["kol-kapagi"], SIY)], (-170, -180, 230), (38, 56, 14)),
        [
            "Ekranı OLED yazan sokete düz tak. Kolu YAYIN'a al, karttaki BOOT düğmesine basılı tutup USB'yi tak, STM32CubeProgrammer ile cihaz.bin dosyasını yükle.",
            "Açılış ekranında X, Y ve Z'nin üçü de OK olmalı. Biri -- ise o antenin telini kontrol et. 1 SARIM SÖK ya da EKLE derse yazanı yap.",
            "Tuşa uzun bas, KENDİNİ TEST'i seç: HER ŞEY TAMAM yazmalı. Sonra kapağı yine 1'den 8'e sıkarak kapat.",
        ],
    ),
]

plt.rcParams["font.family"] = "DejaVu Sans"
MAVI = "#14202e"


def sar(s, n):
    o, u = [""], 0
    for w in s.split():
        if len(o[-1]) + len(w) + 1 > n:
            o.append("")
        o[-1] = (o[-1] + " " + w).strip()
    return o


with PdfPages(Path(__file__).parent.parent / "belgeler" / "montaj-rehberi.pdf") as pdf:
    f = plt.figure(figsize=(8.27, 11.69))
    y = 0.93
    f.text(0.08, y, "Montaj rehberi", fontsize=24, fontweight="bold", color=MAVI)
    f.text(0.08, y - 0.027, "457 kHz çığ alıcı-vericisi, kutu 3. Lehim yok.", fontsize=11, color="#44525f")
    bolum = [
        (
            "Bir cihaz için",
            [
                "Dizilmiş kart, ekran (OLED), 3'lü AA pil yatağı",
                "2 ferrit çubuk (Ø 10 × 100 mm), 7 m 30 AWG sarma teli",
                "11 vida M3 × 12 ve 6 vida M2,5 × 6, hepsi paslanmaz. Başka vida yok",
                "80 cm Ø 3 mm silikon sünger fitil. Başka fitil yok",
                "2 ePTFE membran (Ø 12,5 mm), 1 mıknatıs (Ø 6 × 3 mm), 1 yay (tel 1,0, dış çap 11, boy 10 mm)",
                "Şeffaf film ve ince çift taraflı bant (72 × 36 mm), köpük bant, 5 kablo bağı, 15 cm ip",
                "Basılmış parçalar: mekanik/stl. Mandal ve burçtan ikişer tane",
            ],
        ),
        (
            "Ekipte bir tane yeter",
            [
                "Ferrit kesme kalıbı ve sarma mili (yardimci-*.stl)",
                "RTV silikon, küçük eğe, maket bıçağı, yıldız ve alyan tornavida, USB-C veri kablosu",
            ],
        ),
        (
            "Karıştırmamak için",
            [
                "Her antenin harfi üç yerde aynı: makaranın dilinde, kutunun tabanında, kartta.",
                "Kart, kapak ve antenler tek yönde ve sadece kendi yerlerine oturur. Zorlaman gerekiyorsa yanlış yerdedir.",
                "Kapağın vida sırası üstünde yazıyor: önce 1–4 (ortalar), sonra 5–8 (köşeler, çapraz).",
            ],
        ),
    ]
    y -= 0.075
    for bas, satirlar in bolum:
        f.text(0.08, y, bas, fontsize=14, fontweight="bold", color="#b8440c")
        y -= 0.028
        for s in satirlar:
            for i, p_ in enumerate(sar(s, 86)):
                f.text(0.08 if i == 0 else 0.105, y, ("☐  " if i == 0 else "") + p_, fontsize=11, color=MAVI)
                y -= 0.022
            y -= 0.006
        y -= 0.018
    f.text(0.08, 0.05, "Ayrıntı: belgeler/8-uretim-ve-montaj.md", fontsize=9, color="#44525f")
    pdf.savefig(f)
    plt.close(f)
    for i in range(0, len(ADIM), 2):
        f = plt.figure(figsize=(8.27, 11.69))
        for j, (bas, resim, metin) in enumerate(ADIM[i : i + 2]):
            ust = 0.96 - j * 0.475
            f.text(0.08, ust - 0.02, f"{i + j + 1}", fontsize=24, fontweight="bold", color="#b8440c")
            f.text(0.135, ust - 0.018, bas, fontsize=17, fontweight="bold", color=MAVI)
            ax = f.add_axes([0.08, ust - 0.315, 0.84, 0.285])
            ax.imshow(resim)
            ax.axis("off")
            y = ust - 0.335
            for s in metin:
                for p_ in sar(s, 92):
                    f.text(0.08, y, p_, fontsize=10.5, color=MAVI)
                    y -= 0.0185
                y -= 0.004
        f.text(0.92, 0.02, str(i // 2 + 2), fontsize=9, color="#44525f", ha="right")
        pdf.savefig(f)
        plt.close(f)
