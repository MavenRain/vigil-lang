# S1 validation

On 2026-12-14, `make check` passed at the unmodified seed
`13276dc198c512ce8c969256a3c3f9ffab616d9a`. Its tree was
`e6d774e14cb44492b5e117a004dd58f3632b04e3`. On AArch64 Darwin,
`make -B check` rebuilt the compiler and front-end tool with TinyCC,
checked C syntax with Clang and passed the extended gate. See
[PIN](../PIN) for the kit versions.

| Check | Result |
|---|---|
| Sample programs | 10 checked, 0 failures |
| Expected parser refusals | 9 checked |
| Expected checker refusals | 19 checked |
| Evaluations | 32 checked |
| Lowering | 10 cases |
| Wasm modules | 13 validated |
| Evaluator compared with Wasm | 813 cases, 0 mismatches |
| Review and domain regressions | Both passed |
| S1 interval examples | Five laws in one guest file passed |
| S1 word probe | Widths and unsigned 64-bit checks passed |

## What the gate establishes

The guest file checks endpoints, double reversal, sort-separated
coordinate expansion and De Morgan duality, the four sides of a
particular square and two-prefix composition.
Separate temporary changes to each of these five behaviors gave
`TYPE_REFL` at the corresponding law. A proposed complement law failed
at (0,0), as required. The guest checker reports `NAME_UNKNOWN` for
`Path` and `hcomp`. These finite examples do not establish cubical
composition or transport.

In a separate probe, evaluating and running `addPrice 19 23` gave 42.
Both tools also printed `trap` on the largest Nat plus one. Even a
closed overflowing definition passed checking, emission and Wasm
validation. The evaluator reported `EVAL_OVERFLOW`. Matching traps
count as agreement. R1 is still open. See the [host report](../probe/CAPABILITY.md)
for the source, resource limits and measured costs.

## Portable database experiment

`make check-snapshot` is optional and separate. It passed with the
[pinned SQLite 3.54.1 sources](../probe/sqlite.sha256) compiled by
TinyCC. The [reproduction steps](../probe/CAPABILITY.md#12-sqlite-and-portable-snapshots)
use the kit guard with a 3,072 MiB limit and 90-second timeout.

In one transaction, the writer saw 2,1 halfway through updating
two rows. A fresh reader saw 1,1. A reader pinned before commit saw
1,1 after it, then 2,2 on a fresh read. A later rollback left 2,2.
With 4,152 bytes in the live WAL, the main file copied in isolation
read 1,1 and passed integrity checks. The closed backup had no
sidecars. It read 2,2 on its own, including with a second SQLite
version. The probe tests the storage mechanism. It does not implement
Vigil's definition store or prove transaction correctness in general.

## Design references

The [design](../design/DESIGN.md) retains the seed's 13-line preface.
Its 122 lines from the first domain heading onward match the original
design text. Their SHA-256 is
`f67b71908e13a8058e3ea9dcf091a9ac3c5a211925e009de31e68de14a80063c`.

The [specification](../SPEC.md) uses one-based lines in these external
literate modules, including prose and fences. The frozen relative links
remain unresolved in this checkout by Q3. The modules provided source
evidence. S1 did not run an Agda checker or implement these models in
Vigil.

| Key | External source | Lines | SHA-256 |
|---|---|---|---|
| P | `Progress.lagda.md` | 643 | `5b68d079e754c003669a82542874f9727b9629556fb237116dbef948fed061fc` |
| N | `NextBlock.lagda.md` | 676 | `b841d29d19bd22f536403e17279fe50923440739b4ee985890412c961d1341c0` |
| T | `RecoveryTrace.lagda.md` | 300 | `c437fdd8b955bf3943a9251c246e092769950c26f3abee238c116e1c1204978b` |
