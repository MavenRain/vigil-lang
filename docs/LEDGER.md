# What a receipt keeps

A client has a receipt at index 1. Its old log has two blocks. The
checkpoint has three. The new client has four. Two blocks in the new
log pass the payment test. Which one does the receipt describe?

```text
make check-s5-laws
build/langc eval build/s5/suite.lang movedIndex
build/langc eval build/s5/suite.lang belowHead 2
build/langc eval build/s5/suite.lang latestBlock 0 1
```

The results are `1`, `0` and `1`. The index survives both extensions.
Index 2 is outside the original log. The last event in the short
observer example is 1.

The build joins the [S4 library](FINITE.md) and the [S5 definitions](../lib/s5/)
in dependency order. Use `build/s5/library.lang` for these definitions
alone. The suite adds the [models](../test/s5/models.lang), proofs,
contracts and [scalar examples](../test/s5/scalar.lang). The checker
has no implicit imports.

## Histories and observations

An `Observer E A` takes a list of local events to an answer. `now` asks
at the empty history. `after` consumes a prefix. `duplicate` supplies the
residual observer at every prefix. S4 proves the unit and composition
laws by induction on lists. S5 [checks their order](../test/s5/observer.lang)
and derives the [observer of a machine](../lib/s5/observer.lang). The
answer at the empty history is the output of the initial state. At
each head event, update the state and ask at the tail. Induction proves
uniqueness for any observer satisfying those two equations (P79-105).

The [history ledger](../lib/s5/history.lang) takes a history of validated
blocks. The empty history gives height zero. Adding a head puts it at
index zero and shifts every old lookup by one. Its height is the list
length. Induction proves that appending a suffix extends the log,
including agreement at every position already present.

The [confirmation window](../lib/s5/window.lang) fixes one question on
Bool blocks. Is any block confirmed? Its states are arbitrary histories.
Each state realizes the ledger observer after that history. Appending
the next prefix implements the dual action by `residual`. The answer
after append is the disjunction of the two nonempty tests. This gives
stability for every next prefix. The empty history and a single false
block represent the two classes. The checked S4 `Former` proves reach,
restoration, exactness, stability and factorization at width one.

The bit cannot recover a height, a block or a receipt. A history of one
false block and a history of two true blocks give the same bit. The
[negative tests](../test/s5/refuse/) reject attempts to use it as a
complete encoding. Pairing an unbounded height with a proof leaves
it unbounded. There is no general quotient operation for a ledger,
chain or receipt.

## The log and its common checkpoint

Use `le m n` for evidence of the natural comparison and `lt k n` for
`le (suc k) n`. The [order proof](../lib/s5/order.lang) eliminates the
impossible cases and cancels three successors to prove transitivity.
`growAt` applies transitivity to the successor of the index.

A [log](../lib/s5/log.lang) is a dependent pair. `cut B n f` has
`height` n and `block` f. The function needs an index and a strict
bound. There is no default value at a missing position. The application
supplies B, including block validation, parent commitments and ordered
execution results (P109-112).

`Agree B u v` takes any shared index and both bound proofs. It returns
a path between the selected blocks. `Extends B u v` pairs height growth
with that whole family. Equal heights alone say nothing about a fork.

Suppose u and v both extend into j. For a shared index, `common`
extends the bound from u to j. It uses that same proof in both paths
to the checkpoint block. The first path is the cap of a square. The
left wall is constant. The right wall follows the second path back
by inversion. The top joins the original blocks. Inversion itself
fills a square (Q1). Reversing a directed label cannot undo growth.

## What a chain promises

The [chain](../lib/s5/chain.lang) has five fields. Use ordered dependent
pairs and functions to define the fields and project their values.
The [projection laws](../test/s5/chain.lang) check both directions.
The name `at` already applies a path. The derived field `atLog` reads
the ledger at the history supplied by `seen`.

| Field | Obligation |
|---|---|
| `ledger` | Consume only a seen history to compute the log. |
| `seen` | Give the history for an execution, an honest client and a slot. |
| `chronological` | For ordered slots of one client, give a suffix and a path from the appended history to the later history. |
| `stable` | For those slots, give an extension of the local log. |
| `safe` | For one execution, give agreement for any two honest clients at any two slots. |

`Admitted` pairs an execution with its trust, network, fault and
participation evidence. `Honest` pairs a client with its membership
proof. The general record accepts these as parameters. A protocol model
supplies their predicates and the chain proofs. The S5 laws check these
packages polymorphically, while the two-execution example below fixes
validated Bool blocks and both honest clients directly. No market
observation can supply a missing safety proof.

The [S6 example](FORECAST.md) instantiates the same record for a
single opportunity after a checkpoint. Its two clients see a
certificate at different times. A plan fixes a run for every
compatible continuation. The current log is fixed by the observed
history. The [receipt proof](../lib/s6/meaning.lang) at a future
deadline cannot act as a [present receipt](../test/s6/refuse/final-now.lang).

In the [two executions](../test/s5/executions.lang), w is the first
validated block. Both clients receive the second block by slot 1.

| Client | At slot 0 | From slot 1 |
|---|---|---|
| Early | [w] | [w, true] |
| Late | [] | [w, true] |

The model constructs suffixes and proves local growth. Both views
extend into the full history of their own execution. `common` proves
safety even for the early client at 0 and the late client at 2.
The first blocks can differ across executions. `locality` applies
the ledger to a path of seen histories. It compares even different
executions when those histories agree.

## Transport and handoff

A [Final receipt](../lib/s5/receipt.lang) contains an index k, a proof
p that it is in range and evidence for the successful test on exactly
that block. `carry` keeps k and derives a new bound q. It transports
the evidence along the family that applies the test to the moving
block at k, using both p and q. The [laws](../test/s5/receipt.lang)
check this entire dependent result.

A `Handoff` chooses one anchor. `gather` supplies an extension from
every old honest client. `resume` supplies an extension to every
synchronized new client. `preserved` uses `carry` once on each side.
In the example, the early client's old blocks are [false, true].
The anchor adds false. The late client's synchronized log adds true.
A new search could pick 3. The proof keeps 1.

A conflicting pair of old logs rules out every possible anchor.
A shorter new view can still be catching up. The handoff describes
the synchronized state. [S8](PROTOCOL.md#a-change-of-authority)
checks separate endorsements on this anchor, installs a new roster
and epoch, and rules out a prior vote. Availability of the checkpoint,
consistent freezing and persistence remain deployment obligations
(P229-234). The S5 transport theorem applies to any handoff.

See [validation](VALIDATION.md) for edit replay, refusals, scalar
bounds and portable snapshots.
