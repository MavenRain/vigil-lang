# S0 validation

On 2026-12-14, `make check` exited with status 0 on AArch64 Darwin
using the [versions in PIN](../PIN). TinyCC built `build/langc` and
`build/fronttool`. Clang checked both with warnings treated as errors.

| Check | Result |
|---|---|
| Sample programs | 10 checked, 0 failures |
| Expected parser refusals | 9 checked |
| Expected checker refusals | 19 checked |
| Evaluations | 32 checked |
| Lowering | 10 cases |
| Wasm modules | 13 validated and inspected |
| Evaluator compared with Wasm | 813 cases, 0 mismatches |
| Review and domain regressions | Both passed |

The first five [README commands](../README.md#try-the-sample) exited
with status 0 in this checkout. The checker printed `ok` and the
compiler wrote `build/entries.wasm`. The evaluator and the Wasm export
both printed `42` for `addPrice 19 23`.

With inputs `18446744073709551615` and `1`, both reported `trap`.
The evaluator also reported `EVAL_OVERFLOW`. Matching traps count as
agreement in this gate. The sample still fails the planned safety rule.
These tests cover the kit alone. They check no ledger, no consensus
rule, no verdict of the design and no proof.

The 122 lines of [the design](../design/DESIGN.md) from its first
heading (line 14) to the end have this SHA-256:
`f67b71908e13a8058e3ea9dcf091a9ac3c5a211925e009de31e68de14a80063c`.
S0 records it so that a later edit shows. S0 does not compare it with
any other copy of the design.
