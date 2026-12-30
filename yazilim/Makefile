# Cihazın yazılımı.   make            -> derle/cihaz.bin
#                     make test       -> bilgisayarda bütün testler (yaklaşık 3 dakika)
#                     make test-hizli -> kısa hali (yarım dakika)
#                     make test-sanal -> derlenmiş dosyayı sanal işlemcide, çizilmiş devreye bağlı çalıştırır (iki çekirdekte yaklaşık 50 dakika)
#                     make hazir      -> yüklenecek dosyaları hazir/ klasörüne koyar
#                     make yukle      -> USB'den karta yazar (kart yükleme modunda olmalı)
# Gerekenler: gcc-arm-none-eabi 13.2, gcc, python3, git, dfu-util (sadece yukle için), clang-format (sadece bicimle için)
#               test-sanal için: pip install "unicorn>=2.1.4"

CROSS ?= arm-none-eabi-
CC_PC ?= gcc
D     := derle
K     := kutuphane

MODUL := main yayin arama oz_test kalibrasyon anten_ayari hareket pil kullanici ortak dsp donanim ekran
HAL   := hal hal_adc hal_adc_ex hal_cortex hal_dma hal_dma_ex hal_flash hal_flash_ex hal_flash_ramfunc \
         hal_gpio hal_i2c hal_i2c_ex hal_pwr hal_pwr_ex hal_rcc hal_rcc_ex

ISLEMCI := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
CFLAGS  := $(ISLEMCI) -DSTM32G431xx -DUSE_HAL_DRIVER -DHSE_VALUE=24000000U -O2 -g -ffunction-sections -fdata-sections \
           -Iinclude -Isrc -I$(K)/hal/Inc -I$(K)/cmsis-g4/Include -I$(K)/cmsis/Include -I$(K)/cmsis/CMSIS/Core/Include
UYARI   := -Wall -Wextra -Wno-unused-parameter
LDFLAGS := $(ISLEMCI) -Tbaglayici.ld -Wl,--gc-sections -Wl,-Map=$(D)/cihaz.map --specs=nano.specs --specs=nosys.specs -Wl,--no-warn-rwx-segments

NESNE := $(MODUL:%=$(D)/%.o) $(HAL:%=$(D)/stm32g4xx_%.o) $(D)/system_stm32g4xx.o $(D)/startup_stm32g431xx.o

.PHONY: hepsi test ekranlar test-hizli test-sanal hazir yukle bicimle temiz
hepsi: $(D)/cihaz.bin

$(D)/cihaz.elf: $(NESNE) baglayici.ld
	$(CROSS)gcc $(LDFLAGS) $(NESNE) -lm -o $@ 2>&1 | grep -vE "warning: _|In function|is not implemented" || true
	$(CROSS)size $@

$(D)/cihaz.bin: $(D)/cihaz.elf
	$(CROSS)objcopy -O binary $< $@
	$(CROSS)objcopy -O ihex $< $(D)/cihaz.hex

$(D)/%.o: src/%.c $(wildcard src/*.h) $(wildcard include/*.h) | $(K)/tamam
	@mkdir -p $(D)
	$(CROSS)gcc $(CFLAGS) $(UYARI) -c $< -o $@
$(D)/stm32g4xx_%.o: $(K)/tamam include/stm32g4xx_hal_conf.h
	@mkdir -p $(D)
	$(CROSS)gcc $(CFLAGS) -c $(K)/hal/Src/stm32g4xx_$*.c -o $@
$(D)/system_stm32g4xx.o: $(K)/tamam
	@mkdir -p $(D)
	$(CROSS)gcc $(CFLAGS) -c $(K)/cmsis-g4/Source/Templates/system_stm32g4xx.c -o $@
$(D)/startup_stm32g431xx.o: $(K)/tamam
	@mkdir -p $(D)
	$(CROSS)gcc $(CFLAGS) -c $(K)/cmsis-g4/Source/Templates/gcc/startup_stm32g431xx.s -o $@

# ST'nin kütüphaneleri depoda durmaz, sabitlenmiş sürümleri GitHub'dan indirilir
$(K)/tamam: kutuphane_indir.sh
	sh kutuphane_indir.sh $(K)

# ---- bilgisayarda testler (kart ve ST kütüphanesi gerekmez)
$(D)/sim: test/sim.c test/kirpma.h src/dsp.c src/dsp.h include/ayarlar.h
	@mkdir -p $(D)
	$(CC_PC) -O2 -Iinclude -Isrc test/sim.c src/dsp.c -lm -o $@
$(D)/arayuz: test/arayuz.c test/kirpma.h $(wildcard src/*.c) $(wildcard src/*.h) include/ayarlar.h
	@mkdir -p $(D)/ekran
	$(CC_PC) -O2 -DBILGISAYAR -DEKRAN_KLASORU='"$(D)/ekran"' -Iinclude -Isrc test/arayuz.c src/ekran.c src/dsp.c -lm -o $@

test: $(D)/sim $(D)/arayuz
	./$(D)/sim > $(D)/sim.txt & ./$(D)/arayuz > $(D)/arayuz.txt; wait
	python3 test/degerlendir.py $(D)/sim.txt $(D)/arayuz.txt
ekranlar: test  # belgelerdeki ekran resmi (python3-pil gerekir)
	python3 test/ekranlar.py $(D)/ekran ../belgeler/gorseller/ekranlar.png
test-hizli: $(D)/arayuz
	NQ=5 ./$(D)/arayuz > $(D)/arayuz-hizli.txt
	python3 test/degerlendir.py $(D)/arayuz-hizli.txt

# ---- sanal kart (test/sanal/kart.h başındaki açıklama)
UNICORN = $(shell python3 -c "import unicorn, os; print(os.path.dirname(unicorn.__file__))" 2>/dev/null)
DEVRE   := ../elektronik/simulasyon/devre.txt
$(D)/sanal: $(wildcard test/sanal/*) test/kirpma.h src/ekran.c src/ekran.h
	@mkdir -p $(D)
	@test -n "$(UNICORN)" || { echo 'Önce: pip install "unicorn>=2.1.4"'; exit 1; }
	$(CC_PC) -O2 -Isrc -Iinclude -I$(UNICORN)/include $(wildcard test/sanal/*.c) $(UNICORN)/lib/libunicorn.a -lm -lpthread -o $@
test-sanal: $(D)/sanal $(D)/cihaz.bin
	./$(D)/sanal $(D)/cihaz.bin $(DEVRE)

hazir: $(D)/cihaz.bin
	@mkdir -p hazir
	cp $(D)/cihaz.bin $(D)/cihaz.hex hazir/

yukle: $(D)/cihaz.bin
	dfu-util -d 0483:df11 -a 0 -s 0x08000000:leave -D $(D)/cihaz.bin

bicimle:
	clang-format -i src/*.c src/*.h test/*.c test/*.h test/sanal/*.c test/sanal/*.h

temiz:
	rm -rf $(D)
