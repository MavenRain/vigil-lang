# vigil-lang plan

A vigil-lang client should answer three questions from one ledger. What
has finalized? What could stop the next confirmation? What would be
sufficient to restore it? Start with the
[slot 42 example](../design/DESIGN.md#a-blockchain-that-can-explain-its-next-step).
A fresh checker must return the same blockers and the same two minimal
repairs. It must refuse a forecast that claims to finalize a block.

**S1 sets the scope. S2 checks proofs and scalar entries. S3 checks edits.**
**S4 checks finite observations. S5 checks logs and receipts.**
**S6 checks forecasts and repairs. S7 checks service and recovery.**
**S8 checks signatures, quorum agreement and authority changes.**
**S9 emits [one Wasm module for three local roles](ROLES.md).**
**S10 checks [execution proofs with STARK and FRI](STARK.md).**
**S11 emits [local EVM and Wasm verifiers](EVM.md).**
**S12 checks [Ligero over the S10 trace](LIGERO.md).**
[Status](STATUS.md) and [validation](VALIDATION.md) describe them.
Sections 2 and 12 record decisions. The remaining implementation
plans are proposals unless marked USER. The S numbers track
vigil-lang work. P, N and T name the design modules Progress, NextBlock
and RecoveryTrace. A number after the letter is a line of that module.
The three modules are not in this repository (question 3).

## 1. Requirements and fixed choices

| ID | Requirement | Source |
|---|---|---|
| R1 | Refuse to compile any program that could cause a run-time error. | USER |
| R2 | Use TinyCC as the host compiler. | USER |
| R3 | Admit only first-class finite observational quotients of cell monads and their duals as type formers. Keep a univalent cubical architecture with Glue, computational paths, local truncation, twisted intervals as the computational interval and twisted finite monoids for bidirectional observation. | USER |
| R4 | Admit only the base types and operations needed to implement the blockchain in the design. | USER |
| R5 | Compile to the targets chosen by multiple choice: a Wasm module and EVM verifier bytecode. | USER |
| R6 | Make every execution zero-knowledge provable with post-quantum security and no lattice assumption. | USER |
| R7 | Keep typed, resolved and checked definitions in one portable file, as in Unison. Identify them by hash. Names are metadata. Rename in constant time with respect to callers. Text is input. | USER |
| R8 | Update in one checked transaction. Reuse typing for unchanged types. Require all affected tests, contracts and proofs to pass. Give precise diagnostics and queries. | USER |
| R9 | Make scripting in the language attractive to agents. Provide tools, graded examples, discovery, prices, funding information and measurements. | USER |

**USER decisions, 2026-12-14.** The name is `vigil-lang`. The targets
are a Wasm module and EVM verifier bytecode. Native C11 and a RISC-V
rv32im image were offered and not selected. Use a hash-based STARK with
FRI first and Ligero (MPC-in-the-head) second over the same execution
trace. Publish one signed-off public seed commit under
`MavenRain/vigil-lang` and enable the Sponsor button. That approval
ends with the seed.

## 2. Readings for S1

The 2026-12-14 rulings in [section 12](#12-questions-for-s1) govern
this plan. [SPEC.md](../SPEC.md) gives the resulting obligations.
[Basis for the measurements](../probe/CAPABILITY.md) describes the
host, interval and database probes.

### 2.1 Interval

Use equality dimensions for computational paths and twisted pairs
for directed steps (Q1). Equality dimensions have 0, 1, names, meet
and join, with no primitive negation. Invert a path by filling a
square. For a path from x to y, put that path on the left, x along
the bottom and x along the right. The top goes from y to x. Use this
construction where the Agda proofs reverse equality paths (P152-156,
N163-168). Because equality expressions without negation are monotone,
S2 must supply bidirectional transport (`0 -> 1` and `1 -> 0` with a
constancy face `phi`, or directional coercion `coe r -> s` reducing
strictly when `r = s`) and bidirectional homogeneous composition
(`0 -> 1` and `1 -> 0`, or `hcom r -> s`) so dependent functions,
`PathP`, `Glue` and univalence compute without equality negation.

Prefix consumption (P85-90) and log extension (P142-143) are directed.
For a pair of coordinates, use the operations below.

```text
zero               = (0, 1)
one                = (1, 0)
rev (p,n)          = (n,p)
meet (p,n) (q,m)   = (meet p q, join n m)
join (p,n) (q,m)   = (join p q, meet n m)
```

Substitute the pair together. Reversing twice restores it. There is
no complement law. A label swap never licenses undoing a confirmation.
The [finite probe](../probe/interval.lang) checks endpoints, reversal,
sort-separated De Morgan expansion, a square boundary and prefix
composition. The seed reports `NAME_UNKNOWN` for `Path` and `hcomp`.
The [S2 kernel](KERNEL.md) checks actual composition, transport and
Glue under substitution. The [directed laws](../test/s2/directed.lang)
bind both coordinates together and mix them with equality faces.

### 2.2 Scope

Keep the section 3 limit. Naturals and lists are base data. Require
a finite observational quotient for each user-defined former. The
modules stay external. See [validation](VALIDATION.md) for their hashes.

Begin with n validators and a quorum k. Count distinct eligible votes
with SLH-DSA signatures. Use the slot 42 instance to check n = 4 and
k = 3. Derive safety and service under explicit protocol assumptions.
Check the hash-based k-of-n authorization in Vigil as well as the
checkpoint extension and post-restart service proofs (P216-226,
P330-344, T103-106).

The kit can trap. S2 must reject unsafe programs. A forecast remains
conditional on the compatible domain. Neither a value observation nor
a forecast can certify a block. The optional economy uses public
model parameters only. The proof trace covers transitions, diagnosis
and checker replay. A portable SQLite file must include committed WAL
data. The raw main file alone failed this test.

R8 contracts specify definitions. The selected EVM target is a verifier.
No general smart contract facility follows from either requirement.

## 3. Minimum base types and operations (R4)

| Item | Design use | First slice |
|---|---|---|
| `Path`, `PathP`, path abstraction and application | P27-28, P52-56, N399-407 | S2 |
| Bidirectional composition (`hcomp` / `hcom`) and transport (`transp` with constancy face / `coe`) | P152-156, P203-212, N163-175, N628-631 | S2 |
| Equality path inversion by filling | P154-156, N163-168 | S2, by Q1 |
| Two universe levels and large elimination | P37, P48-50, P117-123, P257 | S2 |
| Dependent functions and dependent pairs | P32, P37-38, P42, P79-80 | S2 |
| Empty, Unit and Bool with case analysis | P29, P40-50, N30-38 | S2 |
| Natural numbers with recursion, `+`, `*`, `<=` and `<` | P30, P115-129, P255, P265, T132 | S2 |
| Lists with append and its laws | P31, P58-68 | S4 |
| Records with copattern equations for their projections (Log, Chain, Handoff) | P131-136, P158-171, P216-226, N314-329, T94-100 | S5 |
| Service and Economy with the same record rules | P257-299 | S7 |
| Finite enumerations (Answer, Client, Run, Notice, Limit) | P535-536, N234-235, T27-31, T207-208 | S4 |
| Closed tagged sums and indexed families (Event, Verdict, Dec, Gap, Either) | P467-475, P606-608, N237-239, N583-585 | S6 |
| Decision procedures and exhaustive search on a finite domain | P477-596 | S6 |
| One higher inductive type (Evidence: none, add, swap, retry) | N190-201 | S6 |

The design uses no Glue, no univalence, no truncation, no meet and no
join. R3 keeps them in the architecture. S2 supplies independent
[guest checks](VALIDATION.md) for each one. No design definition
depends on them.

The design has no hash, signature, network message, clock, string,
ratio type or floating-point number. The ratio `p/q` is two naturals
compared by multiplication (P264-268). The signature and recovery
checks in Q7 and Q9 are protocol requirements. They do not enlarge
this table.

## 4. Type formers (R3)

[SPEC sections 3 and 4](../SPEC.md#3-type-formers) place each form
in the proof structure or the limited base. At the surface, require
a derivation of each user-defined former through the
allowed formers or leave the form open. The
[kit catalogue](../formers/FORMERS.md) grants no exceptions.

S4 checks the [guest library](FINITE.md) in the kernel and store.
It derives lists and the five enumerations in section 3 from the S2
base. Each quotient fixes its window before comparing states.

- `Observer E A = List E -> A` (P79-80) observes the free monoid on
  events. `after` (P85-86) is the action of a consumed prefix. The
  free action pairs a history with a payload. Both units and
  associativity hold for ordered append and for substitution.
- S5 [derives a ledger observation](LEDGER.md) at one bit. It checks
  the dual action under all prefixes. Functions and dependent pairs
  implement the record fields and copattern equations. Heights and
  histories stay unbounded. The quotient grants no full log operation.
- `Outlook` (P374-390) and the continuations of a history are the dual
  side. The cofree observer satisfies both counits and coassociativity.
  A two-state instance checks compatibility under every prefix.
  S6 [checks separate windows](FORECAST.md#fixed-observations) for
  secured conditions and for requests with either reply.
- The four-bit table (N118-145) with `SameFuture` (N157-175) is the
  first finite observational quotient. Single facts reach all 16
  masks. A world separates any two distinct masks. This covers only
  the four futures of the slot 42 question.
- The observer of `Evidence` (N190-201) respects exchange and retry
  on histories and their codes. S6 checks the [eliminator](KERNEL.md#evidence)
  and transports the [full report](../lib/s6/evidence.lang) along
  both paths. A code can answer membership. It cannot name the source.
- S7 checks [bounded positions and recovery observations](SERVICE.md#fixed-observations).
  The service records use functions and dependent pairs. Search keeps
  the indexed evidence. The small first-window report alone cannot
  identify the future run or prove a deadline miss.
- S8 checks [four fixed observations](PROTOCOL.md#fixed-observations)
  for positions, counts, ballot choices and check requests. They use
  the stationary dual. The full signatures remain separate.
- S9 checks [tallies, phase, two world sets and two samples](ROLES.md#checked-observations-and-erasure).
  The domain, representative and finite bound belong to each
  observation. The full certificates and reasons remain available
  when checking the projection to a word.
- S10 checks [an execution channel and a replay record](STARK.md#the-machine).
- S12 checks [four lane labels](LIGERO.md#guest-and-host-responsibilities)
  with the stationary dual and a fixed two-bit observation.

Pass the signature, observer, finite image and its evidence together
as a first-class value. For each quotient require a bound and an
encoding of the reachable classes. Prove that related inputs stay
related under every operation and that every permitted observation
factors through the class map. Never infer equality of full ledgers
from equality under a smaller observer.

For a finite monoid `M`, S4 derives `Tw M = M x M^op`. A pair supplies the
consumed prefix and the continuation around a history summary `x`.

```text
(a,b) * (c,d) = (a*c,d*b)
(a,b) . x     = a*x*b
x ~ y         iff o(a*x*b) = o(a*y*b) for all a,b in M
```

The design law `after u o v = o (u ++ v)` (P85-86) is the prefix half.
The [twisted action](../lib/s4/twist.lang) checks the unit, composition,
reversal of products, involution and closure under both contexts.
Reset and flip expose the order. Swap grants no rollback.

## 5. Safety (R1)

- **Programs.** Every program is total. Recursion is structural or has
  a checked measure. Every match is complete. The base has no division.
- **Numbers.** Naturals do not overflow in the language. A target word
  needs a bound proof or a wide representation. The isolated kit still
  traps on overflow. The public compiler proves bounds through 256 bits.
- **Search.** `classify` (P492-502) needs an explicit finite domain.
  The design gives an unfinished search no verdict. A time limit is not
  an answer.
- **Node boundary.** A malformed message, a missing vote and a late
  delivery are events. Decoding returns a sum. Each entry point has a
  static bound on memory and steps.
- **Wasm.** No `unreachable`, no out-of-bounds access and no trap in
  emitted code.
- **EVM.** A rejected proof is the answer `false`. It is not an error.
  Require enough gas for a worst-case bound on capped inputs and work
  (Q12).

S2 uses [checked scalar graphs](SAFETY.md) with a fixed word ABI.
The checker eliminates closed recursion and recognizes a proved
translation fold. It refuses a residual loop or an unsupported
operation. Every future extension needs a total lowering and a bound.

S5 proves locality and requires chronological histories, local
extension and agreement in one admitted world. A handoff preserves
receipts after synchronization. [S8](PROTOCOL.md) supplies the signed
evidence for the example. It proves agreement under durable locks
and a strict fault bound. Service uses the actual quorum shortfall
and conditional scheduling and delivery. Trusted enrollment, physical
faults and coverage of real continuations remain assumptions.

## 6. Database and transactions (R7, R8)

Keep one SQLite file. It holds definitions by hash, each with its
resolved syntax tree and stored type. It holds names by namespace,
dependency edges, tests, contracts and proofs.

- A hash covers the syntax tree with every reference replaced by the
  hash of its target and every inferred type resolved.
- A definition at a hash never changes. A rename updates one name row.
- An update adds a definition and repoints its name in one transaction.
  Reuse typing only after replaying conversion with the new bodies.
  Rehash dependents. A changed type or inferred head requires a fresh
  check of every affected dependent. Rerun affected tests, contracts
  and proofs. Check scalar bounds before commit.
- A reader sees the state before the transaction or the state after
  it.
- A failure names the exact definition, contract or type constraint.
  It gives a stable identifier for more detail on demand.
- Queries return callers, types, dependents and definitions with a
  matching signature.

The [S3 store](STORE.md) implements this plan. Its test identities
remain local. It exports committed WAL pages in a single file and
checks that file independently (Q11). S10 includes full execution
proofs in this check when the user attaches them.
S5 checks changes to a payment test, its receipt index and the
transport proof. A change to either end of the handoff must still
pass its callers, contracts and proofs.

## 7. Targets (R2, R5)

TinyCC builds `langc`. The selected targets are these.

- **Wasm module.** One module with explicit host imports serves the node,
  validator and light client on Node, wasmtime and browsers (Q13).
  [S9](ROLES.md) specializes the signed instances at admission.
  It checks the exact role interfaces, a single guard call per
  entry and the paths that justify erasure. Real embedding still
  needs trusted state, durable locks and delivery.
- **EVM verifier bytecode.** [S11](EVM.md) emits a checkpoint or
  execution verifier and its Wasm counterpart from the same checked
  definition. It measures the runtime bytecode on local Sepolia and
  Adiri fixtures. The [gas bound](EVM.md#gas-accounting) includes
  malformed inputs. The caller must check the chain limits too.

Not selected: native C11 in the TinyCC profile, and a RISC-V rv32im
image.

## 8. Execution proofs (R6)

[S10](STARK.md) uses one arithmetic trace for ledger transitions,
client diagnosis and checker replay. It checks a hash-based STARK
with masked columns and a separate FRI mask. The relation binds
the checked graph, public inputs and return values. A joint decision
uses the same hidden deliveries for the node and light client.
Checker replay retests primitive observations before tracing the
guest step. External coverage and host honesty remain assumptions.

The [first slot 42 comparison](STARK.md#hash-choice-and-first-measurement)
measured all six assignments of the three candidates. Q10 fixes
SHA3-256 for the checked program, SHA-256 for trace commitments
and Keccak-256 for the verifier transcript and FRI commitments.
The parties agree on each shared digest. Keep the requirement for
zero knowledge and post-quantum soundness without lattice assumptions.
The [remaining analysis](STARK.md#masking-leakage-and-security-limits)
is needed before making either claim. S11 keeps the VST1 proof
intact and authenticates additional public column openings.
[S12](LIGERO.md) uses the same checked program, trace and public
statement. It checks three masked responses over one column tree.
The store verifies VST1 and VLG1 attachments together. The
[measurements](LIGERO.md#costs-and-limits) cover the same five
claims. Neither proof system has an established security level here.

## 9. Agent adoption, discovery and funding (R9)

| Item | State at S13 |
|---|---|
| One canonical form per operation and `langc fmt` | [Canonical source](TOOLS.md#canonical-source) |
| `langc check --json` with fix hints and counts (parsed, typed, laws discharged) | [Structured checks](TOOLS.md#reading-a-check-result) |
| `SKILL.md` with `name` and `description` frontmatter and 3 to 5 graded examples | [Four examples](../SKILL.md) |
| `langc mcp`, an MCP server written in TinyCC | [Three local tools](TOOLS.md#mcp-on-stdio) |
| `AGENTS.md` and the README table of when to use the language | Present |
| Token comparison with Python and Rust | [Two measured tasks](TOKENS.md) |
| MCP registry entry, OpenAPI description, price in the 402 response | Planned, S14 |
| `llms.txt`, `FUNDING.yml`, `funding.json` and funding files | Planned, S14. The Sponsor button is on. |
| One paid endpoint (x402), USD 0.01 to 0.20 per use | Planned, S14 (provisional, Q14) |
| Escrowed milestones on an agent funding service | Later. GitHub Sponsors stays the main path. |
| Measured agent traffic and payments | Planned, S14, before any larger campaign |

## 10. Slices

| Slice | Work |
|---|---|
| S1 | All 14 rulings, SPEC, TinyCC, SQLite and interval probes. |
| S2 | Implemented for the [kernel](KERNEL.md) and [bounded scalar entries](SAFETY.md). |
| S3 | Implemented for the [checked codebase](STORE.md), transactions, queries and portable snapshots. |
| S4 | Implemented for [cells, duals, finite observational quotients and twisted finite monoids](FINITE.md). |
| S5 | Implemented for [observers, histories, logs, chains, the safety law and receipt transport](LEDGER.md) (P79-226). |
| S6 | Implemented for [questions, outlooks, May and Must, four verdicts, blockers, repairs and information requests](FORECAST.md) (P353-547). Checks the slot 42 example (N) under its stated assumptions. |
| S7 | Implemented for [conditional service, the optional loss premise, restart and timed diagnosis](SERVICE.md) (P238-344, P563-632). Checks the recovery model (T) on the ledger. |
| S8 | Implemented the [bounded n-validator protocol](PROTOCOL.md) with SLH-DSA certificates, conditional agreement and service, and a separate checked recovery quorum (Q4, Q7, Q9). |
| S9 | Implemented [one local wasm32 module](ROLES.md) for the node, validator and light client, with a checked host boundary, forecast and audit (Q13). |
| S10 | Implemented [bounded execution proofs](STARK.md) with a hash-based STARK and FRI. The security analysis remains open. |
| S11 | Implemented [local EVM and Wasm verifiers](EVM.md) for checkpoints and execution proofs. Measured gas and checked the chain limits. |
| S12 | Implemented [Ligero](LIGERO.md) on the same trace, compared both proof systems and checked mixed attachments. Security analysis remains open. |
| S13 | Implemented [formatting, JSON and MCP](TOOLS.md), [graded examples](../SKILL.md) and a [token comparison](TOKENS.md). |
| S14 | Discovery, pricing and funding files. One paid endpoint. Traffic measurement. |

## 11. Risks and release checks

- **Interval.** Keep checking substitution and filling for each new
  type. S2 checks open terms and boundaries. A formal proof of
  normalization and stability for the implementation remains open.
- **R3 and R4.** Naturals and lists are base data. Prove the finite
  bound and factorization for each proposed observer.
- **Protocol evidence.** The design examples are finite witnesses.
  The design lists what a deployment must justify separately:
  certificate uniqueness, workload and delivery assumptions, the market
  model, observation coverage and authenticated recovery authority.
- **Forecasts.** A verdict is conditional on its domain covering the
  actual continuations. The value premise is optional and strong. No
  output may present a forecast as unconditional finality.
- **Proof cost.** Exhaustive search inside a proved trace can be
  expensive. Measure it on the slot 42 model first.
- **EVM.** Compare the [full transaction cost](EVM.md#chain-limits)
  with the target limits. Even calldata alone can exceed the cap.
- **Dead links.** The design links to modules that are not here.
- **Release checks.** No personal path in a tracked file. ASCII outside
  the design. `make check` exits 0.

## 12. Questions for S1

All 14 questions were answered on 2026-12-14. These are USER rulings.
Q10 deferred the concrete hash functions until the S10 measurement.

| Q | Subject | Decision |
|---|---|---|
| 1 | Interval | Use equality dimensions with inversion by filling, plus twisted pairs for directed steps. |
| 2 | Minimum base | Use section 3 as the limit. Naturals and lists are base data. User-defined formers require finite observational quotients. |
| 3 | Modules | Keep Progress, NextBlock and RecoveryTrace external. The frozen design's relative links remain unresolved here. |
| 4 | Chain | Start with a protocol for n validators and a quorum k. |
| 5 | Safety | Require total programs and resource bounds. Represent malformed or late inputs and missing votes as events or explicit results. |
| 6 | Executions | One trace format covers ledger transitions, client diagnosis and checker replay. |
| 7 | Votes | Require stateless hash-based signatures using SLH-DSA. |
| 8 | Value | Use only public parameters `p`, `q`, `V` and `V*` for the optional premise. |
| 9 | Recovery | Check a k-of-n hash-based authorization in Vigil. |
| 10 | Hash | Choose separate functions for definitions, traces and the EVM verifier after measuring proof and verification costs. |
| 11 | Store | Use SQLite and export one portable snapshot with all data committed as of that snapshot. |
| 12 | EVM | Check checkpoints and execution proofs. Start with Sepolia and Adiri. Cap input sizes and work, derive the worst-case gas bound and measure it in S11. |
| 13 | Wasm | One module with three roles and explicit host imports. |
| 14 | Agent use | Defer prices and endpoints to S14. USD 0.01 to 0.20 per use remains provisional. |

## 13. Sources

- [The design](../design/DESIGN.md), kept byte for byte. It lists its
  own background sources.
- The modules Progress (643 lines), NextBlock (676 lines) and
  RecoveryTrace (300 lines). They are literate Cubical Agda for Agda
  2.8.0 with `--safe` and `--cubical`. They have no postulate.
- The USER request and answers of 2026-12-14.
- The [kit guide](host/README.md) and the
  [type former catalogue](../formers/FORMERS.md).
