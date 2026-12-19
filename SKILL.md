---
name: vigil-lang
description: Write and check Vigil programs for bounded Wasm entries, ledger receipts, finite forecasts and dependent path proofs. Use the local Vigil compiler for admission, formatting and source diagnostics.
---

# Vigil

Work from the checkout root. Build with `make build` and invoke
`build/langc`. Another language may own the bare `langc` command.
Use [the store](docs/STORE.md) for edits against an existing checked
codebase. The compiler and its MCP tools check one self-contained
source at a time.

## From law to program

1. Write the expected result as a `Path`, or a `PathP` when its type
   varies. Pair related observations under one path. Keep hypotheses
   visible. Add a case that must fail.
2. Run `build/langc check --json FILE`. Confirm the expected failure.
   Add definitions before their uses. Correct the first diagnostic
   and repeat until `ok` is true. A typed declaration can still fail
   scalar admission. Check the refusal again.
3. Inspect `build/langc fmt FILE` before saving its output. It omits
   comments. Use `build/langc fmt --check FILE` for a silent comparison.
4. Use `build/langc abi FILE` to find scalar exports, then
   `build/langc eval FILE NAME ARGS` to try an input. The command
   `build/langc build FILE -o OUTPUT.wasm` emits a checked module.

## Four examples in order

1. **Check a threshold.** [g1](examples/skill/g1.lang) checks 2 and
   3 votes against a threshold of 3 in one path. Run
   `build/langc check --json examples/skill/g1.lang`. Expect two
   typed definitions and one discharged law. A count alone gives
   no evidence of distinct valid voters.
2. **Separate progress from payment.** [g2](examples/skill/g2.lang)
   assumes votes A and B. C or D makes progress possible. Payment
   also needs timely data. Try
   `build/langc eval examples/skill/g2.lang paid 0 1 0` and change
   the last input to 1. The results are 0 and 1. See the
   [forecast model](docs/FORECAST.md) for the full premises.
3. **Keep the bound.** [g3](examples/skill/g3.lang) pairs an index
   with its evidence in `Validator n`. The law compares whole
   validators. In a scratch copy, replace `locate 4 3 unit` with
   `locate 4 4 unit`. The new index would require evidence of Empty.
4. **Follow a changing type.** [g4](examples/skill/g4.lang) has a
   reading of type Unit or Nat according to readiness. Apply the
   input path at dimension `i` and take the reading there. The law
   checks the full dependent result under three binders. It does
   not assert that a path between false and true exists.

Each example is a complete file. Run `make check-s13` to check all
four. [The kernel guide](docs/KERNEL.md) covers binders and paths.
[Scalar admission](docs/SAFETY.md) explains why a large or unresolved
computation can fail even when unused.

## Local tools

Start `build/langc mcp` on stdio. Use `check_json` for progress and
hints, `check` for a short result and `fmt` for canonical source.
Each takes one `source` string. See the [protocol and limits](docs/TOOLS.md).
For a failed check, keep the code, definition, location and input.
A successful example only establishes its stated assumptions.
