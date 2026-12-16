# Three roles in one Wasm module

S9 runs a local, bounded instance of the [protocol](PROTOCOL.md).
One wasm32 module exports `node`, `validator`, `light`, `forecast` and
`audit`. The first three share the same authority, signed packets
and checkpoint. The other two answer questions. Neither can install
a checkpoint, issue a vote or supply a receipt.

## Build and call

```
make check-s9-laws
build/langc role-abi build/s9/roles.lang
build/langc roles build/s9/roles.lang -o build/s9/roles.wasm
build/langc eval build/s9/roles.lang node 0 17 7 9 42 1 0 1 0 0 142 241 342 442 1 0
node test/run-wasm.mjs --vigil build/s9/host/open.wasm build/s9/roles.wasm node 0 17 7 9 42 1 0 1 0 0 142 241 342 442 1
wasmtime run --preload vigil=build/s9/host/open.wasm --invoke node build/s9/roles.wasm 0 17 7 9 42 1 0 1 0 0 142 241 342 442 1
```

All three calls return 123. The final zero in the evaluator is the
host response. The module obtains that word itself. The four small
[host fixtures](../test/s9/host/) supply test policies. Only the
role module contains the five entries.

Every visible parameter and every return value is an i64. Interpret
it as an unsigned word. Accept exactly the documented number of
words in the range 0 through 2^64 - 1 before calling. Reject any
other shape or out-of-range integer in the adapter. The Wasmtime
CLI takes the signed spelling of the same bits. For instance, pass
-1 for 2^64 - 1. The source evaluator takes unsigned decimal words.

Node and browsers can instantiate the bytes with the standard
WebAssembly API. Supply the function at `imports.vigil.guard`.
Use BigInt for arguments, the host response and the result. Check
length and range before conversion, as the existing runner does
with `--vigil`. JavaScript can silently drop
extra arguments and wrap out-of-range BigInts. No file access, WASI,
threads, shared memory or Node-specific facility is required by the
module. See [validation](VALIDATION.md) for the runtimes exercised.

## Host contract

There is one import. Its type is
`vigil.guard(role, phase, seat, lock) -> veto` with four i64 inputs
and one i64 result. Role IDs 1 through 5 follow the export order
above. Phase is the first raw argument, including the audit start.
Only the validator supplies seat and lock. All other roles pass two
zeros. Every call, including a malformed frame, invokes the guard
once. It must accept all bit patterns.

Zero allows the guest to check the request. Any other word forces
a zero result. The [profile check](../src/total/roles.c) proves that
property for every entry. It marks the hidden input nonzero, tracks
literal zero and nonzero values, and rules out equality across those
classes. With a known condition it takes the selected fact. Otherwise
both arms must agree to retain a fact. Unknown results fail the
check. The [refusals](../test/s9/guard/) include ignoring the guard
and checking only for one.

The embedding supplies an authenticated, immutable view for each
call. It pins the program and the whole request, including arrival
times, before entry. The four import inputs alone cannot establish
that view. It must veto stale phases, wrong identities, inaccurate
fault or lock information and unavailable context. The host owns
durable state. It must serialize changes, record the exact signing
lock before releasing a signature, and retire the outgoing authority
on installation. It must keep recovery locks separate. The module
never writes a lock or possesses a secret key. Treat a validator
success as permission to consider that one signature. It is useless
as evidence of a signature.

The import reads a prepared decision. It must be total, bounded,
nonthrowing and free of side effects, allocation, I/O and reentry.
Budget a single leaf call. The test hosts use at most 472 additional
Wasm instructions, 159 locals and stack depth 3 with no further
calls. A replacement must meet these bounds or be checked under a
new budget. The engine must provide the declared stack and locals
for both frames. Instantiation and external host failures are caller
obligations. An open test guard grants no real authority.

## Protocol frames

The first ten words are phase, network, authority, epoch, slot,
height, prefix bits, choice, next epoch and synchronization slot.
They must match one complete row. The choice is the Boolean proposal
in an ordinary round and the incoming authority ID in recovery.

| Phase | Network | ID | Epoch | Slot | Height | Bits | Choice | Next | Sync | Board | Maximum faulty |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---:|
| 0 | 17 | 7 | 9 | 42 | 1 | 0 | 1 | 0 | 0 | 3 of 4 | 1 |
| 1 | 17 | 7 | 9 | 1 | 1 | 0 | 8 | 10 | 2 | 2 of 3 guardians | 0 |
| 2 | 17 | 8 | 10 | 3 | 1 | 0 | 1 | 0 | 0 | 2 of 2 | 1 |

Slot 42 is a separate example. In the recovery run the old views
freeze at 1. The signed anchor is the one-block prefix [false].
The new views synchronize at 2. The first successor payment is at 3.
The last visible word is the claimed fault bound for the active
board. The check uses n + f < 2k. This safety premise differs from
the service requirement k + missing <= n. In phase 2 the independent
guardian premise of zero faulty positions still applies.

The node and light client take four delivery words between the frame
and the fault bound. Zero denotes no packet. Otherwise the word is
100 times a packet number plus its arrival slot from 0 through 99.
Numbers below 100 other than zero and numbers above 999 invalidate
the whole call.

| Number | Evidence in the [catalogue](../lib/s9/packets.lang) | Last timely slot |
|---|---|---:|
| 1, 2, 3 | Votes A, B and C for the slot 42 proposal | 42 |
| 4 | Vote D from a disabled position | 42 |
| 5 | A damaged vote at position zero | 42 |
| 6, 7 | Recovery signatures at positions 0 and 2 | 2 |
| 8, 9 | Successor votes at positions 0 and 1 | 3 |

The checker verifies [closed SLH-DSA packets](../test/s8/vectors.lang)
against the full S8 messages and ordered rosters. A delivery selects
a packet and its local time. It cannot supply a claimed count or a
verification bit. Use the first timely delivery for each packet,
with 100 as an internal late sentinel. S8 counts each eligible
signer position once. A damaged or late copy cannot suppress a
timely good one. Other domains contribute zero. New keys, proposals,
checkpoints or signature bytes need fresh admission. Open signature
computations are still refused.

* **Node.** Zero rejects the frame or host context. A shortage gives
  1 plus the number of votes or 11 plus the number of seals. Check
  seals first in phase 2. Success is 100 times (phase + 1) plus ten
  times the resulting height plus the applicable count. The three
  successes are 123, 212 and 322.
* **Light client.** Recheck the same evidence. Zero rejects, including
  a shortage. Success uses the same hundreds digit. The tens digit
  gives one plus the old receipt index. The units digit gives one
  plus the new tip index, or zero when absent. The replies are 112,
  210 and 312. The [receipt proofs](../lib/s9/receipts.lang) carry
  the old payment at index 0 and the new payment at index 1. They
  quantify over the old and synchronized readers.
* **Validator.** Replace the four deliveries with seat, lock and two
  seal deliveries. Lock 0 is free and 1 is an exact retry. Refuse
  every other value. The two seal words must be zero in phases 0
  and 1. In phase 2 they must authorize this handoff. Check the
  seat in the active roster. Return 10, 20 or 30 plus the zero-based
  seat in the respective phase. Zero rejects.

Agreement still requires the S8 single-key locks, actual fault
masks, trusted rosters, common round and application validity.
[The guest laws](../test/s9/witnesses.lang) compare against any
approved rival at the same root. A local count or store identity
cannot establish those premises.

## Forecast

Use phase 0, then four retention bits for worlds 00, 01, 10, 11,
then four bits for keeping C, arranging D, relaying x and asking
about payment. A zero final bit asks about growth. Any invalid bit,
phase or veto gives zero. This is the [S6 model](FORECAST.md).
A and B are responsive. The first world bit gives D availability
and the second gives data availability. A control is an achieved
condition. The hypothetical D in this model cannot grant a vote
to the disabled D in the signed example.

Read the nonzero result minus one. Bits 0 and 1 give conflict (0),
certain (1), impossible (2) or mixed (3). Bits 2 through 5 give
the hit set and bits 6 through 9 give the miss set, each in the
order above with the first world at the low bit. An empty domain
therefore gives 1. The idle payment with all four worlds gives
484. It has a hit at 11 and misses at 00, 01 and 10.

[The proof](../lib/s9/forecast.lang) relates the fast answer to
every checked report and proves membership in both sets for any
world. The [coverage law](../lib/s9/meaning.lang) recovers the
reason behind a certain answer. Transfer to actual continuations
needs an inhabitant and a mapping from each actual continuation to
a retained point with the implication for that goal. Silence alone
cannot supply coverage. A model hit needs realization to establish
a real possibility.

## Service audit

The fourteen inputs are start, admitted, eligible, queue, ready at
start, ready at deadline, missing at start, missing at deadline,
p, q, V at start, V* at start, V at deadline and V* at deadline.

* The inclusive windows are [0,1] with k=3 of 4 and [2,3] with
  k=2 of 2. Count actual missing positions from 0 through n.
  Readiness is 1 for ready, 0 for a gap and 2 for a missing sample.
* Admission and eligibility are bits. For a fresh request require
  admission at the start and eligibility over the whole window.
  Use queue 0. For a backlog require the old pending request,
  continuous eligibility and either retention through restoration
  (1) or readmission there (2). Zero records a missing queue premise.
  The caller must substantiate these summaries and the readings.
* Six zero price fields turn off the optional check. Otherwise
  require p < q and positive baselines. Low means q V <= p V*.
  The only economic implication is the separate pointwise premise
  that excess implies Low, used for the [diagnosis](SERVICE.md).

Return 0 on invalid input or veto, 1 on incomplete readings, 2 for
absent admission or eligibility, and 3 for a missing queue premise,
in that order. Otherwise return 100 + 10 times the technical code
plus the warning code. Each scan reports its own first problem.

| Code | Technical | Warning |
|---:|---|---|
| 0 | Ready with enough service at both slots | Neither gap |
| 1 | Readiness gap at start | Readiness gap at start |
| 2 | k + missing > n at start | Low at start |
| 3 | Readiness gap at deadline | Readiness gap at deadline |
| 4 | k + missing > n at deadline | Low at deadline |
| 5 | Unused | Price check off |

These codes report premises. Under the S7 service law a covered,
pending request with the technical conditions gets a receipt by
the deadline for every client. Explaining a failure requires an
actual miss for a client. A warning cannot predict one. The
[recovery runs](../test/s9/meaning.lang) give 133 for the partition,
144 for the captured and initially disrupted runs, and 102 after
restoration. The recovered client receives x at 3 while value stays
low. No bound on reaching restoration or price rebound is assumed.

## Checked observations and erasure

The [four formers](../lib/s9/windows.lang) use the S4 derivation
through the stationary dual. Labels leave the observation fixed.
Each has a finite code, a representative and a section. The bound
is the number of bit strings, including unused codes.

| Former | Domain | Fixed observation | Bound |
|---|---|---|---:|
| countsWindow9 | Counts through 4, 3 and 2 | The three counts | 512 |
| phaseWindow9 | Through 2 | One phase | 4 |
| factsWindow9 | Two predicates on four worlds | Two truth tables | 256 |
| auditWindow9 | Two triples of bits | Readiness, shortfall and Low at each slot | 64 |

The [five contracts](../lib/s9/erasure.lang) are paths of functions.
They compare every result with the first projection of a full
decision on the same inputs, including the raw veto. The compiler
checks the path family and both endpoints. It opens the detail
function and right endpoint on shared fresh variables. Neither a
sample call nor a path at an unrelated type suffices. The details
carry deliveries, certified counts, conditional approvals, receipts,
the forecast report or the two service samples. Numeric counts,
receipt positions, both world sets and both reasons survive.
The contract verifies the chosen projection. The guest laws and
the trusted program selection establish its intended meaning.

## Resource bounds

The [checked interface](../test/s9/expected.abi) describes a 172237
byte module. The following counts include rejection and the call
instruction. Add the host budget separately. Each entry has operand
stack depth 4 and one result word.

| Export | Inputs | Graph values | Locals including inputs | Wasm instructions | Body bytes | Result bound |
|---|---:|---:|---:|---:|---:|---:|
| node | 15 | 437 | 3515 | 23258 | 52314 | 322 |
| validator | 15 | 240 | 1939 | 9232 | 20446 | 31 |
| light | 15 | 429 | 3451 | 22568 | 50541 | 312 |
| forecast | 9 | 234 | 1885 | 11472 | 26338 | 1024 |
| audit | 14 | 187 | 1514 | 9898 | 22369 | 145 |

The [encoder](../src/total/wasm.c) checks both arms of each select.
There is no linear memory, heap, table, global, start function,
indirect call, loop, division or unreachable instruction. All local
indices and stack transitions are checked. One call to function zero
fills the private last argument. See [safety](SAFETY.md) for the
common limits. The host decode and evaluation counts include that
last source word. They count work in the source evaluator.

Use `build/store match-roles DB build/s9/roles.wasm` to check bytes
against a fresh [store audit](STORE.md). The compiler first checks
all ordinary entries, including helpers. It then selects the five
exports in fixed order and checks the actual guarded encoding.
The store compares the exact bytes through EOF. A successful match
does not authenticate the host, authorize a packet or prove an
execution.
