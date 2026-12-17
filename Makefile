# wave4all -- a wavetable synth for Linux handhelds, made for the R36 Ultra.
# Sound engine: Vital by Matt Tytel (engine/vital, GPL-3.0-or-later), unchanged where possible.
# Kim Schultz · @kimschultz.jpg · kimschultz.com.br -- GPL-3.0-or-later
#
#   make render    build/render.host: plays notes through the engine, writes a WAV, prints CPU use
#   make bench     the bench screen on this machine, offline: build/bench.txt + build/bench.png
#   make w4bench   the bench screen as a normal window (with the live speaker test)
#   make aarch64   handheld binaries (zig, Cortex-A35)
#   make sd-bench  copy the bench to the SD card (only when Kim says so)
#   make clean

VERSION = 0.1-dev
CC     ?= cc
CXX    ?= c++
ZIG    ?= $(shell command -v zig 2>/dev/null || (python3 -c "import ziglang" 2>/dev/null && echo "python3 -m ziglang"))

VITAL_DIRS = $(shell find engine/vital/src/synthesis -type d -not -path '*effects_engine*')
VITAL_INC  = -Iengine/shim -Iengine/vital/src -Iengine/vital/src/common -Iengine/vital/third_party -Ithird_party/pffft \
             $(addprefix -I,$(VITAL_DIRS))
VITAL_SRC  = $(shell find engine/vital/src -name '*.cpp' -o -name '*.h') $(wildcard engine/shim/*.h)
# FFT: pffft (NEON) by default; FFT=kiss builds Vital's own Linux path (kissfft) to compare.
# kissfft is also forced on the Mac so it never uses Apple's FFT (the handheld has none).
FFT       ?= pffft
VITAL_DEF  = -DNDEBUG -DWAVE4ALL_KISSFFT=1
ifeq ($(FFT),pffft)
VITAL_DEF += -DWAVE4ALL_PFFFT=1
endif
PFFFT_DEF  = -Ithird_party/pffft -O3 -DPFFFT_ENABLE_NEON -Wno-\#pragma-messages
CXXFLAGS  ?= -O3
CXXFLAGS  += -std=c++17 -fno-math-errno -Wno-implicit-const-int-float-conversion \
             -Wno-deprecated-literal-operator -Wno-vla-cxx-extension -Wno-unknown-warning-option
CXXFLAGS  += $(EXTRA)
ARM_FLAGS  = -target aarch64-linux-gnu.2.29 -mcpu=cortex_a35
ARM_INC    = cross/include
ARM_LIB    = cross/lib

W4_SRC   = src/wavetables.cpp
W4_HDR   = src/wavetables.h
BENCH_C  = src/fonts.c src/third.c

.PHONY: render bench w4bench app shots aarch64 sd r36 sd-bench clean

# ---- desktop ---------------------------------------------------------------------------
build/vital.host.o: engine/vital_unity.cpp $(VITAL_SRC) build/pffft.host.o
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(VITAL_DEF) $(VITAL_INC) -c $< -o $@
build/pffft.host.o: engine/pffft_unit.c third_party/pffft/pffft.c
	mkdir -p build
	$(CC) $(PFFFT_DEF) -c $< -o $@

render: build/render.host
build/render.host: test/render.cpp $(W4_SRC) $(W4_HDR) build/vital.host.o
	$(CXX) $(CXXFLAGS) $(VITAL_DEF) $(VITAL_INC) -Isrc -o $@ test/render.cpp $(W4_SRC) build/vital.host.o build/pffft.host.o

w4bench: build/w4bench.host
build/w4bench.host: bench/w4bench.cpp $(W4_SRC) $(W4_HDR) $(BENCH_C) build/vital.host.o
	$(CC) -O2 -c src/fonts.c -o build/fonts.host.o
	$(CC) -O2 -c src/third.c -o build/third.host.o
	$(CXX) $(CXXFLAGS) $(VITAL_DEF) $(VITAL_INC) -Isrc -Ithird_party $$(sdl2-config --cflags) -o $@ \
	  bench/w4bench.cpp $(W4_SRC) build/vital.host.o build/pffft.host.o build/fonts.host.o build/third.host.o $$(sdl2-config --libs)

bench: build/w4bench.host
	SDL_VIDEODRIVER=dummy W4_LIVE=0 W4_OUT=build/bench.txt W4_SHOT=build/bench.png ./build/w4bench.host

# ---- the app ---------------------------------------------------------------------------
#   make app     build/wave4all.host (desktop window; the computer keyboard plays notes)
#   make shots   layout screenshots at several screen sizes -> build/shots/
APP_SRC  = src/main.cpp src/synth.cpp src/ui.cpp src/screens.cpp src/input.cpp src/pads.cpp src/midi.cpp src/presets.cpp $(W4_SRC)
APP_HDR  = src/app.h src/ui.h $(W4_HDR)

# Ableton Link (header-only, own object: asio is heavy to compile)
LINK_INC  = -DW4_LINK=1 -Ithird_party/link/include -Ithird_party/asio/include -Wno-deprecated-declarations
HOST_OS  := $(shell uname -s)
ifeq ($(HOST_OS),Darwin)
LINK_HOST = -DLINK_PLATFORM_MACOSX=1
else
LINK_HOST = -DLINK_PLATFORM_LINUX=1
endif
build/link.host.o: src/link.cpp src/app.h
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(LINK_INC) $(LINK_HOST) -Isrc $$(sdl2-config --cflags) -c $< -o $@
build/link.aarch64.o: src/link.cpp src/app.h
	mkdir -p build
	$(ZIG) c++ $(ARM_FLAGS) $(CXXFLAGS) $(LINK_INC) -DLINK_PLATFORM_LINUX=1 -Isrc -I$(ARM_INC) -I$(ARM_INC)/SDL2 -D_REENTRANT -c $< -o $@

app: build/wave4all.host
build/fonts.host.o: src/fonts.c
	mkdir -p build
	$(CC) -O2 -c $< -o $@
build/third.host.o: src/third.c
	mkdir -p build
	$(CC) -O2 -c $< -o $@
build/wave4all.host: $(APP_SRC) $(APP_HDR) build/vital.host.o build/fonts.host.o build/third.host.o build/link.host.o
	$(CXX) $(CXXFLAGS) -Wall -Wno-unused-function $(VITAL_DEF) $(VITAL_INC) -Isrc -Ithird_party $$(sdl2-config --cflags) -o $@ \
	  $(APP_SRC) build/link.host.o build/vital.host.o build/pffft.host.o build/fonts.host.o build/third.host.o $$(sdl2-config --libs)

shots: build/wave4all.host
	sh test/shots.sh

# ---- handheld --------------------------------------------------------------------------
build/vital.aarch64.o: engine/vital_unity.cpp $(VITAL_SRC) build/pffft.aarch64.o
	mkdir -p build
	$(ZIG) c++ $(ARM_FLAGS) $(CXXFLAGS) $(VITAL_DEF) $(VITAL_INC) -c $< -o $@
build/pffft.aarch64.o: engine/pffft_unit.c third_party/pffft/pffft.c
	mkdir -p build
	$(ZIG) cc $(ARM_FLAGS) $(PFFFT_DEF) -c $< -o $@

aarch64: build/wave4all.aarch64 build/render.aarch64 build/w4bench.aarch64

build/fonts.aarch64.o: src/fonts.c
	$(ZIG) cc $(ARM_FLAGS) -O2 -c $< -o $@
build/third.aarch64.o: src/third.c
	$(ZIG) cc $(ARM_FLAGS) -O2 -c $< -o $@
build/wave4all.aarch64: $(APP_SRC) $(APP_HDR) build/vital.aarch64.o build/fonts.aarch64.o build/third.aarch64.o build/link.aarch64.o
	ln -sf libSDL2-2.0.so.0 $(ARM_LIB)/libSDL2.so
	$(ZIG) c++ $(ARM_FLAGS) $(CXXFLAGS) $(VITAL_DEF) $(VITAL_INC) -Isrc -Ithird_party -I$(ARM_INC) -I$(ARM_INC)/SDL2 \
	  -D_REENTRANT -o $@ $(APP_SRC) build/link.aarch64.o build/vital.aarch64.o build/pffft.aarch64.o build/fonts.aarch64.o \
	  build/third.aarch64.o -L$(ARM_LIB) -lSDL2 -lpthread -Wl,--as-needed -s
build/render.aarch64: test/render.cpp $(W4_SRC) $(W4_HDR) build/vital.aarch64.o
	$(ZIG) c++ $(ARM_FLAGS) $(CXXFLAGS) $(VITAL_DEF) $(VITAL_INC) -Isrc -o $@ test/render.cpp $(W4_SRC) \
	  build/vital.aarch64.o build/pffft.aarch64.o -lpthread -s

build/w4bench.aarch64: bench/w4bench.cpp $(W4_SRC) $(W4_HDR) $(BENCH_C) build/vital.aarch64.o
	$(ZIG) cc $(ARM_FLAGS) -O2 -c src/fonts.c -o build/fonts.aarch64.o
	$(ZIG) cc $(ARM_FLAGS) -O2 -c src/third.c -o build/third.aarch64.o
	ln -sf libSDL2-2.0.so.0 $(ARM_LIB)/libSDL2.so
	$(ZIG) c++ $(ARM_FLAGS) $(CXXFLAGS) $(VITAL_DEF) $(VITAL_INC) -Isrc -Ithird_party -I$(ARM_INC) \
	  -I$(ARM_INC)/SDL2 -D_REENTRANT -o $@ bench/w4bench.cpp $(W4_SRC) build/vital.aarch64.o build/pffft.aarch64.o \
	  build/fonts.aarch64.o build/third.aarch64.o -L$(ARM_LIB) -lSDL2 -lpthread -Wl,--as-needed -s

# bench launcher for the Ports menu (only when Kim says so: it writes to the SD card).
# The Mac writes "._" files next to each copy (cp -X does not stop it on this card's mount);
# they are removed by exact name, or Ports shows a broken "._wave4all bench" entry.
SDCARD ?= /Volumes/STORAGE/games-internal/roms/ports
sd-bench: build/w4bench.aarch64
	@test -d "$(SDCARD)" || (echo "SD card not found at $(SDCARD)"; exit 1)
	mkdir -p "$(SDCARD)/wave4all-bench"
	cp -X build/w4bench.aarch64 port/wave4all-bench/w4bench.gptk port/wave4all-bench/LICENSE.font-barlow.txt \
	  "$(SDCARD)/wave4all-bench/"
	cp -X "port/wave4all bench.sh" "$(SDCARD)/"
	rm -f "$(SDCARD)/._wave4all bench.sh" "$(SDCARD)/wave4all-bench/._w4bench.aarch64" \
	  "$(SDCARD)/wave4all-bench/._w4bench.gptk" "$(SDCARD)/wave4all-bench/._LICENSE.font-barlow.txt"
	sync
	@echo "installed: $(SDCARD)/wave4all bench.sh"

# the app on the SD card (only when Kim says so). Settings / mapping in ports/wave4all/data stay.
sd: build/wave4all.aarch64
	@test -d "$(SDCARD)" || (echo "SD card not found at $(SDCARD)"; exit 1)
	mkdir -p "$(SDCARD)/wave4all"
	cp -X build/wave4all.aarch64 port/wave4all/wave4all.gptk port/wave4all/CONTROLS.md \
	  port/wave4all/LICENSE.font-barlow.txt "$(SDCARD)/wave4all/"
	cp -X LICENSE "$(SDCARD)/wave4all/LICENSE.txt"
	cp -X third_party/link/LICENSE.md "$(SDCARD)/wave4all/LICENSE.ableton-link.md"
	mkdir -p "$(SDCARD)/wave4all/presets"
	cp -X port/wave4all/presets/*.w4p "$(SDCARD)/wave4all/presets/"
	cp -X port/wave4all.sh "$(SDCARD)/"
	rm -f "$(SDCARD)/._wave4all" "$(SDCARD)/._wave4all.sh" "$(SDCARD)/._wave4all USB MIDI.sh" "$(SDCARD)/wave4all/._wave4all.aarch64" "$(SDCARD)/wave4all/._wave4all.gptk" \
	  "$(SDCARD)/wave4all/._CONTROLS.md" "$(SDCARD)/wave4all/._LICENSE.font-barlow.txt" "$(SDCARD)/wave4all/._LICENSE.txt"
	sync
	@echo "installed: $(SDCARD)/wave4all.sh"

# install over WiFi (the R36 on AURKNIX, SSH key from Kim, Dec 9). Same files as `make sd`.
# The old "wave4all USB MIDI.sh" is removed: the r36midi ports (USB MIDI ON / OFF) replace it.
R36_IP  ?= 192.168.0.65
R36_KEY ?= $(HOME)/.ssh/r36_aurknix
R36_SSH  = ssh -o ConnectTimeout=8 -o BatchMode=yes -i $(R36_KEY) root@$(R36_IP)
R36_DIR ?= /storage/roms/ports
r36: build/wave4all.aarch64
	$(R36_SSH) 'mkdir -p $(R36_DIR)/wave4all && rm -f "$(R36_DIR)/wave4all USB MIDI.sh"'
	scp -O -q -i $(R36_KEY) build/wave4all.aarch64 port/wave4all/wave4all.gptk port/wave4all/CONTROLS.md \
	  port/wave4all/LICENSE.font-barlow.txt root@$(R36_IP):$(R36_DIR)/wave4all/
	scp -O -q -i $(R36_KEY) LICENSE root@$(R36_IP):$(R36_DIR)/wave4all/LICENSE.txt
	scp -O -q -i $(R36_KEY) third_party/link/LICENSE.md root@$(R36_IP):$(R36_DIR)/wave4all/LICENSE.ableton-link.md
	$(R36_SSH) 'mkdir -p $(R36_DIR)/wave4all/presets'
	scp -O -q -i $(R36_KEY) port/wave4all/presets/*.w4p root@$(R36_IP):$(R36_DIR)/wave4all/presets/
	scp -O -q -i $(R36_KEY) port/wave4all.sh root@$(R36_IP):$(R36_DIR)/
	$(R36_SSH) 'chmod +x $(R36_DIR)/wave4all.sh $(R36_DIR)/wave4all/wave4all.aarch64 && sync && md5sum $(R36_DIR)/wave4all/wave4all.aarch64'
	@md5 -q build/wave4all.aarch64
	@echo "installed over WiFi: $(R36_IP):$(R36_DIR)/wave4all.sh"

clean:
	rm -rf build dist
