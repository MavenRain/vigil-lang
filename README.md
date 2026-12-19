# vigil-lang

Receipt x is due by slot 42. Validators A and B are available. C has
scheduled downtime. D is unresolved. Can the payment still miss the
deadline, and what is the smallest change that prevents it?

The [design](design/DESIGN.md) answers from one ledger. Keeping C
available guarantees a block. For the payment, timely delivery of x is
also needed. Securing D instead of C is the other minimal repair. The
forecast never gets the authority to finalize anything.

**S13 compiler tools.** Start with the [four examples](SKILL.md).
Run `build/langc check --json examples/skill/g1.lang` to see a
checked threshold and its law. The [tool guide](docs/TOOLS.md)
covers canonical formatting, diagnostics and local MCP calls.

**S12 Ligero.** [Compare two proofs of the slot 42 forecast](docs/LIGERO.md).
The store can keep both formats in one portable snapshot. The
Ligero prototype has no established security level.

**S11 local verification.** [Check a checkpoint or execution proof](docs/EVM.md)
with the same verifier on Wasm and the EVM. The checks measure gas
locally. Some arguments exceed the transaction limits.

**S10 execution proofs.** [Prove the slot 42 answer](docs/STARK.md)
from checked source or a stored program. The same arithmetic trace
covers ledger decisions, diagnosis and checker replay. A node and
light client can share four hidden deliveries. A proof does not
establish model coverage, host honesty or actual delivery. Security
claims about privacy and quantum adversaries remain open.

**S9 local roles.** [One Wasm module](docs/ROLES.md) checks a
proposal, a validator request and a light client's receipts. It
also reports which futures allow a payment and where a service
condition failed. Run `make check-s9-laws` to build it. The signed
packets are fixed at admission. The host must supply trusted state.

**S8 validator protocol.** The [signed example](docs/PROTOCOL.md)
checks three distinct SLH-DSA votes out of four. The agreement proof
works for a bounded validator set under explicit fault and locking
assumptions. A separate recovery quorum signs the checkpoint and
successor. Replaying an old vote cannot authorize the change.

**S7 service and recovery.** The [recovery trace](docs/SERVICE.md)
checks why a payment can miss its deadline at full value. A network
partition and a capture give different warnings. After a checked
restart at slot 2, every client has the retained payment by slot 3.
The value stays at 20 out of 100. The forecast assumes that service
continues from the restart.

**S6 forecasts.** The [slot 42 example](docs/FORECAST.md) checks
both minimal repairs. Each guarantee includes a compatible future and
a proof for every such future. A request for help can be refused.
Contradictory evidence gives a conflict even with all three levers.
The [ledger library](docs/LEDGER.md) checks
agreement at shared positions and moves a receipt through a common
checkpoint. It keeps the original index even when a later block
also passes the test.
The [finite library](docs/FINITE.md)
checks how a history can answer a fixed question with bounded state.
For the four possible futures, single facts reach all 16 masks.
Asking about one world can distinguish any two different masks.
The [SQLite store](docs/STORE.md) checks
edits, tests, contracts and proofs in one transaction. It can export
a single file and check it against the live database.
TinyCC builds the cubical checker.
For scalar entries it also checks a resource bound, evaluates the
program and emits Wasm. Live networking remains open.
The [specification](SPEC.md) starts with a protocol for n validators
and a quorum of k. Slot 42 is the case n = 4 and k = 3.

vigil-lang will be the language of a blockchain whose clients can
explain the next step. The [plan](docs/PLAN.md) requires the compiler
to reject every program that could fail at run time. It calls for a
single file of checked definitions, a Wasm module, EVM verifier
bytecode and post-quantum zero-knowledge proofs of executions without
lattice assumptions.

## When to use vigil-lang

| Task | Use | Example |
|---|---|---|
| Check a path or run a bounded program | This checkout | Compare `addPrice` in the evaluator and Wasm. |
| Locate a failed proof | [Structured checks](docs/TOOLS.md#reading-a-check-result) | See how many declarations checked before the failed endpoint. |
| Check or format a snippet in an editor | [Local MCP tools](docs/TOOLS.md#mcp-on-stdio) | Pass a source string to `check_json` or `fmt`. |
| Check that a receipt survives a handoff | [Ledger example](docs/LEDGER.md) | Transfer a receipt from a two-block log through a checkpoint to a four-block log. |
| Ask what can stop the next confirmation | [Forecast example](docs/FORECAST.md) | Check which futures allow a receipt and which commitments suffice in all of them. |
| Diagnose a missed deadline | [Recovery trace](docs/SERVICE.md) | Check the slot and failed premise. Test what delivery requires after a restart. |
| Check which keys authorize a block or restart | [Protocol example](docs/PROTOCOL.md) | Verify votes and a separate recovery quorum against their ordered rosters. |
| Call three roles on one instance | [Wasm roles](docs/ROLES.md) | Check a handoff, the first successor payment and both receipt positions. |
| Verify a proof on both targets | [Local verifiers](docs/EVM.md) | Check the slot 42 result and measure the gas for a malformed argument. |
| Compare two execution proofs | [Ligero and STARK](docs/LIGERO.md) | Prove the same forecast and audit both attachments in one store. |
| Automate files, processes or HTTP today | errand-lang | Run a check and collect diagnostics. |

## Try the sample

From the repository root, use the tools in [PIN](PIN). The existing
test scripts also use ripgrep and awk.

```text
make build
build/langc check test/s2/design.lang
build/langc check examples/entries.lang
build/langc abi examples/entries.lang
build/langc eval examples/entries.lang addPrice 19 23
build/langc build examples/entries.lang -o build/entries.wasm
wasm-interp build/entries.wasm -r addPrice -a i64:19 -a i64:23
make check
```

The checker prints `ok`. The evaluator prints `42`. The interpreter
reports `i64:42, i64:0`. The sum of two unsigned input words needs
up to 65 bits. The export always returns two words, low word first.
Try `build/langc eval test/s2/wide.lang bad` to see the exact result
`18446744073709551616` for the original overflow example.

To try the four-world observation, run these commands.

```text
make check-s4-laws
build/langc eval build/s4/suite.lang maskAt 1 0 1 0 1 0
```

The first four arguments give a mask. The last two select world
`10`. The answer is the third bit, `1`.

To see the original receipt index after the handoff, run these commands.

```text
make check-s5-laws
build/langc eval build/s5/suite.lang movedIndex
```

The result is `1`. The example uses zero-based indices.

To ask the payment question with all four futures open, try this.

```text
make check-s6-laws
build/langc eval build/s6/suite.lang forecast42 1 1 1 1 0 0 0 1
build/langc eval build/s6/suite.lang forecast42 1 1 1 1 1 0 1 1
```

The first call leaves the plan idle. The answer is `3` (mixed).
The second secures C and the data. The answer is `1` (certain).
The last bit selects payment. Set it to zero for growth.
The [guest proofs](test/s6/) check the reasons behind the numbers.

Try the same low quote and two different futures.

```text
make check-s7-laws
build/langc eval build/s7/library.lang priceBand 1 5 20 100
build/langc eval build/s7/library.lang receiptSeen 1 0 3
build/langc eval build/s7/library.lang receiptSeen 1 1 3
```

The results are 1 for Low, 0 for no receipt under continuing capture
and 1 for the receipt after the assumed restart. The two leading
bits name a [run](docs/SERVICE.md#the-four-runs).

To check the signed vote, a damaged signature and the handoff, run

```text
make check-s8-laws
build/langc eval build/s8/suite.lang test_admit
build/langc eval build/s8/suite.lang test_damaged
build/langc eval build/s8/suite.lang test_handoff
```

All three return 1. The middle test checks rejection.

## Files

- [AGENTS.md](AGENTS.md) lists working commands and planned slices.
- [SKILL.md](SKILL.md) introduces four complete programs, from a cutoff to a dependent path.
- [Token counts](docs/TOKENS.md) compare two bounded tasks with Python and Rust.
- [The plan](docs/PLAN.md) records requirements and the 14 S1 decisions.
- [The kernel](docs/KERNEL.md) explains how to write and check paths.
- [Entry safety](docs/SAFETY.md) gives bounds, the ABI and refusal rules.
- [The store](docs/STORE.md) shows how to update and query definitions.
- [Finite observations](docs/FINITE.md) explains the laws for a new window.
- [Ledger laws](docs/LEDGER.md) covers observers, logs, safety and receipts.
- [Forecasts](docs/FORECAST.md) covers evidence, questions and repairs.
- [Service](docs/SERVICE.md) covers deadlines, warnings and restart.
- [Protocol](docs/PROTOCOL.md) covers signed votes, agreement and recovery.
- [Wasm roles](docs/ROLES.md) gives the five calls, guard contract and bounds.
- [Execution proofs](docs/STARK.md) gives the relation, proof format and measurements.
- [Ligero](docs/LIGERO.md) gives the second format, shared trace and measured costs.
- [The design](design/DESIGN.md) gives the meaning, the interface and
  the three laws. The three Cubical Agda modules stay external, so
  the design's relative links to them do not resolve here.
- [The host probe](probe/CAPABILITY.md) gives commands, measured limits
  and a SQLite snapshot experiment.
- [The kit guide](docs/host/README.md), [type formers](formers/FORMERS.md)
  and [Wasm support](formers/tcc-wasm.md) describe the starting kit.
- [Status](docs/STATUS.md) and [validation](docs/VALIDATION.md) record
  what works and what the tests cover.

## License

[MIT](LICENSE-MIT) OR [Apache-2.0](LICENSE-APACHE).
