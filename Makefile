# Super Kof in C. See README.md and BUILDING.md.
#   make build       native build into build/
#   make test        all tests (those that need MONKEY.RSC skip without it)
#   make test-asan   the C tests and the key scripts under the address and undefined-behaviour sanitizers
#   make assets      extract MONKEY.RSC into assets/ (the game also does it by itself)
#   make dos         the game for 32-bit DOS: build/dos/superkof.exe (needs Open Watcom)
#   make dos-dist    the same in build/superkof-dos, ready to copy; players add their MONKEY.RSC
#   make dos-check   compile the shared code with Open Watcom for 32-bit DOS
#   make dos-test    build for DOS and test that in DOSBox-X (all key scripts with SUPERKOF_ALL_DOS=1)
#   make format      lay out our C files with clang-format (.clang-format)
#   make format-check  list the C files clang-format would change, and fail if there are any
#   make lint        check our C files with clang-tidy (.clang-tidy); reports only
# Settings such as WATCOM and SUPERKOF_RSC can go into local.mk, which git ignores.
-include local.mk

SUPERKOF_RSC ?= orig/MONKEY.RSC
export SUPERKOF_RSC
SUPERKOF_DECOMP ?= ../superkof-decomp
export SUPERKOF_DECOMP

# One set of flags for checking and for the programs: -ox optimizes, -3r is for a 386.
WCC_FLAGS := -zq -bt=dos -za99 -ox -3r -i=src -i=.
DOS := build/dos
DOS_SHARED := $(patsubst %.c,$(DOS)/obj/%.obj,$(wildcard src/render/*.c src/game/*.c third_party/*/*.c))
DOS_APP := $(patsubst %.c,$(DOS)/obj/%.obj,$(wildcard src/app/*.c src/extract/*.c) src/host/files.c)
DOS_TRACE := $(patsubst %.c,$(DOS)/obj/%.obj,src/host/headless/host_headless.c tests/c/trace_main.c)
DOS_HOST := $(patsubst %.c,$(DOS)/obj/%.obj,$(wildcard src/host/dos/*.c))
DOS_PROGRAMS := $(DOS)/superkof.exe $(DOS)/trace.exe $(DOS)/testhost.exe $(DOS)/typer.exe
DOS_HEADERS := $(wildcard src/*/*.h src/*/*/*.h third_party/*/*.h)
WATCOM_ENV = WATCOM="$(WATCOM)" INCLUDE="$(WATCOM)/h" PATH="$$PATH:$(WATCOM)/binl64:$(WATCOM)/binw"
# The extender, DOS/32A, becomes part of the program.
DOS_LINK = $(WATCOM_ENV) wlink option quiet system dos32a option stack=64k name $@ file { $(filter %.obj,$^) }
# Our own C: everything under src, tests and tools. third_party is left as its authors wrote it.
C_SOURCES := $(shell find src tests tools -name '*.[ch]' | sort)
CLANG_FORMAT ?= clang-format
RUN_CLANG_TIDY ?= run-clang-tidy

.PHONY: build test test-asan assets dos dos-check dos-test dos-dist dos-watcom format format-check lint clean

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

assets: build
	build/superkof --extract "$(SUPERKOF_RSC)" --assets assets

dos: $(DOS)/superkof.exe

dos-check: $(DOS_SHARED) $(DOS_APP) $(DOS_HOST)

dos-test: build $(DOS_PROGRAMS)
	SUPERKOF_DOS="$(CURDIR)/$(DOS)" uv run --with pytest pytest tests/tools/test_dos.py -q -p no:cacheprovider

# A folder to copy to a DOS PC or to play from DOSBox. make puts only the program there; the game extracts its art
# there from the MONKEY.RSC a player puts beside it. That art, and the high scores, stay: pass on superkof.exe alone.
dos-dist: $(DOS)/superkof.exe
	mkdir -p build/superkof-dos
	cp $(DOS)/superkof.exe build/superkof-dos/

format:
	$(CLANG_FORMAT) -i $(C_SOURCES)

format-check:
	$(CLANG_FORMAT) --dry-run -Werror $(C_SOURCES)

# What the native build compiles: the DOS host and its tests are checked by make dos-check (Open Watcom) only.
lint: build
	$(RUN_CLANG_TIDY) -p build -quiet '^$(CURDIR)/(src|tests|tools)/'

dos-watcom:
	@if [ -z "$(WATCOM)" ]; then echo "set WATCOM to the Open Watcom directory (environment or local.mk)" >&2; exit 1; fi

# Warnings are errors, except in third_party.
$(DOS)/obj/third_party/%.obj: third_party/%.c $(DOS_HEADERS) Makefile | dos-watcom
	@mkdir -p $(@D)
	@echo "wcc386 $<"
	@$(WATCOM_ENV) wcc386 $(WCC_FLAGS) -fo=$@ $<

$(DOS)/obj/%.obj: %.c $(DOS_HEADERS) Makefile | dos-watcom
	@mkdir -p $(@D)
	@echo "wcc386 $<"
	@$(WATCOM_ENV) wcc386 $(WCC_FLAGS) $(EXTRA_FLAGS) -wx -we -fo=$@ $<

# The host may use what Open Watcom has for DOS. What runs in an interrupt finds some other stack: -s -zu.
$(DOS)/obj/src/host/dos/%.obj: EXTRA_FLAGS := -ze -s -zu
$(DOS)/obj/src/host/dos/host_dos.obj $(DOS)/obj/tests/dos/test_host.obj: EXTRA_FLAGS := -ze

$(DOS)/superkof.exe: $(DOS_SHARED) $(DOS_APP) $(DOS_HOST)
	@echo "wlink $@"
	@$(DOS_LINK)

$(DOS)/testhost.exe: $(DOS)/obj/tests/dos/test_host.obj $(DOS_HOST)
	@echo "wlink $@"
	@$(DOS_LINK)

$(DOS)/typer.exe: tests/dos/typer.c Makefile | dos-watcom
	@echo "wcc $<"
	@mkdir -p $(DOS)/obj/tests/dos
	@$(WATCOM_ENV) wcc -zq -bt=dos -ms -s -ox -wx -we -fo=$(DOS)/obj/tests/dos/typer.obj $<
	@$(WATCOM_ENV) wlink option quiet system dos name $@ file $(DOS)/obj/tests/dos/typer.obj

$(DOS)/trace.exe: $(DOS_SHARED) $(DOS_TRACE)
	@echo "wlink $@"
	@$(DOS_LINK)

clean:
	rm -rf build
