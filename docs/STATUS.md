# vigil-lang status

S0 supplies the TinyCC Wasm kit, the [domain design](../design/DESIGN.md)
and the [language plan](PLAN.md). Only the arithmetic sample in
[domain](../domain/) runs today. Try the [sample commands](../README.md#try-the-sample).

## What works

- The front end in `src/front/` parses, checks and evaluates the kit
  examples. It lowers eligible entries to a first-order representation.
- `src/wasm.c` writes Wasm modules. The Node runner calls their exports.
  [Validation](VALIDATION.md) records the comparison with the evaluator.

## Limits and next steps

The kit accepts programs that can trap on overflow. The compiler still
needs the safety checks in the plan. A callable module also leaves the
Wasm executable entry and resource limits open.

The ledger, the validators, the consensus rules and the proof systems do
not exist yet. The three questions of the design have no checked answer.
What has finalized, what could stop the next confirmation and what
would restore it are all open. The slot 42 example is text only. Its
Cubical Agda modules, Progress, NextBlock and RecoveryTrace, are not in
this repository.

The cubical kernel, finite observational quotients, checked database,
proof replay and execution provers are future work. The EVM verifier
bytecode and the Ligero prover are future work too. The first checked
verdict on a forecast is planned for S6.

S1 starts with the [questions in section 12](PLAN.md#12-questions-for-s1),
including the roles of twisted and equality dimensions in the interval.
It fills [SPEC.md](../SPEC.md) and records [host probes](../probe/CAPABILITY.md).
Both files are templates at S0.
