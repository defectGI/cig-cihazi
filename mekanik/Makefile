# Kutu.  make          -> denetle + stl/ ve step/ dosyalarını yenile
#        make denetle  -> çakışma, yan kol ve su testi
#        make gorsel   -> belgelerdeki resimler ve montaj rehberi
#        make agirlik  -> kalem kalem ağırlık, fitil ve tel boyları
#        make dayanim  -> kapağın ve gövdenin esnemesi (ayrıca gmsh ve calculix-ccx ister)
# Gerekenler: Python 3.10+ ve  pip install -r gereksinimler.txt

.PHONY: hepsi denetle dosyalar gorsel agirlik dayanim bicimle
hepsi: denetle dosyalar

denetle:
	python3 denetle.py
dosyalar:
	python3 disa_aktar.py
	python3 film_sablonu.py
gorsel:
	python3 gorsel.py
	python3 montaj_rehberi.py
agirlik:
	python3 agirlik.py
dayanim:
	python3 dayanim.py
bicimle:
	black -l 150 *.py
