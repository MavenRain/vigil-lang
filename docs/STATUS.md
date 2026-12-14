# Vigil status

S1 on 2026-12-14 records [14 decisions](PLAN.md#12-questions-for-s1)
and the [specification](../SPEC.md). The TinyCC Wasm sample still
runs. The node, validator, light client and verifier do not exist yet.

## What works

- The seed checks and evaluates arithmetic examples and emits Wasm.
  Try the [sample](../README.md#try-the-sample).
- [Five guest laws](../probe/interval.lang) check a finite model of
  the split interval, including sort-separated De Morgan expansion,
  a square boundary and directed prefix composition.
- The [SQLite probe](../probe/CAPABILITY.md#12-sqlite-and-portable-snapshots)
  observes a two-row transaction and exports a standalone snapshot.
  Copying the live main file alone lost a committed revision.
- [Validation](VALIDATION.md) gives the results and limits. The frozen
  design links to three external Agda modules. Their relative links
  remain unresolved here by decision.

## What remains

**S2 is the cubical kernel and totality gate.** The kit uses ordinary
equality. It rejects the names `Path` and `hcomp`. It can also compile
a closed addition that traps. Require distinct equality and directed
dimensions, inversion by filling, checked resource bounds and total
results before claiming safety.

The protocol has n validators and a quorum k from the start. Votes
require SLH-DSA and recovery requires checked k-of-n authorization.
The slot 42 case uses four validators and three votes. Neither its
forecast nor the recovery trace has run in Vigil. The first checked
forecast is due in S6. The proofs of protocol safety, service and
continuation coverage remain open.

S3 must implement checked storage and transactions. S4 must check
finite observational quotients and their laws. Execution proofs,
Wasm for all three roles and EVM verification remain planned. Choose
separate hashes after measuring costs. Prices and endpoints wait for
S14. See [the slices](PLAN.md#10-slices).
