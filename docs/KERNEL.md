# The Vigil proof kernel

Check a file with `build/langc check FILE`. A file contains ordered
definitions. For example, this path follows a dependent function as
its input moves.

```text
def follow : (A : Type 0) -> (B : A -> Type 0) -> (f : (x : A) -> B x) ->
  (x y : A) -> (p : Path A x y) -> PathP (fun i => B (at p i)) (f x) (f y) :=
  fun A B f x y p i => f (at p i)
```

## Context and base

- `Type 0 : Type 1`. The levels are distinct. `Type 1` can classify
  a top-level definition. There is no rule for a third universe.
  Form `(x : A) -> B` and `Sigma (x : A) B` at the maximum of their
  component levels. Instantiate B at the argument or first projection.
  `Prod A B` is a constant Sigma. Use `pack` or `pair` to introduce a
  pair and `witness` / `payload` or `first` / `second` to project it.
- `absurd T e` needs `e : Empty`. For a motive P use
  `unitElim P u x`, `boolElim P no yes b` or `natRec P z step n`.
  Branches inhabit P at their own constructors. In the Nat step,
  given m and a value at m, return a value at `suc m`. Motives may
  compute small types. For example, use `boolElim (fun b => Type 0)
  Empty Unit b` to type evidence of b.
- `boolIf b yes no`, `boolAnd` and `boolOr` cover ordinary choices.
  Nat has zero, literals, `suc`, `natAdd`, `natMul`, truncated
  `natSub`, `natLe`, `natLt` and `natEq`. Comparisons reduce through
  successors. The supported kit `fold` cases use Nat recursion or
  the [translation law](SAFETY.md). Flag spellings denote Bool.
- The [elaborator](../src/kernel/check.c) checks every definition
  before extending the context. Builtins have fixed arity. There is
  no arbitrary axiom, user rewrite, recursive binding, forward lookup
   or data declaration. The [closed data](PLAN.md#3-minimum-base-types-and-operations-r4)
  do not license new surface type formers.

Each binder has a fresh identity. [Substitution](../src/kernel/term.c)
visits the domain outside the binder. It stops at a shadowing binder
and freshens any binder free in the replacement before descending.
A variable mask can rule out an occurrence. A matching bit alone
cannot establish one. Memoized substitutions use a fresh pass number.
Only context-independent weak head results are cached.

[Conversion](../src/kernel/reduce.c) compares shared applications by
congruence, then computes heads as needed. It compares binders at the
same fresh variable. Functions, pairs, paths and glued elements have
extensional checks against their introductions. Equalities asserted
by a guest do not become reduction rules. A failed check or exhausted
budget invalidates the entire derivation.

## Dimensions, paths and faces

Use `(i : I)` or `(d : D)` as a named function binder. Neither sort
is a data type or a Boolean. The [dimension checker](../src/kernel/dim.c)
uses the following operations.

| Sort | Expressions | Boundary tests |
|---|---|---|
| I | names, `i0`, `i1`, `meet`, `join` | `is0 i`, `is1 i` |
| D | names, `d0`, `d1`, `neither`, `both`, `reverse`, `dMeet`, `dJoin` | `dir0 d`, `dir1 d` |

Equality expressions form a bounded distributive lattice. Check each
inequality by searching for a valuation making its left side 1 and
its right side 0. Both directions give equality. Decompose a meet
required to be 1 into two requirements. To make it 0, consider each
possible failing operand. Join is dual. Conflicting assignments
eliminate a branch.

A directed name owns two independent coordinates. The four constants
above are (0,1), (1,0), (0,0) and (1,1) in order. Meet uses meet on
the first coordinate and join on the second. Join is dual. Reversal
swaps the coordinates. Substitute a single directed argument before
projecting either coordinate. A directed endpoint tests both. The
swap neither implies complement nor supplies a reverse log extension.

Write `Path A x y` for the constant family and `PathP F x y` for a
line of types F. A path abstraction `fun i => t` checks in F i and
must give x and y at the respective endpoints. `at p i` computes by
substitution or by the endpoint rule even on an unknown p. `refl`
requires a constant family and convertible endpoints. `cong` can
produce a dependent path. `Eq` uses the same Path rule. For `inv p`
(or `symm p`), fill a square whose cap is x, whose left wall is p
and whose right wall stays x. Its lid runs from y back to x.
`trans` checks the shared endpoint and fills another square.

## Composition and transport

```text
hcom T r s cap (side phi (fun j => wall) end)
coe (fun i => T) r s value
```

Nest `side` to give more walls. Use `inter` and `union` on faces.
Each wall has type T on its face. At r it must match the cap.
Intersect every pair of faces and check the walls at a fresh j,
including their interiors. A face check substitutes only required
equations. Unmentioned names stay open. In particular, the two ends
of i do not cover a generic i. A restricted type can expose a head
only when conversion holds across the entire active face. Compare
systems by support and values on intersections, independent of order.

Both operations compute in either direction. At equal endpoints
return the input. On a live face composition returns that wall at s.
`hcomp` is another spelling of `hcom`. `transport P p x` coerces x
along `fun i => P (at p i)`. The [computation rules](../src/kernel/kan.c)
include the following cases.

- At a function, transport the argument backwards and the result
  forwards. Compose functions pointwise.
- At a pair, form the first filler. Use it to index the family of
  second components. Transport these to the destination before
  composing them.
- At a path, act on each point. Add the two required endpoint walls.
  Transport each intermediate endpoint into the destination fiber.
- In a known small type a constant system returns its cap. Transport
  in a constant small family returns its input. A large function,
  pair or path can contain a universe. Preserve the component rules
  there. A neutral case can hide that universe.
- A box of small types at opposite endpoints computes to
  [Glue over the cap](../src/kernel/universe.c). Its local equivalence
  uses both transports and cancellation squares. If an open endpoint
  can still become the other endpoint, keep the box neutral until
  substitution resolves it. This preserves strict diagonal reduction.

## Glue, univalence and local truncation

For small types A and B, `Equiv A B` expands to a dependent pair.
It contains a map f and a proof that every fiber of f is contractible.
The fiber at y consists of x in A and a path from f x to y. A
contraction supplies a center and a path from it to every point.

`equiv A B f g left right` checks both inverse homotopies. The
[guest derivation](../src/kernel/fiber.lang) then supplies the fiber
contraction. The [kernel](../src/kernel/contract.c) checks the source
in an empty environment and compares its final type with the required
statement. It refuses a circular derivation. The projections are
`forwardOf`, `backwardOf`, `sectionOf`, `retractOf` and `contractOf`.

`Glue B phi A e` uses a type A and an equivalence e from A to B on
phi. It reduces to A on that face and to B when the face is empty.
For `glue B phi A e a b`, check on phi that the forward image of a
is b. Use `unglue B phi A e x` for the map to B. On phi it is the
forward map. Away from phi it is the identity.

Composition fills the partial type first. Its forward image gives an
extra wall in the base. For transport, keep the part of phi true for
the entire line. Endpoint equations on monotone expressions need
only the opposite extreme for that test. Transport locally there,
align the transported base with its image and extend in the fiber
by contraction. The resulting path corrects the base on the target
face. Leave a correction suspended when a later substitution could
identify the endpoints.

`ua A B e` is the line `fun i => Glue B (is0 i) A e`. Coercing along
it computes the two maps. The [inverse laws](../test/s2/univalence-inverse.lang)
go beyond pointwise computation. The guest proves that a fixed map
has proposition-valued equivalence evidence. It also contracts the
space of small types equipped with an equivalence to B. These give
the section and retraction for arbitrary equivalences and paths.

`inc A x` introduces a point of `Trunc A`. For two such elements
`squash A x y` is a path. `truncRec A B prop f z` needs a supplied
path between any two elements of B. It uses f on points, prop on
squash paths, and maps the cap and every side of a formal box.
Transport handles the same constructors. The rule is local to
truncation. No other type gains proof irrelevance.

## Evidence

S6 adds one closed [higher inductive type](../src/kernel/evidence.c)
at level zero (N190-201). Its fact argument is exactly a function
from a pair of Booleans to a Boolean. The guest calls this type
`Fact`. The kernel builds the type directly. Renaming a definition
cannot change it.

| Term | Type or endpoints |
|---|---|
| `Evidence` | `Type 0` |
| `evNone` | `Evidence` |
| `evAdd a s` | `Evidence`, given a fact a and evidence s |
| `evSwap a b s` | Path from `evAdd a (evAdd b s)` to `evAdd b (evAdd a s)` |
| `evRetry a s` | Path from `evAdd a (evAdd a s)` to `evAdd a s` |

Write `evInd P z f exchange retry s` for elimination at s. The
motive P maps evidence to small types. Give z at `evNone`. Given
a, t and an induction hypothesis h in `P t`, the step `f a t h`
lives in `P (evAdd a t)`. Each path branch takes the same facts as
its constructor, t and h. Along the constructor path p it must give
a dependent path in `fun i => P (at p i)`.

For exchange the endpoints are `f a (evAdd b t) (f b t h)` and
`f b (evAdd a t) (f a t h)`. For retry use the first endpoint with
b equal to a, then `f a t h`. The checker instantiates these
endpoints before checking the branches. In an open dimension the
eliminator applies the selected branch to the recursive result on t
and evaluates its path there. At either end this agrees with the
point computation. These paths use the equality interval.

Constant transport preserves evidence. For a formal box, let F
be the filler obtained by varying its destination. Apply induction
to the cap and each point of every wall. Transport each result
along `fun i => P (F i)` from its own coordinate to the destination.
Compose in that destination fiber with the original faces. On a
live face F agrees with the wall. The [guest](../test/s6/client.lang)
checks this equation for a varying motive. The
[other laws](../test/s6/evidence.lang) check paths in free dimensions.
The eliminator supplies no equality between arbitrary evidence values.

## Protocol evidence

S8 has two fully applied forms returning Bool. Their operand types
are built from Nat, Bool, products and functions.

```text
slhVote    header active signer signature
slhRecover header old guardians next signer signature
```

The [guest types](../lib/s8/wire.lang) give the shapes. The checker
requires all 16 header fields, every roster function, the index and
the complete signature. A `slh128s_` literal expands to 246 natural
chunks. Reserve that prefix and both verifier names. Reject a bad
literal length or digit. No primitive key, signature or message type
enters the universe rules.

[Reduction](../src/kernel/protocol.c) inspects all 16 header words in
wire order and checks the frame bounds. It then inspects the signer
index and checks its range against the signing board size. Next it
inspects the rosters in wire order, checking key widths, eligibility
flags and duplicate keys. Finally it inspects the signature chunks in
wire order before calling the verifier. An open field reached before a
rejecting check leaves the term neutral. Substitution can expose a
later computation. Invalid closed fields, duplicate keys or a failed
verification yield false. The [protocol](PROTOCOL.md#signed-bytes)
defines the exact encoding and role separation. Signer eligibility,
arrival, application validity and the quorum are guest obligations.
The two observations provide no general cryptographic or signing
operation.

Each `langc` or `put` context permits 256 calls to the
[verifier](../src/kernel/slh.c). A further call gives `SLH_LIMIT`.
Each actual verification also charges 4,050 work units against
`MAX_WORK`. Full-store `audit`, `snapshot`, `verify` and `signature`
query checks reset the 256-call limit for each definition, for scalar
admission and for each query candidate, and invalidate cached
verification results at each reset. The
[cost bound](PROTOCOL.md#verification-cost) includes the longest
handoff message. Rejection for exhausted work provides no claim about
a signature.

## Checking limits

Source inputs are at most 1 MiB and may contain no NUL. The checker
allows at most 2048 definitions, 64 walls per source system and 4096
compatible cases per restricted comparison. It limits semantic depth
to 384, term height to 1024, charged kernel work to 8000000 units
and arena payload to 256 MiB. These bounds can cause conservative
refusals. An unresolved conversion is never accepted by timeout.
[Runtime bounds](SAFETY.md) are checked separately.

S4 checks the [finite library](FINITE.md) with the same rules and
limits. Substitution uses a mask of possible free variables. In a
source checked from a closed context without a face restriction, each
completed definition can refer only to closed predecessors and its own
bound variables. The [checker](../src/kernel/check.c) sets the mask on
its type and value roots to zero, and the [store](../src/store/transaction.c)
clears the same root masks on derived definitions. This avoids
traversing closed definitions during later substitutions. The bodies
retain their masks for instantiation. An open binding in the initial
environment or a face restriction disables this optimization. The
[API checks](../test/refusals.c) exercise closed single and sequential
checks, open type and value bindings and a face restriction.

The [guest suite](VALIDATION.md) exercises open substitution and
computation. Subject reduction, confluence, normalization and
completeness for the implementation have no formal metatheory here.
The design obligations are checked with explicit premises. S5 uses
the same kernel for [observers and ledger proofs](LEDGER.md).
[S8](PROTOCOL.md#why-two-certificates-agree) proves agreement for
certified views under explicit schedule, lock and fault premises.
