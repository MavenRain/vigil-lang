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
VERIFIER = $(wildcard src/verifier/*.c)
ADMISSION = $(addprefix src/store/,resolve.c digest.c transaction.c terms.c machine.c claim.c)
AGENT_SRC = src/agent/tools.c src/agent/format.c src/agent/json.c src/agent/mcp.c
VIGIL_SRC = src/vigil.c $(AGENT_SRC) $(SYNTAX) $(KERNEL) $(ADMISSION) $(wildcard src/stark/*.c) $(VERIFIER)
VIGIL = -DVIGIL_SOURCE_ONLY $(VIGIL_SRC)
VHEAD = $(wildcard src/kernel/*.h src/total/*.h src/store/*.h src/stark/*.h src/verifier/*.h) $(HEADERS) build/s11/guest.h
LAWS = $(wildcard test/s2/*.lang)
SAMPLES = $(addprefix build/s2/,entries.wasm equality.wasm functions.wasm sigma.wasm universes.wasm)
IR_SAMPLES = build/s2/lazy.wasm build/s2/proof-trap.wasm
MODULES = $(patsubst test/s2/%.lang,build/s2/%.wasm,$(LAWS)) $(SAMPLES) $(IR_SAMPLES)
REFUSALS = test/refusals.c $(SYNTAX) $(KERNEL)
S12_C = src/ligero/layout.c src/ligero/encode.c src/ligero/protocol.c
STORE_SRC = $(wildcard src/store/*.c src/stark/*.c) $(S12_C)
STORE = $(STORE_SRC) $(SYNTAX) $(KERNEL) $(VERIFIER)
STORE_HEADERS = $(VHEAD) $(wildcard src/ligero/*.h)
STORE_LAWS = $(wildcard test/s3/*.lang)
STORE_REFUSALS = $(wildcard test/s3/refuse/*.lang)

.PHONY: build check check-clang check-snapshot check-kit kit-regressions check-laws clean
.PHONY: check-refusals check-modules check-compare check-cli check-smoke check-ascii

build: build/langc build/fronttool

build/domain.c: domain/domain.lang gen/embed.c
	mkdir -p build
	$(TCC) -run gen/embed.c domain/domain.lang build/domain.c

build/fiber.c: src/kernel/fiber.lang gen/embed.c
	mkdir -p build
	$(TCC) -run gen/embed.c $< $@

build/s11/guest.lang: lib/s11/verifier.lang test/s11/relation.lang test/s11/program.lang
	mkdir -p build/s11
	cat $^ > $@

build/s11/guest.h: build/s11/guest.lang gen/embed.c
	$(TCC) -run gen/embed.c $< $@

build/langc: $(VIGIL_SRC) $(VHEAD) $(wildcard src/agent/*.h)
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

check-clang: build/domain.c build/fiber.c build/s11/guest.h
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

check: build/langc check-clang check-ascii check-kit check-laws check-refusals check-smoke check-store-laws
	$(TCC) -std=c99 -Wall -Werror -run probe/words.c

# The guest laws need no SQLite installation. Supply the pinned external
# amalgamation for the host API, transaction and backup checks.
.PHONY: check-store-laws check-s3 check-s3-pins $(STORE_LAWS:.lang=.law)
check-store-laws: $(STORE_LAWS:.lang=.law)
$(STORE_LAWS:.lang=.law): %.law: %.lang build/langc
	build/langc check $<

CHECK_SQLITE_SHA256 = if command -v sha256sum >/dev/null 2>&1; then sha256sum -c probe/sqlite.sha256; else shasum -a 256 -c probe/sqlite.sha256; fi

check-s3-pins: build/sqlite/sqlite3.c build/sqlite/sqlite3.h probe/sqlite.sha256
	$(CHECK_SQLITE_SHA256)

build/s3-sqlite.o: build/sqlite/sqlite3.c build/sqlite/sqlite3.h probe/sqlite.sha256 | check-s3-pins
	$(TCC) -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION -DSQLITE_DQS=0 -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_DISABLE_INTRINSIC -c -o $@ $<

build/store: src/store.c $(STORE) $(STORE_HEADERS) build/s3-sqlite.o
	$(TCC) $(CFLAGS) -Ibuild/sqlite build/s3-sqlite.o src/store.c $(STORE) -o $@

build/store-test: test/s3/store.c $(STORE) $(STORE_HEADERS) build/s3-sqlite.o
	$(TCC) $(CFLAGS) -Ibuild/sqlite build/s3-sqlite.o test/s3/store.c $(STORE) -o $@

build/store-corpus: test/s3/corpus.c $(STORE) $(STORE_HEADERS) build/s3-sqlite.o
	$(TCC) $(CFLAGS) -Ibuild/sqlite build/s3-sqlite.o test/s3/corpus.c $(STORE) -o $@

build/store-cli: test/s3/cli.c
	mkdir -p build
	$(TCC) $(CFLAGS) test/s3/cli.c -o $@

.PHONY: check-store-corpus
check-store-corpus: build/store-corpus
	build/store-corpus $(LAWS) src/kernel/fiber.lang $(STORE_LAWS)

check-s3: check-store-laws build/fiber.c build/store build/store-test build/store-cli check-store-corpus
	$(CC) $(CLANG_FLAGS) $(SYNTAX) $(KERNEL)
	$(CC) $(CLANG_FLAGS) -pedantic -Wshadow -Wconversion -isystem build/sqlite src/store.c test/s3/store.c test/s3/corpus.c test/s3/cli.c $(STORE_SRC)
	build/store-test $(STORE_REFUSALS)
	build/store-cli build/store

# Optional second build. Instrument our C and use the system SQLite.
SANITIZE = -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
.PHONY: check-store-sanitize
check-store-sanitize: build/fiber.c src/store.c $(STORE) $(STORE_HEADERS) test/s3/store.c test/s3/corpus.c test/s3/cli.c
	$(CC) $(CFLAGS) $(SANITIZE) test/s3/store.c $(STORE) -lsqlite3 -o build/store-san
	build/store-san $(STORE_REFUSALS)
	$(CC) $(CFLAGS) $(SANITIZE) test/s3/corpus.c $(STORE) -lsqlite3 -o build/corpus-san
	build/corpus-san $(LAWS) src/kernel/fiber.lang $(STORE_LAWS)
	$(CC) $(CFLAGS) $(SANITIZE) src/store.c $(STORE) -lsqlite3 -o build/store-san-bin
	$(CC) $(CFLAGS) $(SANITIZE) test/s3/cli.c -o build/store-cli-san
	build/store-cli-san build/store-san-bin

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
check-snapshot: build/sqlite/sqlite3.c build/sqlite/sqlite3.h probe/sqlite.sha256
	$(CHECK_SQLITE_SHA256)
	$(CC) $(CLANG_FLAGS) -isystem build/sqlite probe/snapshot.c
	$(TCC) -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION -DSQLITE_DQS=0 -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_DISABLE_INTRINSIC -c -o build/s1-sqlite.o build/sqlite/sqlite3.c
	$(TCC) -std=c99 -Wall -Werror -Ibuild/sqlite build/s1-sqlite.o probe/snapshot.c -o build/s1-snapshot
	build/s1-snapshot build

# S4 uses the same guest checker. Compose definitions in dependency order.
S4_LIB = history enums signature finite quotient image products dual facts worlds evidence twist summary machine switches
S4_TEST = history enums packages products dual worlds twist contexts observations entry bits quotient evidence spare image
S4_LIBRARY = $(addprefix lib/s4/,$(addsuffix .lang,$(S4_LIB)))
S4_LAWS = $(addprefix test/s4/,$(addsuffix .lang,$(S4_TEST)))
S4_MISSING = $(filter-out $(S4_LIBRARY) $(S4_LAWS),$(wildcard lib/s4/*.lang test/s4/*.lang))
S4_BAD = $(sort $(notdir $(wildcard test/s4/refuse/*.lang)))
S4_EDITS = $(sort $(filter-out equal.lang facts-equal.lang,$(notdir $(wildcard test/s4/edits/*.lang))))
S4_NEGATIVE = $(addprefix build/s4/refuse/,$(S4_BAD))

build/s4/library.lang: $(S4_LIBRARY) Makefile
	mkdir -p build/s4
	cat $(S4_LIBRARY) > $@

build/s4/suite.lang: build/s4/library.lang $(S4_LAWS)
	cat $^ > $@

build/s4/refuse/%.lang: build/s4/suite.lang test/s4/refuse/%.lang
	mkdir -p build/s4/refuse
	cat $^ > $@

.PHONY: check-s4-laws check-s4 check-s4-sanitize
check: check-s4-laws
check-s4-laws: build/langc build/s4/suite.lang
	$(if $(S4_MISSING),$(error unlisted S4 sources $(S4_MISSING)))
	build/langc check build/s4/library.lang
	build/langc check build/s4/suite.lang
	build/langc abi build/s4/suite.lang
	build/langc build build/s4/suite.lang -o build/s4/suite.wasm
	wasm-validate build/s4/suite.wasm

# Pass absolute paths, as in check-compare. The driver creates a fresh
# temporary directory for the live store, sentinel and snapshots.
# Snapshot paths must have no symlink components. The platform
# temporary path can start with a symlink even for a fresh directory.
# Scope TMPDIR to the driver command under build/s4 so clean removes any
# leftovers from uncatchable terminations and prerequisites stay isolated.
S4_CC = $(CURDIR)/build/langc
S4_DB = $(CURDIR)/build/store
S4_RUN = TMPDIR="$(CURDIR)/build/s4" $(ERRANDC) run tools/s4.lang main $(S4_CC) $(S4_DB) $(INTERP) $(CURDIR) "$(S4_BAD)" "$(S4_EDITS)"

check-s4-sanitize check-store-sanitize: export ASAN_OPTIONS := abort_on_error=1:exitcode=66
check-s4-sanitize check-store-sanitize: export UBSAN_OPTIONS := abort_on_error=1:exitcode=66

check-s4: check-s4-laws build/store $(S4_NEGATIVE)
	$(if $(ERRANDC),,$(error supply ERRANDC for the S4 driver))
	$(if $(INTERP),,$(error supply INTERP for the S4 driver))
	$(ERRANDC) check --json tools/s4.lang
	$(ERRANDC) fmt --check tools/s4.lang
	$(S4_RUN)

# Exercise the same corpus through instrumented versions of both CLIs.
check-s4-sanitize: S4_CC = $(CURDIR)/build/s4/langc-san
check-s4-sanitize: S4_DB = $(CURDIR)/build/s4/store-san
check-s4-sanitize: check-s4-laws $(S4_NEGATIVE)
	$(if $(ERRANDC),,$(error supply ERRANDC for the S4 driver))
	$(if $(INTERP),,$(error supply INTERP for the S4 driver))
	$(ERRANDC) check --json tools/s4.lang
	$(ERRANDC) fmt --check tools/s4.lang
	$(CC) $(CFLAGS) $(SANITIZE) $(VIGIL) -o build/s4/langc-san
	$(CC) $(CFLAGS) $(SANITIZE) $(REFUSALS) -o build/s4/refusals-san
	build/s4/refusals-san $(notdir $(wildcard test/s2/refuse/*.lang))
	$(CC) $(CFLAGS) $(SANITIZE) src/store.c $(STORE) -lsqlite3 -o build/s4/store-san
	$(S4_CC) check build/s4/library.lang
	$(S4_CC) abi build/s4/suite.lang >/dev/null
	$(S4_CC) build build/s4/suite.lang -o build/s4/suite-san.wasm
	cmp build/s4/suite.wasm build/s4/suite-san.wasm
	$(S4_RUN)

# S5 extends the checked S4 library without importing any test fixtures.
S5_LIB = observer order log history chain receipt window
S5_TEST = observer order log chain receipt window models executions scalar entries
S5_LIBRARY = $(addprefix lib/s5/,$(addsuffix .lang,$(S5_LIB)))
S5_LAWS = $(addprefix test/s5/,$(addsuffix .lang,$(S5_TEST)))
S5_MISSING = $(filter-out $(S5_LIBRARY) $(S5_LAWS),$(wildcard lib/s5/*.lang test/s5/*.lang))
S5_BAD = $(sort $(notdir $(wildcard test/s5/refuse/*.lang)))
S5_OK = same-carry.lang same-index.lang same-pay.lang
S5_EDITS = $(sort $(filter-out $(S5_OK),$(notdir $(wildcard test/s5/edits/*.lang))))
S5_NEGATIVE = $(addprefix build/s5/refuse/,$(S5_BAD))

build/s5/library.lang: build/s4/library.lang $(S5_LIBRARY) Makefile
	mkdir -p build/s5
	cat build/s4/library.lang $(S5_LIBRARY) > $@

build/s5/suite.lang: build/s5/library.lang $(S5_LAWS)
	cat $^ > $@

build/s5/refuse/%.lang: build/s5/suite.lang test/s5/refuse/%.lang
	mkdir -p build/s5/refuse
	cat $^ > $@

.PHONY: check-s5-laws
check: check-s5-laws
check-s5-laws: build/langc build/s5/suite.lang
	$(if $(S5_MISSING),$(error unlisted S5 sources $(S5_MISSING)))
	build/langc check build/s5/library.lang
	build/langc check build/s5/suite.lang
	build/langc abi build/s5/suite.lang
	build/langc build build/s5/suite.lang -o build/s5/suite.wasm
	wasm-validate build/s5/suite.wasm

# The S5 entry reuses the S4 process checks, manifests and snapshot helper.
build/s5/driver.lang: tools/s4.lang tools/s5.lang
	mkdir -p build/s5
	cat $^ > $@

S5_CC = $(CURDIR)/build/langc
S5_DB = $(CURDIR)/build/store
S5_RUN = env TMPDIR="$(CURDIR)/build/s5" $(ERRANDC) run build/s5/driver.lang s5Main $(S5_CC) $(S5_DB) $(INTERP) $(CURDIR) "$(S5_BAD)" "$(S5_EDITS)"

.PHONY: check-s5-driver check-s5 check-s5-sanitize
check-s5-driver: build/s5/driver.lang
	$(if $(filter /%,$(ERRANDC)),,$(error supply an absolute ERRANDC for S5))
	$(ERRANDC) check --json $<
	$(ERRANDC) fmt --check $<

check-s5: check-s5-laws check-s5-driver build/store $(S5_NEGATIVE)
	$(if $(filter /%,$(INTERP)),,$(error supply an absolute INTERP for S5))
	$(S5_RUN)

check-s5-sanitize: export ASAN_OPTIONS := abort_on_error=1:exitcode=66
check-s5-sanitize: export UBSAN_OPTIONS := abort_on_error=1:exitcode=66
check-s5-sanitize: S5_CC = $(CURDIR)/build/s5/langc-san
check-s5-sanitize: S5_DB = $(CURDIR)/build/s5/store-san
check-s5-sanitize: check-s5-laws check-s5-driver $(S5_NEGATIVE)
	$(if $(filter /%,$(INTERP)),,$(error supply an absolute INTERP for S5))
	$(CC) $(CFLAGS) $(SANITIZE) $(VIGIL) -o build/s5/langc-san
	$(CC) $(CFLAGS) $(SANITIZE) src/store.c $(STORE) -lsqlite3 -o build/s5/store-san
	$(S5_CC) check build/s5/library.lang
	$(S5_CC) check build/s5/suite.lang
	$(S5_CC) abi build/s5/suite.lang
	$(S5_CC) build build/s5/suite.lang -o build/s5/suite-san.wasm
	cmp build/s5/suite.wasm build/s5/suite-san.wasm
	$(S5_RUN)

# S6 depends on the ledger library. Test helpers from S5 stay separate.
S6_LIB = sums questions modal search forecast slot branch meaning repairs information evidence windows outlook headline entries
S6_TEST = sums questions search slot forecasts remedies evidence windows domains examples runtime entries bounds
S6_LIBRARY = $(addprefix lib/s6/,$(addsuffix .lang,$(S6_LIB)))
S6_LAWS = $(addprefix test/s6/,$(addsuffix .lang,$(S6_TEST)))
S6_CLIENT = test/s6/client.lang
S6_MISSING = $(filter-out $(S6_LIBRARY) $(S6_LAWS) $(S6_CLIENT),$(wildcard lib/s6/*.lang test/s6/*.lang))
S6_BAD = $(sort $(notdir $(wildcard test/s6/refuse/*.lang)))
S6_OK = same-due.lang same-meaning.lang same-payment.lang
S6_EDITS = $(sort $(filter-out $(S6_OK),$(notdir $(wildcard test/s6/edits/*.lang))))
S6_NEGATIVE = $(addprefix build/s6/refuse/,$(S6_BAD))

build/s6/library.lang: build/s5/library.lang $(S6_LIBRARY) Makefile
	mkdir -p build/s6
	cat build/s5/library.lang $(S6_LIBRARY) > $@

build/s6/suite.lang: build/s6/library.lang $(S6_LAWS)
	cat $^ > $@

# Check the same client in source and as a new submission after replay.
build/s6/client.lang: build/s6/suite.lang $(S6_CLIENT)
	cat $^ > $@

build/s6/refuse/%.lang: build/s6/suite.lang test/s6/refuse/%.lang
	mkdir -p build/s6/refuse
	cat $^ > $@

.PHONY: check-s6-laws check-s6-driver check-s6 check-s6-sanitize
check: check-s6-laws
check-s6-laws: build/langc build/s6/client.lang
	$(if $(S6_MISSING),$(error unlisted S6 sources $(S6_MISSING)))
	build/langc check build/s6/library.lang
	build/langc abi build/s6/library.lang
	build/langc build build/s6/library.lang -o build/s6/library.wasm
	wasm-validate build/s6/library.wasm
	build/langc check build/s6/suite.lang
	build/langc abi build/s6/suite.lang
	build/langc build build/s6/suite.lang -o build/s6/suite.wasm
	wasm-validate build/s6/suite.wasm
	build/langc check build/s6/client.lang
	build/langc abi build/s6/client.lang
	build/langc build build/s6/client.lang -o build/s6/client.wasm
	wasm-validate build/s6/client.wasm
	cmp build/s6/suite.wasm build/s6/client.wasm

build/s6/driver.lang: tools/s4.lang tools/s5.lang tools/s6.lang
	mkdir -p build/s6
	cat $^ > $@

S6_CC = $(CURDIR)/build/langc
S6_DB = $(CURDIR)/build/store
S6_RUN = env TMPDIR="$(CURDIR)/build/s6" $(ERRANDC) run build/s6/driver.lang s6Main $(S6_CC) $(S6_DB) $(INTERP) $(CURDIR) "$(S6_BAD)" "$(S6_EDITS)"

check-s6-driver: build/s6/driver.lang
	$(if $(filter /%,$(ERRANDC)),,$(error supply an absolute ERRANDC for S6))
	$(ERRANDC) check --json $<
	$(ERRANDC) fmt --check $<

check-s6: check-s6-laws check-s6-driver build/store $(S6_NEGATIVE)
	$(if $(filter /%,$(INTERP)),,$(error supply an absolute INTERP for S6))
	$(S6_RUN)

check-s6-sanitize: export ASAN_OPTIONS := abort_on_error=1:exitcode=66
check-s6-sanitize: export UBSAN_OPTIONS := abort_on_error=1:exitcode=66
check-s6-sanitize: S6_CC = $(CURDIR)/build/s6/langc-san
check-s6-sanitize: S6_DB = $(CURDIR)/build/s6/store-san
check-s6-sanitize: check-s6-laws check-s6-driver $(S6_NEGATIVE)
	$(if $(filter /%,$(INTERP)),,$(error supply an absolute INTERP for S6))
	$(CC) $(CFLAGS) $(SANITIZE) $(VIGIL) -o build/s6/langc-san
	$(CC) $(CFLAGS) $(SANITIZE) src/store.c $(STORE) -lsqlite3 -o build/s6/store-san
	$(S6_CC) check build/s6/library.lang
	$(S6_CC) abi build/s6/library.lang
	$(S6_CC) build build/s6/library.lang -o build/s6/library-san.wasm
	cmp build/s6/library.wasm build/s6/library-san.wasm
	$(S6_CC) check build/s6/suite.lang
	$(S6_CC) abi build/s6/suite.lang
	$(S6_CC) build build/s6/suite.lang -o build/s6/suite-san.wasm
	cmp build/s6/suite.wasm build/s6/suite-san.wasm
	$(S6_CC) check build/s6/client.lang
	$(S6_CC) abi build/s6/client.lang
	$(S6_CC) build build/s6/client.lang -o build/s6/client-san.wasm
	cmp build/s6/client.wasm build/s6/client-san.wasm
	$(S6_RUN)

# S7 uses the S6 library, including search, Gap and the ledger.
S7_LIB = slots workload service economy restart queue audit partial \
         stages trace conditions delivery market warnings recovery outlook \
         codes through windows reports quotes observations
S7_TEST = slots service restart audit trace runs warnings recovery windows runtime interrupt counter
S7_LIBRARY = $(addprefix lib/s7/,$(addsuffix .lang,$(S7_LIB)))
S7_LAWS = $(addprefix test/s7/,$(addsuffix .lang,$(S7_TEST)))
S7_CLIENT = test/s7/client.lang
S7_MISSING = $(filter-out $(S7_LIBRARY) $(S7_LAWS) $(S7_CLIENT),$(wildcard lib/s7/*.lang test/s7/*.lang))
S7_BAD = $(sort $(notdir $(wildcard test/s7/refuse/*.lang)))
S7_OK = same-clock.lang same-payment.lang same-product.lang
S7_EDITS = $(sort $(filter-out $(S7_OK),$(notdir $(wildcard test/s7/edits/*.lang))))
S7_NEGATIVE = $(addprefix build/s7/refuse/,$(S7_BAD))

build/s7/library.lang: build/s6/library.lang $(S7_LIBRARY) Makefile
	mkdir -p build/s7
	cat build/s6/library.lang $(S7_LIBRARY) > $@

build/s7/suite.lang: build/s7/library.lang $(S7_LAWS)
	cat $^ > $@

build/s7/client.lang: build/s7/suite.lang $(S7_CLIENT)
	cat $^ > $@

build/s7/refuse/%.lang: build/s7/suite.lang test/s7/refuse/%.lang
	mkdir -p build/s7/refuse
	cat $^ > $@

.PHONY: check-s7-laws check-s7-driver check-s7 check-s7-sanitize
check: check-s7-laws
check-s7-laws: build/langc build/s7/client.lang
	$(if $(S7_MISSING),$(error unlisted S7 sources $(S7_MISSING)))
	build/langc check build/s7/library.lang
	build/langc abi build/s7/library.lang
	build/langc build build/s7/library.lang -o build/s7/library.wasm
	wasm-validate build/s7/library.wasm
	build/langc check build/s7/suite.lang
	build/langc abi build/s7/suite.lang
	build/langc build build/s7/suite.lang -o build/s7/suite.wasm
	wasm-validate build/s7/suite.wasm
	build/langc check build/s7/client.lang
	build/langc abi build/s7/client.lang
	build/langc build build/s7/client.lang -o build/s7/client.wasm
	wasm-validate build/s7/client.wasm
	cmp build/s7/suite.wasm build/s7/client.wasm

build/s7/driver.lang: tools/s4.lang tools/s5.lang tools/s6.lang tools/s7.lang
	mkdir -p build/s7
	cat $^ > $@

S7_CC = $(CURDIR)/build/langc
S7_DB = $(CURDIR)/build/store
S7_RUN = env TMPDIR="$(CURDIR)/build/s7" $(ERRANDC) run build/s7/driver.lang s7Main $(S7_CC) $(S7_DB) $(INTERP) $(CURDIR) "$(S7_BAD)" "$(S7_EDITS)"

check-s7-driver: build/s7/driver.lang
	$(if $(filter /%,$(ERRANDC)),,$(error supply an absolute ERRANDC for S7))
	$(ERRANDC) check --json $<
	$(ERRANDC) fmt --check $<

check-s7: check-s7-laws check-s7-driver build/store $(S7_NEGATIVE)
	$(if $(filter /%,$(INTERP)),,$(error supply an absolute INTERP for S7))
	$(S7_RUN)

check-s7-sanitize: export ASAN_OPTIONS := abort_on_error=1:exitcode=66
check-s7-sanitize: export UBSAN_OPTIONS := abort_on_error=1:exitcode=66
check-s7-sanitize: S7_CC = $(CURDIR)/build/s7/langc-san
check-s7-sanitize: S7_DB = $(CURDIR)/build/s7/store-san
check-s7-sanitize: check-s7-laws check-s7-driver $(S7_NEGATIVE)
	$(if $(filter /%,$(INTERP)),,$(error supply an absolute INTERP for S7))
	$(CC) $(CFLAGS) $(SANITIZE) $(VIGIL) -o build/s7/langc-san
	$(CC) $(CFLAGS) $(SANITIZE) src/store.c $(STORE) -lsqlite3 -o build/s7/store-san
	$(S7_CC) check build/s7/library.lang
	$(S7_CC) abi build/s7/library.lang
	$(S7_CC) build build/s7/library.lang -o build/s7/library-san.wasm
	cmp build/s7/library.wasm build/s7/library-san.wasm
	$(S7_CC) check build/s7/suite.lang
	$(S7_CC) abi build/s7/suite.lang
	$(S7_CC) build build/s7/suite.lang -o build/s7/suite-san.wasm
	cmp build/s7/suite.wasm build/s7/suite-san.wasm
	$(S7_CC) check build/s7/client.lang
	$(S7_CC) abi build/s7/client.lang
	$(S7_CC) build build/s7/client.lang -o build/s7/client-san.wasm
	cmp build/s7/client.wasm build/s7/client-san.wasm
	$(S7_RUN)

# The S8 proof suite and the independent public signing vectors.
S8_LIB = quorum addition overlap agreement wire packets prefix votes safety views \
         rotation handoff windows availability deployment service forecast \
         origins switch missing trust
S8_TEST = quorum safety vectors headers crypto batches ballots recovery handoff binding \
          windows runtime service resumed delivery origins limits switch \
          whole queued missing trust
S8_LIBRARY = $(addprefix lib/s8/,$(addsuffix .lang,$(S8_LIB)))
S8_LAWS = $(addprefix test/s8/,$(addsuffix .lang,$(S8_TEST)))
S8_CLIENT = test/s8/client.lang
S8_BUDGET = test/s8/budget/maximum.lang test/s8/budget/reuse.lang test/s8/budget/extra.lang
S8_MISSING = $(filter-out $(S8_LIBRARY) $(S8_LAWS) $(S8_CLIENT) $(S8_BUDGET),$(wildcard lib/s8/*.lang test/s8/*.lang test/s8/budget/*.lang))
S8_BAD = $(sort $(notdir $(wildcard test/s8/refuse/*.lang)))
S8_OK = same-credit.lang same-count.lang same-slot.lang same-limits.lang
S8_EDITS = $(sort $(filter-out $(S8_OK),$(notdir $(wildcard test/s8/edits/*.lang))))
S8_NEGATIVE = $(addprefix build/s8/refuse/,$(S8_BAD))

build/s8/library.lang: build/s7/library.lang $(S8_LIBRARY) Makefile
	mkdir -p build/s8
	cat build/s7/library.lang $(S8_LIBRARY) > $@

build/s8/suite.lang: build/s8/library.lang $(S8_LAWS)
	cat $^ > $@

build/s8/client.lang: build/s8/suite.lang $(S8_CLIENT)
	cat $^ > $@

build/s8/maximum.lang: build/s8/library.lang test/s8/vectors.lang test/s8/headers.lang test/s8/budget/maximum.lang
	cat $^ > $@

build/s8/reuse.lang: build/s8/library.lang test/s8/vectors.lang test/s8/headers.lang test/s8/budget/reuse.lang
	cat $^ > $@

build/s8/extra.lang: build/s8/library.lang test/s8/vectors.lang test/s8/headers.lang test/s8/budget/extra.lang
	cat $^ > $@

build/s8/past.lang: build/s8/library.lang test/s8/vectors.lang test/s8/headers.lang test/s8/refuse/limit.lang
	cat $^ > $@

build/s8/refuse/%.lang: build/s8/suite.lang test/s8/refuse/%.lang
	mkdir -p build/s8/refuse
	cat $^ > $@

.PHONY: check-s8-laws check-s8-driver check-s8 check-s8-sanitize
check: check-s8-laws
check-s8-laws: build/langc build/s8/client.lang build/s8/maximum.lang build/s8/reuse.lang build/s8/extra.lang build/s8/past.lang
	$(if $(S8_MISSING),$(error unlisted S8 sources $(S8_MISSING)))
	build/langc check build/s8/maximum.lang
	build/langc check build/s8/reuse.lang
	build/langc check build/s8/extra.lang
	build/langc check build/s8/library.lang
	build/langc abi build/s8/library.lang
	build/langc build build/s8/library.lang -o build/s8/library.wasm
	wasm-validate build/s8/library.wasm
	build/langc check build/s8/suite.lang
	build/langc abi build/s8/suite.lang
	build/langc build build/s8/suite.lang -o build/s8/suite.wasm
	wasm-validate build/s8/suite.wasm
	build/langc check build/s8/client.lang
	build/langc abi build/s8/client.lang
	build/langc build build/s8/client.lang -o build/s8/client.wasm
	wasm-validate build/s8/client.wasm
	cmp build/s8/suite.wasm build/s8/client.wasm

build/s8/driver.lang: tools/s4.lang tools/s5.lang tools/s6.lang tools/s7.lang tools/s8.lang
	mkdir -p build/s8
	cat $^ > $@

S8_CC = $(CURDIR)/build/langc
S8_DB = $(CURDIR)/build/store
S8_RUN = env TMPDIR="$(CURDIR)/build/s8" $(ERRANDC) run build/s8/driver.lang s8Main $(S8_CC) $(S8_DB) $(INTERP) $(CURDIR) "$(S8_BAD)" "$(S8_EDITS)"

check-s8-driver: build/s8/driver.lang
	$(if $(filter /%,$(ERRANDC)),,$(error supply an absolute ERRANDC for S8))
	$(ERRANDC) check --json $<
	$(ERRANDC) fmt --check $<

check-s8: check-s8-laws check-s8-driver build/store $(S8_NEGATIVE)
	$(if $(filter /%,$(INTERP)),,$(error supply an absolute INTERP for S8))
	$(S8_RUN)

check-s8-sanitize: export ASAN_OPTIONS := abort_on_error=1:exitcode=66
check-s8-sanitize: export UBSAN_OPTIONS := abort_on_error=1:exitcode=66
check-s8-sanitize: S8_CC = $(CURDIR)/build/s8/langc-san
check-s8-sanitize: S8_DB = $(CURDIR)/build/s8/store-san
check-s8-sanitize: check-s8-laws check-s8-driver $(S8_NEGATIVE)
	$(if $(filter /%,$(INTERP)),,$(error supply an absolute INTERP for S8))
	$(CC) $(CFLAGS) $(SANITIZE) $(VIGIL) -o build/s8/langc-san
	$(CC) $(CFLAGS) $(SANITIZE) src/store.c $(STORE) -lsqlite3 -o build/s8/store-san
	$(S8_CC) check build/s8/library.lang
	$(S8_CC) abi build/s8/library.lang
	$(S8_CC) build build/s8/library.lang -o build/s8/library-san.wasm
	cmp build/s8/library.wasm build/s8/library-san.wasm
	$(S8_CC) check build/s8/suite.lang
	$(S8_CC) abi build/s8/suite.lang
	$(S8_CC) build build/s8/suite.lang -o build/s8/suite-san.wasm
	cmp build/s8/suite.wasm build/s8/suite-san.wasm
	$(S8_CC) check build/s8/client.lang
	$(S8_CC) abi build/s8/client.lang
	$(S8_CC) build build/s8/client.lang -o build/s8/client-san.wasm
	cmp build/s8/client.wasm build/s8/client-san.wasm
	$(S8_RUN)

# The role profile reuses the signed examples and the checked recovery
# service. S8 still runs the full set of independent mutations.
S9_BASE = $(addprefix test/s8/,$(addsuffix .lang,quorum vectors batches ballots handoff resumed whole))
S9_LIB = packets receipts windows forecast audit frame roles erasure
S9_TEST = packets interfaces observations service witnesses
S9_LIBRARY = $(addprefix lib/s9/,$(addsuffix .lang,$(S9_LIB)))
S9_LAWS = $(addprefix test/s9/,$(addsuffix .lang,$(S9_TEST)))
S9_CLIENT = test/s9/client.lang
S9_MEANING = lib/s9/meaning.lang test/s9/meaning.lang
S9_HOST = open closed pinned after
S9_STUBS = $(addprefix test/s9/host/,$(addsuffix .lang,$(S9_HOST)))
S9_MISSING = $(filter-out $(S9_LIBRARY) $(S9_LAWS) $(S9_CLIENT) $(S9_STUBS) $(S9_MEANING),$(wildcard lib/s9/*.lang test/s9/*.lang test/s9/host/*.lang))
S9_BAD = $(sort $(notdir $(wildcard test/s9/refuse/*.lang)))
S9_OK = same-lock.lang same-rows.lang
S9_EDITS = $(sort $(filter-out $(S9_OK),$(notdir $(wildcard test/s9/edits/*.lang))))
S9_PROFILES = $(sort $(notdir $(wildcard test/s9/profile/*.lang)))
S9_GUARDS = $(sort $(notdir $(wildcard test/s9/guard/*.lang)))
S9_NEGATIVE = $(addprefix build/s9/refuse/,$(S9_BAD))

build/s9/roles.lang: build/s8/library.lang $(S9_BASE) $(S9_LIBRARY) Makefile
	mkdir -p build/s9
	cat build/s8/library.lang $(S9_BASE) $(S9_LIBRARY) > $@

build/s9/suite.lang: build/s9/roles.lang $(S9_LAWS)
	cat $^ > $@

build/s9/client.lang: build/s9/suite.lang $(S9_CLIENT)
	cat $^ > $@

build/s9/meaning.lang: $(S9_MEANING)
	mkdir -p build/s9
	cat $^ > $@

build/s9/complete.lang: build/s9/client.lang build/s9/meaning.lang
	cat $^ > $@

build/s9/refuse/%.lang: build/s9/suite.lang test/s9/refuse/%.lang
	mkdir -p build/s9/refuse
	cat $^ > $@

build/s9/host/%.wasm: test/s9/host/%.lang build/langc
	mkdir -p build/s9/host
	build/langc check $<
	build/langc build $< -o $@
	wasm-validate $@

.PHONY: check-s9-laws check-s9-driver check-s9 check-s9-sanitize
check: check-s9-laws
check-s9-laws: build/langc build/s9/complete.lang $(addprefix build/s9/host/,$(addsuffix .wasm,$(S9_HOST)))
	$(if $(S9_MISSING),$(error unlisted S9 sources $(S9_MISSING)))
	build/langc check build/s9/roles.lang
	build/langc role-abi build/s9/roles.lang > build/s9/roles.abi
	cat build/s9/roles.abi
	cmp test/s9/expected.abi build/s9/roles.abi
	build/langc roles build/s9/roles.lang -o build/s9/roles.wasm
	wasm-validate --disable-mutable-globals --disable-saturating-float-to-int --disable-sign-extension --disable-simd --disable-multi-value --disable-bulk-memory --disable-reference-types build/s9/roles.wasm
	wasm-objdump -x build/s9/roles.wasm
	build/langc check build/s9/suite.lang
	build/langc roles build/s9/suite.lang -o build/s9/suite.wasm
	cmp build/s9/roles.wasm build/s9/suite.wasm
	build/langc check build/s9/client.lang
	build/langc roles build/s9/client.lang -o build/s9/client.wasm
	cmp build/s9/roles.wasm build/s9/client.wasm
	build/langc check build/s9/complete.lang
	build/langc roles build/s9/complete.lang -o build/s9/complete.wasm
	cmp build/s9/roles.wasm build/s9/complete.wasm
	head -c 64 build/s9/roles.wasm > build/s9/short.wasm
	cat build/s9/roles.wasm build/s9/short.wasm > build/s9/trailer.wasm

build/s9/driver.lang: build/s8/driver.lang tools/s9.lang
	mkdir -p build/s9
	cat $^ > $@

S9_CC = $(CURDIR)/build/langc
S9_DB = $(CURDIR)/build/store
S9_PATH = $(filter /%,$(subst :, ,$(PATH)))
NODE ?= $(firstword $(wildcard $(addsuffix /node,$(S9_PATH))))
WASMTIME ?= $(firstword $(wildcard $(addsuffix /wasmtime,$(S9_PATH))))
S9_RUN = env TMPDIR="$(CURDIR)/build/s9" $(ERRANDC) run build/s9/driver.lang s9Main $(S9_CC) $(S9_DB) $(INTERP) $(CURDIR) "$(S9_BAD)" "$(S9_EDITS)" "$(S9_PROFILES)" "$(NODE)" "$(WASMTIME)" "$(S9_GUARDS)"

check-s9-driver: build/s9/driver.lang
	$(if $(filter /%,$(ERRANDC)),,$(error supply an absolute ERRANDC for S9))
	$(ERRANDC) check --json $<
	$(ERRANDC) fmt --check $<

check-s9: check-s9-laws check-s9-driver build/store $(S9_NEGATIVE)
	$(if $(filter /%,$(INTERP)),,$(error supply an absolute INTERP for S9))
	$(if $(filter /%,$(NODE)),,$(error supply an absolute NODE for S9))
	$(if $(filter /%,$(WASMTIME)),,$(error supply an absolute WASMTIME for S9))
	$(S9_RUN)

check-s9-sanitize: export ASAN_OPTIONS := abort_on_error=1:exitcode=66
check-s9-sanitize: export UBSAN_OPTIONS := abort_on_error=1:exitcode=66
check-s9-sanitize: S9_CC = $(CURDIR)/build/s9/langc-san
check-s9-sanitize: S9_DB = $(CURDIR)/build/s9/store-san
check-s9-sanitize: check-s9-laws check-s9-driver $(S9_NEGATIVE)
	$(if $(filter /%,$(INTERP)),,$(error supply an absolute INTERP for S9))
	$(if $(filter /%,$(NODE)),,$(error supply an absolute NODE for S9))
	$(if $(filter /%,$(WASMTIME)),,$(error supply an absolute WASMTIME for S9))
	$(CC) $(CFLAGS) $(SANITIZE) $(VIGIL) -o build/s9/langc-san
	$(CC) $(CFLAGS) $(SANITIZE) src/store.c $(STORE) -lsqlite3 -o build/s9/store-san
	$(S9_CC) role-abi build/s9/roles.lang > build/s9/san.abi
	cmp build/s9/roles.abi build/s9/san.abi
	$(S9_CC) roles build/s9/roles.lang -o build/s9/roles-san.wasm
	cmp build/s9/roles.wasm build/s9/roles-san.wasm
	$(S9_CC) roles build/s9/suite.lang -o build/s9/suite-san.wasm
	cmp build/s9/roles.wasm build/s9/suite-san.wasm
	$(S9_CC) roles build/s9/client.lang -o build/s9/client-san.wasm
	cmp build/s9/roles.wasm build/s9/client-san.wasm
	$(S9_CC) roles build/s9/complete.lang -o build/s9/complete-san.wasm
	cmp build/s9/roles.wasm build/s9/complete-san.wasm
	$(S9_RUN)

S10_LIBRARY = lib/s10/machine.lang lib/s10/claims.lang
S10_LAWS = test/s10/machine.lang test/s10/replay.lang test/s10/claims.lang
S10_CLIENT = test/s10/client.lang
S10_MISSING = $(filter-out $(S10_LIBRARY) $(S10_LAWS) $(S10_CLIENT),$(wildcard lib/s10/*.lang test/s10/*.lang))
S10_BAD = $(sort $(notdir $(wildcard test/s10/refuse/*.lang)))
S10_EDITS = $(sort $(filter-out same.lang,$(notdir $(wildcard test/s10/edits/*.lang))))
S10_NEGATIVE = $(addprefix build/s10/refuse/,$(S10_BAD))

build/s10/limbs.lang: test/s10/limbs/graph.lang test/s10/limbs/laws.lang
	mkdir -p build/s10
	cat $^ > $@

build/s10/library.lang: build/s9/complete.lang $(S10_LIBRARY)
	mkdir -p build/s10
	cat $^ > $@

build/s10/suite.lang: build/s10/library.lang $(S10_LAWS)
	cat $^ > $@

build/s10/complete.lang: build/s10/suite.lang $(S10_CLIENT)
	cat $^ > $@

build/s10/refuse/%.lang: build/s10/suite.lang test/s10/refuse/%.lang
	mkdir -p build/s10/refuse
	cat $^ > $@

build/s10/driver.lang: build/s9/driver.lang tools/s10.lang
	mkdir -p build/s10
	cat $^ > $@

.PHONY: check-s10-laws check-s10-driver check-s10 check-s10-sanitize
check: check-s10-laws
check-s10-laws: build/langc build/s10/complete.lang build/s10/limbs.lang
	$(if $(S10_MISSING),$(error unlisted S10 sources $(S10_MISSING)))
	build/langc check build/s10/limbs.lang
	build/langc check build/s10/library.lang
	build/langc check build/s10/suite.lang
	build/langc check build/s10/complete.lang
	build/langc role-abi build/s10/complete.lang > build/s10/roles.abi
	cmp test/s9/expected.abi build/s10/roles.abi
	build/langc roles build/s9/complete.lang -o build/s10/prior.wasm
	build/langc roles build/s10/complete.lang -o build/s10/roles.wasm
	cmp build/s10/prior.wasm build/s10/roles.wasm

build/s10/host-check: test/s10/check.c $(STORE) $(STORE_HEADERS) build/s3-sqlite.o
	mkdir -p build/s10
	$(TCC) $(CFLAGS) -Ibuild/sqlite build/s3-sqlite.o test/s10/check.c $(STORE) -o $@

check-s10-driver: build/s10/driver.lang
	$(if $(filter /%,$(ERRANDC)),,$(error supply an absolute ERRANDC for S10))
	$(ERRANDC) check --json $<
	$(ERRANDC) fmt --check $<

S10_CC = $(CURDIR)/build/langc
S10_DB = $(CURDIR)/build/store
S10_HOST = $(CURDIR)/build/s10/host-check
S10_RUN = env TMPDIR="$(CURDIR)/build/s10" $(ERRANDC) run build/s10/driver.lang s10Main $(S10_CC) $(S10_DB) $(INTERP) $(CURDIR) "$(S10_BAD)" "$(S10_EDITS)" $(S10_HOST)

check-s10: check-s10-laws check-s10-driver build/store build/s10/host-check $(S10_NEGATIVE)
	$(if $(filter /%,$(INTERP)),,$(error supply an absolute INTERP for S10))
	$(CC) $(CLANG_FLAGS) -pedantic -Wshadow -Wconversion -isystem build/sqlite src/store.c test/s10/check.c $(STORE_SRC)
	build/s10/host-check build/s10/limbs.lang
	$(S10_RUN)

check-s10-sanitize: export ASAN_OPTIONS := abort_on_error=1:exitcode=66
check-s10-sanitize: export UBSAN_OPTIONS := abort_on_error=1:exitcode=66
check-s10-sanitize: S10_CC = $(CURDIR)/build/s10/langc-san
check-s10-sanitize: S10_DB = $(CURDIR)/build/s10/store-san
check-s10-sanitize: S10_HOST = $(CURDIR)/build/s10/host-san
check-s10-sanitize: check-s10-laws check-s10-driver $(S10_NEGATIVE)
	$(if $(filter /%,$(INTERP)),,$(error supply an absolute INTERP for S10))
	$(CC) $(CFLAGS) $(SANITIZE) $(VIGIL) -o build/s10/langc-san
	$(CC) $(CFLAGS) $(SANITIZE) src/store.c $(STORE) -lsqlite3 -o build/s10/store-san
	$(CC) $(CFLAGS) $(SANITIZE) test/s10/check.c $(STORE) -lsqlite3 -o build/s10/host-san
	$(S10_CC) check build/s10/complete.lang
	$(S10_CC) role-abi build/s10/complete.lang > build/s10/san.abi
	cmp test/s9/expected.abi build/s10/san.abi
	$(S10_CC) roles build/s10/complete.lang -o build/s10/roles-san.wasm
	cmp build/s10/roles.wasm build/s10/roles-san.wasm
	$(S10_CC) check build/s10/limbs.lang
	build/s10/host-san build/s10/limbs.lang
	$(S10_RUN)

S11_LIBRARY = lib/s11/verifier.lang lib/s11/checkpoint.lang
S11_LAWS = test/s11/opening.lang test/s11/checkpoint.lang test/s11/relation.lang test/s11/program.lang
S11_CLIENT = test/s11/client.lang
S11_DELIVERIES = test/s11/deliveries.lang
S11_MISSING = $(filter-out $(S11_LIBRARY) $(S11_LAWS) $(S11_CLIENT) $(S11_DELIVERIES),$(wildcard lib/s11/*.lang test/s11/*.lang))
S11_BAD = $(sort $(notdir $(wildcard test/s11/refuse/*.lang)))
S11_EDITS = $(sort $(filter-out same.lang,$(notdir $(wildcard test/s11/edits/*.lang))))
S11_NEGATIVE = $(addprefix build/s11/refuse/,$(S11_BAD))

build/s11/library.lang: build/s10/complete.lang $(S11_LIBRARY)
	mkdir -p build/s11
	cat $^ > $@

build/s11/suite.lang: build/s11/library.lang $(S11_LAWS)
	cat $^ > $@

# Keep each submission inside the existing signature check limit.
build/s11/deliveries.lang: build/s11/library.lang $(S11_DELIVERIES)
	cat $^ > $@

build/s11/complete.lang: build/s11/suite.lang $(S11_CLIENT)
	cat $^ > $@

build/s11/refuse/%.lang: build/s11/suite.lang test/s11/refuse/%.lang
	mkdir -p build/s11/refuse
	cat $^ > $@

S11_DRIVER = tools/s11.lang tools/s11-compare.lang tools/s11-run.lang tools/s11-cases.lang tools/s11-store.lang tools/s11-gas.lang tools/s11-verify.lang tools/s11-targets.lang tools/s11-gates.lang tools/s11-suite.lang
build/s11/driver.lang: build/s10/driver.lang $(S11_DRIVER)
	mkdir -p build/s11
	cat $^ > $@

.PHONY: check-s11-laws check-s11-driver check-s11-inputs
check: check-s11-laws
check-s11-laws: build/langc build/s11/complete.lang build/s11/deliveries.lang
	$(if $(S11_MISSING),$(error unlisted S11 sources $(S11_MISSING)))
	build/langc check lib/s11/verifier.lang
	build/langc check build/s11/library.lang
	build/langc check build/s11/suite.lang
	build/langc check build/s11/complete.lang
	build/langc check build/s11/deliveries.lang
	build/langc role-abi build/s11/complete.lang > build/s11/roles.abi
	cmp test/s9/expected.abi build/s11/roles.abi
	build/langc roles build/s10/complete.lang -o build/s11/prior.wasm
	build/langc roles build/s11/complete.lang -o build/s11/roles.wasm
	cmp build/s11/prior.wasm build/s11/roles.wasm

check-s11-driver: build/s11/driver.lang
	$(if $(filter /%,$(ERRANDC)),,$(error supply an absolute ERRANDC for S11))
	$(ERRANDC) check --json $<
	$(ERRANDC) fmt --check $<

build/s11/host-check: test/s11/check.c $(STORE) $(STORE_HEADERS) build/s3-sqlite.o
	mkdir -p build/s11
	$(TCC) $(CFLAGS) -Ibuild/sqlite build/s3-sqlite.o test/s11/check.c $(STORE) -o $@

build/s11/cases: test/s11/cases.c $(VHEAD)
	mkdir -p build/s11
	$(TCC) $(CFLAGS) -DVIGIL_SOURCE_ONLY $< -o $@

check-s11-inputs: check-s11-laws check-s11-driver $(S11_NEGATIVE)

EVM ?= evm
S11_TMP ?= $(CURDIR)/build/s11
S11_KEEP = $(if $(S11_OUT),"$(S11_OUT)")
S11_CC = $(CURDIR)/build/langc
S11_DB = $(CURDIR)/build/store
S11_CASES = $(CURDIR)/build/s11/cases
S11_HOST = $(CURDIR)/build/s11/host-check
S11_RUN = env TMPDIR="$(S11_TMP)" $(ERRANDC) run build/s11/driver.lang s11Main $(S11_CC) $(S11_DB) $(INTERP) $(CURDIR) "$(S11_BAD)" "$(S11_EDITS)" $(EVM) $(S11_CASES) $(S11_HOST)

.PHONY: check-s11 check-s11-frames check-s11-proofs check-s11-sanitize
check-s11 check-s11-frames check-s11-proofs: check-s11-inputs build/store build/s11/cases build/s11/host-check
	$(if $(filter /%,$(INTERP)),,$(error supply an absolute INTERP for S11))
	$(S11_RUN) $(if $(filter check-s11,$@),all,$(patsubst check-s11-%,%,$@)) $(S11_KEEP)

.PHONY: build-s11-sanitize
build-s11-sanitize: build/fiber.c build/s11/guest.h
	$(CC) $(CFLAGS) $(SANITIZE) $(VIGIL) -o build/s11/langc-san
	$(CC) $(CFLAGS) $(SANITIZE) src/store.c $(STORE) -lsqlite3 -o build/s11/store-san
	$(CC) $(CFLAGS) $(SANITIZE) -DVIGIL_SOURCE_ONLY test/s11/cases.c -o build/s11/cases-san
	$(CC) $(CFLAGS) $(SANITIZE) test/s11/check.c $(STORE) -lsqlite3 -o build/s11/host-san

check-s11-sanitize: export ASAN_OPTIONS := abort_on_error=1:exitcode=66
check-s11-sanitize: export UBSAN_OPTIONS := abort_on_error=1:exitcode=66
check-s11-sanitize: S11_CC = $(CURDIR)/build/s11/langc-san
check-s11-sanitize: S11_DB = $(CURDIR)/build/s11/store-san
check-s11-sanitize: S11_CASES = $(CURDIR)/build/s11/cases-san
check-s11-sanitize: S11_HOST = $(CURDIR)/build/s11/host-san
check-s11-sanitize: check-s11-inputs build-s11-sanitize
	$(if $(filter /%,$(INTERP)),,$(error supply an absolute INTERP for S11))
	$(S11_CC) check build/s11/complete.lang
	$(S11_RUN) all $(S11_KEEP)

# The S12 guest checks extend the S10 program without changing the
# program used to compare proofs.
S12_LIBRARY = lib/s12/ligero.lang lib/s12/transcript.lang lib/s12/accept.lang
S12_LAWS = test/s12/lanes.lang test/s12/relation.lang test/s12/response.lang \
           test/s12/transcript.lang test/s12/limits.lang test/s12/queries.lang \
           test/s12/messages.lang test/s12/accept.lang test/s12/example.lang
S12_MISSING = $(filter-out $(S12_LIBRARY) $(S12_LAWS),$(wildcard lib/s12/*.lang test/s12/*.lang))
S12_BAD = $(sort $(notdir $(wildcard test/s12/refuse/*.lang)))
S12_NEGATIVE = $(addprefix build/s12/refuse/,$(S12_BAD))

build/s12/library.lang: build/s10/complete.lang $(S12_LIBRARY)
	mkdir -p build/s12
	cat $^ > $@

build/s12/suite.lang: build/s12/library.lang $(S12_LAWS)
	cat $^ > $@

build/s12/refuse/%.lang: build/s12/suite.lang test/s12/refuse/%.lang
	mkdir -p build/s12/refuse
	cat $^ > $@

build/s12/driver.lang: build/s10/driver.lang tools/s12.lang tools/s12-store.lang
	mkdir -p build/s12
	cat $^ > $@

.PHONY: check-s12-laws check-s12-driver check-s12-guest
check: check-s12-laws
check-s12-laws: build/langc build/s12/suite.lang
	$(if $(S12_MISSING),$(error unlisted S12 sources $(S12_MISSING)))
	build/langc check build/s12/library.lang
	build/langc check build/s12/suite.lang
	build/langc role-abi build/s12/suite.lang > build/s12/roles.abi
	cmp test/s9/expected.abi build/s12/roles.abi
	build/langc roles build/s10/complete.lang -o build/s12/prior.wasm
	build/langc roles build/s12/suite.lang -o build/s12/roles.wasm
	cmp build/s12/prior.wasm build/s12/roles.wasm

check-s12-driver: build/s12/driver.lang
	$(if $(filter /%,$(ERRANDC)),,$(error supply an absolute ERRANDC for S12))
	$(ERRANDC) check --json $<
	$(ERRANDC) fmt --check $<

check-s12-guest: check-s12-laws check-s12-driver build/store $(S12_NEGATIVE)
	env TMPDIR="$(CURDIR)/build/s12" $(ERRANDC) run build/s12/driver.lang s12Guest \
	  $(CURDIR)/build/langc $(CURDIR)/build/store $(CURDIR)/build/s12/roles.wasm $(CURDIR) "$(S12_BAD)"

# S12 C fixtures use only the common trace and arithmetic. The
# comparison binary also links the S10 verifier and the store.
S12_CONTROL = src/kernel/wide.c src/kernel/sha256.c $(wildcard src/stark/*.c)
S12_SHARED = src/kernel/wide.c src/kernel/sha256.c src/stark/field.c \
             src/stark/hash.c src/stark/trace.c
S12_HEADERS = $(wildcard test/s12/*.h) $(STORE_HEADERS)

.PHONY: check-s12-host check-s12-host-sanitize
build/s12/profile: test/s12/profile.c src/ligero/layout.c $(S12_HEADERS)
	mkdir -p build/s12
	$(TCC) $(CFLAGS) $< src/ligero/layout.c -o $@

build/s12/host: test/s12/host.c $(S12_C) $(S12_SHARED) $(S12_HEADERS)
	mkdir -p build/s12
	$(TCC) $(CFLAGS) -DS12_LIGERO $< $(S12_C) $(S12_SHARED) -o $@

build/s12/control: test/s12/host.c $(S12_CONTROL) $(S12_HEADERS)
	mkdir -p build/s12
	$(TCC) $(CFLAGS) -DS12_CONTROL $< $(S12_CONTROL) -o $@

build/s12/compare: test/s12/compare.c $(S12_HEADERS) $(STORE) build/s3-sqlite.o
	mkdir -p build/s12
	$(TCC) $(CFLAGS) -Ibuild/sqlite build/s3-sqlite.o $< $(STORE) -o $@

check-s12-host: build/s10/complete.lang build/s12/profile build/s12/control build/s12/host build/s12/compare
	$(CC) $(CLANG_FLAGS) -pedantic -Wshadow -Wconversion -isystem build/sqlite -DS12_LIGERO $(S12_C) test/s12/profile.c test/s12/host.c test/s12/compare.c
	build/s12/profile
	build/s12/control
	build/s12/host
	build/s12/compare build/s10/complete.lang forecast 484 0 1 1 1 1 0 0 0 1 0

check-s12-host-sanitize check-s12-store-sanitize: export ASAN_OPTIONS := abort_on_error=1:exitcode=66
check-s12-host-sanitize check-s12-store-sanitize: export UBSAN_OPTIONS := abort_on_error=1:exitcode=66
check-s12-host-sanitize: build/s10/complete.lang $(S12_HEADERS) $(STORE)
	mkdir -p build/s12
	$(CC) $(CFLAGS) $(SANITIZE) test/s12/profile.c src/ligero/layout.c -o build/s12/profile-san
	$(CC) $(CFLAGS) $(SANITIZE) -DS12_CONTROL test/s12/host.c $(S12_CONTROL) -o build/s12/control-san
	$(CC) $(CFLAGS) $(SANITIZE) -DS12_LIGERO test/s12/host.c $(S12_C) $(S12_SHARED) -o build/s12/host-san
	$(CC) $(CFLAGS) $(SANITIZE) test/s12/compare.c $(STORE) -lsqlite3 -o build/s12/compare-san
	build/s12/profile-san
	build/s12/control-san
	build/s12/host-san
	build/s12/compare-san build/s10/complete.lang replay 1 proof_conversions10

# Each driver creates fresh directories under S12_OUT. Keep both
# formats in one portable store over the exact S10 program.
S12_OUT ?= $(CURDIR)/build/s12
S12_CC = $(CURDIR)/build/langc
S12_DB = $(CURDIR)/build/store
S12_TEST = $(CURDIR)/build/s12/store-check
S12_RUN = env TMPDIR="$(S12_OUT)" $(ERRANDC) run build/s12/driver.lang s12Store \
          $(S12_CC) $(S12_DB) $(CURDIR)/build/s12/roles.wasm $(CURDIR) $(S12_TEST)

build/s12/store-check: test/s12/store.c $(STORE) $(STORE_HEADERS) build/s3-sqlite.o
	mkdir -p build/s12
	$(TCC) $(CFLAGS) -Ibuild/sqlite build/s3-sqlite.o $< $(STORE) -o $@

.PHONY: check-s12-store check-s12-store-sanitize check-s12 check-s12-sanitize
check-s12-store: check-s12-laws check-s12-driver build/store build/s12/store-check
	$(CC) $(CLANG_FLAGS) -pedantic -Wshadow -Wconversion -isystem build/sqlite src/store.c test/s12/store.c $(STORE_SRC)
	$(S12_RUN)

check-s12-store-sanitize: S12_CC = $(CURDIR)/build/s12/langc-san
check-s12-store-sanitize: S12_DB = $(CURDIR)/build/s12/store-san
check-s12-store-sanitize: S12_TEST = $(CURDIR)/build/s12/store-check-san
check-s12-store-sanitize: check-s12-laws check-s12-driver $(S12_NEGATIVE)
	$(CC) $(CFLAGS) $(SANITIZE) $(VIGIL) -o $(S12_CC)
	$(CC) $(CFLAGS) $(SANITIZE) src/store.c $(STORE) -lsqlite3 -o $(S12_DB)
	$(CC) $(CFLAGS) $(SANITIZE) test/s12/store.c $(STORE) -lsqlite3 -o $(S12_TEST)
	$(S12_CC) check build/s12/suite.lang
	$(S12_CC) roles build/s12/suite.lang -o build/s12/roles-san.wasm
	cmp build/s12/roles.wasm build/s12/roles-san.wasm
	env TMPDIR="$(S12_OUT)" $(ERRANDC) run build/s12/driver.lang s12Guest \
	  $(S12_CC) $(S12_DB) $(CURDIR)/build/s12/roles.wasm $(CURDIR) "$(S12_BAD)"
	$(S12_RUN)

check-s12: check-s12-guest check-s12-host check-s12-store
check-s12-sanitize: check-s12-host-sanitize check-s12-store-sanitize

.PHONY: check-s13 check-s13-sanitize check-s13-roundtrip
check: check-s13

S13_VECTORS = health clip
S13_CASES = $(addprefix build/s13/,$(addsuffix .checked,$(S13_VECTORS)))
S13_FORMAT = $(patsubst test/s2/%.lang,build/s13/s2/%.checked,$(LAWS))

.PHONY: $(S13_CASES) $(S13_FORMAT)
$(S13_CASES): build/s13/%.checked: test/s13/tokens/%.lang test/s13/tokens/%-laws.lang build/langc
	mkdir -p build/s13
	build/langc fmt --check $<
	cat $< test/s13/tokens/$*-laws.lang > build/s13/$*.lang
	build/langc check --json build/s13/$*.lang

$(S13_FORMAT): build/s13/s2/%.checked: test/s2/%.lang build/s2/%.wasm build/langc
	mkdir -p build/s13/s2
	build/langc fmt $< > build/s13/s2/$*.lang
	build/langc fmt --check build/s13/s2/$*.lang
	build/langc build build/s13/s2/$*.lang -o build/s13/s2/$*.wasm
	cmp build/s2/$*.wasm build/s13/s2/$*.wasm

check-s13-roundtrip: build/langc build/s12/suite.lang $(S13_FORMAT)
	mkdir -p build/s13
	build/langc fmt build/s12/suite.lang > build/s13/suite.lang
	build/langc fmt --check build/s13/suite.lang
	build/langc check --json build/s12/suite.lang > build/s13/source.json
	build/langc check --json build/s13/suite.lang > build/s13/canonical.json
	cmp build/s13/source.json build/s13/canonical.json
	build/langc role-abi build/s13/suite.lang > build/s13/roles.abi
	cmp test/s9/expected.abi build/s13/roles.abi
	build/langc roles build/s12/suite.lang -o build/s13/source.wasm
	build/langc roles build/s13/suite.lang -o build/s13/canonical.wasm
	cmp build/s13/source.wasm build/s13/canonical.wasm

check-s13: build/langc check-s13-roundtrip $(S13_CASES)
	$(CC) $(CLANG_FLAGS) test/s13/tools.c
	$(TCC) $(CFLAGS) -run test/s13/tools.c build/langc

check-s13-sanitize: build/langc build/s12/suite.lang
	mkdir -p build/s13
	$(CC) $(CFLAGS) $(SANITIZE) $(VIGIL) -o build/s13/langc-san
	$(CC) $(CFLAGS) $(SANITIZE) test/s13/tools.c -o build/s13/tools-san
	build/s13/tools-san build/s13/langc-san

# Optional comparison. The two external pairs are read as data only.
TTOK ?= ttok
COVENANT ?= ../covenant-lang
PAYOFF ?= ../payoff-lang
.PHONY: check-s13-tokens
check-s13-tokens: $(S13_CASES)
	"$(TTOK)" --model gpt-4o -i test/s13/tokens/health.lang > build/s13/tokens.txt
	"$(TTOK)" --model gpt-4o -i "$(COVENANT)/test/tokens/t1-health.py" >> build/s13/tokens.txt
	"$(TTOK)" --model gpt-4o -i "$(COVENANT)/test/tokens/t1-health.rs" >> build/s13/tokens.txt
	"$(TTOK)" --model gpt-4o -i test/s13/tokens/clip.lang >> build/s13/tokens.txt
	"$(TTOK)" --model gpt-4o -i "$(PAYOFF)/test/tokens/t4-frameorder.py" >> build/s13/tokens.txt
	"$(TTOK)" --model gpt-4o -i "$(PAYOFF)/test/tokens/t4-frameorder.rs" >> build/s13/tokens.txt
	"$(TTOK)" --model gpt-4o -i build/s13/health.lang >> build/s13/tokens.txt
	"$(TTOK)" --model gpt-4o -i build/s13/clip.lang >> build/s13/tokens.txt
	cmp test/s13/tokens/expected.txt build/s13/tokens.txt

clean:
	rm -rf build/s13
	rm -rf build/s12
	rm -rf build/s11
	rm -rf build/s10
	rm -f build/s3-sqlite.o build/store build/store-test build/store-corpus build/store-cli
	rm -rf build/store-san build/corpus-san build/store-san-bin build/store-cli-san build/*.dSYM build/s3.* build/corpus.* build/cli.* build/errand.*
	rm -rf build/kit build/s2 build/s4 build/s5 build/s6 build/s7 build/s8 build/s9 build/refusals build/fiber.c
	rm -rf build/langc build/fronttool build/domain.c build/*.wasm build/s1-sqlite.o build/s1-snapshot build/vigil-wal.*
	if [ -d build ]; then rmdir build 2>/dev/null || true; fi
