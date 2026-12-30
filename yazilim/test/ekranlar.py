"""Testin çıkardığı ekranlardan (derle/ekran/*.pbm) belgelerdeki tek resmi yapar: python3 test/ekranlar.py derle/ekran cikti.png"""

import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

EKRAN = [
    ("acilis", "Açılış testi"),
    ("yayin_test", "Yayın, ilk 5 saniye"),
    ("yayin", "Yayın"),
    ("pil", "Pil azaldı"),
    ("anten", "Anten bağlı değil"),
    ("menu_yayin", "Yayın menüsü"),
    ("oz_test_1", "Kendini test, 1. sayfa"),
    ("oz_test_2", "Kendini test, 2. sayfa"),
    ("grup", "Grup testi"),
    ("bekleme", "Bekleme"),
    ("arama_yok", "Arama, kimse yok"),
    ("arama_3", "Arama, 3 cihaz"),
    ("menu_arama", "Arama menüsü"),
    ("tarama", "Tarama"),
    ("ince", "İnce arama"),
    ("buldun_mu", "İşaretlemeden önce"),
    ("isaretlendi", "İşaretlendi"),
    ("isaret_sonrasi", "Sonraki cihaz"),
    ("geri_don", "Ters yöne gidince"),
    ("hareketsiz", "Hareketsizlik sayacı"),
]
SUTUN, KAT, BOSX, BOSY = 4, 2, 34, 52
klasor, cikti = Path(sys.argv[1]), sys.argv[2]
en, boy = 128 * KAT, 64 * KAT
satir = -(-len(EKRAN) // SUTUN)
r = Image.new("RGB", (20 + SUTUN * (en + BOSX), 34 + satir * (boy + BOSY)), "white")
c = ImageDraw.Draw(r)
yazi = ImageFont.truetype("DejaVuSans.ttf", 16)
for i, (ad, baslik) in enumerate(EKRAN):
    x, y = 20 + i % SUTUN * (en + BOSX), 34 + i // SUTUN * (boy + BOSY)
    e = Image.open(klasor / f"{ad}.pbm").convert("L").resize((en, boy), Image.NEAREST)
    r.paste(Image.composite(Image.new("RGB", e.size, "#0c1018"), Image.new("RGB", e.size, "#8fd8ff"), e), (x, y))
    c.text((x, y - 23), baslik, fill="black", font=yazi)
r.quantize(16).save(cikti, optimize=True)
