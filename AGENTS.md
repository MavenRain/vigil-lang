# Working on vigil-lang at S13

Use the [kernel](docs/KERNEL.md) and [entry rules](docs/SAFETY.md)
for Vigil. The [S1 probes](probe/CAPABILITY.md) describe the seed.
Start with
[when to use vigil-lang](README.md#when-to-use-vigil-lang).
Keep [the design](design/DESIGN.md) byte for byte. Use plain English
and ASCII hyphens in the other files.

## Commands at S13

Work from the repository root. Use this checkout's `build/langc`.
A bare `langc` may run a different language. See [PIN](PIN) for
versions and the [kit guide](docs/host/README.md) for background.

| Command | Expected result |
|---|---|
| `make build` | TinyCC builds `build/langc` and `build/fronttool`. |
| `build/langc check --json examples/skill/g1.lang` | Read the counts and first diagnostic. [Four examples](SKILL.md) start here. |
| `build/langc fmt FILE` | Print canonical source without comments. Use `fmt --check FILE` for a silent comparison. |
| `build/langc mcp` | Start the [local stdio tools](docs/TOOLS.md) for one source string at a time. |
| `build/langc check examples/entries.lang` | The checker prints `ok`. |
| `build/langc eval examples/entries.lang addPrice 19 23` | The evaluator prints `42`. |
| `build/langc build examples/entries.lang -o build/entries.wasm` | The compiler writes a Wasm module. |
| `build/langc abi examples/entries.lang` | Show argument types, result widths and resource bounds. |
| `wasm-interp build/entries.wasm -r addPrice -a i64:19 -a i64:23` | The result is `i64:42, i64:0`. |
| `make check` | Run guest laws, refusals, Wasm validation, smoke tests and the original kit gate before handoff. |
| `make check-compare ERRANDC=... INTERP=...` | Supply absolute paths to the errand-lang compiler and wasm-interp. Compare exact outputs and refusals. |
| `make check-snapshot` | Optional. Supply the pinned SQLite sources as described in the probe. Expect `PASS`. |
| `make check-s3` | Use the same SQLite pin. Build the [store](docs/STORE.md) and check reuse, rollback, queries and snapshots. |
| `make check-store-sanitize` | Optional. Instrument the store tests with Clang and use the system SQLite. |
| `make check-s4-laws` | Check [finite observations](docs/FINITE.md), the guest suite, the ABI and the Wasm module. Included in `make check`. |
| `make check-s4 ERRANDC=... INTERP=...` | Use both absolute paths and the S3 SQLite pin. Check the S4 refusals, edits, exports and snapshots. |
| `make check-s4-sanitize ERRANDC=... INTERP=...` | Repeat the S4 driver with instrumented CLIs and the system SQLite. |
| `make check-s5-laws` | Check the [ledger library](docs/LEDGER.md), guest proofs, ABI and Wasm. Included in `make check`. |
| `make check-s5 ERRANDC=... INTERP=...` | Supply both absolute paths and the S3 SQLite pin. Check refusals, edits, replay, snapshots and scalar exports. |
| `make check-s5-sanitize ERRANDC=... INTERP=...` | Check the same inputs with instrumented CLIs and system SQLite. |
| `make check-s6-laws` | Check [forecasts](docs/FORECAST.md), the guest client, scalar bounds and Wasm. Included in `make check`. |
| `make check-s6 ERRANDC=... INTERP=...` | Use both absolute paths and the S3 SQLite pin. Check refusals, replay, snapshots and execution. |
| `make check-s6-sanitize ERRANDC=... INTERP=...` | Repeat with instrumented CLIs and the system SQLite. |
| `make check-s7-laws` | Check [service and recovery](docs/SERVICE.md), guest proofs, scalar bounds and Wasm. Included in `make check`. |
| `make check-s7 ERRANDC=... INTERP=...` | Use both absolute paths and the S3 SQLite pin. Check the trace, diagnostics, edits, replay, portable snapshots and execution. |
| `make check-s7-sanitize ERRANDC=... INTERP=...` | Repeat with instrumented CLIs and the system SQLite. |
| `make check-s8-laws` | Check the [validator protocol](docs/PROTOCOL.md), signed cases, client and Wasm. Included in `make check`. |
| `make check-s8 ERRANDC=... INTERP=...` | Use both absolute paths and the S3 SQLite pin. Check votes, recovery, refusals, edits, replay and portable snapshots. |
| `make check-s8-sanitize ERRANDC=... INTERP=...` | Repeat with instrumented CLIs and the system SQLite. |
| `make check-s9-laws` | Build the [role module](docs/ROLES.md), check the interface and compare the guest proofs and client. Included in `make check`. |
| `make check-s9 ERRANDC=... INTERP=...` | Supply both absolute paths. Run the source, store, interpreter, Node and Wasmtime checks. Set `NODE` and `WASMTIME` to absolute paths if absent from PATH. |
| `make check-s9-sanitize ERRANDC=... INTERP=...` | Repeat with instrumented CLIs and the system SQLite. |
| `make check-s10-laws` | Check the [execution laws](test/s10/), client, arithmetic and unchanged S9 module. Included in `make check`. |
| `make check-s10 ERRANDC=... INTERP=...` | Supply both absolute paths. Check the [STARK](docs/STARK.md), refusals, edits, replay and snapshots. |
| `make check-s10-sanitize ERRANDC=... INTERP=...` | Run the same checks with instrumented guest and store binaries and host tests. |
| `make check-s11-laws` | Check the [verifier laws](test/s11/), the client and the unchanged S9 module. Included in `make check`. |
| `make check-s11 ERRANDC=... INTERP=... EVM=...` | Supply the two absolute paths and the local Geth evm tool. Compare [checkpoint and execution verifiers](docs/EVM.md) and measure gas. |
| `make check-s11-sanitize ERRANDC=... INTERP=... EVM=...` | Repeat with instrumented C programs and system SQLite. |
| `make check-s12-laws` | Check the Ligero guest and the S9 role bytes. Included in `make check`. |
| `make check-s12 ERRANDC=...` | Supply an absolute errand-lang compiler path. Check [Ligero](docs/LIGERO.md), both proof formats, edits and portable snapshots. |
| `make check-s12-sanitize ERRANDC=...` | Repeat the guest, host and store checks with instrumented C and system SQLite. |
| `make check-s13` | Run the tool tests, examples and source round trips. Included in `make check`. |
| `make check-s13-sanitize` | Run the CLI and MCP tests under both sanitizers. |
| `make check-s13-tokens` | Optional. Repeat the [token counts](docs/TOKENS.md) with two external reference trees and ttok. |

Keep all kit inputs, including its trap cases. Only `make check-kit`
uses the old compiler under `build/kit/`. For Vigil, any trap fails.
Report the input, expected result and actual result for a mismatch.
Add guest laws in `test/s2/` and refusals with their expected diagnostic
in `test/s2/refuse/` before changing a rule. Use `test/s3/` and
`test/s3/refuse/` for store laws and failures. Keep both gates.
For S4, write the guest laws in `test/s4/` before the definitions in
`lib/s4/`. List positive files in dependency order in the Makefile.
Record each refusal and failing edit with its code and definition in
the corresponding `expect.txt`. Keep the SQLite and kit builds separate.
S5 uses the same order in `test/s5/` and `lib/s5/`. Build the driver
from the S4 helpers and the S5 entry with `make build/s5/driver.lang`.
The entry is `s5Main`. Keep `tools/s4.lang` independently runnable.
For S6, start with `test/s6/` and then write `lib/s6/`. Keep the
client as a separate submission after the edits. The driver combines
the two earlier files with `tools/s6.lang` and runs `s6Main`.
For S7, write the guest laws and refusals in `test/s7/` first.
Use the S6 library in `lib/s7/`. The driver adds `tools/s7.lang`
and runs `s7Main`. Check the client again after replay. Keep the
recovery notice separate from S8 authorization.
For S8, start with `test/s8/` and the failed edits. The guest library
in `lib/s8/` uses S4 through S7. Add `tools/s8.lang` to the earlier
driver files and run `s8Main`. Use the public test vectors only.
Keep private keys out of the checkout.
For S9, start with `test/s9/`, then `lib/s9/`. Run `s9Main` from the
combined driver. Keep the checked packets and host fixtures separate.
Any role interface change needs a new erasure check and a comparison
of the resource bounds with `test/s9/expected.abi`.
For S10, start with `test/s10/`, then `lib/s10/`. Run `s10Main` from
the combined driver. Keep the proof suite fixed on both sides.
Use the [security limits](docs/STARK.md#masking-leakage-and-security-limits)
when reporting proof results.
For S11, start with `test/s11/` and the refusals, then `lib/s11/`.
Run `s11Main` from the combined driver. Preserve the separate
delivery submission to stay within the signature check limit.
Use a new absolute directory for `S11_OUT` to keep generated files.
Keep the proof bytes intact. Test both local chain profiles and
include rejected arguments in the gas checks.
For S12, keep the guest laws and refusals ahead of the changes to
`lib/s12/`. Test store changes in `test/s12/store.c` and the checked
driver. Run `check-s12-guest`, `check-s12-host` and `check-s12-store`
separately for a focused check. Use `build/s10/complete.lang` for
cross-format comparisons. Keep the S11 execution input VST1 only.
For S13, start with a failing [tool test](test/s13/tools.c) or
guest law. Use the public compiler. Keep the check and format paths
under full admission. Compare the role ABI and Wasm after formatting.
Review comments before saving any formatter output.

## Slices

These are milestones in [the plan](docs/PLAN.md). S1 records the
[specification](SPEC.md). S2 covers the kernel and scalar programs.
S3 adds checked transactions. Store identities are local test values.

| Slice | Planned work |
|---|---|
| S1 | Record all 14 decisions. Probe TinyCC, SQLite and the split interval. |
| S2 | Pin the cubical kernel with the ruled interval and reject unsafe programs. |
| S3 | Store checked definitions and update them in transactions. Query types, callers, dependents and matching signatures. |
| S4 | Check cell monads, duals, finite observational quotients and twisted finite monoids. |
| S5 | Check observers, histories, logs, chains, the safety law and receipt transport. |
| S6 | Check questions, May and Must, four-way verdicts, blockers, repairs and information requests. Replay the slot 42 model. |
| S7 | Check service, the optional value premise, recovery and timed diagnosis. Replay the recovery model. |
| S8 | Implement the n-validator protocol specified from the outset, including SLH-DSA votes and checked handoffs. |
| S9 | Produce a Wasm module for the node, the validator and the light client. |
| S10 | Prove executions with a hash-based STARK and FRI. |
| S11 | Emit EVM verifier bytecode for checkpoints and execution proofs. |
| S12 | Verify Ligero over the same trace and audit mixed proof attachments. |
| S13 | Add `langc fmt`, `langc check --json`, `SKILL.md`, `langc mcp` and a token comparison with Python and Rust. |
| S14 | Prepare discovery, pricing and funding files. Offer one paid endpoint and measure usage. |

Support [MavenRain on GitHub Sponsors](https://github.com/sponsors/MavenRain).
