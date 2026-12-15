# TinyCC, Wasm and SQLite probes

These are S1 measurements. For the historical compiler commands below,
run `make check-kit` and use `build/kit/build/langc` in place of
`build/langc` from the repository root. The public command now uses
the [S2 kernel](../docs/KERNEL.md) and [wide ABI](../docs/SAFETY.md).
See [validation](../docs/VALIDATION.md) for the two sets of checks.

On 2026-12-14, TinyCC from [PIN](../PIN) built a fresh copy of the
seed compiler on AArch64 Darwin at `13276dc`. The host can manipulate
64-bit words and emit validated Wasm. The seed accepts overflowing
programs and lacks cubical path primitives. These are limits on its
use for [the kernel](../SPEC.md#3-type-formers).

From the repository root, run `make check` for the kit, the interval
examples and the word probe. Section 12 gives the separate SQLite
command. To repeat individual measurements on this host, prefix each
command with `probe/guard.py --rss-mb 3072 --timeout 90 --`. The
existing guard uses macOS process accounting. It samples resident
memory of the process tree and reports the largest child separately.
The largest reading in the individual S1 probe runs was 50.2 MiB
during strict Clang syntax checks on `probe/snapshot.c` (section 12).
Guarding the full `make check` gate peaked at 50.7 MiB polled
(43.5 MiB largest child) in clean-export verification. No limit fired.
Wall times include startup and polling. Other machine activity was
uncontrolled.

## 1. Commands

```text
make build
build/langc check examples/entries.lang
build/langc eval examples/entries.lang addPrice 19 23
build/langc eval examples/equality.lang back
build/langc build examples/entries.lang -o build/entries.wasm
wasm-validate build/entries.wasm
wasm-objdump -x build/entries.wasm
node test/run-wasm.mjs build/entries.wasm addPrice 19 23
cc -std=c99 -Wall -Wextra -Wswitch-enum -Werror -fsyntax-only probe/words.c
tcc -std=c99 -Wall -Werror -run probe/words.c
```

Checking prints `ok`. Evaluation prints `42` and `refl` respectively.
The compiler writes a Wasm module with ten exported functions.
Validation is silent on success. The runner prints `42`. Each command
above exits 0. Use `eval` without arguments to see the normal form
of a proof. Only entry definitions accept command-line arguments.
The driver also offers `ir` and `abi`.

## 2. Several files

`check` accepts one program path. Two paths give `USAGE` and exit 2.
An `import entries` line gives `PARSE_EXPECT` and exit 1. Place the
definitions in dependency order in one file. The driver already
includes the compiled domain.

## 3. Recursion and totality

The folds in `examples/algebra.lang` and the bounded unfold check.
`test/check/rec.lang` exits 1. The diagnostic is reproduced below.

```text
langc: REFUSE_REC: loop: def rec is refused (rule R3); use fold or unfold
```

A self-reference without `rec` also gives `REFUSE_REC`. The rule
numbers in seed diagnostics refer to the kit. Recursion restrictions
alone leave the arithmetic failure in section 4.

## 4. Nat and host words

[words.c](words.c) measured an 8-bit byte. An int and a uint32_t used
4 bytes each. Long, long long, size_t, a pointer and uint64_t used
8 bytes each. TinyCC passed the unsigned product, quotient, remainder,
shift, addition and wrap checks. Unsigned wrap is unsuitable as the
meaning of guest addition.

The kit has `natAdd`, `natSub`, `natMul`, `natEq` and `natLe`.
`fold` iterates a step on Nat. The evaluator and Wasm runner agreed
on the following calls to `examples/entries.lang`.

| Call | Result |
|---|---|
| `discount 3 5` | 0 |
| `scale 4294967295 4294967297` | 18446744073709551615 |
| `addPrice 18446744073709551615 0` | 18446744073709551615, the largest Nat in the kit |
| `addPrice 18446744073709551615 1` | `trap` |

Even this closed definition passed `check`, `build` and
`wasm-validate`.

```text
def bad : Nat := natAdd 18446744073709551615 1
```

Evaluating `bad` gave `EVAL_OVERFLOW` and `trap`. Calling the Wasm
export gave `trap`. Both tools exited 0. Check the result text as well
as the exit status. S2 needs to prove a bound, provide safe wide
arithmetic or refuse the unsafe compilation.

## 5. Results and memory limits

The evaluator prints normal forms. Compiled first-order results
leave through Wasm exports. `addPrice` takes two i64 values and returns
one i64. The emitted sample has one initial memory page and a maximum
of 16,384 pages (1 GiB). The compiler arena limit is 1 GiB. A
1,048,577-byte input gave `IO_SIZE` and exit 2. The source limit is
1 MiB. See `src/main.c`, `src/front/front.h` and `src/wasm.c`.
Checker and evaluator depth caps are 2,000. Evaluation has a
20,000,000-step budget (`src/front/check.c` and `src/front/core.h`).
These implementation limits do not prove that a particular entry
will run within them.

## 6. Cost

Use this program with both occurrences of 100 set to N. Run `check`,
`build`, `eval FILE steps 0` and `node test/run-wasm.mjs FILE.wasm steps 0`
separately under the guard. N counts increments, not definitions.

```text
def steps : (x : Nat) -> Nat := fun (x : Nat) => fold (fun (a : Nat) => natAdd a 1) x 100
def stepsLaw : Eq Nat (steps 0) 100 := refl
```

| Step | N = 100, seconds / peak child MiB | N = 1000, seconds / peak child MiB |
|---|---|---|
| Check | 0.023 / 1.7 | 0.025 / 2.1 |
| Build | 0.029 / 2.2 | 0.026 / 4.5 |
| Evaluate | 0.022 / 1.8 | 0.027 / 2.3 |
| Run Wasm in Node | 0.050 / 41.5 | 0.052 / 41.7 |

Both modules validated. Evaluation and Wasm returned N in both cases.
These are single observations. The guard polls every 20 ms, close to
the duration of a check. Do not infer scaling from the timing order.

## 7. Parametric families

`domain/domain.lang` declares `Lot (size : Nat)`. A term `makeLot 3 250`
checked at `Lot 3`, and the projected price equaled 250 by `refl`.
The same term at `Lot 4` gave `TYPE_MISMATCH`. An attempted new family
in `test/check/data.lang` gave `REFUSE_DATA`. The kit evidence covers
an indexed domain family. It establishes no general surface former.

## 8. Sigma projection and eta

`examples/sigma.lang` checks both `witness` and `payload`. Evaluating
`offered` returned 1200. The checker accepted this open eta law.

```text
def etaPair : (s : Sigma (n : Nat) (Eq Nat n n)) ->
  Eq (Sigma (n : Nat) (Eq Nat n n)) (pack (witness s) (payload s)) s :=
  fun (s : Sigma (n : Nat) (Eq Nat n n)) => refl
```

A binder written `fun (pack n proof : ...) => n` was read as a
group of binders. It gave `TYPE_MISMATCH` for a single projected
result. Use the projections.

## 9. Equality

`examples/equality.lang` checks `Eq Nat`, `refl`, `symm`, `trans`,
`transport` and `cong`. The same equality former checked on Flag and
on the product types of section 11. This is seed equality. Probing
`Path` and `hcomp` produced `NAME_UNKNOWN` for each.

## 10. Axioms

The driver has no axiom listing command. `axioms` gave `USAGE` and
exit 2. Use `check`. The equality example printed `ok`. The input
`axiom magic : Nat` in `test/check/axiom.lang` exited 1 with
`REFUSE_AXIOM`. Reusing a core name gave `REFUSE_NAME`.

## 11. Split interval

Run `build/langc check probe/interval.lang`. The
[guest file](interval.lang) samples equality faces with flags and
represents a directed label by two independent flags.

| Checked law | What would make it fail |
|---|---|
| `endpointLaw` swaps the endpoints and checks meet and join on the equal-coordinate pairs. | Identifying the two endpoints. |
| `doubleLaw` restores both open coordinates after two swaps. | Changing how reversal acts on (0,0). |
| `mixedLaw` keeps an equality face (`Flag`) separate from a twisted pair (`D`), checks De Morgan duality `rev (d join e) = (rev d) meet (rev e)` and checks coordinate expansion under beta-reduction. | Reusing one negative coordinate for the other. |
| `boxLaw` checks all four edges of the square `(i, meet i j)` at the two faces of each dimension. The top joins (0,0) to (1,1). | Replacing meet by join in the square. |
| `prefixLaw` composes two one-event prefixes at an arbitrary observer and tail. Even a reversed label consumes a second event. | Appending the prefix after the tail. |

All five checked. Each alteration above gave `TYPE_REFL` at its
intended law. A separate claim that `meetD d (rev d) = d0` failed
at `d = (0,0)`. The result was (0,0), while d0 is (0,1).
This is a counterexample to a complement rule.

The square supplies a specific filler and checks the finite boundary.
`mixedLaw` checks sort-separated coordinate expansion under
beta-reduction rather than kernel-level mixed dimension substitution
order. The seed represents its labels and vertices by ordinary products.
It does not enforce distinct dimension sorts. S2 must check the
actual binding and substitution rules, composition on open boxes,
inversion by filling, dependent transport, Glue, univalence and
local truncation. The seed's `symm` is no test of cubical inversion.

## 12. SQLite and portable snapshots

Place the unmodified SQLite 3.54.1 amalgamation and header at
`build/sqlite/sqlite3.c` and `build/sqlite/sqlite3.h`. Run
`probe/guard.py --rss-mb 3072 --timeout 90 -- make check-snapshot`.
The target checks [both hashes](sqlite.sha256) with `sha256sum` or
`shasum`, checks [snapshot.c](snapshot.c) with Clang, builds SQLite
with TinyCC, links the object first and runs `build/s1-snapshot`.
To repeat the 50.2 MiB strict Clang syntax reading on `snapshot.c`,
run `cc -std=c99 -pedantic -Wall -Wextra -Wshadow -Wconversion -Werror -Ibuild/sqlite -fsyntax-only probe/snapshot.c`.
It uses one thread and two independent connections. The source is
external to this repository. The target downloads nothing. Each run
creates a fresh private directory under `build/` and removes it on
exit (pass `--keep` to `build/s1-snapshot` to retain the directory
for inspection). `make clean` removes generated outputs while keeping
`build/sqlite/`.

With WAL enabled and automatic checkpoints disabled, initialize
two rows at revision 1 and checkpoint. Update both to revision 2 in
one transaction. Observe each stage with a second connection.

| Stage | Writer | Reader |
|---|---|---|
| After the first update | 2,1 | 1,1 in a fresh read |
| After the second, before commit | 2,2 | 1,1 in a new transaction |
| After commit | 2,2 | 1,1 in the same transaction |
| After ending that read | 2,2 | 2,2 in a fresh read |
| After a later partial change and rollback | 3,2 before rollback | 2,2 before and after rollback |

The live WAL was 4,152 bytes. With writes paused, the negative control
copied only the main file through its existing file handle. It read
1,1. The [SQLite backup API](https://sqlite.org/backup.html) copied
the committed state. The probe required a completed backup, switched
the destination to DELETE journal mode, closed it, checked for
sidecars and reopened it read-only. It read 2,2. Both copies passed
integrity checks. Moving the 8,192-byte snapshot alone to a different
directory and reading it with SQLite 3.51.0 also returned 2,2.

A [live WAL](https://sqlite.org/wal.html#the_wal_file) can contain
committed state. Export a consistent snapshot and check its expected
revision before handing it off. Never discard a live journal to
obtain one file. This experiment covers a specific interleaving.
The [S3 tests](../docs/VALIDATION.md) also cover an interrupted writer,
writer conflicts and checked definition updates.
