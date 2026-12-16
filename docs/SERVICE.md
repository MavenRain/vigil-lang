# Service, restart and timed diagnosis

Can a pending payment reach every client before the value recovers?
In the [recovery trace](../test/s7/recovery.lang) the answer is yes.
The new authority starts service at slot 2. The payment arrives by
slot 3 at 20 out of 100. The same quote also occurs in a run that
never delivers the payment.

S7 checks the [guest library](../lib/s7/) with the Vigil kernel and
the [store](STORE.md). P and T refer to the pinned external
[design modules](VALIDATION.md). The proof uses the [S5 ledger](LEDGER.md)
and [S6 questions](FORECAST.md). S7 uses the existing primitives,
proof rules and store records. The comparison kit has no admission
authority.

## The four runs

At slot 0 the log contains one old block. The new payment x is
pending. The delay is one slot. Every run starts ready, without
excess faults, at full value. The first audit covers slots 0 and 1.

| Run bits | At slot 1 | Value at 1 | First audit | First Final for x |
|---|---|---|---|---|
| 00 ordinary | The payment has arrived. | 100 | Clear | Slot 1 |
| 01 partition | The network is unavailable. | 100 | Network gap at 1 | Never |
| 10 captured | The fault threshold is exceeded. | 20 | Value gap at 1 | Never |
| 11 restored | The same capture has occurred. | 20 | Value gap at 1 | Slot 3 |

These are all four cases of T27-245. The trace fixes one eligible
request with capacity for it. Clients share the synchronized view in
each run. [Stage order](../lib/s7/stages.lang) determines the notice
history at every slot. The [chain](../lib/s7/trace.lang) proves the
suffix, log extension and shared-position laws within each run.
The model takes any client type. Unit gives the single reader of T.

The old block is at index 0. The ledger adds index 1 only for the
ordered history of authorization followed by final payment. An
authorization alone leaves the old log unchanged. The payment test
fails at index 0. An index above 0 needs a bound that the old log
cannot supply. This proves absence at the old log. The
[client agreement law](../test/s7/trace.lang) covers any two readers.

## The conditional guarantee

A [workload](../lib/s7/workload.lang) fixes the chain, request type,
payment test, delay, admission, eligibility, excess faults and
readiness. Admission must be durable. Eligibility includes the
relevant conflict and expiry conditions. A pending request has
both witnesses at the start of the window.

Readiness is a technical premise. Audit network delivery, validator
availability, the epoch, candidate data, capacity and fair scheduling
independently of the receipt. In T only network readiness varies.
Excess refers to the fault threshold that can stop this service.
For example, two nonresponders can block three votes out of four.

For each slot s from t through `t + delta`, inclusive, Good requires
Ready and a refutation of Excess. [Service](../lib/s7/service.lang)
packages a workload with a proof that Good throughout implies
delivery. For each pending request and each client, delivery gives
a bounded index and a successful test in that client's log at the
deadline. [Horizon](../lib/s7/slots.lang) computes that deadline by
structural recursion over `delta`. It aligns with S6 `Outlook.by`
(`natAdd`) on closed slots and delays within the kernel recursion
and height bounds and at zero delay for an open start slot. A
taller log alone cannot prove delivery. The
[trace proof](../lib/s7/delivery.lang) covers every start slot,
including windows after completion. A new protocol owes its own
service proof (P238-241, P276-307).

### The optional value premise

Use only the public naturals p, q, V and V*. Require `p < q` and
`0 < V*`. Measure the quote V and the counterfactual baseline V*
in the same units under the same external conditions. Compare
the products exactly.

```text
Low   = q * V <= p * V*
High  = Not Low
loss  = Excess -> Low  at each world and slot
```

For p = 1, q = 5 and V* = 100, a quote of 20 is Low. Strictly
above 20 is High. The [economic route](../lib/s7/economy.lang)
applies loss at each slot. High there rules out Excess. With
readiness throughout, this gives Good throughout. One high quote
cannot cover the future. An expected or delayed loss cannot
discharge the pointwise premise. Leave the premise open if the
evidence is missing (P243-274, P294-314).

The [trace market](../lib/s7/market.lang) proves this implication
for the four runs. Low alone gives no proof of excess faults.
A separate [three-slot example](../test/s7/interrupt.lang) and its
[proofs](../test/s7/counter.lang) have a ready start and end. A
network failure or excess faults in the middle can each coexist
with a Final receipt at the deadline.

## What a missed deadline proves

[Through and Slot](../lib/s7/slots.lang) retain a slot and its
bounds. A zero delay still includes one slot. Structural search
splits zero from the successors and uses S6 dependent search for
the lower bound. Each test may depend on the bound evidence.
A hit retains the position and proof. A negative answer refutes
every possible witness (P563-596).

[Scan](../lib/s7/audit.lang) takes readiness decisions and decides
Low from each quote. It searches the inclusive window in order.
The S6 Gap at that same index carries a readiness refutation or
evidence of Low. If both hold there the decision chooses the
readiness failure. A Warning pairs the slot with this reason.

- `clear` takes a refutation of Warning. At each slot it rules out
  failed readiness and Low. The readiness decision supplies the
  positive witness. The economic route then gives delivery.
- `diagnose` takes a pending request and a client's refutation of
  its Final receipt at the deadline. A clear window would contradict
  that miss. The remaining decision contains a Warning.
- [Partial search](../lib/s7/partial.lang) first checks for a
  missing readiness sample anywhere in the window. Even a gap
  before a missing sample leaves the result incomplete. Once
  `completeWindow` recovers a window-scoped `WindowReady` decider,
  `partialScan`, `partialClear` and `partialDiagnose` certify a
  decision, delivery or warning without requiring readiness
  decisions outside the audited window. A timeout gives no evidence.

The audit uses the service proof, public quotes, pointwise loss and
readiness decisions (P600-632). A warning identifies a failed premise
of this guarantee. It cannot establish the cause of a particular
miss. In the partition the price stays high throughout the first
window. Both capture runs have the same slot 1 history, log and
quote. Their later outcomes differ.

## Restart without a price rebound

The [restart](../lib/s7/restart.lang) has a freeze f and a first
synchronized slot r with `f <= r`. The handoff supplies one
checkpoint extending every frozen log. Every restored client
extends that checkpoint. The third field supplies Good from r
onward. There is no bound on obtaining the restart.

1. `preserve` extends a receipt from any slot through f to the
   frozen log, moves it through the checkpoint and extends it to
   any later synchronized log. The receipt keeps its index.
2. `live` restricts the continuing service premises to the chosen
   window starting at or after r. It applies the service proof.
3. [Backlog](../lib/s7/queue.lang) takes a pending request at f.
   It requires eligibility through r, including every intervening
   slot. Either admission persists or there is a new admission
   at r. Delivery to every client follows by `r + delta`.
   This gives no guarantee for an expired or discarded request.

In the [restored run](../lib/s7/recovery.lang) f is 1 and r is 2.
The old payment at index 0 survives the handoff. The request for x
is still pending. Its new deadline is slot 3. The receipt at index
1 meets this deadline even though the earlier deadlines were missed.
The quote remains Low and the value warning still applies. This
route uses continuing service directly (P316-344, T247-281).

### Two forecasts for slot 3

At slot 1 the empty history fits two futures. Continued capture
misses and restoration delivers. The [first outlook](../lib/s7/outlook.lang)
gives a contingent verdict with both witnesses. At slot 2 the
second outlook assumes authenticated recovery, synchronization,
the checked handoff, retention and continuing service. The one
remaining future delivers. The guarantee includes that future
and a proof for every admitted case (T282-300).

The [guest laws](../test/s7/recovery.lang) check both outlooks
against the ledger at the same absolute deadline. Neither verdict
finalizes x. The notice records an assumption in this example.
[S8](PROTOCOL.md#a-change-of-authority) checks two recovery seals
on this handoff, retires the old authority and checks the next signed
ballot. Its [full restored run](../test/s8/whole.lang) keeps the
admission, eligibility and readiness fields. It derives excess
from the number of eligible responders. It checks the same deadline
after retention or readmission. The S7 notice alone is insufficient.

## Fixed observations

These are S4 `Former` values. Each uses the S6 fixed dual
observation. Every prefix acts by identity. The class map has representatives
and a finite code. The [laws](../test/s7/windows.lang) check the
chosen domains, round trips and bounds. The width bounds the
observation. The full terms and proofs can be larger.

| Former | Domain and observation | Bits |
|---|---|---|
| `throughWindow n` | A position through n, with its bound | n |
| `slotWindow t d` | A position from t through t + d, with both bounds | t + d |
| `traceRuns` | One of the four runs | 2 |
| `traceNotices` | Authorization or final payment | 1 |
| `traceLimits` | Network or value reason | 1 |
| `lowWindow` | Low at slot 0 of a valid quote on Unit | 1 |
| `warningWindow` | A run with a first-window warning, observed by reason | 1 |
| `reportWindow` | A run observed by its first report, including clear | 2 |

The [position code](../lib/s7/through.lang) is unary. The width is
a bound, with no claim of minimality. Spare patterns may decode to
the start. Search constructs evidence independently of decoding.
There is no uniform bound on all slots or prices.

The [report proof](../lib/s7/reports.lang) rules out a gap at
slot 0 in all four runs. This recovers the slot from a reason in
that one window. Expanding a report gives exactly the result of
the audit. The value report forgets which of two runs produced it.
No operation on this code predicts the later restart.

## Checked execution

Run `make check-s7-laws` and use `build/langc eval` with
`build/s7/library.lang`. The [ABI](../test/s7/library.abi) fixes
argument types and resource bounds. Each Nat argument is one
unsigned 64-bit word. Boolean inputs must be 0 or 1.

| Entry | Result |
|---|---|
| `publicProduct a b` | Exact product, two Wasm words with the low word first |
| `priceBand p q V base` | 0 if p is at least q or the baseline is zero, 1 for Low, 2 for High |
| `waiting stage` | Whether the request is pending at this trace stage |
| `acceptsX block`, `oldPayment block` | Payment tests on a Boolean block |
| `firstWarning a b` | For the two run bits, 0 clear, 1 network, 2 value |
| `receiptSeen a b s` | Whether x has a Final receipt at slot s in this run |
| `carriedIndex`, `retainedIndex` | Old and new receipt indices from the restored run |
| `recoveryForecast restored` | For 0 (before the announcement), 3 (mixed headline from the contingent verdict); for 1 (under the restart assumptions), 1 (certain headline from the guaranteed verdict) |

[Quote proofs](../lib/s7/quotes.lang) relate all three raw-input
codes (0 invalid, 1 Low, 2 High) to the exact predicates and derive
the valid-price bands. [Observation proofs](../lib/s7/observations.lang)
pin the three `firstWarning` codes (`reportWords` and
`warningWordMeaning`) and prove both directions for `receiptSeen`
and `waiting` across every client and slot. Boolean arguments
use a Wasm validity tag before the payload. Invalid encodings give
a zero tag and zero payload. A trap always fails. The scalar words
do not replace the evidence carried by the guest terms. See
[validation](VALIDATION.md) for the full checks.
