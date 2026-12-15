# Vigil and the isolated tcc-wasm comparison kit.
TCC ?= tcc
CC ?= cc
CFLAGS = -std=c99 -Wall -Werror -Isrc
CLANG_FLAGS = -std=c99 -Wall -Wextra -Wswitch-enum -Werror -fsyntax-only -Isrc
FRONT = src/front/base.c src/front/lexer.c src/front/parser.c src/front/front.c src/front/eval.c src/front/check.c src/front/lower.c
TARGET = src/wasm.c
SRC = src/main.c $(FRONT) $(TARGET)
FRONT_TOOL = test/fronttool.c $(filter-out src/front/front.c src/front/lower.c,$(FRONT))
HEADERS = $(wildcard src/*.h src/front/*.h)
SYNTAX = src/front/base.c src/front/lexer.c src/front/parser.c
KERNEL = $(wildcard src/kernel/*.c src/total/*.c) build/fiber.c
VIGIL = src/vigil.c $(SYNTAX) $(KERNEL)
VHEAD = $(wildcard src/kernel/*.h src/total/*.h) $(HEADERS)
LAWS = $(wildcard test/s2/*.lang)
SAMPLES = $(addprefix build/s2/,entries.wasm equality.wasm functions.wasm sigma.wasm universes.wasm)
IR_SAMPLES = build/s2/lazy.wasm build/s2/proof-trap.wasm
MODULES = $(patsubst test/s2/%.lang,build/s2/%.wasm,$(LAWS)) $(SAMPLES) $(IR_SAMPLES)
REFUSALS = test/refusals.c $(SYNTAX) $(KERNEL)

.PHONY: build check check-clang check-snapshot check-kit kit-regressions check-laws clean
.PHONY: check-refusals check-modules check-compare check-cli check-smoke check-ascii

build: build/langc build/fronttool

build/domain.c: domain/domain.lang gen/embed.c
	mkdir -p build
	$(TCC) -run gen/embed.c domain/domain.lang build/domain.c

build/fiber.c: src/kernel/fiber.lang gen/embed.c
	mkdir -p build
	$(TCC) -run gen/embed.c $< $@

build/langc: $(VIGIL) $(VHEAD)
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ $(VIGIL)

# Keep the original inputs, expectations and tools together. The kit
# cannot be selected by any command of the public compiler.
build/kit/build/langc: $(SRC) $(HEADERS) build/domain.c
	mkdir -p build/kit/build
	$(TCC) $(CFLAGS) -o $@ $(SRC) build/domain.c

check-kit: build/kit/build/langc build/fronttool
	ln -sfn ../../examples build/kit/examples
	ln -sfn ../../test build/kit/test
	ln -sfn ../../probe build/kit/probe
	$(MAKE) -C build/kit -f ../../Makefile kit-regressions
	build/fronttool

kit-regressions:
	sh test/gate.sh
	sh test/review.sh
	build/langc check probe/interval.lang

build/fronttool: $(FRONT_TOOL) $(HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -o build/fronttool $(FRONT_TOOL)

check-clang: build/domain.c build/fiber.c
	$(CC) $(CLANG_FLAGS) $(VIGIL)
	$(CC) $(CLANG_FLAGS) $(REFUSALS)
	$(CC) $(CLANG_FLAGS) $(SRC) build/domain.c
	$(CC) $(CLANG_FLAGS) $(FRONT_TOOL)
	$(CC) $(CLANG_FLAGS) probe/words.c
	$(CC) $(CLANG_FLAGS) test/ascii.c

check-laws: $(LAWS:.lang=.law)
	build/langc check src/kernel/fiber.lang

.PHONY: $(LAWS:.lang=.law)
$(LAWS:.lang=.law): %.law: %.lang build/langc
	build/langc check $<

build/refusals: $(REFUSALS) $(VHEAD)
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ $(REFUSALS)

check-refusals: build/refusals
	build/refusals $(notdir $(wildcard test/s2/refuse/*.lang))

$(SAMPLES): build/s2/%.wasm: examples/%.lang build/langc
	mkdir -p build/s2
	build/langc build $< -o $@

$(IR_SAMPLES): build/s2/%.wasm: test/ir/%.lang build/langc
	mkdir -p build/s2
	build/langc build $< -o $@

build/s2/%.wasm: test/s2/%.lang build/langc
	mkdir -p build/s2
	build/langc build $< -o $@

check-modules: $(MODULES:.wasm=.validate)

.PHONY: $(MODULES:.wasm=.validate)
$(MODULES:.wasm=.validate): %.validate: %.wasm
	wasm-validate $<

check-smoke: check-modules
	build/langc eval test/s2/wide.lang bad > build/s2/wide.host
	cmp test/s2/expected.host build/s2/wide.host
	wasm-interp build/s2/wide.wasm -r bad > build/s2/wide.out
	cmp test/s2/expected.wasm.txt build/s2/wide.out
	wasm-interp build/s2/limits.wasm -r tagged -a i64:0 -a i64:2 -a i64:1 -a i64:0 > build/s2/reject.out
	cmp test/s2/reject.wasm.txt build/s2/reject.out

check-ascii: test/ascii.c
	$(TCC) -std=c99 -Wall -Werror -run test/ascii.c

check: build/langc check-clang check-ascii check-kit check-laws check-refusals check-smoke
	$(TCC) -std=c99 -Wall -Werror -run probe/words.c

# Optional independent oracle. Supply the external errand-lang compiler
# and wasm-interp as ERRANDC and INTERP.
COMPARE = $(ERRANDC) run tools/compare.lang main $(CURDIR)/build/langc $(INTERP)
check-cli: check-modules
	$(if $(ERRANDC),,$(error supply ERRANDC for the independent comparisons))
	$(if $(INTERP),,$(error supply INTERP for the independent comparisons))
	$(ERRANDC) check --json tools/refuse.lang
	build/langc build test/s2/wide.lang -o build/s2/refusal-output.wasm
	$(ERRANDC) run tools/refuse.lang main $(CURDIR)/build/langc $(INTERP) $(CURDIR)
	cmp build/s2/wide.wasm build/s2/refusal-output.wasm

check-compare: check-cli
	$(ERRANDC) check --json tools/compare.lang
	$(COMPARE) $(CURDIR)/examples/entries.lang $(CURDIR)/build/s2/entries.wasm entries
	$(COMPARE) $(CURDIR)/examples/equality.lang $(CURDIR)/build/s2/equality.wasm equality
	$(COMPARE) $(CURDIR)/examples/functions.lang $(CURDIR)/build/s2/functions.wasm functions
	$(COMPARE) $(CURDIR)/examples/sigma.lang $(CURDIR)/build/s2/sigma.wasm sigma
	$(COMPARE) $(CURDIR)/test/ir/lazy.lang $(CURDIR)/build/s2/lazy.wasm lazy
	$(COMPARE) $(CURDIR)/test/ir/proof-trap.lang $(CURDIR)/build/s2/proof-trap.wasm proof-trap
	$(COMPARE) $(CURDIR)/test/s2/base.lang $(CURDIR)/build/s2/base.wasm base
	$(COMPARE) $(CURDIR)/test/s2/glue.lang $(CURDIR)/build/s2/glue.wasm glue
	$(COMPARE) $(CURDIR)/test/s2/wide.lang $(CURDIR)/build/s2/wide.wasm wide
	$(COMPARE) $(CURDIR)/test/s2/partial.lang $(CURDIR)/build/s2/partial.wasm partial
	$(COMPARE) $(CURDIR)/test/s2/trunc.lang $(CURDIR)/build/s2/trunc.wasm trunc
	$(COMPARE) $(CURDIR)/test/s2/limits.lang $(CURDIR)/build/s2/limits.wasm limits

# Optional S1 probe. Supply the pinned amalgamation in build/sqlite (kept by clean).
check-snapshot: build/sqlite/sqlite3.c build/sqlite/sqlite3.h
	if command -v sha256sum >/dev/null 2>&1; then sha256sum -c probe/sqlite.sha256; else shasum -a 256 -c probe/sqlite.sha256; fi
	$(CC) $(CLANG_FLAGS) -isystem build/sqlite probe/snapshot.c
	$(TCC) -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION -DSQLITE_DQS=0 -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_DISABLE_INTRINSIC -c -o build/s1-sqlite.o build/sqlite/sqlite3.c
	$(TCC) -std=c99 -Wall -Werror -Ibuild/sqlite build/s1-sqlite.o probe/snapshot.c -o build/s1-snapshot
	build/s1-snapshot build

clean:
	rm -rf build/kit build/s2 build/refusals build/fiber.c
	rm -rf build/langc build/fronttool build/domain.c build/*.wasm build/s1-sqlite.o build/s1-snapshot build/vigil-wal.*
	if [ -d build ]; then rmdir build 2>/dev/null || true; fi
