# Vigil status

S4 adds [finite observations](FINITE.md) to the TinyCC proof checker,
bounded scalar execution and [SQLite codebase](STORE.md).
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
- The [store](STORE.md) resolves names across namespaces. It checks
  each edit and its dependents together. It replays conversion checks,
  reruns affected tests and proofs, and rebuilds scalar bounds. Query a
  type, callers, dependents or a matching signature. Renaming changes
  no callers. A snapshot includes committed WAL pages. A fresh reader
  checks the result against the selected transaction.
- The [guest library](../lib/s4/) proves the free cell and dual laws.
  A finite observer carries its domain, actions, bound, encoding and
  quotient proofs. A fixed four-world question gives 16 distinct masks.
  The observer respects exchange and retry. Twisted products preserve
  order on the left and reverse it on the right.
- [Validation](VALIDATION.md) gives the results and limits. The frozen
  design links to three external Agda modules. Their relative links
  remain unresolved here by decision.

## What remains

**S5 covers logs, chains, safety and receipts.** The compiler checks one file at a
time. The store also accepts edits against a checked database.
Large or unresolved computations may be refused. Only Nat, Bool
and Unit have a runtime ABI. A formal proof
of the kernel metatheory and a machine-checked refinement of the
compiler to Wasm remain open.

The protocol has n validators and a quorum k from the start. Votes
require SLH-DSA. Recovery requires checked k-of-n hash authorization.
The only public value parameters are p, q, V and V*.
The slot 42 case uses four validators and three votes. Neither its
forecast nor the recovery trace has run in Vigil. The first checked
forecast is due in S6. The proofs of protocol safety, service and
continuation coverage remain open.

Each new observation still needs its own proof. Execution proofs,
Wasm for all three roles and EVM verification remain planned. Choose
separate hashes after measuring costs. Prices and endpoints wait for
S14. See [the slices](PLAN.md#10-slices).
