# Super Kof in C. See README.md.
#   make build       native build into build/
#   make test        all tests (those that need MONKEY.RSC skip without it)
#   make test-asan   the C tests and the key scripts under the address and undefined-behaviour sanitizers
#   make assets      extract MONKEY.RSC into assets/
#   make dos-check   compile the shared code with Open Watcom for 32-bit DOS
# Settings such as WATCOM and SUPERKOF_RSC can go into local.mk, which git ignores.
-include local.mk

SUPERKOF_RSC ?= orig/MONKEY.RSC
export SUPERKOF_RSC
SUPERKOF_RE ?= ../superkof-re
export SUPERKOF_RE

WCC_FLAGS := -zq -bt=dos -za99 -i=src -i=.
DOS_PROJECT_SOURCES := $(wildcard src/render/*.c src/game/*.c src/app/*.c)
DOS_VENDOR_SOURCES := $(wildcard third_party/*/*.c)

.PHONY: build test test-asan assets dos-check clean

build:
	cmake -S . -B build
	cmake --build build -j

test: build
	ctest --test-dir build --output-on-failure
	uv run --with pytest pytest tests/tools -q -p no:cacheprovider

test-asan:
	cmake -S . -B build/asan -DSUPERKOF_SANITIZE=ON
	cmake --build build/asan -j
	ctest --test-dir build/asan --output-on-failure
	SUPERKOF_BUILD="$(CURDIR)/build/asan" uv run --with pytest pytest tests/tools/test_traces.py -q -p no:cacheprovider

assets:
	tools/extract_assets --rsc "$(SUPERKOF_RSC)"

dos-check:
	@if [ -z "$(WATCOM)" ]; then echo "dos-check: set WATCOM to the Open Watcom directory (environment or local.mk)" >&2; exit 1; fi
	@mkdir -p build/dos
	@set -e; export WATCOM="$(WATCOM)" INCLUDE="$(WATCOM)/h"; \
	for f in $(DOS_VENDOR_SOURCES); do echo "wcc386 $$f"; "$(WATCOM)/binl64/wcc386" $(WCC_FLAGS) -fo=build/dos/ $$f; done; \
	for f in $(DOS_PROJECT_SOURCES); do echo "wcc386 $$f"; "$(WATCOM)/binl64/wcc386" $(WCC_FLAGS) -wx -we -fo=build/dos/ $$f; done

clean:
	rm -rf build
