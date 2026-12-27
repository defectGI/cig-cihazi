# Kutu.  make          -> denetle + stl/ ve step/ dosyalarını yenile
#        make denetle  -> çakışma, yan kol ve su testi
#        make gorsel   -> belgelerdeki resimler
# Gerekenler: Python 3.10+ ve  pip install -r gereksinimler.txt

.PHONY: hepsi denetle dosyalar gorsel bicimle
hepsi: denetle dosyalar

denetle:
	python3 denetle.py
dosyalar:
	python3 disa_aktar.py
	python3 film_sablonu.py
gorsel:
	python3 gorsel.py
bicimle:
	black -l 150 *.py
