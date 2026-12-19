# Vigil status

S13 adds [local source tools](TOOLS.md). Try the [four examples](../SKILL.md)
with `build/langc check --json`. The formatter uses the checked types
to distinguish interval endpoints from numbers. The TinyCC MCP server
accepts one source string per call. The [token comparison](TOKENS.md)
measures a product check and a clip constructor.

S12 checks [Ligero](LIGERO.md) and STARK proofs of the same
execution. The slot 42 forecast uses 92728 bytes in VLG1 and
509376 bytes in VST1. The [comparison](LIGERO.md#costs-and-limits)
also covers checker replay, the node, the light client and their
joint decision. These are prototype measurements.

S11 emits [EVM and Wasm verifiers](EVM.md) for checkpoints and
VST1 executions. The checks use local Sepolia and Adiri fixtures.
The 164-byte checkpoint fits both local gas budgets. At full
calldata price every proof size exceeds the Sepolia cap. The
largest also exceeds the Adiri batch budget. See the
[gas bounds](EVM.md#worst-cases-by-trace-size) and
[measured calls](VALIDATION.md#local-measurements).

S10 checks [bounded execution proofs](STARK.md) from guest source
and stored definitions. It uses a hash-based STARK with binary FRI.

S9 emits [one local wasm32 module](ROLES.md) for the node, validator
and light client. S8 checks [votes, agreement and recovery](PROTOCOL.md).
It uses the [ledger](LEDGER.md), [forecasts](FORECAST.md) and
[service proofs](SERVICE.md), the TinyCC proof checker,
[finite observations](FINITE.md), bounded scalar execution and
the [SQLite codebase](STORE.md).
It follows the [14 decisions](PLAN.md#12-questions-for-s1) and the
[specification](../SPEC.md).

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
- [Validator rules](../lib/s8/quorum.lang) require a positive quorum
  through the board size, with at most 32 positions. The verifier
  checks SLH-DSA-SHA2-128s signatures on a candidate, its entire
  bounded prefix and the active roster. The [agreement proof](../lib/s8/safety.lang)
  uses an honest intersection and a lock. The service theorem uses
  the number of eligible responders throughout the inclusive window.
- The [signed restart](../test/s8/queued.lang) checks two separate
  recovery endorsements out of three. The anchor extends every
  frozen view. Installation changes the authority, advances the
  epoch and excludes prior votes. The signed payment after recovery
  reaches every client by slot 3.
- The [role module](ROLES.md) checks the active frame, deliveries
  and lock inputs. The light client rechecks the certificates and
  returns receipt positions. The forecast preserves hit and miss
  sets. The audit reports technical and price conditions separately.
  Every entry checks a host veto and has a path to its full result.
  The store can compare the module with freshly audited definitions.
- The [execution trace](STARK.md#the-machine) covers all five roles
  and replay of checked decisions. A joint proof shares its hidden
  inputs between the node and the light client. The first slot 42
  forecast used 2126 active rows and a 509376-byte proof. The store
  checks both proof formats in edits, audits and portable snapshots.
- The checkpoint verifier returns the light client's receipt code
  for one pinned phase. The execution verifier checks a full proof
  and public openings for one program and statement. Source and
  audited storage must produce identical artifacts. Both targets
  have a bounded rejection path.
- [Validation](VALIDATION.md) gives the results and limits. The frozen
  design links to three external Agda modules. Their relative links
  remain unresolved here by decision.

## What remains

The execution verifier still checks the program and primitive
observations. There is no proof of kernel execution. S10 masks the
trace and FRI queries. S12 masks the encoded lanes and three
responses. Privacy simulation and analysis of soundness against
quantum adversaries remain open for both.

The S9 module selects from signed examples checked at admission.
New signature bytes require a new check. The host supplies a
trusted snapshot, delivery times and durable lock state. There
is no live network or signing service.

The compiler checks one file
at a time. The store also accepts edits against a checked database.
Large or unresolved computations may be refused. Only Nat, Bool
and Unit have a runtime ABI. A formal proof
of the kernel metatheory and a machine-checked refinement of the
compiler to Wasm and EVM remain open.

The [protocol premises](PROTOCOL.md) include trusted enrollment,
key security, honest locks, consistent round assignment, application
validity, fair scheduling, delivery and durable state. The current
wire format binds up to 64 Boolean blocks. The slot 42 model fixes
four validators and three votes. Its coverage of real continuations
and its client delivery times remain assumptions. The optional
loss premise uses only p, q, V and V*. Neither a warning nor a
forecast establishes a missed deadline. There is no bound on
obtaining restoration.

Each new observation still needs its own proof.
The MCP tools check standalone files. They expose no database or
network operations. Prices and endpoints wait for S14.
See [the slices](PLAN.md#10-slices).
