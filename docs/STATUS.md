# Vigil status

S2 implements a TinyCC proof checker and bounded scalar execution.
It follows the [14 decisions](PLAN.md#12-questions-for-s1) and the
[specification](../SPEC.md). The node, validator, light client and
execution verifier do not exist yet.

## What works

- The [kernel](KERNEL.md) checks dependent terms and computational
  paths. It separates equality and directed dimensions, checks face
  intersections and computes composition, transport, Glue, univalence
  and local truncation. The [guest proofs](../test/s2/) include both
  inverse laws for univalence.
- Every scalar export gets a [resource bound](SAFETY.md) before
  evaluation or emission. Try the [sample](../README.md#try-the-sample).
  The original closed overflow now returns 2^64 exactly.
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

**S3 is the checked store.** The public compiler currently checks
one source file at a time. Large or unresolved computations may be
refused. Only Nat, Bool and Unit have a runtime ABI. A formal proof
of the kernel metatheory and a machine-checked refinement of the
compiler to Wasm remain open.

The protocol has n validators and a quorum k from the start. Votes
require SLH-DSA and recovery requires checked k-of-n authorization.
The slot 42 case uses four validators and three votes. Neither its
forecast nor the recovery trace has run in Vigil. The first checked
forecast is due in S6. The proofs of protocol safety, service and
continuation coverage remain open.

S3 must check reuse and transactions. S4 must check
finite observational quotients and their laws. Execution proofs,
Wasm for all three roles and EVM verification remain planned. Choose
separate hashes after measuring costs. Prices and endpoints wait for
S14. See [the slices](PLAN.md#10-slices).
