# Working on vigil-lang at S1

The arithmetic sample in [domain](domain/) and the
[S1 probes](probe/CAPABILITY.md) run. Start with
[when to use vigil-lang](README.md#when-to-use-vigil-lang).
Keep [the design](design/DESIGN.md) byte for byte. Use plain English
and ASCII hyphens in the other files.

## Commands at S1

Work from the repository root. Use this checkout's `build/langc`.
A bare `langc` may run a different language. See [PIN](PIN) for
versions and the [kit guide](docs/host/README.md) for background.

| Command | Expected result |
|---|---|
| `make build` | TinyCC builds `build/langc` and `build/fronttool`. |
| `build/langc check examples/entries.lang` | The checker prints `ok`. |
| `build/langc eval examples/entries.lang addPrice 19 23` | The evaluator prints `42`. |
| `build/langc build examples/entries.lang -o build/entries.wasm` | The compiler writes a Wasm module. |
| `node test/run-wasm.mjs build/entries.wasm addPrice 19 23` | The Wasm export prints `42`. |
| `make check` | The kit gate, interval laws and word checks pass. Run it before handoff. |
| `make check-snapshot` | Optional. Supply the pinned SQLite sources as described in the probe. Expect `PASS`. |

Keep the trap cases in the comparison. Report any mismatch with the
input, expected result and actual result. A matching overflow trap
shows why the safety work is still needed. The examples under
`examples/` belong to the kit. The ledger examples in the design
describe future checks.

## Slices

These are milestones in [the plan](docs/PLAN.md). S1 records the
[specification](SPEC.md). Later commands remain planned.

| Slice | Planned work |
|---|---|
| S1 | Record all 14 decisions. Probe TinyCC, SQLite and the split interval. |
| S2 | Pin the cubical kernel with the ruled interval and reject unsafe programs. |
| S3 | Store checked definitions and update them in transactions. Query types, callers, dependents and matching signatures. |
| S4 | Check cell monads, duals, finite observational quotients and twisted finite monoids. |
| S5 | Check observers, histories, logs, the safety law and receipt transport. |
| S6 | Check questions, May and Must, four-way verdicts, blockers, repairs and information requests. Replay the slot 42 model. |
| S7 | Check service, the optional value premise, recovery and timed diagnosis. Replay the recovery model. |
| S8 | Implement the n-validator protocol specified from the outset, including SLH-DSA votes and checked handoffs. |
| S9 | Produce a Wasm module for the node, the validator and the light client. |
| S10 | Prove executions with a hash-based STARK and FRI. |
| S11 | Emit EVM verifier bytecode for checkpoints and execution proofs. |
| S12 | Add Ligero over the same trace. |
| S13 | Add `langc fmt`, `langc check --json`, `SKILL.md`, `langc mcp` and a token comparison with Python and Rust. |
| S14 | Prepare discovery, pricing and funding files. Offer one paid endpoint and measure usage. |

Support [MavenRain on GitHub Sponsors](https://github.com/sponsors/MavenRain).
