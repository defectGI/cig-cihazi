# Kart.   make denetle  -> şema ile kart aynı mı, kart kurallara uyuyor mu
#         make uretim   -> fabrikaya giden dosyalar (uretim/)
#         make konum    -> parça yerlerini kutuya bildirir (mekanik/kart_konumlari.json)
#         make sema     -> baglanti-semasi.pdf
#         make simulasyon -> devre hesapları ve ngspice
#         make devre      -> karttan bağlantı listesi çıkarır; yazilim/test/sanal bu devreyi çözer
# Gerekenler: KiCad 7 (kicad-cli ve python3 pcbnew modülü), matplotlib, ngspice, numpy, poppler-utils

.PHONY: hepsi denetle uretim konum devre sema simulasyon bicimle
hepsi: denetle uretim devre sema

denetle:
	cd araclar && python3 denetle.py
uretim: denetle
	cd araclar && python3 uretim_dosyalari.py
devre:
	cd araclar && python3 devre_cikar.py
konum:
	cd araclar && python3 konum_cikar.py
sema:
	cd sema && python3 baglanti.py && python3 sema.py && pdfunite 1.pdf 2.pdf 3.pdf 4.pdf baglanti-semasi.pdf && rm -f 1.pdf 2.pdf 3.pdf 4.pdf
simulasyon:
	cd simulasyon && for f in anten anten_bagi parazit verici guc alici miknatis yakinlik; do echo "== $$f"; python3 $$f.py || exit 1; done
bicimle:
	black -l 160 araclar simulasyon sema ilk-uretec
