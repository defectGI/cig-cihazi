# Bütün proje. Ayrıntı her alt klasörün kendi Makefile'ında.
.PHONY: hepsi denetle test uretim

hepsi: denetle uretim

denetle:
	$(MAKE) -C elektronik denetle
	cd elektronik/araclar && python3 konum_cikar.py --denetle
	$(MAKE) -C mekanik denetle
	$(MAKE) -C yazilim test-hizli

uretim:
	$(MAKE) -C elektronik uretim sema
	$(MAKE) -C mekanik dosyalar
	$(MAKE) -C yazilim hazir

test:
	$(MAKE) -C yazilim test
