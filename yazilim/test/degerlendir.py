"""Test çıktısını okur, kabul sınırlarıyla karşılaştırır. Bir tanesi bile tutmazsa çıkış kodu 1.

Sınırlar bugünkü sonucun biraz altında: amaç, bir değişikliğin bir şeyi BOZDUĞUNU yakalamak.
Bilgisayar simülasyonudur, gerçek menzil hakkında bir şey kanıtlamaz (belgeler/9-test-raporu.md).
"""
import re
import sys

m = "\n".join(open(f, encoding="utf-8").read() for f in sys.argv[1:])
sonuc = []


def bak(ad, desen, kosul, sinir):
    """desen'deki sayıları alır, kosul(*sayilar) doğru mu diye bakar. Desen yoksa (hızlı test) atlar."""
    for e in re.finditer(desen, m):
        s = [float(x) for x in e.groups()]
        sonuc.append(bool(kosul(*s)))
        print(f"{'GECTI' if sonuc[-1] else 'KALDI'}  {ad.format(*s):58s} sınır: {sinir}")


bak("karşılıklı {0:.0f} m: %{1:.0f} bulundu", r"karsilikli\s+(20|25|30|35) m:\s+(\d+)%", lambda r, y: y >= 95, ">= %95")
bak("yan yatık {0:.0f} m: %{1:.0f} bulundu", r"yan yatik\s+(20|25|30) m:\s+(\d+)%", lambda r, y: y >= 90, ">= %90")
bak("boş havada yanlış alarm: {0:.0f} sn / 30 dk", r"yanlis gosterilen saniye: (\d+)", lambda s: s == 0, "0")
bak("açı {0:.0f} yerine {1:.0f} derece", r"gercek\s+(-?\d+) ->\s+(-?\d+) derece", lambda a, b: abs(a - b) <= 5, "fark <= 5")
bak("{0:.0f} cihaz, farklı frekans: sayı %{1:.0f} doğru", r"(2|3) cihaz \(farkli frekans\): sayi dogru %(\d+)", lambda n, y: y >= (95 if n == 2 else 88), "2: >= %95, 3: >= %88")
bak("işaret korunan: {0:.0f} / 100", r"korunan (\d+)", lambda n: n >= 88, ">= 88")
bak("tuş takılı, yayında en uzun ara: {0:.1f} sn", r"yayindayken 20.*en uzun ara ([\d.]+)", lambda s: s <= 10, "<= 10 sn")
bak("tuş takılı açılışta son darbeden beri {0:.1f} sn, yükleme modu {1:.0f}", r"tus basili aciliyor.*beri (-?[\d.]+) sn, yukleme modu (\d)", lambda s, y: 0 <= s <= 2 and y == 0, "<= 2 sn, 0")
bak("aramada hareketsiz + tuş takılı: yayına döndü, {0:.1f} sn", r"aramada hareketsiz.*beri (-?[\d.]+)", lambda s: 0 <= s <= 2, "<= 2 sn")
bak("basılı aç, bırak, bas: yükleme modu {0:.0f}", r"basili ac, birak.*yukleme modu (\d)", lambda y: y == 1, "1")
bak("yayında: yavaş saat %{0:.0f}, yükselteç %{1:.2f}, ekran %{2:.0f}, yanlış iş {3:.0f}", r"yavas saat %([\d.]+).*yukseltec %([\d.]+), ekran %([\d.]+), yavasken yanlis is (\d+)", lambda y, u, e, h: y >= 88 and u == 0 and e == 0 and h == 0, ">= %88, 0, 0, 0")
bak("pil 40 saatte biterken: {0:.0f} + {1:.0f} + {2:.0f} uyarı, en uzunu {4:.1f} sn", r"azaldi (\d+), bitiyor (\d+), son (\d+) uyari \| en sik (\d+) dakikada bir, en uzunu ([\d.]+) sn", lambda a, b, c, d, u: a == 1 and 2 <= b <= 8 and c >= 3 and d >= 30 and u <= 1, "1, 2-8, >= 3, en sık 30 dk, <= 1 sn")
bak("kol yanlışlıkla ARA'da: {0:.0f} hatırlatma / 20 dk", r"hatirlatma (\d+) kere", lambda n: 3 <= n <= 5, "3-5")
bak("dönerken ok hatası en çok {0:.1f} derece", r"en cok ([\d.]+) derece", lambda a: a <= 3, "<= 3")
bak("numara: {0:.0f} doğru, {1:.0f} yanlış", r"dogru numara (\d+), yanlis numara (\d+)", lambda d, y: d >= 370 and y == 0, ">= 370, 0")
bak("sanal arama, {0:.0f} gömülü: {1:.0f}/{2:.0f} bulundu", r"(\d) cihaz: \d+/\d+ sahnede.*toplam (\d+)/(\d+)", lambda n, b, t: b >= t * (0.8 if n == 4 else 0.92), "1-3: >= %92, 4: >= %80")

print(f"\n{sum(sonuc)} geçti, {len(sonuc) - sum(sonuc)} kaldı")
sys.exit(0 if sonuc and all(sonuc) else 1)
