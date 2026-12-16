# A checked certificate for one ledger position

A payment at slot 42 needs three different votes in the
[example](../test/s8/ballots.lang). Start with its signed ballot.
The prefix at height 1 contains one false block. The proposed block
is true. The first three enrolled validators sign the same proposal.
Two deliveries arrive at 42, one at 41. The cutoff includes 42.
The [certificate](../lib/s8/votes.lang) permits an append. The old
block remains at index 0. The new receipt has index 1.

```text
make check-s8-laws
build/langc eval build/s8/suite.lang test_admit
build/langc eval build/s8/suite.lang test_damaged
build/langc eval build/s8/suite.lang test_handoff
build/langc eval build/s8/suite.lang safeWord 5 4 2
build/langc eval build/s8/suite.lang blockedWord 5 4 2
```

All five answers are 1. The damaged signature failed verification.
The last two answer different questions. With five validators and
quorum four, two equivocators cannot defeat the lock. Two missing
participants can stop service. See [validation](VALIDATION.md) for
the full gate. No signing key or external cryptography library is
needed to check the suite.

## Admission

[Rules](../lib/s8/quorum.lang) carries natural numbers n and k with
proofs of `0 < k <= n <= 32`. A validator has an index and a proof
that it lies below n. Each [board](../lib/s8/wire.lang) has these
rules and an ordered table of public keys and eligibility bits.
Only indices below n are enrolled. A disabled position still takes
up a slot. It contributes zero votes.

The trusted input for a position is a round. It fixes the network,
active authority, epoch, board, slot, confirmed prefix and application
validity test. The caller must obtain this state from a trusted start
and accepted transitions. A sender cannot choose it by presenting
a ballot. The application checks each candidate against its state.
Here the entire block is one validated execution bit, as in N218-223.
False means a present empty block. Absence of a block gives no index.
A richer application needs a new binding to its actual block data.

1. Check the proposal against the round and its chosen bit. Require
   the exact scope, height, ordered prefix, room for one block and a
   positive validity witness. A signature alone cannot supply them.
2. Inspect a [bounded batch](../lib/s8/packets.lang) of at most 64
   packets. For each enrolled position, look for the same signer
   index, arrival by the inclusive cutoff and a valid signature on
   this proposal and roster. Arrival is a local observation. Trust
   the receiving clock and the mapping of deliveries to this round.
3. Count each enabled position once if such a packet exists.
   Retries, order and earlier invalid packets cannot earn another
   vote. Missing, late, ineligible, out-of-range or invalid evidence
   gives no credit. [Origin proofs](../lib/s8/origins.lang) recover
   an in-bounds delivery and the successful checks for any credited
   vote or seal. A malformed literal refuses the source. Bad message
   fields and noncanonical wire integers fail verification.
4. `Approved` requires all proposal checks and at least k credited
   positions. [Append](../lib/s8/safety.lang) retains the prefix,
   increases its height by one and fixes the new block. The proof
   transports an arbitrary successful block test to the tip.

[Stamp](../lib/s8/prefix.lang) reads every block in increasing order.
Starting at zero, double the word and add the next bit. The first bit
is the most significant used bit. The height preserves leading zeros.
Both the height and word are signed. Every checked index goes through
the bound in the [S5 log](LEDGER.md). The word fits through height 64.
At 64 a handoff can preserve the log. Another append requires a new
format. No suffix is silently dropped.

## Why two certificates agree

Assume one trusted round for each position of a given execution.
Honest validators check the round and candidate before voting.
They keep a durable lock on one choice for that position across
retries and restarts. Put every key able to break this rule in a
fault mask. This includes compromised signers. The link from a
verified packet to a signer's action assumes authentic enrollment,
key custody and unforgeability. Key bytes must be distinct. This
check cannot establish independent control of the keys.

Let f count the fault mask. Require `n + f < 2k`.
[Intersection](../lib/s8/overlap.lang) is a construction on two
masks. At each index it either finds a common honest mark or bounds
the two contributions by one plus that index's fault bit. Induction
gives a shared honest index or a sum at most n + f. Two quorums rule
out the second alternative. The [general theorem](../lib/s8/agreement.lang)
uses the shared index to apply the lock. `voteAgreement` specializes
this argument to validated proposals with independent deliveries.
It proves equality of the chosen blocks. `sameExtension` then gives
a path of logs.

The strict inequality matters. [Two sets of three](../test/s8/quorum.lang)
out of four can share exactly two faulty keys. Two sets of two can
be disjoint. A count alone gives no uniqueness guarantee. Conversely,
a quorum can exist or agree even where this sufficient bound fails.

[Certified views](../lib/s8/views.lang) attach a certificate, the
prefix extension and the block path at each observed position.
For two such views in one schedule, `safeViews` proves agreement at
every shared index for every pair of bounds. With nondecreasing
height, `stableView` gives extension. Position data include the
round at its proper height, the fault bound and the per-key lock.
They do not include a winner. This proof assumes consistent round
assignment and evidence for each observed block. Chronological
delivery, monotone height and the connection to a particular
history observer are still obligations of a chain implementation.
No view-change or network protocol is proved here.

## Signed bytes

Use pure [SLH-DSA-SHA2-128s](https://csrc.nist.gov/pubs/fips/205/final)
with an empty context. This stateless parameter set keeps signatures
small among the SHA2 choices at category 1. Slower signing is a
tradeoff. S8 verifies only. The [implementation](../src/kernel/slh.c)
uses the SHA2 instantiation in FIPS 205. Here the hash output n is
16 bytes, distinct from the board size. The hypertree height is 63
in seven layers of nine. FORS has 14 trees of height 12. WOTS+ uses
base 16 with 35 chains. The message digest has 30 bytes.

The [public vectors](../test/s8/vectors.lang) came from independent
OpenSSL signatures on eight complete messages. Additional public
OpenSSL signatures in [limits](../test/s8/limits.lang) cover aliased
rosters. Neither file contains private keys. The public key is the 16-byte seed followed by the
16-byte root. The 7,856-byte signature holds R, the FORS signature
and seven XMSS signatures in standard order. Use raw bytes without
ASN.1 wrappers. The source abbreviation `slh128s_` takes exactly
15,712 lowercase hexadecimal digits. It expands to ordinary products
of naturals. Read 245 chunks of 32 bytes and one of 16 bytes in order.
Each chunk is big-endian. Reject excess high bits in the last chunk.
The type [Signature8](../lib/s8/wire.lang) gives the exact grouping.

For the message, concatenate the eight ASCII domain bytes, sixteen
unsigned 64-bit big-endian words, the ordered rosters below and the
signer's unsigned 64-bit big-endian index. No terminator or padding
occurs between fields. FIPS 205 adds the pure-mode and context-length
bytes, both zero, before the message. The [protocol encoder](../src/kernel/protocol.c)
requires exact field widths. It never truncates a larger natural.

| Index | Ordinary vote, `VIGILv01` | Recovery seal, `VIGILr01` |
|---|---|---|
| 0, 1, 2 | Network, active authority ID, epoch | Network, outgoing authority ID, epoch |
| 3 | Vote slot | Freeze slot |
| 4, 5 | Active n and k | Outgoing n and k |
| 6, 7 | Prefix height and bits | Checkpoint height and bits |
| 8, 9 | New height and block bit | Incoming authority ID and epoch |
| 10, 11 | Both zero | Incoming n and k |
| 12, 13 | Both zero | Recovery n and k |
| 14, 15 | Both zero | Synchronization slot and zero |

A vote contains the active roster. A seal contains the outgoing,
recovery and incoming rosters in that order. Each has exactly its
declared n entries starting at zero. Each entry uses the 32 key
bytes, then one byte with value 0 or 1 for eligibility. The whole
message binds all entries, including disabled keys. Reject a repeated
key anywhere in the message. This instance requires disjoint rosters
across the change. A seal's signing index is in the recovery roster.
Eligibility and timely delivery are checked in Vigil separately from
cryptographic validity. The disabled fourth validator in the example
has a cryptographically valid signature and cannot contribute a vote.

### Verification cost

The signed message has at most `8 + 128 + 3 * 32 * 33 + 8 = 3312`
bytes. Constructing the rosters makes at most 4,560 pairwise key
comparisons. The fixed SHA-256 bounds below include padding blocks.
The verifier compresses the public seed block once. It copies the
result before adding a 22-byte compressed address and its input.

| Part | Maximum SHA-256 compression calls |
|---|---:|
| Hash of R, key, two context bytes and message | 53 |
| MGF1 with one counter | 2 |
| Seed block | 1 |
| FORS leaves and paths | 14 * 13 = 182 |
| Compression of 14 roots | 4 |
| Seven layers of chains, public key compression and path | 7 * (35 * 15 + 10 + 9) = 3808 |
| Total per signature | 4050 |

One `langc` or `put` context allows 256 actual verifications, or at
most 1,036,800 such compression calls. A further attempt refuses with
`SLH_LIMIT`. Each actual verification also charges 4,050 work units
against `MAX_WORK`. Full-store `audit`, `snapshot`, `verify` and
`signature` query checks reset the 256-verification limit for each
definition, for scalar admission and for each query candidate. Each
reset invalidates cached verification results so prior checks cannot
bypass the limit. Separate commits then pass `audit`, `snapshot`,
`verify` and `signature` query checks within `MAX_WORK`. The evaluator
reuses pooled scratch slots off the C stack so repeated invalid or
open protocol checks do not exhaust the kernel arena.
This budget counts forced operations. It does not assume a
particular cache hit rate. The two fixed protocol operations can stay
neutral on open terms. Their operands remain in the checked graph.
Ordinary kernel work, source, arena and depth limits apply as well.
These are bounds on admission. A scalar result reduced during checking
has a separate [execution bound](SAFETY.md).

The core has no general signing, hashing, networking or clock API.
Only the SHA-256 computation is shared with the store. A local
`t3-` identity has no signing authority. Q10 leaves the definition,
trace and verifier hashes open until cost measurements.

## A change of authority

Fix the outgoing authority and a separately authorized recovery
board as the [trust state](../lib/s8/trust.lang). Pin the intended
freeze and synchronization slots, successor and checkpoint before
checking a release. Do not bootstrap trust from a packet. The
[rotation](../lib/s8/rotation.lang) checks the same network, a
changed authority ID, an epoch exactly one higher, ordered slots,
the checkpoint bound and a quorum of distinct timely recovery
signers. The outgoing authority cannot sign for the recovery board.
The recovery threshold and size are independent of the ordinary
ones. Maximal epoch has no encodable successor.

The [handoff](../lib/s8/handoff.lang) requires the S5 proof that
the checkpoint extends every frozen view and that every restored
view extends it. `authorize` checks signatures on that very anchor.
`activate` also accepts a separately supplied destination with an
explicit path to the anchor. A bare checkpoint, notice, old vote
or repeated seal cannot install an authority. `restoreReceipt`
keeps the index and transports the old test for any pair of clients.

From the freeze until the authorized synchronization slot the
[transition round](../lib/s8/switch.lang) rejects every candidate.
At synchronization and later, its active authority and prefix come
from installation. Any accepted continuation names the successor
epoch. An [old epoch](../test/s8/origins.lang) would have to equal
its own successor. The new roster and domain are checked again for
the next ordinary vote. The first new block then advances the log
in the usual way. Operators must freeze consistently, persist the
change, retire the old authority and prevent rollback of the trusted
state. Pure functions cannot erase old signing keys.

For two releases from the same trust state, assume a separate fault
mask and a durable recovery lock. One honest recovery signer never
endorses incompatible releases from that state, including different
freeze or synchronization choices. With `n + f < 2k` on that board,
`recoveryAgreement` proves equality of the header, agreement on each
enrolled successor key and flag, and agreement on checkpoint blocks.
It uses the same intersection proof. No delivery or liveness promise
follows from these locks. In particular two of three protects against
zero double signers under this bound. A stronger adversary needs
different parameters or an additional premise.

## Service and coverage

A [deployment](../lib/s8/deployment.lang) specifies a chain, delay,
requests and tests, admission, eligibility, readiness and the active
round and responders at every slot. Count only enabled responders.
If m positions are missing, [partitionCount](../lib/s8/missing.lang)
proves the responder count plus m is n. Meeting the threshold is
equivalent to `k + m <= n`. Excess is the negation. Use this service
threshold even where majority and agreement thresholds differ.

[Delivery](../lib/s8/service.lang) needs the following premises.

- A request is admitted and eligible at the start. Check readiness
  and absence of excess faults at every slot from admission through
  the deadline, including both endpoints.
- Given readiness throughout, a pending request gets a slot in that
  window and a valid opportunity. This assumes scheduling capacity,
  data by cutoff, fair inclusion and successful execution. Every
  promised responder supplies a timely valid signature. No step
  infers a signature from an availability bit.
- Given the resulting certificate, the deadline log of every client
  extends the certified append. This is the dissemination premise.

The [subset proof](../lib/s8/availability.lang) and decidability of
the threshold turn the good slot into a quorum. The tip test supplies
a receipt. S5 carry transports it to each client's deadline log.
This constructs the S7 service field. It neither fills in an absent
schedule nor proves a real network meets its latency bound.

The [restored run](../test/s8/whole.lang) uses the S7 admission,
eligibility, network and client histories. Three of four positions
respond at 0, none at 1. The freeze is at 1. Two of three separate
guardians authorize the handoff at 2. Both new validators respond
from 2. Their signed payment is included at 3. [Queue proofs](../test/s8/queued.lang)
exercise both retained admission and readmission. Both need
continued eligibility. Every client keeps the old receipt at 0
and sees the new one at 1, using zero-based block indices. There
is no time bound on obtaining restoration in general. Conditional
service resumes from the supplied synchronization slot.

Keep the [S7 economic premise](SERVICE.md) optional. Its public inputs
are p, q, V and V*. It requires actual excess to imply low value at
that slot. Prove it separately for any deployment that uses it.
In the example value stays low through the payment. There is no
rebound premise. A warning alone cannot predict a miss. A diagnosis
uses a real missed deadline, pending evidence, complete observations
and the service and loss premises.

For [slot 42](FORECAST.md), [slot42Law](../lib/s8/forecast.lang)
relates the count to the S6 vote and payment questions for every
plan and weather pair. A and B participate. C and D reflect achieved
conditions. The four worlds use one opportunity, timely data for x,
one locked choice, inclusion and the named delivery times. The masks
are assumptions about possible responses. The signed example is
one concrete case, with D disabled. Silence removes no world.
Each use outside this model still needs a compatible point for every
actual continuation and a proof transporting success. A claimed
real counterexample also needs realization. No finite test establishes
that coverage.

## Fixed observations

The [four windows](../lib/s8/windows.lang) use the S4 dual derivation
through the S6 stationary construction. The action is identity.
Encoding, decoding and the section for the chosen observation are
checked. Each bound counts possible encodings. It does not bound
the size of an arbitrary source term.

| Window | Domain and observation | Code bits | Bound |
|---|---|---:|---:|
| `memberWindow m` | An index below m + 1, observed with its bound | m | 2^m |
| `tallyWindow n` | A tally through n, observed with its bound | n | 2^n |
| `choiceWindow sample` | Any ballot, observed by the one execution bit | 1 | 2 |
| `kindWindow a` | A proposal or rotation, observed by which check it requests | 1 | 2 |

The latter two use representatives constructed from the sample
or authority. [Tests](../test/s8/windows.lang) show why these
observations cannot authenticate anything. Signatures, packets,
rosters and deployments are records made of existing types. S8 adds
no quotient of arbitrary protocols, equality of unbounded histories,
new dimension or user-defined primitive type.

## Execution boundary

`credit`, `limitsWord`, `enoughWord`, `safeWord`, `blockedWord`,
`available42` and `third42` are the seven new library exports.
Invalid threshold parameters or out-of-range counts return false
in the scalar predicates. `BothWays` proofs connect `limitsWord`, `enoughWord`, `safeWord`,
`blockedWord` and `third42` to `Bounds8`, `Enough`, `SafeFaults`,
`Not (Enough ...)` and `Excess`, and `Enough rules42 (available42 ...)`.
The fault proofs for `safeWord` and `blockedWord` use `sum8EqAdd32` on
`Through 32` ([runtime checks](../test/s8/runtime.lang)).
Only the typed protocol can admit a
certificate. A closed signature check can contribute to a constant
result such as `test_admit`. No Wasm entry takes a signature or a
board. The [three S9 roles](ROLES.md) use that same boundary.
They select closed signed packets by delivery number, bind the
entire frame and recompute the position masks and thresholds.
The guardian quorum and the new authority's votes remain distinct.
The host must pin the active state and enforce durable locks.
Execution proofs and EVM verification belong to
[later slices](PLAN.md#10-slices).
