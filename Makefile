# SANKET. Everything runs on a laptop. First time: tools/setup.sh
# To start again from nothing, delete the build folder by hand.
SHELL := /bin/bash
MAKEFLAGS += --no-print-directory
JOBS ?= $(shell n=$$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4); echo $$((n>2?n-1:1)))
PY := .venv/bin/python
CXX ?= c++
INC := -Ifirmware/core -Ifirmware/hal -Ifirmware/targets/sim -Ifirmware/targets/host
STRICT := -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror -fno-exceptions
CORE := $(wildcard firmware/core/*.cpp)
SIM := $(wildcard firmware/targets/sim/*.cpp)
HDR := $(wildcard firmware/core/*.h firmware/hal/*.h firmware/targets/sim/*.h firmware/targets/host/*.h)
GEN := build/.generated

.PHONY: all check test scenarios sweep batch

all: check test scenarios batch

check:                      ## data agrees with itself
	@$(PY) tools/check_pack.py | tail -1

$(GEN): $(wildcard data/*) tools/gen_constants.py
	@mkdir -p build && $(PY) tools/gen_constants.py && touch $@
$(HDR): ;

# release objects for the runner, checked objects (address and undefined-behaviour sanitizers) for the tests
build/o/core/%.o: firmware/core/%.cpp $(HDR) $(GEN)
	@mkdir -p $(@D) && $(CXX) -std=c++17 -O2 $(STRICT) $(INC) -c $< -o $@
build/o/%.o: firmware/targets/%.cpp $(HDR) $(GEN)
	@mkdir -p $(@D) && $(CXX) -std=c++17 -O2 -Wall -Wextra $(INC) -c $< -o $@
build/t/core/%.o: firmware/core/%.cpp $(HDR) $(GEN)
	@mkdir -p $(@D) && $(CXX) -std=c++17 -O1 -g -fsanitize=address,undefined $(STRICT) $(INC) -c $< -o $@
build/t/%.o: firmware/targets/%.cpp $(HDR) $(GEN)
	@mkdir -p $(@D) && $(CXX) -std=c++17 -O1 -fsanitize=address,undefined -Wall $(INC) -c $< -o $@

OBJ := $(CORE:firmware/core/%.cpp=build/o/core/%.o) $(SIM:firmware/targets/%.cpp=build/o/%.o)
TOBJ := $(CORE:firmware/core/%.cpp=build/t/core/%.o) $(SIM:firmware/targets/%.cpp=build/t/%.o)
build/sanket: $(OBJ) build/o/host/main.o
	@$(CXX) $^ -pthread -o $@
build/tests: $(TOBJ) build/t/host/tests.o
	@$(CXX) $^ -fsanitize=address,undefined -o $@
build/path_cases.txt: reference/sanket_ref.py tools/gen_path_cases.py
	@mkdir -p build && $(PY) tools/gen_path_cases.py $@

test:                       ## firmware tests on the laptop
	@$(MAKE) -j$(JOBS) build/tests build/path_cases.txt
	@$(PY) tools/run_tests.py build/tests evidence/host-tests.txt

scenarios:                  ## S01 to S15 with five seeds
	@$(MAKE) -j$(JOBS) build/sanket
	@build/sanket scenarios 5 evidence/scenarios.csv | tee evidence/scenarios.txt; exit $${PIPESTATUS[0]}

sweep:                      ## 100 other seeds, printed as they are
	@$(MAKE) -j$(JOBS) build/sanket
	@build/sanket sweep 101 200 | tee evidence/seed-sweep.csv

batch:                      ## 8,000 approaches and 1,000 oncoming passes
	@$(MAKE) -j$(JOBS) build/sanket
	@build/sanket batch evidence/batch.csv | tee evidence/batch.txt; exit $${PIPESTATUS[0]}
	@build/sanket oncoming 1000 | tee evidence/oncoming.csv
	@$(PY) tools/make_charts.py

limits:                     ## the known weak spots, measured
	@$(PY) tools/limits.py

firmware:                   ## ESP32-C3 programs, copied to firmware/bin
	@$(MAKE) $(GEN) && $(PY) tools/build_firmware.py

emulator:                   ## one chip, then two chips that hear each other, in Espressif QEMU (first: tools/setup_qemu.sh)
	@$(PY) tools/run_qemu.py & a=$$!; $(PY) tools/run_qemu_pair.py; b=$$?; wait $$a && exit $$b

wasm: $(GEN)                ## firmware core and virtual world for the web app
	@tools/build_wasm.sh

wasm-test: ; @node tools/test_wasm.mjs

CADPARTS := SANKET-4 SANKET-2 prototype exploded
cad:                        ## STEP, STL, DXF, PDF, GLB
	@mkdir -p build && $(MAKE) -j4 $(CADPARTS:%=cad-%) && cat $(CADPARTS:%=build/cad-%.log) | grep -E "ok |FAIL|RESULT" | tee evidence/cad-checks.txt
cad-%: ; @$(PY) cad/build.py $* > build/cad-$*.log 2>&1 || (cat build/cad-$*.log; exit 1)

.PHONY: limits firmware emulator wasm wasm-test cad

one-core:                   ## the alert rule exists only in firmware/core
	@$(PY) tools/check_one_core.py | tee evidence/one-core.txt; exit $${PIPESTATUS[0]}

prove:                      ## change one number, rebuild, see the web app change
	@tools/prove.sh

studio-build: $(GEN)        ## web app as static files in studio/dist
	@test -f studio/src/wasm/sanket.wasm || tools/build_wasm.sh
	@cd studio && npm run build --silent

one-file: studio-build      ## SANKET-Studio.html: the whole app in one file, opens with a double-click
	@cp studio/dist/index.html SANKET-Studio.html && ls -la SANKET-Studio.html | awk '{printf "SANKET-Studio.html: %.1f MB\n", $$5/1e6}'

studio: studio-build        ## opens the web app at http://localhost:4173
	@cd studio && npm run preview --silent -- --open

studio-test: studio-build   ## acceptance checks in the installed Chrome
	@cd studio && node test/app.mjs

.PHONY: one-file one-core prove studio studio-build studio-test

build/feed: $(CORE:firmware/core/%.cpp=build/o/core/%.o) build/o/host/feed.o
	@$(CXX) $^ -o $@

rehearse:                   ## the table test, without boxes: checks the test tool itself
	@$(MAKE) -j$(JOBS) build/feed
	@$(PY) tools/bench_test.py S01 --rehearse && $(PY) tools/bench_test.py S03 --rehearse && $(PY) tools/make_voices.py --check

drawings: $(GEN)            ## schematic, six harness drawings, one-page overview, and their check
	@$(PY) tools/gen_drawings.py

.PHONY: rehearse drawings

sop: studio-build           ## build and fitting manual, PDF and web page
	@node tools/gen_sop.mjs

report:                     ## test report and README results, from evidence/
	@$(PY) tools/gen_report.py

zip: studio-build           ## submission ZIP in build/
	@$(PY) tools/make_zip.py

evidence:                   ## every test again, then the report. Emulator only if tools/setup_qemu.sh was run
	@$(MAKE) check test scenarios sweep batch limits wasm wasm-test one-core
	@$(MAKE) firmware cad drawings
	@if [ -d .toolchains/qemu ]; then $(MAKE) emulator; fi
	@$(MAKE) studio-test prove report

.PHONY: sop report zip evidence
