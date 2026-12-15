# Can the payment still miss slot 42?

Yes. With A and B available and C scheduled to stop, a timely vote
from D can produce a block. Payment x also needs timely data. The
idle plan admits a paid block, an empty block and no block. The
[guest](../lib/s6/) checks all three possibilities above one fixed
checkpoint. The calculations use the assumptions of N1-78.

## Run the example

Use the tools in [PIN](../PIN) from the repository root.

```text
make check-s6-laws
build/langc eval build/s6/suite.lang forecast42 1 1 1 1 0 0 0 1
build/langc eval build/s6/suite.lang forecast42 1 1 1 1 1 0 0 0
build/langc eval build/s6/suite.lang forecast42 1 1 1 1 1 0 0 1
build/langc eval build/s6/suite.lang forecast42 1 1 1 1 0 1 1 1
build/langc eval build/s6/suite.lang forecast42 0 0 0 0 1 1 1 1
```

The results in order are 3, 1, 3, 1 and 0. The first four bits
retain worlds `00`, `01`, `10` and `11`. The first coordinate of
a world says whether D responds in time. The second says whether
the data arrive in time. A mask may correlate these coordinates.

The next three bits describe commitments secured now. C stays up,
D participates, or X delivers the data. The last bit selects growth
(0) or payment (1). These answers are for the early client.

| Word | Headline | Evidence in the full verdict |
|---|---|---|
| 0 | conflict | A refutation of the continuation type |
| 1 | certain | A continuation and a proof of success for every continuation |
| 2 | impossible | A continuation and a refutation of success for every continuation |
| 3 | mixed | A success and a failure, each with its own continuation |

[The entry contract](../test/s6/runtime.lang) relates the scalar to
the full search for every input. [The proof](../lib/s6/headline.lang)
uses a bit for a miss and a bit for a hit. Any valid verdict gives
these bits. The word alone cannot supply the witnesses. The Wasm
[validity tag](SAFETY.md#boundary-contract) is separate.

## One question at a time

Fix the client, slot, history, epoch, public assumptions and plans
available at that slot. The [outlook](../lib/s6/questions.lang)
includes waiting. Choose the plan before the external continuation.
For each pair, `runNow` supplies an execution. The current client
sees the given history by `fits`. For a fixed continuation, all
plans agree on each client's history through the present by `past`.
Applying the ledger to `fits` proves `unchanged` (P353-401).

Use `pairQ` to ask two questions at the same continuation. The
[client](../test/s6/client.lang) searches for growth and a receipt
together. Its idle hit is world `11` with a receipt at index zero.
Its miss is `00`. Two separate possibilities need not share a
witness. The [Boolean example](../test/s6/questions.lang) exhibits
each value and rules out their conjunction. A pair of headlines
such as `monitor` makes two separate claims.

The [modal operations](../lib/s6/modal.lang) keep the continuation
in `May` and require an inhabitant in `Must`. When evidence grows,
`retain` maps a surviving continuation back to the original domain.
It leaves the weather unchanged. Given a survivor, `refine` moves a
guarantee forward. With `forget`, a new witness gives an old one.
The client checks both laws on `Paid`. A change of plan, deadline,
validator set or public model calls for a fresh question.

A real guarantee needs a coverage argument. For each real continuation,
`Coverage` requires a compatible model point and a way to carry its
success to that continuation. The client must also supply a real
inhabitant. Samples do not establish coverage. An overapproximation
can include model examples with no real execution. Using an example
outside the model requires its realization.

## Why the search can answer

[The alternatives](../lib/s6/sums.lang) use a Boolean tag and a
dependent payload. `Either` has two branches. `Dec A` carries A or
a function from A to Empty. `Gap` keeps both predicates at one slot.
`Event` keeps the whole snapshot or a certified block. A `Verdict`
pairs its headline with a reason indexed by that headline, the domain
and the goal. The dependent case rule checks all four branches.

[Search](../lib/s6/search.lang) takes a predicate and a decision
at every point (P467-547). It checks both Boolean cases before
refuting a hit. For a dependent pair, search each fiber and then
the base. For a Boolean constraint the fiber is Unit or Empty.
This covers every retained world, including the empty domain.

Search for a hit and a miss. If no miss is possible, the pointwise
decision at any continuation gives a success or a contradiction.
If no hit is possible, a proposed success refutes that result. If
both are impossible, a continuation itself would yield a
contradiction. When both are possible, keep both witnesses.
The client uses `Either Unit A` for a partial result. Missing either
decision leaves `finish` incomplete. A resource refusal also supplies
no verdict.

## Reading the ledger

[The chain](../lib/s6/slot.lang) fixes one opportunity in one epoch
(N216-383). Three distinct validators must vote on the same valid
proposal. A and B are assumed available. The model assumes a locking
rule that permits at most one certified candidate in a run. Payment
x is eligible. It executes if the data reach the proposer by cutoff.
Under these premises the conditions are

```text
votes     = C or D or timely response from D
dataReady = X or timely data
payment   = votes and dataReady
```

A lever represents an achieved condition. A request has a different
[outlook](../lib/s6/branch.lang). Each retained world has two replies.
Acceptance realizes the plan. Refusal gives the idle run in that
same world. This example models one reply to the whole request.
Partial cooperation would need its own response model. Requesting
CX gives a mixed result even though secured CX guarantees payment.

Slot 41 is time zero. The early client receives the certificate at
one and the late client at two. The log is the suffix above the
checkpoint. Only a snapshot followed by one certificate yields a
block. A false block has index zero. Absence leaves no index.
The guest proves that visibility persists, histories extend and
local logs grow. At a shared index both clients read the same block
in that execution. This proves the [S5 obligations](LEDGER.md).

For delay one the early client asks `growsBy` for a strict height
increase and `by` for a `Final` receipt. [The two directions](../lib/s6/meaning.lang)
construct the evidence from a Boolean success and recover the
success from any such evidence. The receipt carries the index, its
bound and the test result. `clientMeaning` also accounts for delivery
at any time for either client. Even with CX, the late client sees
neither result at one. It sees both at two. The
[present receipt test](../test/s6/refuse/final-now.lang) refuses to
apply a forecast to the current log.

## Blockers, repairs and observations

With no further facts the [eight plans](../test/s6/forecasts.lang)
give the following results at slot 42.

| Secured | Growth | Payment |
|---|---|---|
| Idle | mixed | mixed |
| C | certain | mixed |
| D | certain | mixed |
| X | mixed | mixed |
| CX | certain | certain |
| DX | certain | certain |
| CD | certain | mixed |
| CDX | certain | certain |

If the client learns that D will respond and data will arrive, both
idle answers are certain. If D will be absent, both are impossible.
If D will respond but data will be late, only growth is certain.
Conflicting reports about D leave no world. The result is conflict
even with CDX. Silence before the deadline removes no world. Only
authenticated claims or explicit assumptions for this window may
restrict the mask. The program takes these as inputs.

[The cut proof](../lib/s6/repairs.lang) considers all values of
the final resources. Payment fails exactly when data are late or
both C and D are absent. Both can hold. For each blocker the guest
supplies a feasible case and rules out success wherever it holds.
Dropping the data condition allows CX. Dropping either absence allows
that validator with the data. Those witnesses prove minimality. A
miss by itself cannot identify which condition failed or why.

In world 01, securing C changes a miss to a hit. In world 10,
securing X does so. Both comparisons keep the world fixed. In
world 00, securing C still misses. A uniform repair must work in
every retained world (P425-464, N484-616).

For the full domain, world 00 is a necessary test since it belongs
to the domain. The proof `uniform` shows that passing there implies
passing everywhere. This justifies the shortcut under these gates.
If evidence excludes 00 or a lever can disrupt another condition,
recheck the premises. The ordinary forecast searches the given mask.

Order plans by inclusion of commitments. CX and DX each work in
every world. Every strict subplan misses in 00. The proof `complete`
shows that any successful plan includes CX or DX. Thus these are
all the minimal repairs. Cost and lead time are outside this order.
An expired deadline requires a new question and a new eligibility
check.

An [observation](../lib/s6/information.lang) settles a question when
equal observations force equal answers. D's status settles idle
growth. It leaves the two payment outcomes in 10 and 11 unresolved.
Data timing alone leaves 01 and 11 unresolved. With C secured, ask
about data. With X secured, ask about D. The same questions work
when a timely vote or timely data are already known. Learning a fact
restricts the domain. Securing a lever changes the run at a fixed
point of that domain.

## Fixed observations

Each row is a value of the S4 [Former interface](FINITE.md).
The bound counts available bit patterns. The class type and its
representatives determine which patterns are used.

| Former | Domain and complete observation | Bits | Bound |
|---|---|---:|---:|
| `eitherTags` | Plan with a proof of one repair inclusion, read the chosen side | 1 | 2 |
| `decTags` | Boolean with a decision of its truth, read the decision tag | 1 | 2 |
| `gapTags` | Slot with a gap for Empty readiness and Unit low result, read the tag | 1 | 2 |
| `verdictTags` | Constraint with an idle payment report, read the headline | 2 | 4 |
| `weatherObserver` | Weather, read both coordinates | 2 | 4 |
| `planObserver` | Plan, read all three commitments | 3 | 8 |
| `eventObserver` | Event, read snapshot mask or certificate bit with its tag | 5 | 32 |
| `runObserver` | Validated slot run, read plan and weather | 5 | 32 |
| `outlookObserver` | Fact history, ask membership at each weather pair | 4 | 16 |
| `responseObserver` | Fact history, ask membership at each weather pair and reply | 4 | 16 |
| `evidenceObserver` | Evidence, ask membership at each weather pair | 4 | 16 |

The [first eight](../lib/s6/windows.lang) use a constant dual
observer with Unit-prefix labels. Every prefix acts by identity. The map
back must realize each observed value. A snapshot has 16 possible
masks, so events use 18 of 32 codes. The run representative uses
the empty fact list. `runFactors` recovers the log for every client
and time, without recovering the snapshot. The gap row checks tags
at arbitrary slots for two fixed predicates. Service belongs to S7.

The [other three](../lib/s6/outlook.lang) act on every fact prefix.
Histories use ordered append. The request observer admits both replies
for each retained pair. Asking with the refusal reply recovers the
weather question. A singleton fact reaches every mask. S4 proves
that one weather question distinguishes any two distinct masks.
Agreement survives every further history by conjunction. Each
window checks reachability, restoration, exactness, stability and
factorization. This grants no observation of provenance, length,
arrival order or an arbitrary dependent proof.

[Evidence](KERNEL.md#evidence) adds facts to a point. Its meaning
is conjunction, with all four worlds initially open. Induction
proves agreement with the history interpretation. The paths for
exchange and retry change the index of `Possible`. Applying
[reportPath](../lib/s6/forecast.lang) gives a [dependent path of
whole reports](../lib/s6/evidence.lang) along each change. The [reason projection](../test/s6/evidence.lang)
tracks the moving headline as well. No choice of canonical witness
or equality of arbitrary histories is assumed.

## Scope

The example fixes four validators and three votes. The [protocol
requirements](../SPEC.md#protocol-parameters-from-the-outset)
remain n validators, quorum k, SLH-DSA votes and checked k-of-n
hash authorization for recovery. The optional value premise has
only public p, q, V and V*. The guest proves the finite model under
the stated assumptions. Protocol safety, service, cryptographic
verification and actual coverage require separate evidence.
