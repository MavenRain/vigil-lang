# vigil-lang plan

A vigil-lang client should answer three questions from one ledger. What
has finalized? What could stop the next confirmation? What would be
sufficient to restore it? Start with the
[slot 42 example](../design/DESIGN.md#a-blockchain-that-can-explain-its-next-step).
A fresh checker must return the same blockers and the same two minimal
repairs. It must refuse a forecast that claims to finalize a block.

**S0 is a seed.** Only the arithmetic kit runs. [Status](STATUS.md)
and [validation](VALIDATION.md) describe it. Everything below the fixed
requirements is a proposal unless marked USER. The S numbers track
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

The first eight decisions in section 12 correspond to these readings.
Record the answers in [SPEC.md](../SPEC.md) before implementing them.

### 2.1 Interval

R3 asks for twisted intervals as the computational interval. The
design modules are Cubical Agda. They use path abstraction, `PathP`,
`hcomp`, `transp` and interval reversal (P152-156, N163-175). They use
no meet, no join, no Glue, no univalence and no truncation.

There are two readings. In the first, one twisted interval computes
both equality and the direction of history. Then the reversal at P154
must be the swap below, and S1 must show that a swap inverts a path
without permission to undo a confirmation. In the second, equality
dimensions have 0, 1, names, meet and join, with inversion by filling,
and twisted dimensions carry only directed steps. A directed step is
the extension of a log (P142-143) or the consumption of a prefix
(P85-86). The plan proposes the second reading. It needs a ruling.

```text
zero               = (0, 1)
one                = (1, 0)
rev (p,n)          = (n,p)
meet (p,n) (q,m)   = (meet p q, join n m)
join (p,n) (q,m)   = (join p q, meet n m)
```

Substitute the pair together. Swapping twice restores it. There is no
complement law for the coordinates. Check mixed substitution,
endpoints, composition, transport and Glue before relying on either
reading.

### 2.2 Other defaults

| Decision | Proposed reading |
|---|---|
| 2. Minimum base | Stop at the needs of P, N and T. Require a module line for every item in section 3. |
| 3. Modules | Keep the three modules outside this repository at S0. The design links to them by relative path, so those links are dead here. |
| 4. Safety | All vigil-lang programs are total. A message, a vote or a clock reading is an event in an observation history, never a failure. S0 can trap and fails R1. |
| 5. Executions | Cover ledger transitions, client diagnosis and checker replay with one machine trace format. Require a proof before claiming quantum soundness. |
| 6. Database | Probe SQLite under TinyCC. Deliver one portable file. Test what happens to committed data in a live write-ahead log (WAL). |
| 7. Contracts | In R8 a contract is a specification of a definition. Programs that users deploy on the chain are outside this reading. The EVM contract of R5 only verifies. |
| 8. Agent use | S0 offers no endpoint, registry entry, price or payment. Consider USD 0.01 to 0.20 per use later. |

## 3. Minimum base types and operations (R4)

| Item | Design use | First slice |
|---|---|---|
| `Path`, `PathP`, path abstraction and application | P27-28, P52-56, N399-407 | S2 |
| Composition (`hcomp`) and transport (`transp`) | P152-156, P203-212, N163-175, N628-631 | S2 |
| Interval reversal | P154-156, N163-167 | S2, after question 1 |
| Two universe levels and large elimination | P37, P48-50, P117-123, P257 | S2 |
| Dependent functions and dependent pairs | P32, P37-38, P42, P79-80 | S2 |
| Empty, Unit and Bool with case analysis | P29, P40-50, N30-38 | S2 |
| Natural numbers with recursion, `+`, `*`, `<=` and `<` | P30, P115-129, P255, P265, T132 | S2 |
| Lists with append and its laws | P31, P58-68 | S5 |
| Records with copatterns (Log, Chain, Service, Economy) | P131-136, P158-171, N314-329, T94-100 | S5 |
| Finite enumerations (Answer, Client, Run, the validators) | P535-536, N234-235, T27-31 | S4 |
| Indexed families (Verdict, Dec, Gap, Either) | P467-475, P606-608, N583-585 | S6 |
| Decision procedures and exhaustive search on a finite domain | P477-596 | S6 |
| One higher inductive type (Evidence: none, add, swap, retry) | N190-201 | S6 |

The design uses no Glue, no univalence, no truncation, no meet and no
join. R3 keeps them in the architecture. The kernel must supply them
and a kernel test must use each one. No design definition depends on
them.

The design has no hash, signature, network message, clock, string,
ratio type or floating-point number. The ratio `p/q` is two naturals
compared by multiplication (P264-268). Do not add any of these without
a ruling (questions 7 to 9).

## 4. Type formers (R3)

S1 must explain how each form in section 3 fits R3. Treat functions,
pairs and universes needed by the checker as proof structure
provisionally. At the surface, require a derivation through the
allowed formers or leave the form open. The
[kit catalogue](../formers/FORMERS.md) grants no exceptions.

The design gives the first candidates.

- `Observer E A = List E -> A` (P79-80) observes the free monoid on
  events. `after` (P85-86) is the action of a consumed prefix. Start
  with a cell signature for events and a free monad for finite
  histories. Check the unit and associativity laws.
- `Outlook` (P374-390) and the continuations of a history are the dual
  side. Try a cocell signature with a cofree comonad for responses.
  Check counit, coassociativity and a finite bound for each query.
- The four-bit table (N118-145) with `SameFuture` (N157-175) is the
  first finite observational quotient. It has 16 classes (N154), an
  encoding, a decoding and a round trip. It covers only the four
  futures of the slot 42 question.
- `Evidence` (N190-201) is the free monad on `add` under `swap` and
  `retry`. Its map `meaning` (N197-201) is the observer.

Pass the signature, observer, finite image and its evidence together
as a first-class value. For each quotient require a bound and an
encoding of the reachable classes. Prove that related inputs stay
related under every operation and that every permitted observation
factors through the class map. Never infer equality of full ledgers
from equality under a smaller observer.

For a finite monoid `M`, try `Tw M = M x M^op`. A pair supplies the
consumed prefix and the continuation around a history summary `x`.

```text
(a,b) * (c,d) = (a*c,d*b)
(a,b) . x     = a*x*b
x ~ y         iff o(a*x*b) = o(a*y*b) for all a,b in M
```

The design law `after u o v = o (u ++ v)` (P92-94) is the prefix half.
Check the identity, composition and reversal laws.

## 5. Safety (R1)

- **Programs.** Every program is total. Recursion is structural or has
  a checked measure. Every match is complete. The base has no division.
- **Numbers.** Naturals do not overflow in the language. A target word
  needs a bound proof or a wide representation. The kit sample traps on
  overflow today.
- **Search.** `classify` (P492-502) needs an explicit finite domain.
  The design gives an unfinished search no verdict. A time limit is not
  an answer.
- **Node boundary.** A malformed message, a missing vote and a late
  delivery are events. Decoding returns a sum. Each entry point has a
  static bound on memory and steps.
- **Wasm.** No `unreachable`, no out-of-bounds access and no trap in
  emitted code.
- **EVM.** A rejected proof is the answer `false`. It is not an error.
  Exhausted gas is outside the language. Question 12 asks how to bound
  it.

## 6. Database and transactions (R7, R8)

Keep one SQLite file. It holds definitions by hash, each with its
resolved syntax tree and stored type. It holds names by namespace,
dependency edges, tests, contracts and proofs.

- A hash covers the syntax tree with every reference replaced by the
  hash of its target and every inferred type resolved.
- A definition at a hash never changes. A rename updates one name row.
- An update adds a definition and repoints its name in one
  transaction. With the same type, dependents get new hashes without a
  new type check. Affected tests, contracts and proofs run before the
  commit. With a changed type, every affected dependent must be updated
  and checked in the same transaction.
- A reader sees the state before the transaction or the state after
  it.
- A failure names the exact definition, contract or type constraint.
  It gives a stable identifier for more detail on demand.
- Queries return callers, types, dependents and definitions with a
  matching signature.

S1 chooses the hash function (question 10) and probes SQLite.

## 7. Targets (R2, R5)

TinyCC builds `langc`. The selected targets are these.

- **Wasm module.** A node, a validator and a light client for node,
  wasmtime and browsers. The kit emits Wasm for the arithmetic sample
  today.
- **EVM verifier bytecode.** A contract that checks this chain's
  checkpoints and execution proofs on Ethereum or Telcoin. Sepolia and
  Adiri are the test networks. `langc` emits it from the same verifier
  definition that the Wasm module uses. Measure its gas cost in S11.

Not selected: native C11 in the TinyCC profile, and a RISC-V rv32im
image.

## 8. Execution proofs (R6)

Use one machine trace format for every run. Prove it first with a
hash-based STARK with FRI (S10). Add Ligero over the same trace (S12).
Security rests on hash functions. There is no lattice assumption.

Zero knowledge needs a masked trace and masked FRI queries. State the
exact property proved. Cite an analysis before any claim of soundness
against a quantum adversary. The EVM verifier needs a hash that the
EVM computes at low cost. A hash that is cheap inside the trace is
newer and less reviewed. Question 10 asks for the choice.

## 9. Agent adoption, discovery and funding (R9)

| Item | State at S0 |
|---|---|
| One canonical form per operation and `langc fmt` | Planned, S13 |
| `langc check --json` with fix hints and counts (parsed, typed, laws discharged) | Planned, S13 |
| `SKILL.md` with 3 to 5 graded examples | Planned, S13 |
| `langc mcp`, an MCP server written in TinyCC | Planned, S13 |
| `AGENTS.md` and the README table of when to use the language | Present |
| Token comparison with Python and Rust | Planned, S13 |
| MCP registry entry, OpenAPI description, price in the 402 response | Planned, S14 |
| `llms.txt`, `funding.json`, funding files | Planned, S14. The Sponsor button is on. |
| One paid endpoint (x402), USD 0.01 to 0.20 per use | Planned, S14 |
| Escrowed milestones on an agent funding service | Later. GitHub Sponsors stays the main path. |
| Measured agent traffic and payments | Planned, S14, before any larger campaign |

## 10. Slices

| Slice | Work |
|---|---|
| S1 | Rulings, SPEC, host and SQLite probes. |
| S2 | Cubical kernel with the ruled interval. Refuse unsafe programs. |
| S3 | Codebase database, transactions and queries. |
| S4 | Cell monads, duals, finite observational quotients, twisted finite monoids. |
| S5 | Observers, histories, logs, chains, the safety law and receipt transport (P79-226). |
| S6 | Questions, outlooks, May and Must, four-way verdicts, blockers, repairs, information requests, timed diagnosis (P368-632). The slot 42 model (N). |
| S7 | Service, the optional value premise, recovery. The recovery model (T). |
| S8 | Ledger state, votes, certificates and checkpoints for more than the finite models, by the rulings of questions 4 and 7. |
| S9 | Wasm module: node, validator, light client. |
| S10 | Execution proofs with a hash-based STARK and FRI. |
| S11 | EVM verifier bytecode for checkpoints and execution proofs. |
| S12 | Ligero over the same trace. |
| S13 | `langc fmt`, `langc check --json`, `SKILL.md`, `langc mcp`, token comparison. |
| S14 | Discovery, pricing and funding files. One paid endpoint. Traffic measurement. |

## 11. Risks and release checks

- **Interval.** Kan operations on a twisted-only interval are not
  established here. The split reading adds a second kind of dimension.
- **R3 against R4.** A finite quotient cannot hold all naturals. S1
  must rule whether naturals and lists are base types with finite
  observers on top.
- **Models, not a protocol.** The design examples are finite witnesses.
  The design lists what a deployment must justify separately:
  certificate uniqueness, workload and delivery assumptions, the market
  model, observation coverage and authenticated recovery authority.
- **Forecasts.** A verdict is conditional on its domain covering the
  actual continuations. The value premise is optional and strong. No
  output may present a forecast as a guarantee.
- **Proof cost.** Exhaustive search inside a proved trace can be
  expensive. Measure it on the slot 42 model first.
- **EVM.** Gas limits bound the verifier. A hash-based proof is large.
- **Dead links.** The design links to modules that are not here.
- **Release checks.** No personal path in a tracked file. ASCII outside
  the design. `make check` exits 0.

## 12. Questions for S1

1. Interval: twisted only, or equality dimensions plus twisted directed dimensions (section 2.1)?
2. Minimum base: accept the table in section 3 as the limit?
3. Modules: add Progress, NextBlock and RecoveryTrace under `design/`, or keep them outside?
4. Chain scope: the finite models first, or a protocol with `n` validators and a quorum `k` from the start?
5. Safety: accept the reading that node inputs are events and every program is total?
6. Executions: prove ledger transitions only, or also client diagnosis and checker replay?
7. Votes: abstract evidence as in the design, or hash-based signatures? If signatures, which family?
8. Value premise: public model parameters `p`, `q`, `V` and `V*` only, or a price input with its own evidence?
9. Recovery authority: a premise outside the language, or a checked `k` of `n` hash-based authorization?
10. Hash: one function for definitions, traces and the EVM verifier, or separate functions?
11. Database: SQLite in one file, or a libSQL (Turso) file?
12. EVM verifier: checkpoints, execution proofs or both? Which networks first? How to bound gas?
13. Wasm: one module with three roles, or three modules? WASI or host imports?
14. Agent use: confirm that prices and endpoints wait for S14?

## 13. Sources

- [The design](../design/DESIGN.md), kept byte for byte. It lists its
  own background sources.
- The modules Progress (643 lines), NextBlock (676 lines) and
  RecoveryTrace (300 lines). They are literate Cubical Agda for Agda
  2.8.0 with `--safe` and `--cubical`. They have no postulate.
- The USER request and answers of 2026-12-14.
- The [kit guide](host/README.md) and the
  [type former catalogue](../formers/FORMERS.md).
