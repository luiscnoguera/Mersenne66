CC ?= gcc
EXEEXT ?=
PYTHON ?= /usr/bin/python3
ifeq ($(OS),Windows_NT)
EXEEXT = .exe
PYTHON = python
endif
CFLAGS ?= -O3 -march=native -flto -std=c11 -Wall -Wextra
LDLIBS = -lgmp -lz -lm
OMPFLAGS ?= -fopenmp
FFTLIBS ?= -lfftw3_threads -lfftw3 -lpthread
.PHONY: all fft clean
all: mersenne66$(EXEEXT)
mersenne66$(EXEEXT): mersenne66.c
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)
fft: mersenne66_fft$(EXEEXT)
mersenne66_fft$(EXEEXT): mersenne66.c fft_motor.h
	$(CC) $(CFLAGS) $(OMPFLAGS) -DWITH_FFT $< -o $@ $(FFTLIBS) $(LDLIBS)
clean:
	rm -f mersenne66$(EXEEXT) mersenne66_fft$(EXEEXT) mersenne66_gwnum$(EXEEXT) mersenne66_all$(EXEEXT)

# Point GWROOT to matching headers + archive from one Prime95 source release.
GWROOT ?= ../Prime95
GWLIB ?= $(GWROOT)/gwnum/gwnum.a
GWCPPFLAGS ?= -DX86_64 -I"$(GWROOT)/gwnum" -I"$(GWROOT)"
GWPOLY ?= $(wildcard $(GWROOT)/gwnum/polymult.a)
GWLDLIBS ?= -lstdc++ -lpthread -lsqlite3 -ldl
.PHONY: gwnum all-engines check-gwnum
check-gwnum:
	@test -f "$(GWROOT)/gwnum/gwnum.h" || (echo 'Missing gwnum.h: set GWROOT'; exit 1)
	@test -f "$(GWLIB)" || (echo 'Missing gwnum.a: build the library according to its documentation'; exit 1)
gwnum: check-gwnum mersenne66_gwnum$(EXEEXT)
mersenne66_gwnum$(EXEEXT): mersenne66.c gwnum_motor.h $(wildcard $(GWLIB))
	$(CC) $(CFLAGS) -std=gnu11 $(GWCPPFLAGS) -DWITH_GWNUM $< -o $@ "$(GWLIB)" $(GWPOLY) $(GWLDLIBS) $(LDLIBS)
all-engines: check-gwnum mersenne66_all$(EXEEXT)
mersenne66_all$(EXEEXT): mersenne66.c gwnum_motor.h fft_motor.h $(wildcard $(GWLIB))
	$(CC) $(CFLAGS) -std=gnu11 $(GWCPPFLAGS) $(OMPFLAGS) -DWITH_GWNUM -DWITH_FFT $< -o $@ "$(GWLIB)" $(GWPOLY) $(GWLDLIBS) $(FFTLIBS) $(LDLIBS)

.PHONY: gui
gui: mersenne66$(EXEEXT)
	$(PYTHON) gui.py
