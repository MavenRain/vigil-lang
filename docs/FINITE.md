# Finite observations

What can a client keep when a history keeps growing? Fix the question
and the assumptions first. For one question about four worlds, four
bits suffice. The proofs give a history for every mask and a world
that tells any two different masks apart. A mask carries no provenance.

## Try it

Use the tools in [PIN](../PIN) from the repository root.

```text
make check-s4-laws
build/langc eval build/s4/suite.lang maskAt 1 0 1 0 1 0
```

The first four arguments are the answers at `00`, `01`, `10` and `11`.
The last two choose a world. This call returns `1`. The entry goes
through the representative, the class map and the answer on classes.
Its [contract](../test/s4/bits.lang) covers all six inputs.

The Makefile combines the [library](../lib/s4/) in dependency order
as `build/s4/library.lang`. It appends the [guest laws](../test/s4/)
to form `build/s4/suite.lang`. The checker accepts each as one file.
A separate file has no implicit definitions from the library.

To work in the [store](STORE.md), supply the pinned SQLite files.
Use a fresh database path.

```text
make build/store build/s4/library.lang
build/store init build/finite.db
build/store put build/finite.db build/s4/library.lang
build/store query build/finite.db signature Former
```

The query returns `fourWorlds`, `prefixObserver` and `switches`.
The suite adds a test with a spare bit pattern. Use a separate fresh
database for the suite.

## Choose a source

[History](../lib/s4/history.lang) defines `List A` as a natural length
and a vector of that length. Zero has a Unit payload. A successor has
an element and the rest. Induction on the length gives `listInd`,
ordered append and its laws. The [five enumerations](../lib/s4/enums.lang)
use Bool, Unit and products with dependent cases. These are closed
definitions in the limited base.

- `Cell E A` pairs a list of events with a payload. `unitCell` starts
  with the empty history. `bindCell` appends the history returned by
  the continuation after the original history. The proofs of both
  units and associativity allow changes in the payload type.
- `Observer E A` answers at every prefix. `now` reads at the empty
  prefix. `duplicate` returns the observer after each prefix. The first
  counit reduces by the empty prefix. The second uses `readAfter` and
  the right unit of append. `residual` uses associativity and gives
  coassociativity.

Neither construction supplies a bound on the history.

The S5 [confirmation window](LEDGER.md#histories-and-observations)
uses the dual with unbounded input histories. The answer only records
whether the current log is nonempty. A prefix acts by disjunction
on that one bit. The full height still requires a natural number.

## Build a checked observation

1. Choose a [signature](../lib/s4/signature.lang) with `cellSignature`
   or `dualSignature`. It carries the corresponding laws. The cell
   labels supply a prefix and suffix. The dual labels supply a prefix.
2. Pack a `Domain`. Give a state type, a map from states to the source,
   a step for every label and a path showing that each step agrees with
   the source action. This is where a restricted domain has to prove
   compatibility. A `Window` fixes the domain, question type, reply type
   and observation. `Same` compares the two complete answer functions
   within that window.
3. Pack a [presentation](../lib/s4/finite.lang). Supply the class type,
   its encoding, a map from states to classes, a representative for
   each class and the answers on classes. `Finite` checks a bit width
   `n`, a bound equal to `2^n`, a writer, a reader and a path from
   reading a written class back to the class. Width zero has one code.
   Because `Bits n` is inhabited for every `n`, `Finite` certifies
   nonempty finite types (`1 <= |C| <= 2^n`), so `Presentation` and
   `Former` require inhabited classes and states.
4. Supply all five proofs below. `Former` pairs the presentation with
   these proofs. The checker refuses missing fields and false paths.

| Proof | What it guarantees |
|---|---|
| `Reach` | Projecting the representative recovers each class. |
| `Restore` | The representative of a projected state answers like that state. |
| `Exact` | States with the same answers project to equal classes. |
| `Stable` | Every label takes related states to related states. |
| `Factors` | Answers read from a class agree with the original answers on every question. |

[Factorization](../lib/s4/quotient.lang) also gives the converse of
`Exact`. For a checked former `f`, apply `actCode f` to a label and a
class. It steps a representative and projects the result. The law
`descends` combines `Restore`, `Stable` and `Exact` to justify this
choice. `askAfter` recovers the original answer after that step.
An arbitrary continuation on payloads has no such permission.

[Encoded](../lib/s4/image.lang) witnesses a string in the image with
a state and a path. Writing a class gives such a string. Reading and
writing an encoded string recovers it. A [one-class example](../test/s4/spare.lang)
uses only `false` at width one. Extending the second law to the unused
`true` [fails](../test/s4/refuse/spare.lang).

## Three examples

**Prefixes.** In the [dual example](../lib/s4/dual.lang), the answer
is the most recent Bool or the initial value if no event has arrived.
`responds` holds for every input state, prefix and remaining history.
This compatible domain needs two states. Any new outlook needs its
own compatibility and bound.

**Four worlds.** A [fact](../lib/s4/facts.lang) retains a subset of the
four fixed worlds in N88-175. `know` combines facts by pointwise
conjunction. The empty history retains every world. The
[table](../lib/s4/worlds.lang) encodes the answer function in four bits.
A singleton reaches every mask, including the empty one. `distinguish`
returns a world and a proof that its answers differ for any two
distinct masks. Thus all 16 masks are necessary.

Appending the same tail combines each answer with the same fact.
Equality now gives equality after every tail. The empty tail proves
the reverse direction. Adding the same prefix preserves this relation
too. [Exchange and retry](../lib/s4/evidence.lang) preserve the answer
and its code. These paths leave the history intact. They grant no
equality of ledgers or validator sets. S6 checks the [Evidence
type](KERNEL.md#evidence) and separate [forecast windows](FORECAST.md#fixed-observations).
The request window keeps both replies possible for each retained
world. It needs the same four bits as the window for secured plans.
This relies on the stated response model.

**Two-sided contexts.** For a finite monoid `M`, a [twisted pair](../lib/s4/twist.lang)
`(a,b)` acts on `x` by `a*x*b`. Products use `(a*c,d*b)`. A second
context therefore composes with the first. Swap reverses products
and swaps back to the original pair. It supplies no inverse action.
`Related` compares answers in all contexts. `closedContexts` proves
closure under every prefix and suffix. The unit context recovers the
current answer. [Summarizing histories](../lib/s4/summary.lang)
gives a cell derivation for `M` and its twisted monoid.

The [machine](../lib/s4/machine.lang) composes two Boolean functions
in parallel. Reset after flip gives false. Flip after reset gives true.
There are 16 pairs and 256 twisted contexts. The
[observer](../lib/s4/switches.lang) sees only the first function.
A suffix can choose either input, so exactly four classes remain.
The hidden function can change without changing any answer.

The [S8 observations](PROTOCOL.md#fixed-observations) use the
stationary dual. Two ballots can have the same execution bit with
different signers. Verification needs the full evidence.

See [validation](VALIDATION.md) for the checked edits, scalar limits
and portable snapshots.
