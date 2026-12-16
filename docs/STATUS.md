# Vigil status

S7 checks [service, recovery and timed diagnosis](SERVICE.md) on the
[S5 ledger](LEDGER.md). It uses the [S6 forecasts](FORECAST.md),
the TinyCC proof checker, [finite observations](FINITE.md),
bounded scalar execution and the
[SQLite codebase](STORE.md).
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
- The [ledger library](../lib/s5/) derives the observer of a machine
  and proves that ordered append extends a log. A one-bit observer
  detects a nonempty log. The chain requires a suffix, local extension
  and agreement within each admitted execution. A single checkpoint
  gives common agreement. A successful test at a bounded index moves
  through a handoff to every synchronized client.
- The [forecast library](../lib/s6/) checks a total plan for each
  compatible future. It searches for both a hit and a miss. The full
  verdict carries witnesses. Exchange and retry transport the entire
  report. The scalar forecast returns just its headline.
- On the four example futures, securing C guarantees growth. Payment
  needs timely data too. Securing D and the data also suffices.
  The proofs cover every strict subplan and every successful repair.
  The [client](../test/s6/client.lang) checks a joint question,
  refinement at one deadline and partial search results.
- The [service library](../lib/s7/) checks delivery to every client
  under named premises at every slot through the deadline. It checks
  a separate route through the public loss premise. A warning retains
  its slot and reason. A missing sample leaves the audit incomplete.
- The [recovery trace](SERVICE.md#the-four-runs) distinguishes a
  partition at full value from capture at 20 out of 100. With checked
  restoration at slot 2, the old receipt survives. The retained
  request has a receipt by slot 3 while value stays low. At slot 1
  the forecast for slot 3 still has a hit and a miss.
- [Validation](VALIDATION.md) gives the results and limits. The frozen
  design links to three external Agda modules. Their relative links
  remain unresolved here by decision.

## What remains

**S8 covers the validator protocol.** The compiler checks one file
at a time. The store also accepts edits against a checked database.
Large or unresolved computations may be refused. Only Nat, Bool
and Unit have a runtime ABI. A formal proof
of the kernel metatheory and a machine-checked refinement of the
compiler to Wasm remain open.

The protocol has n validators and a quorum k from the start. Votes
require SLH-DSA. Recovery requires checked k-of-n hash authorization.
The only public value parameters are p, q, V and V*.
The slot 42 example fixes four validators and three votes. It assumes
the locking rule and client delivery times. Coverage of real futures
remains an external premise. The recovery model assumes authorization
and synchronized delivery. S8 must check the authority change, the
quorum evidence and retirement of the old authority. There is no
bound on obtaining restoration.

Each new observation still needs its own proof. Execution proofs,
Wasm for all three roles and EVM verification remain planned. Choose
separate hashes after measuring costs. Prices and endpoints wait for
S14. See [the slices](PLAN.md#10-slices).
