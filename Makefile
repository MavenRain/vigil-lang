# Builds the tcc-wasm kit with TinyCC. See README.md.
TCC ?= tcc
CC ?= cc
CFLAGS = -std=c99 -Wall -Werror -Isrc
CLANG_FLAGS = -std=c99 -Wall -Wextra -Wswitch-enum -Werror -fsyntax-only -Isrc
FRONT = src/front/base.c src/front/lexer.c src/front/parser.c src/front/front.c src/front/eval.c src/front/check.c src/front/lower.c
TARGET = src/wasm.c
SRC = src/main.c $(FRONT) $(TARGET)
FRONT_TOOL = test/fronttool.c $(filter-out src/front/front.c src/front/lower.c,$(FRONT))
HEADERS = $(wildcard src/*.h src/front/*.h)

.PHONY: build check check-clang check-snapshot clean

build: build/langc build/fronttool

build/domain.c: domain/domain.lang gen/embed.c
	mkdir -p build
	$(TCC) -run gen/embed.c domain/domain.lang build/domain.c

build/langc: $(SRC) $(HEADERS) build/domain.c
	$(TCC) $(CFLAGS) -o build/langc $(SRC) build/domain.c

build/fronttool: $(FRONT_TOOL) $(HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -o build/fronttool $(FRONT_TOOL)

check-clang: build/domain.c
	$(CC) $(CLANG_FLAGS) $(SRC) build/domain.c
	$(CC) $(CLANG_FLAGS) $(FRONT_TOOL)
	$(CC) $(CLANG_FLAGS) probe/words.c

check: build/langc build/fronttool check-clang
	sh test/gate.sh
	sh test/review.sh
	build/fronttool
	build/langc check probe/interval.lang
	$(TCC) -std=c99 -Wall -Werror -run probe/words.c

# Optional S1 probe. Supply the pinned amalgamation in build/sqlite (kept by clean).
check-snapshot: build/sqlite/sqlite3.c build/sqlite/sqlite3.h
	if command -v sha256sum >/dev/null 2>&1; then sha256sum -c probe/sqlite.sha256; else shasum -a 256 -c probe/sqlite.sha256; fi
	$(CC) $(CLANG_FLAGS) -isystem build/sqlite probe/snapshot.c
	$(TCC) -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION -DSQLITE_DQS=0 -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_DISABLE_INTRINSIC -c -o build/s1-sqlite.o build/sqlite/sqlite3.c
	$(TCC) -std=c99 -Wall -Werror -Ibuild/sqlite build/s1-sqlite.o probe/snapshot.c -o build/s1-snapshot
	build/s1-snapshot build

clean:
	rm -rf build/langc build/fronttool build/domain.c build/*.wasm build/s1-sqlite.o build/s1-snapshot build/vigil-wal.*
	if [ -d build ]; then rmdir build 2>/dev/null || true; fi
