# Vigil language specification

S1 records the decisions of 2026-12-14. S2 implements the
[proof kernel](docs/KERNEL.md) and [scalar admission](docs/SAFETY.md).
S3 uses both in the [checked codebase](docs/STORE.md).
S4 checks [finite observations](docs/FINITE.md) as guest definitions.
S5 checks [logs, chains and receipt transport](docs/LEDGER.md).
S6 checks [questions, forecasts and the slot 42 model](docs/FORECAST.md).
S7 checks [conditional service, restart and timed diagnosis](docs/SERVICE.md).
S8 checks [votes, agreement and authorized handoffs](docs/PROTOCOL.md).
S9 emits [one local wasm32 module for three roles](docs/ROLES.md).
S10 checks [bounded execution proofs](docs/STARK.md).
S11 emits [checkpoint and execution verifiers](docs/EVM.md).
S12 checks [Ligero on the same execution trace](docs/LIGERO.md).
[Status](docs/STATUS.md) lists what runs. The
[decision record](docs/PLAN.md#12-questions-for-s1) numbers the rulings
Q1 to Q14. R1 to R9 are the fixed requirements in the same plan.

## 1. Purpose

A client reads a finite history. It can show a receipt for a confirmed
payment, a possible reason for missing a deadline, or a plan sufficient
to meet it. Only the confirmed log can supply a receipt for the present.
A forecast cannot extend that log.

Fix a client, slot `t`, public model and observed history `h`. The meaning
of a program at `h` is the pair below. The second component answers a
question for each compatible continuation.

```text
(ledger h, fun plan goal u => goal (run h plan u))
```

The domain vocabulary comes only from the
[design](design/DESIGN.md#choose-the-meaning-first) and its three
literate modules. P, N and T followed by line numbers refer to
Progress, NextBlock and RecoveryTrace. Q3 keeps them outside this
repository. [Validation](docs/VALIDATION.md) pins their versions.
Sections 5 and 6 give types and equations in mathematical notation.
They do not promise new parser syntax.

## 2. Programs and admission

A text input supplies definitions of the form `def name : type := term`.
References must resolve. The checker elaborates all types, checks the
laws and records the resolved result. Only the compiler writes target
code. TinyCC builds the host. Its selected targets are a Wasm module
and EVM verifier bytecode.

Reject an undeclared name, a redefinition of a reserved name, an
unproved axiom, an unrestricted data declaration or an unlicensed type
former. Require complete matches, total primitives and structural
recursion or a checked decreasing measure. Reject cycles without a
termination proof. A design premise must be a visible parameter.
A timeout or missing proof cannot discharge it.

R1 and Q5 apply to every admitted program. Each entry must have a
checked bound on inputs, steps, stack and memory, including temporary
values and decoding. Refuse code generation if a bound, an array
index, a branch or an arithmetic result cannot be justified. A Nat
has mathematical natural number semantics. Use a proven word bound
or a sufficiently wide representation with a proved space bound.
Never substitute wraparound, a trap or a timeout for a result.

At the boundary, malformed input, refusal, missing votes and late
delivery are observations or explicit alternatives. Decoding is total.
An absent message before a deadline does not by itself remove a
continuation (N72-85). A host must meet its advertised resource and
import contract. Failure to supply that environment cannot be used as
evidence about the ledger.

### S2 entry contract

Check every declaration in source order. A scalar entry has zero to
16 arguments and a result, each of type Nat, Bool or Unit. The compiler
checks all such entries, including unused ones. Other definitions may
appear in proofs or in code that reduces to the scalar language.
They have no independent runtime entry. A reachable residual operation
outside that language prevents admission. No command skips the check.

Each input is an unsigned 64-bit word. Bool accepts 0 or 1 and Unit
accepts 0. Bad command arguments give a diagnostic. A Wasm export
with restricted inputs returns a validity word followed by its data.
On bad input all these words are zero. A natural result uses one to
four words, least significant first. Prove each intermediate fits
256 bits over the full input domain. A larger or unknown bound is a
compilation refusal. This is a restriction on admission. The meaning
of Nat remains exact. The [certificate rules](docs/SAFETY.md) specify
the instruction, stack, temporary storage and decoding limits.

### Protocol parameters from the outset

Q4 generalizes the [three distinct votes in the example](design/DESIGN.md#a-blockchain-that-can-explain-its-next-step).
Take `n` validators and quorum `k`, with `0 < k <= n`. Represent a
validator by a natural index with evidence that it is below `n`
(P117-135). For a candidate in the active authority and slot, count
each eligible signer at most once. At least `k` distinct valid votes
are required. Q7 requires [SLH-DSA](https://csrc.nist.gov/pubs/fips/205/final)
for those votes. A missing or invalid signature contributes no vote.

Check the candidate and the continuation of the confirmed prefix
before extending a log. A threshold alone cannot prove uniqueness.
For example, two quorums can overlap only in validators that signed
both candidates. Specify the fault and voting assumptions and prove
agreement for the protocol. The finite model assumes one certified
candidate per run (N332-336). Use `n = 4` and `k = 3` to test an
instance of the parameterized interface.

For a change of authority, Vigil must check a hash-based authorization
from at least `k` distinct members of the authorized set of `n` (Q9).
Check the intended handoff and its checkpoint. Domain-separate ordinary
votes from recovery authorizations so ordinary votes cannot be reused
as recovery endorsements. Retire the old signing authority on handoff
and bind ordinary votes to their authority and epoch so no ordinary
vote from a prior authority can be reinterpreted under the new
authority (T103-106, P229-230). The authorization and
the prefix and service proofs in sections 5 and 6 are separate
obligations. A bare `authorized` notice in the model does not perform
the signature checks.

These are protocol requirements on admitted evidence. They add no
general-purpose cryptography, network or clock primitive to the core.
S8 checks a [bounded instance](docs/PROTOCOL.md). The trusted round
fixes the network, authority, epoch, ordered roster, slot, prefix and
application validity rule. There are at most 32 positions per board,
64 packets per batch and 64 Boolean blocks per confirmed prefix.
Each packet names a signer and a locally observed arrival slot.
Verify pure SLH-DSA-SHA2-128s with empty context over the
[exact message](docs/PROTOCOL.md#signed-bytes) and a fixed domain.
A kernel context refuses more than 256 forced verifications.

Honest keys lock one choice per position. All keys that might violate
the lock belong to a fault set of size f. Require `n + f < 2k` for
the agreement proof. Consistent round assignment, authenticated
enrollment, key security and the connection between signatures and
honest actions are explicit assumptions. Use independent parameters
and locks for releases from one trust state. A change binds the old,
recovery and new boards, the exact common checkpoint and both slots.
Check distinct keys, unchanged network, a new authority ID and the
successor epoch. From the freeze, reject all candidates until the
authorized boundary. Then use only the installed authority. Enforcing
that state across restarts is an external obligation.

## 3. Type formers

Q2 closes the base at the needs of the design. A user-defined type
former must be a first-class finite observational quotient of a cell
monad or its dual (R3). The kit's
[former catalogue](formers/FORMERS.md) describes host facilities.
It grants no additional surface forms.

| Form | Role and limit | Witness |
|---|---|---|
| Two universe levels, dependent functions and pairs | Proof structure. Products are constant families. Large elimination expresses predicates. | P32-50, P117-123, P257-277 |
| Computational paths and dependent paths | Equality and indexed evidence. See the interval rules below. | P27-28, P52-56, N399-407 |
| Empty, Unit, Bool, finite enumerations and cases | Closed nullary alternatives required by the model. | P29-50, P535-536, N234-235, T27-31, T207-208 |
| Nat and List | Base data. Histories and heights can grow. A finite observer needs its own bound. | P30-31, P58-68, P79-86, P131-136 |
| Records and copatterns | Packages of the indicated fields and laws, expressed by functions and pairs. | P131-171, P257-299, N314-329, T94-100 |
| Closed tagged sums, indexed families and search | The specified alternatives carry payloads, witnesses, refutations and indices. Payloads holding `List` remain unbounded until bounded by an observer. Search needs an exhaustive finite domain. | P467-502, P515-542, P573-596, P606-632, N237-239, N583-585 |
| Evidence | One higher inductive presentation with two paths. Its observer must respect both. | N190-201 |

A closed presentation above does not license arbitrary new families.
In particular, a proof-level function space does not give a first-class
surface constructor for unbounded data. Require the quotient derivation
below for any exposed former. Leave an unproved derivation unavailable.

S2 implements the two levels, functions, pairs, paths, Empty, Unit,
Bool and Nat. The small universe supports Glue, equivalences with
contractible fibers, univalence and local propositional truncation.
Use [the kernel rules](docs/KERNEL.md) for the concrete syntax and
conversion rules. S4 derives `List A` as a length paired with that
many elements. It supplies append, induction and the five closed
enumerations with dependent cases. These definitions live in the
[guest library](lib/s4/). No new primitive or implicit import enters
the kernel. S5 uses dependent pairs and functions for the indicated
records. A constructor supplies all fields in order. Projecting a
field computes its value. Rebuilding the record from its fields gives
the original record. S6 derives [closed sums](lib/s6/sums.lang)
from a Boolean and an indexed payload. It derives
[verdicts](lib/s6/search.lang) from an answer and its reason.
The sole additional higher inductive type is `Evidence` for the
four-world facts. Its [eliminator](docs/KERNEL.md#evidence) requires
both path branches. No general family declaration is available.
S7 uses the same pairs and functions for service records and
reuses the S6 indexed `Gap`. The [slot search](lib/s7/slots.lang)
uses structural recursion on the upper bound.
S8 uses checked records for boards, packets and certificates.
The [two fixed verification forms](docs/KERNEL.md#protocol-evidence)
inspect products, functions and bounded numerals. A signature literal
expands to pairs of naturals. No new base type is available.

### Two kinds of dimension

Equality dimensions have endpoints, names, meet and join, with no
primitive equality negation (Q1). Invert an equality path by filling.
Given `p : x = y`, take a square with constant bottom `x`, left side
`p` and right side constant `x`. Its top runs from `y` to `x`. Use
such inverses in the common-checkpoint and evidence squares that
reverse equality paths (P152-156, N163-168). The design's primitive
reversal there is a requirement on the resulting path, not a primitive
negation of equality dimensions. Because equality expressions without
negation are monotone, transport and composition cannot be restricted
to one direction `0 -> 1`: S2 must supply bidirectional transport
(`0 -> 1` and `1 -> 0` with a constancy face `phi`, or directional
coercion `coe r -> s` reducing strictly when `r = s`) together with
bidirectional homogeneous composition (`0 -> 1` and `1 -> 0`, or
`hcom r -> s`) so dependent functions, `PathP`, `Glue` and
computational univalence compute without equality negation.

Twisted dimensions describe directed steps such as consuming a prefix
(P85-90) and extending a log (P142-143). For coordinate meet `&` and
join `+` in this display alone, use the following operations.

```text
zero = (0,1)                    one = (1,0)
rev (p,n) = (n,p)
meet (p,n) (q,m) = (p & q, n + m)
join (p,n) (q,m) = (p + q, n & m)
```

Substitute both coordinates together and preserve the dimension kind.
Swapping twice restores the pair. The coordinates need not be
complements. Reversing a label does not yield a proof of reverse log
extension. Check mixed substitutions, boundaries and composition
under substitution. Check transport and Glue before relying on them.

R3 also requires Glue, computational univalence and local truncation
in the kernel. Exercise those features and both connections in kernel
tests. They have no independent ledger operation in the design. Local
truncation cannot erase the witness that a client needs to explain a
verdict. The finite [probe](probe/interval.lang) checks only examples
using the seed's `Eq` and flags.

## 4. Structures and finite observations

A former carries its cell or dual signature, operations and laws,
observer, finite image, encoding and evidence. For each allowed
operation prove congruence on related inputs. Every permitted
observation must factor through the class map. Require a bound, a
code for each reachable class, a representative and both round trips
up to the stated relation. Keep the query and its assumptions fixed.

- A history uses the free monoid of events. For the free action on
  payloads, use a history paired with a payload. The unit has empty
  history. Substitution concatenates histories in order. Check both
  units and associativity by P58-68. The unbounded history is the input
  to the observer, never itself the claimed finite quotient.
- On the dual side, the observer of P79-105 gives a response at every
  prefix. Its counit is `now` and its comultiplication is `duplicate`.
  Empty prefix, `read-after` and `residual` give both counits and
  coassociativity. An outlook must separately supply its compatible
  domain and a finite observation bound (P374-397, P489-502).
- For N88-175, observe evidence by the worlds it retains. Meet of
  facts is pointwise conjunction, so appending the same tail preserves
  the observation. Taking the empty tail recovers the current answer.
  The table of four bits has exactly 16 classes. A singleton history
  reaches each mask. Asking about one world distinguishes different
  masks. This is a quotient for one fixed window. It proves no equality
  of provenance, full ledgers or arbitrary validator sets.
- For N190-201 the free additions to `none` respect exchange and retry.
  Interpret the paths by commutation and idempotence of conjunction.
  A report must transport its evidence too (N387-407).

For bidirectional observation, test the finite monoid construction
below against the prefix action (P85-94) and all-tail observation
(N157-175). Here `M` is a finite summary monoid with unit `e`, `o` its
observer and `op` the opposite multiplication.

```text
Tw M            = M x M^op
(a,b) * (c,d)   = (a*c, d*b)
(a,b) . x       = a*x*b
swap (a,b)      = (b,a)
x ~ y           iff o(a*x*b) = o(a*y*b) for every a,b in M
```

The unit is `(e,e)`. Check `(u*v).x = u.(v.x)`, involution and
`swap (u*v) = swap v * swap u`. Contexts compose by associativity, so
related summaries remain related when surrounded by the same prefix
and suffix. This swap reverses the order of contexts. It grants no
rollback operation.

### Checked interface in S4

The [library](docs/FINITE.md) checks the derivation as a dependent
pair, `Former`. Its `Signature` selects the cell or dual and carries
the corresponding laws. A `Domain` realizes each state in that
signature. It supplies a step and a proof that each step realizes
the chosen action. Cells admit all pairs of history prefixes and
suffixes. Duals admit all prefixes. Raw bind and duplicate have laws
on the source. A quotient admits only the operations proved for it.

A `Window` fixes that domain and the complete question and answer
function. Put assumptions in the domain or the fixed observation.
Related states agree on every question in this window. A `Presentation` selects a class type, a map to classes,
representatives and an answer on classes. It must bound the classes by
a fixed bit width and prove that reading a written class recovers it.
Because every fixed-width bit tuple is inhabited, `Finite` certifies
nonempty finite types (`1 <= |C| <= 2^n`), so a `Presentation` or
`Former` has inhabited classes and states. Re-encoding recovers every
reachable string. Spare bit patterns need no representative.

To form a `Former`, prove both representative laws, exactness,
stability and factorization. Exactness sends related states to equal
classes. Factorization gives the converse. Stability quantifies over
all labels, including the suffix on the cell side. Therefore applying
a label to a representative and then projecting agrees with stepping
the original state. No operation can use this interface on a bare
presentation.

### One ledger observation in S5

The [confirmation window](lib/s5/window.lang) fixes Bool blocks and
asks if the validated history contains a block. Its dual source is the
history ledger after each prefix. The next prefix acts by ordered
append. The empty history and a single false block represent the two
classes. A one-bit code suffices because nonemptiness after append is
disjunction. This derivation licenses only the fixed observation and
its proved actions. The log and receipt records below remain proof
structure. A height with evidence still has no uniform finite bound.

### Forecast observations in S6

The [eleven windows](docs/FORECAST.md#fixed-observations) bind each
question to a source domain. A fixed value can show its tag, with
two bits for a verdict and one for either side of a sum. This gives
no operation to recover an arbitrary payload. A snapshot event keeps
the four-bit constraint. A certificate event keeps a Boolean. Their
tagged code uses five bits. A run retains a three-bit plan and a
two-bit weather pair for log queries above one checkpoint.

The two outlooks fix the same four weather pairs. The request model
also admits both replies for each pair. In both models a history
requires four bits to answer membership. A list of arbitrary length
or a value of `Evidence` has this same finite meaning. Each action
of adding facts must preserve agreement under the chosen observation.
These bounds say nothing about storage for a full history or proof.

### Service observations in S7

The [eight observations](docs/SERVICE.md#fixed-observations) use the
S6 fixed dual observation under the S4 `Former` rules. For fixed n, a position through n takes n
unary bits. Restrict the lower bound to t for a window ending at
`t + delta`. Search retains the evidence for both bounds. No fixed
width covers arbitrary endpoints.

The recovery model uses two bits for a run and one each for a notice
and a reason. One bit answers Low for a single valid quote. In the
first window any warning is at slot 1. A reason then takes one bit.
The report with a clear case takes two. It cannot distinguish a
persistent capture from a later restart.

### Protocol observations in S8

The [four fixed windows](docs/PROTOCOL.md#fixed-observations) carry
the S4 derivation. Observe positions below m + 1 with m unary bits
and counts through n with n bits. A choice bit or request tag has
two classes. The tag determines which check to request. None of
these observations grants authority to append or recover.

### Role observations in S9

The [stationary windows](docs/ROLES.md#checked-observations-and-erasure)
retain three counts, a phase, two four-world predicates or two
service samples. Their respective bounds are 512, 4, 256 and 64.
The full inputs and proofs remain separate from these projections.
There is no change to the interval, the base or the term encoding.

## 5. Core types

Use `A -> B` for functions, `Pi x:A. B x` for a dependent function,
`Sigma x:A. B x` for a witness paired with evidence, and `A x B` for
a product. Use `=` between values for a path. A record includes all
its stated obligations. These are the design's types and their
definitions, including derived predicates. Field names abbreviate
projections.

### Values and observations

| Type | Meaning | Source |
|---|---|---|
| `Path A x y`, `PathP F x y` | A path with endpoints x and y, in a constant or varying family F. | P27-28, P52-56, N399-401 |
| `Empty`, `Unit`, `Bool` | No constructors, just `unit`, or `true` and `false`, respectively. | P29, P40-50 |
| `Holds b`, `Not A` | Unit for true, Empty for false. Refutation is `A -> Empty`. | P48-50, P251-252 |
| `Nat`, `List A` | Zero or successor. Empty list or a head followed by a tail. | P30-31, P58-68, P117-129 |
| `E, B, World, Client, Request` | Parameters for event, validated block, execution, client and request. Slot and height use Nat. | P131-136, P158-171, P276-289 |
| `Observer E A` | `List E -> A`. The same finite input gives the same answer. | P79-86, P173-174 |
| `Log B` | Height and `block : Pi i:Nat. i < height -> B`. | P131-136 |
| `Agree u v`, `u <=log v` | Equal blocks at every shared index for all valid bounds. Extension also requires `height u <= height v`. | P138-143 |
| `Chain E B World Client` | `ledger : Observer E (Log B)`, `seen : World -> Client -> Nat -> List E`, chronology, stability and safety. | P158-171 |
| `Final test h` | `Sigma i:Nat. Sigma p:(i < height h). Holds (test (block h i p))`. | P194-207 |
| `Handoff old new` | One anchor, every old honest log extending into it and every new synchronized log extending it. | P216-234 |
| `Rules`, `Validator n` | Board size and quorum with bounds. An index with proof it is below n. | Q4 |
| `Round`, `Ballot`, `Approved` | Trusted context, proposed block with deliveries, and evidence of a matching valid extension with sufficient verified voters. | Q4, Q7 |
| `Trust8`, `Destination`, `Authorized` | Trusted outgoing authority and recovery board, intended successor with slots and checkpoint, and retirement with enough valid seals on the handoff anchor. | Q9 |
| `Deployment`, `Pipeline` | Workload with active rounds and responders. Given readiness, supply a scheduling, execution and dissemination witness for each pending request. | Q4, P276-299 |

### Forecasts and explanations

Write `U` for `K h` and `P` for `Plan h` in the formulas below. A plan
is chosen before the unknown continuation. Include waiting. The
[design](design/DESIGN.md#choose-the-meaning-first) calls an absolute
deadline `d`. In the module, supply a delay such that `d = t + delay`.

| Type | Meaning | Source |
|---|---|---|
| `K h`, `Plan h`, `Goal` | Compatible continuations, available interventions and `World -> Type`. The public model and h determine the first two. | Design, "Choose the meaning first", P355-365, P374-397 |
| `Outlook` | At a chain, client, time and history, a total `run : P -> U -> World` with `fits` and `past`. | P374-383 |
| `Question U A` | `U -> A`. Fixing a plan pulls a goal back to a predicate `g` on U. | P368-390 |
| `May g`, `Must g`, `Fails g u` | `Sigma u:U. g u`, `U x (Pi u:U. g u)`, and `Not (g u)`. Must requires an inhabitant. | P405-415 |
| `Dec A`, `Search U` | Evidence for A or its refutation. Search takes a predicate g and pointwise decisions to `Dec (May g)`. | P473-475, P489-493 |
| `Verdict g`, `Answer` | Four evidence cases and their four lossy headlines, given in section 6. Keep the evidence. | P467-471, P535-547 |
| `Repair goal a`, `Minimal smaller goal a` | `Must (goal a)`, with a miss for every strictly smaller plan in the minimal case. | P425-430 |
| `Counterfactual goal a b` | A single u with `Fails (goal a) u` and `goal b u`. | P432-434 |
| `Blocks g condition` | `May condition` and a refutation of g wherever the condition holds. | P436-442 |
| `Settles g observe` | For any u and v, equal observations imply equal Boolean answers. | P444-445 |

### Service, recovery and the finite instances

| Type | Meaning | Source |
|---|---|---|
| `During t delta F` | F at every slot s with `t <= s <= t + delta`. | P254-255 |
| `Economy World Excess` | Naturals `p < q`, value V, positive baseline V* indexed by world and slot, and `loss : Excess -> Low` at each point. | P243-274 |
| `Low`, `High` | `q * V <= p * V*` and its refutation. Equality is low. | P264-268, T162-188 |
| `Service` | For chain, request and delay delta, a payment test, `pending`, `Excess`, `Ready` and the service theorem. | P276-292, P302-307 |
| `pending w x t` | Admission and eligibility predicate for request x at slot t. | P280, P287-289, P306-307 |
| `Good`, `Delivers w t` | Readiness and no excess faults. Delivery requires final payment for every request pending at t and every client by `t + delta`. | P284-292 |
| `Restart f r` | `f <= r`, a handoff between the logs at f and r, and Good at all slots from r. | P316-344 |
| `Through n`, `Slot t delta` | A natural with evidence it is at most n. A slot is through `t + delta` with lower bound t. | P573-596 |
| `Gap s`, `Warning t` | Failure of readiness or evidence of Low at s. A warning witnesses a slot and its gap within the window. | P606-621 |
| `Weather`, `Fact`, `Possible f` | Two bits for D and data delivery, a predicate `Weather -> Bool` and a weather paired with evidence that f holds. | N18-19, N40-47, N62-66 |
| `Table`, `SameFuture h k` | Four bits. Agreement of `know` for every common appended tail. | N118-158 |
| `Evidence` | Empty evidence, addition of a fact, a swap path and a retry path. | N190-201 |
| Slot 42 `Plan`, `Run`, `Client`, `Event` | Three controls, facts with an action and a compatible future, early or late client, snapshot or certification. | N54-60, N72-78, N221-222, N226-245 |
| `Either A B` | A left witness of A or a right witness of B for the repair alternatives. | N583-595 |
| Recovery `Run`, `Notice`, `Limit` | Ordinary, partitioned, captured or restored execution. Authorization or final payment. Network or value gap. | T27-41, T207-219 |

## 6. Core operations and laws

Types below suppress fixed parameters, including the client, chain,
world, history and model. Use the projections of the records in
section 5 with the indicated types. A named proof is an obligation
or a derived result, never a new axiom.

### Values, paths and finality

| Operation | Type and law | Source |
|---|---|---|
| Abstraction, application, pairing and projections | Introduce and use Pi and Sigma. Project `x : A` before its payload `B x`. | P32-38, P79-94, P205-214 |
| Cases, `absurd`, `and`, `or`, `neg` | Exhaust finite alternatives. `Empty -> A` has no cases. Binary and unary Boolean operations return Bool. | P40-50, N30-38 |
| Successor, recursion, `+`, `*`, `<=`, `<` | Successor takes Nat to Nat. Addition and multiplication take two naturals to Nat. Order yields a type by recursion. `i < n` means `suc i <= n`. | P30, P117-129, P255-268, T128-134 |
| `[]`, cons, `++` | Build lists. Append two lists of the same type by recursion. Empty list is a two-sided unit and append is associative. | P31, P58-68 |
| Path abstraction, application, `refl`, `cong` | Abstract a dimension or evaluate at a dimension. A constant path witnesses `x = x`. A function sends `x = y` to `f x = f y`. | P52-56, N399-407 |
| Inversion, `hcomp`, `transp` | Invert by filling. Compose compatible sides from a cap in one type (`0 -> 1` and `1 -> 0`, or `hcom r -> s`). Transport bidirectionally along `F` (`0 -> 1` and `1 -> 0` with constancy face `phi`, or `coe r -> s` reducing strictly when `r = s`). The checkpoint square takes `x = z` and `y = z` to `x = y`. | P152-156, P203-214, N163-175, N628-631 |
| `now`, `after`, `duplicate` | `now o = o []`. `after u o v = o (u ++ v)`. `duplicate o u = after u o`. Reading after u yields `o u`. Consuming u then v consumes `u ++ v`. | P79-105 |
| `at`, `locality` | `at w c t = ledger (seen w c t) : Log B`. Equal observations yield equal logs. | P158-175 |
| `common` | Extensions of u and v into one checkpoint give `Agree u v`. | P145-156, P189-192 |
| `carry`, `preserved` | `u <=log v -> Final test u -> Final test v`. Keep the index, extend its bound and transport the test witness along the block path. Apply twice across a handoff. | P209-226 |

**Safety.** For one execution, every later observation history is an
extension of the earlier one for that client. The client's log extends.
Any two honest clients agree at all shared positions, including at
different slots. A new authority starts from an anchor extending all
prior confirmations. Equal heights alone do not suffice. Safety makes
no comparison across different possible executions (P166-192).

### Checked finality interface in S5

The [observer](lib/s5/observer.lang) uses the S4 list and prefix laws.
Induction proves that the initial output and one-event step determine
the answer to every finite history. The [history ledger](lib/s5/history.lang)
gives ordered, zero-based access to validated blocks. Each access needs
a proof of `lt k n`, defined as `le (suc k) n`. The [order](lib/s5/order.lang)
computes through the natural comparisons. Growth extends a bound by
transitivity. [Common agreement](lib/s5/log.lang) uses one bound at
the checkpoint and fills the square with equality inversion by Q1.

The [chain](lib/s5/chain.lang) spells the derived field `atLog` since
`at` applies a path. Chronology gives a suffix and an append path.
Stability and safety are separate fields. Use admitted executions
with explicit trust, network, fault and participation assumptions.
Quantify over honest clients. Locality compares even different
executions given equal seen histories. Price supplies no safety proof.

The [receipt](lib/s5/receipt.lang) moves by coercion in the family of
successful tests along the block path. The two extensions in a handoff
pass through the same anchor. Gather all old honest clients and resume
all synchronized new ones. Keep epoch authentication, old authority
retirement and checkpoint availability as separate obligations.

### Forecasts

| Operation | Type and law | Source |
|---|---|---|
| `run`, `fits`, `past` | `P -> U -> World`. The current client sees h. For any one u, all plans agree on every client's past through t. Account for refused interventions. | P355-365, P374-383 |
| `by`, `growsBy` | For a block test, delay, plan and u, ask for Final at the deadline. For growth, compare current height strictly with deadline height in that run. Both yield types. | P385-390 |
| `pairQ` | `Question U A -> Question U B -> Question U (A x B)`. Pair answers at one u before quantifying. | P368-372, P399-401 |
| `refine`, `forget` | With `keep : V -> U` and a witness of V, carry `Must g` to `Must (g . keep)`. Carry `May (g . keep)` back to `May g`. | P417-423, P448-451 |
| `risk`, recommend, request information | `Blocks g c -> May (Fails g)`. Exhibit one plan with Minimal, or an observation with Settles. Equal answers must force equal outcomes. | P425-464, N594-610, N618-641 |
| `searchBool`, `searchHolds`, `searchSigma` | Exhaust Bool and the witnesses of a Boolean fact. Search a dependent sum by searching each fiber and the base. | P515-533 |
| `classify`, `answer` | `Search U -> (g : U -> Type) -> (Pi u:U. Dec (g u)) -> Verdict g`. Project the headline `Verdict g -> Answer`. | P467-508, P535-547 |

Search for a hit and for a miss. In this table "no" means a checked
refutation. Retain the witnesses alongside the headline.

| Hit | Miss | Verdict evidence (P467-502) | Headline (P535-542) |
|---|---|---|---|
| Yes | No | `guaranteed` with `Must g` | `certain` |
| No | Yes | `ruledOut` with `Must (Fails g)` | `impossible` |
| Yes | Yes | `contingent` with both examples | `mixed` |
| No | No | `inconsistent` with `Not U` | `conflict` |

An incomplete search has no verdict (P507-508). A guarantee requires
coverage of the actual continuations. An overapproximation can contain
unrealizable examples. A sample cannot prove coverage. Preserve the
plan, deadline, validator set and model across refinement. If one
changes, ask a new question (P393-401, P448-457). Choosing a different
plan after learning each u does not exhibit a repair.

### Checked forecast interface in S6

The guest spells the question `ForecastQ` and the execution field
`runNow`. The outlook includes a distinguished plan for waiting.
The signature `Search` packages its domain with exhaustive search at
level one. At a fixed domain, `classify` takes that search function
directly. Its negative case needs a function to `Empty`. The
[client](test/s6/client.lang) checks that either unfinished decision
leaves the result incomplete. Only two completed decisions produce a
verdict. It also pairs growth and payment before looking for a witness.

For the [example](docs/FORECAST.md), fix the checkpoint, epoch,
one valid proposal opportunity, eligible payment x and client.
Slot 41 is time zero. The early client receives a certificate at
one and the late client at two. The first payment question has
delay one. A and B are available. The third vote and timely data
can each be secured or supplied by the continuation. The empty log
has no index. A certified empty block has a false bit at index zero.
The guest proves both directions between these Boolean questions
and the ledger predicates, including the bounded receipt index.
The scalar entry returns a number from zero through three. The full
report and its dependent paths remain checked terms.

### Finite observations and service

| Operation | Type and law | Source |
|---|---|---|
| `votes`, `dataReady`, `payment` | In the four-validator instance, `Plan -> Weather -> Bool`. C or D suffices with A and B. Payment also requires timely data. Both forecasts must agree with the corresponding ledger tests in both directions. | N54-78, N345-382 |
| `meet`, `know`, `worlds` | Intersect two facts pointwise. Fold a list of facts from the all-worlds fact to a Fact. Search `Possible f`. | N40-52, N82-96 |
| `encode`, `decode`, `extendSame`, `observeNow` | Fact to Table and back in order 00, 01, 10, 11. Both round trips are identities. Current agreement gives SameFuture and conversely. | N118-175 |
| `none`, `add`, `swap`, `retry`, `meaning` | Start empty or add a Fact to Evidence. Exchange adjacent facts or identify duplicate additions by paths. Map Evidence to Fact, respecting both paths. | N190-201 |
| `report`, `reportPath` | Given retained worlds and a test, classify the test on those worlds. A path between constraints induces a dependent path of whole verdicts. | N393-407 |
| `exclude`, `serve`, `economic` | `High -> Not Excess` under loss. Service takes Good throughout the window to Delivers. The economic route supplies Good from Ready and High throughout. | P257-299 |
| `live`, `backlog` | With Restart, `r <= t -> Delivers w t`. With an eligible frozen request and a witness carrying admission to r, deliver to each client by `r + delta`. | P326-344 |
| `slots`, `checkGap`, `scan` | Search the inclusive window. Decide Gap at a slot and Warning over the window. | P563-596, P606-621 |
| `clear`, `diagnose` | Under the audit premises, `Not (Warning t) -> Delivers w t`. Given a pending request and a client's proof of a missed deadline, return `Warning t`. | P600-632, T210-228 |
| `intersection`, `voteAgreement`, `safeViews` | Derive a shared honest index from two quorums and the strict fault bound. Apply the lock. Compare each shared block of two certified views in the same schedule. | Q4, Q7 |
| `authorize`, `install`, `retiredVote`, `recoveryAgreement` | Check the separate quorum on the handoff. Install the new authority and anchor. Exclude stale votes. Under recovery locks and the recovery fault bound, two releases agree. | Q9 |
| `missingThreshold`, `deliver` | Count m missing positions once. Excess means that `k + m <= n` is false. Use Good throughout the window and the pipeline to derive service for every client. | P276-299, Q4 |

The [S7 implementation](lib/s7/) uses checked pairs and functions.
`Workload` bundles the chain, request type, delay, payment test,
separate `admitted` and `eligible` predicates (whose product defines
`pending`), excess faults and readiness; `Due` names the Final
receipt at the deadline. `horizon` adds one successor per tick by
structural recursion over delay. It proves that the deadline is at
least t, and aligns definitionally with S6 `Outlook.by` (`natAdd`)
on closed inputs within the kernel recursion and height bounds and
at delay zero for open t. Open-slot alignment for positive delays
awaits arithmetic peeling. The search tests the allowed slots in
increasing order. At each slot it uses the indexed S6 `Gap`. A
readiness failure takes priority if both reasons hold there.
`Samples` (following P558-560) gives a bounded-window readiness
decision or marks it missing while keeping the public quote total.
`completeWindow` checks every slot in the window before recovering
`WindowReady`, allowing `partialScan`, `partialClear` and
`partialDiagnose` to certify outcomes without a global readiness
decider over slots outside the window. Missing evidence or resource
exhaustion supplies neither a warning nor a proof of its absence.

`preserve` carries an earlier Final receipt to any synchronized
client through the common checkpoint. It keeps the original index.
`backlog` separately requires pending evidence at the freeze and a
`Requeue` witness (eligibility throughout the closed interval plus
retention or readmission at r, following P321-323, P340-344). Its
deadline starts at restoration.

The [scalar observations](docs/SERVICE.md#checked-execution) include
the exact product, quote comparison, first report, receipt indices,
receipt test, stage waiting test and two forecast headlines. The
quote comparison returns 0 for an invalid ratio or zero baseline, 1
for Low and 2 for High. Guest proofs connect all three quote codes,
all three first-warning codes, the waiting test and the receipt test
to the ledger and audit predicates. No entry authenticates a
recovery notice.

**Economic liveness.** Use public parameters p, q, V and V* only (Q8).
The optional loss premise relates the service fault threshold to Low.
Assume technical readiness and `q * V > p * V*` throughout the service
window. Then each eligible admission gets its deadline. A miss refutes
the conjunction. A failed premise alone predicts no miss. A value
observation at one slot cannot establish the whole window (P238-246,
P302-314).

**Recoverability.** From the first synchronized slot r after checked
restoration, service must hold onward. A frozen request also needs
continued eligibility and retention or readmission. There is no bound
on obtaining restoration and no price rebound premise (P316-344,
[three laws](design/DESIGN.md#three-laws-with-different-premises)).

**Required examples.** With only A and B secured, both outcomes are
mixed. For the slot 42 payment, late data alone blocks success. So does
having neither C nor D. The two minimal repairs secure timely delivery
with C or with D. After securing C, ask about delivery. Contradictory
reports on D yield conflict (N440-482, N583-616, N639-676). In the
recovery trace, a partition can halt service at full value. Capture
can halt it at 20 out of 100. A synchronized restart at slot 2 gives
the retained request a receipt by slot 3 at that same value. The
forecast depends on continuing service (T27-41, T162-193, T198-245,
T249-300).

## 7. Checked definitions and transactions

R7 and R8 apply to the codebase, separate from the chain. SQLite holds
definitions, names, dependency edges, tests, contracts and proofs. A
definition is immutable. Its identity covers its resolved syntax tree,
every reference by target hash and every inferred type in resolved
form. Store the checked type. Namespace names are metadata. Renaming
repoints a name and does constant work with respect to callers.

1. Resolve and check the candidate definitions against one checked
   state. Add new hashes and prepare the name changes together.
2. If the resolved type stays the same, rehash affected dependents
   with the new references and reuse their typing. In a dependent
   system, record the conversion obligations that depended on the old
   body. Their validity must be established before reuse is sound.
3. If the type changes, even through inference, update and check every
   affected dependent in the same transaction. In either case rerun
   all affected tests, definition contracts and proofs before commit.
4. Publish only the whole checked result. A concurrent reader sees
   either the old or the new state. On failure keep the old state.
   Name the definition, contract or type constraint at fault and give a
   stable identifier for details. Support queries for callers, types,
   dependents and matching signatures.

Q11 requires one portable file containing all changes committed at
the selected snapshot. A live WAL can hold committed pages absent
from the main file. Use a consistent SQLite snapshot, finish and close
the output, then verify it independently. A successful integrity
check alone cannot detect stale content. See the
[copy experiment](probe/CAPABILITY.md#12-sqlite-and-portable-snapshots).

### S3 checked store

In S3 a namespace path is one identifier with `__` between parts.
Local binders take precedence. Each name has a stable slot. Different
slots can point to the same content. Each reference records its slot
for future updates and its target identity for the resolved tree.
The [identity input](docs/STORE.md#identity) includes the checked
term, all inferred types and the conversion record. The `t3-` prefix
marks a local test identity. The S10 proof hashes are separate.
S8 appends records for vote and recovery checks with four and six
operands. Keep the operands and signature bytes in the derivation.
Recheck them on admission and on affected replay. The store digest
can never substitute for protocol evidence.

The unit of change is one file of Vigil definitions. References can
use the current codebase and earlier declarations in the file. The
proposed graph must be acyclic. A test must compute to true. Contracts
and proofs must check as paths, possibly under binders. Those roles
survive renaming. A type query uses current names. A signature query
checks conversion in the kernel.

For reuse, replay comparisons in the proposed environment, including
their faces, branch outcomes and exposed heads. A different type or
inferred head requires a fresh check through the affected graph. Check
every scalar bound again. A fresh snapshot audit checks current terms
from source and compares all stored content to the pinned read.

The first successful proof attachment, VST1 or VLG1, adds the strict
version 4 execution table. Store up to eight canonical claims and their
full proofs. Verify them against the freshly checked program in the same
transaction. Reject any edit that invalidates a pinned proof.
Ordinary names remain metadata. Protect the required interface
and any pinned replay subject without walking callers. Include
the exact claim and proof bytes in the snapshot stamp and audit.

## 8. Host, targets and execution proofs

The [pinned host](PIN) builds `langc`. The [probe](probe/CAPABILITY.md)
found bounded memory, 64-bit arithmetic and a working Wasm emitter for
the sample. It also exhibited a checked and compiled constant that
traps. Validation of a module alone cannot establish R1.

- **Wasm (Q13).** Emit one wasm32 module with node, validator and
  light client roles and explicit host imports. Target Node, wasmtime
  and browsers. Check every access, allocation and call against the
  entry bounds. Permit no reachable trap or `unreachable` instruction.
  Retain computational witnesses needed for answers. Erase evidence
  only after checking that erasure preserves the observable result.
  S9 fixes the [word interface](docs/ROLES.md) for the three roles,
  forecast and audit. Closed signed packets are checked at admission.
  The module accepts deliveries for those packets. Require an exact
  frame and all applicable certificates. In particular a post-recovery
  vote cannot replace the separate recovery quorum. The only import
  is a bounded read of the host context. Every nonzero response must
  force zero on all five entries. The host pins the active snapshot,
  arrival times, fault assumptions and durable locks. Recheck the
  path to the full result on every input before selecting an entry.
  A store match requires fresh admission and exact module bytes.
- **EVM (Q12).** Emit verifier bytecode for both checkpoints and
  execution proofs. Use the same verifier definition as Wasm. Start
  with Sepolia and Adiri. Bound encoded inputs and all work, derive
  the worst-case gas bound and measure it locally. Include rejection
  paths. Return false for invalid evidence. Supplying the required
  gas is a caller obligation.
- **All executions (Q6).** Use one machine trace format covering
  ledger transitions, client diagnosis and checker replay. State
  which program, public inputs and results the trace binds and which
  witness data stays private. A proof attests that the checked program
  produced that result from those inputs. It cannot certify that an
  external model covers reality.
- **Proof order (R6).** Start with a hash-based STARK with FRI. Mask
  the trace and FRI queries. Add Ligero over the same trace. Require
  zero knowledge and post-quantum soundness without lattice assumptions.
  Specify the relation, leakage, parameters and supporting analysis
  before making either claim. Q10 requires separate hash choices for
  definitions, traces and the verifier after measuring proof and
  verification costs. The choices must still agree wherever prover and
  verifier compute the same commitment.

### S10 execution relation

Use the [VST1 relation and encoding](docs/STARK.md) for the five
certified role graphs, a joint node and light decision, and the
checked replay step. The program digest binds resolved definitions,
checked images, interface names, instructions, bounds and module.
Bind the entry, public words including the veto, visibility and exact
result. Four private delivery words are optional for node and light.
A joint proof shares the input wires. For replay, bind the subject
and reconstruct each observation in the kernel before proving the
guest decision fold. Keep preprocessing and physical delivery outside
the claim.

Use a fixed arithmetic circuit with a zero anchor, immediate row
order, range and copy constraints, public result checks and a zero
suffix. Reject an invalid claim or proof. A checked rejection word
can be a valid result. Bound the trace at 65536 rows and the proof
input at 2 MiB. The verifier derives the exact length and rejects
trailing bytes. It checks masked trace and quotient commitments and
80 paired queries through binary FRI.

After the [slot 42 measurement](docs/STARK.md#hash-choice-and-first-measurement)
use SHA3-256 for checked programs, SHA-256 for the trace trees and
Keccak-256 for the transcript and FRI trees. Both sides use these
same functions. R6 remains a security requirement. See the
[analysis and limits](docs/STARK.md#masking-leakage-and-security-limits)
before making any privacy or quantum security claim.

### S11 verifier targets

Emit both targets together from the same checked definition and
statement. Fresh admission from source and from the store must agree
on the code, interface, commitments and arguments. Keep the S9 module
and the S10 proof format. A verifier can reject without trapping.
The caller must check the intended program, statement and result.

For a checkpoint, require the full light interface and a checked
projection over all 16 inputs. Bind the phase and program. Check
the [164-byte frame](docs/EVM.md#checkpoints), the active board,
the distinct timely votes, the fault condition and the veto.
Require separate evidence for the authorized handoff. Return the
light receipt word or zero. Keep the host obligations of S9.

For execution, specialize the checked verifier to the S10 circuit
and public claim. Require the exact VST1 proof followed by the
[public column openings](docs/EVM.md#execution-arguments). Bind
the public root in the code. Recompute the queries, authenticated
values, equations and folds. A valid proof returns one. Reject
with zero on any failed check. A packed argument has no authority.

Cap the argument at 793664 bytes. Enforce the exact size for each
instance. Bound every call, loop, stack and memory access. Charge
calldata separately from execution. Test the full gas bill even
for exact-length invalid inputs. Check the short rejection cost
for wrong lengths and chain IDs. Compare with the local Sepolia
and Adiri limits before reporting whether a transaction can fit.

### S12 Ligero

Use the admitted S10 definitions, public claim, kernel observations,
trace and hash choices for [VLG1](docs/LIGERO.md). Keep the four
lane labels as a fixed observation of two bits. Check one weighted
linear system for the selectors, public constant and all copies.
Enforce the product lane at the message points. Bind the public
trace and column root before computing weights. Bind the three
masked responses before selecting 128 distinct columns. Check the
message conditions and all three evaluations at each authenticated
opening. Derive the exact size from the trace. Reject extra bytes.

Give each proof format its own commands. Allow both in the same
eight slots. Reconstruct and verify each saved claim under the
current program. A format mismatch or an unknown prefix fails.
Keep the S11 execution argument unchanged. VLG1 uses one repetition
in the base field. Its security analysis remains open under R6.

### Agent tooling, discovery and funding (R9)

- **S13 agent tooling.** Provide one canonical form per operation with
  `langc fmt`. Provide `langc check --json` emitting structured
  diagnostics with fix hints and counts for parsed definitions, typed
  definitions and laws discharged. Provide `SKILL.md` with `name` and
  `description` frontmatter and 3 to 5 graded examples. Build
  `langc mcp` in TinyCC. Keep `AGENTS.md` and the README usage table
  current. Measure a token-count comparison against Python and Rust.
- **S14 discovery, pricing and funding (Q14).** Publish an MCP registry
  entry, an OpenAPI description, HTTP 402 price signaling and one x402
  paid endpoint (USD 0.01 to 0.20 per use remains provisional until
  S14). Publish `FUNDING.yml`, `funding.json` and `llms.txt`. Keep
  GitHub Sponsors as the primary near-term path, with escrowed
  milestones later. Measure agent traffic and payments before larger
  campaigns.

## 9. Decisions and open work

All [14 questions](docs/PLAN.md#12-questions-for-s1) were ruled on
2026-12-14. The choices are fixed. These implementation obligations
remain open.

| Item | Evidence still required |
|---|---|
| O1. Kernel | S2 checks the rules above and bounds each scalar entry. A formal metatheory and a machine-checked proof of the C implementation remain open. Extend the same checks before admitting each later former or entry shape. |
| O2. Finite formers | S4 checks the cell and dual interface, four worlds and twisted finite monoids. S5 adds confirmation. S6 adds fixed observations of sums, runs, outlooks and evidence. S7 adds bounded slots, a public comparison and recovery observations. S8 adds four protocol observations. S9 adds four fixed role observations. S10 adds execution channels and replay decisions. S11 adds a paired opening observation. S12 adds a four-lane observation. Each new window still needs its own derivation, bound and laws. |
| O3. Protocol | S8 checks the bounded protocol, signed handoffs and conditional safety and service. Discharge trusted enrollment, durable locks, application validity, delivery, synchronization and actual coverage for any deployment. No bound on reaching restoration follows. |
| O4. Store | S3 checks reuse, atomic updates and snapshot freshness. S4 through S12 replay guest definitions. S6 appends the Evidence term tags. S8 appends the verification forms. S9 compares audited module bytes. S10 checks pinned executions and their portable copies. S11 compares verifier and input bytes. S12 audits mixed proof formats. Each new rule still needs a checked record. |
| O5. Targets | S9 checks the five projections, guard interface and Wasm bounds. S11 derives and meters gas locally. S12 compares both proof systems on the same relation. Prove compiler refinement and the resource accounting formally. Discharge the host obligations for any deployment. |
| S10 and S12 security | Prove the circuit refinement, privacy simulation and round-by-round soundness for each protocol. Justify the concrete commitments, transcripts and parameters for quantum adversaries. |
| O6. Agent adoption | Supply S13 canonical formatting, structured JSON diagnostics with counts and fix hints, `SKILL.md` with graded examples, TinyCC MCP server and Python/Rust token comparison. Deliver S14 discovery, funding files, x402 pricing (provisional per Q14) and traffic measurements. |

## 10. Milestones

S1 on 2026-12-14 records the specification and probes. S2 supplies
the kernel and totality checks. S3 covers the checked store. S4 covers
finite formers. S5 checks conditional ledger and receipt laws.
S6 checks conditional forecasts and repairs for slot 42.
Work on the chain is parameterized by n and k from the outset.
S7 checks service, recovery and timed diagnosis on the ledger.
S8 checks the bounded protocol and signed recovery. S9 emits the
local Wasm roles. S10 checks STARK with FRI. S11 emits EVM and
Wasm verifiers. S12 covers Ligero over the same trace.

S13 supplies the canonical printer, structured diagnostics, agent
examples, MCP tools and a measured comparison. Q14 defers endpoint
and pricing work to S14. USD 0.01 to 0.20 per use is provisional.
See the [agent adoption plan](docs/PLAN.md#9-agent-adoption-discovery-and-funding-r9)
and the [slice plan](docs/PLAN.md#10-slices).
