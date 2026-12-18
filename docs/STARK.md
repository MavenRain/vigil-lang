# Execution proofs

S10 checks a bounded execution of a checked program. Both sides
first admit the definitions. They then agree on one arithmetic
trace and check a hash-based STARK with binary FRI. The verifier
uses the public circuit and the proof. It never opens the private
input file.

## Try the slot 42 forecast

Build the store and the checked suite. Choose a new output path.
Each example below is a separate command from the repository root.

```text
make build/store check-s10-laws
build/langc eval build/s10/complete.lang forecast 0 1 1 1 1 0 0 0 1 0
build/store prove-source build/s10/complete.lang build/s10/payment.vst forecast 484 0 1 1 1 1 0 0 0 1 0
build/store verify-source build/s10/complete.lang build/s10/payment.vst forecast 484 0 1 1 1 1 0 0 0 1 0
```

The result 484 describes the payment question with no new evidence.
The [forecast](FORECAST.md) retains both the hit and miss tables.
Changing the result to 244 or asking the votes question instead
invalidates the proof.

Use `prove DB FILE` and `verify-proof DB FILE` with the same claim
to work from stored definitions. The [store](STORE.md) can also
attach a proof to a checked database. A successful prover prints
`proved` after checking its output. The verifier prints `verified`.
Require a zero exit and no diagnostic. Never treat a trap or a
comparison result from the separate compiler kit as acceptance.

## Relation

The [role profile](ROLES.md) admits exactly five projections after
checking their erasure paths, input kinds, bounds, result words and
host veto. The public program includes all five even when only one
executes. The interface uses these claim forms after the file name.

| Claim | Public words after the result | Prover only |
|---|---|---|
| `node Y`, `validator Y`, `light Y` | All 15 role arguments and veto | No extra input |
| `forecast Y` | Nine arguments and veto | No extra input |
| `audit Y` | Fourteen arguments and veto | No extra input |
| `node-private Y`, `light-private Y` | Ten frame words, faults, veto | Four delivery words |
| `sync-private Y Z` | The same twelve words | The same deliveries for both roles |
| `replay 1 NAME` | The checked subject name and its derived decisions | No extra input |

`Y` is the claimed return word. For a joint claim, `Y` comes from
the node and `Z` from the light client. The two graphs reuse the
same sixteen input wires, digit by digit. Two separate existential
proofs would allow different deliveries.

All words are unsigned 64-bit decimal with no leading zero except
zero itself. For a private proof append one file name to the prover
command. Its entire contents must be four such words separated by
single spaces and followed by LF. These are arguments 10 through
13 counting from zero. Verification rejects any extra input.

```text
build/store prove-source build/s10/complete.lang build/s10/receipts.vst sync-private 322 312 2 17 8 10 3 1 0 1 0 0 1 0 test/s10/deliveries.txt
build/store verify-source build/s10/complete.lang build/s10/receipts.vst sync-private 322 312 2 17 8 10 3 1 0 1 0 0 1 0
build/store prove-source build/s10/complete.lang build/s10/replay.vst replay 1 proof_conversions10
build/store verify-source build/s10/complete.lang build/s10/replay.vst replay 1 proof_conversions10
```

The private witness consists of any hidden words, intermediate
wire values and auxiliary values such as carries and inverses.
Existence of suitable deliveries says nothing about which packets
arrived. The example file is public test data. With all inputs
public a verifier can also compute the result itself.

An ill-formed claim, failed admission, failed primitive observation,
exhausted bound, wrong return or invalid proof is an error. A
well-formed request can itself have a negative answer. For example,
an in-range nonzero veto gives a provable zero return. Neither a
proof nor a zero veto authenticates the host.

### What the checker replays

Both checks start from source or from a fresh database audit. The
store compares saved derivations and reference choices with fresh
elaboration. It verifies every stored execution in that read view.
The selected subject has a typed recipe. Its inferred nodes are
bound with the program. For each other journal record, in stored
order, the kernel retests the recorded operands and any restriction.
It supplies an observation bit to the admitted `replayStep10` graph.
A contract must start at this step. No verdict file is accepted.

| High and low bits | Required observation |
|---|---|
| 00 | Conversion succeeds, under the face when present |
| 01 | Conversion fails, under the face when present |
| 10 | The exposed head has the same shape and no face is present |
| 11 | The guard comparison succeeds |

The prior bit starts at one. Each output feeds the next step.
The circuit checks each required observation independently and
requires every step to return one. It refuses empty journals and
more than 1024 decisions. The normal row cap also applies. This
proves the decision fold over independently reconstructed checks.
Parsing, elaboration, reduction, signature checks and compilation
remain trusted preprocessing on both sides. The trace does not
execute the C implementation of the kernel.

### What the ledger still needs

All [protocol premises](PROTOCOL.md) remain in force. Count distinct
eligible voters on one proposal under the active authority, epoch,
slot and prefix. Keep the lock rule and fault bound. The intended
checkpoint and the handoff each need their own authorization. The
[guest laws](../test/s10/claims.lang) carry both receipts for
arbitrary synchronized clients. The host still supplies trusted
state, durable locks and delivery. Admission checks the fixed
signed cases. New signatures require new checks.

An answer about a model needs a coverage map and an actual world
to imply a guarantee about real continuations. Keep readiness and
the actual threshold at every slot of the inclusive window. Check
pending requests, retention or readmission and the deadline for
each client. The optional value premise uses only p, q, V and V*.
A warning can accompany delivery. It cannot predict failure.
There is no price rebound premise or bound on reaching restoration.
See [service](SERVICE.md) and [the full observation](../lib/s10/claims.lang).

## The machine

The two [finite formers](../lib/s10/machine.lang) use the S4
derivation on immutable data. One observes the channel and two flags.
One observes a tag and its two inspection bits. Both keep the identity
observation and a code bound of 16. The bound counts code space. The
port admits three channels. Neither former ranges over possible
programs or all proofs.

The [builder](../src/stark/trace.c) visits a certified scalar graph in
topological order. A row has three field values A, B and C. Its public
data consists of three wire numbers and five selectors. It requires

```text
qM A B + qL A + qR B + qO C + qC = 0.
```

All appearances of a wire must agree. The claim supplies the public
inputs and result. Together the claim and the checked program fix
the active length, selectors and wire numbers.
The verifier builds this layout with zero placeholders for any
hidden words. It never consults the trace values in verification.

1. Row zero fixes wire zero at zero. Constant rows fix public digits.
   Hidden inputs use five 12-bit digits and one 4-bit digit. Each bit
   satisfies `b*b=b`. Horner steps recover each digit.
2. The next row is always the immediate successor. The checked graph
   fixes every operation, including both arms of a selection. Fresh
   wires represent intermediate values. Operand references reuse wires.
   The program counter is a row index, never a witness field.
3. The final active rows equate all output digits to the claimed
   result. In replay, check each decision and the final success bit.
   Round the row count up to a power of two between 2048 and 65536.
   Fail on overflow. Every column in the entire suffix uses wire zero.
   Its equation selectors are zero. No later active row is possible.

The [guest laws](../test/s10/machine.lang) specify these index and
boundary checks. Their enforcement in C uses the fixed layout,
public constant rows and copy constraints. A formal refinement
proof from the C builder to the laws remains open.

### Natural numbers

Use the existing upper bound at each instruction to choose a width.
The radix is 4096. At most 22 digits cover 256 bits. Private inputs
and each new split digit have range checks. For exact single-digit
sums and products the certified upper bound already suffices.

For addition each column has a bit carry. For multiplication sum
at most 22 digit products and an incoming carry below 2^17. The sum
is at most `22 * 4095^2 + 131071`, below the field modulus. The
outgoing digit plus 4096 times the 17-bit carry is also below it.
Require a zero final carry. The certified bound excludes omitted
high products. For subtraction constrain

```text
a - b - borrow_in + 4096 * borrow_out = digit
```

with both borrows Boolean and the digit in range. The last borrow
implements strict comparison. Reverse and complement for less than
or equal. Clear the difference on underflow. Equality tests each
difference x using `x * inv + z = 1` and `x * z = 0`, then multiplies
the z bits. Selection computes `no + b * (yes - no)` digit by digit.
These rules preserve the [bounded semantics](SAFETY.md) by induction
on the graph. They need the certified operand kinds and bounds.

## Polynomial constraints

Work over the prime field of order p = 2013265921. Its multiplicative
generator g = 31 has order `15 * 2^27`. The tests check its powers at
the prime divisors 2, 3 and 5 of p-1. Use the extension with basis
`1,u,v,uv`, where `u^2 = 31` and `v^2 = u`. The generator is a
nonsquare. The norm of u is -31, also a nonsquare since -1 is a
square. Thus both extensions have degree two. All products of reduced
base coordinates fit in 64 bits.

For n rows let H be the subgroup of order n and w its generator.
Open on the disjoint coset of length L = 16n with points
`x_i = g * g^((p-1)i/L)`. Multiplication by w advances 16 indices.
Interpolate A, B and C on H. Independently add `(X^n - 1)r(X)`
to each, with 320 uniform base coefficients per r. The degree of
each column is less than `n + 320`. Commit all three as T.

The copy argument uses the permutation idea from
[PLONK](https://eprint.iacr.org/2019/953). Give position (i,j) the
label `g^j w^i` for j in 0, 1, 2. These three cosets are disjoint.
Cycle occurrences of each wire in row order. Interpolate the next
labels as three public sigma columns. Interpolate the five equation
selectors as well. The verifier uses the Lagrange weights
`h * (x^n - 1) / (n * (x - h))` for h in H.

Draw extension challenges beta and gamma. For the three columns a_j
define the products I and S using position and successor labels.

```text
I(X) = product_j (a_j(X) + beta * g^j X + gamma)
S(X) = product_j (a_j(X) + beta * sigma_j(X) + gamma)
Z(1) = 1
Z(wX) * S(X) = Z(X) * I(X)  on H
```

The prover refuses a zero denominator or failed wrap. Mask Z with
320 new extension coefficients as above. Commit Z. Draw alpha.
Write G for the row equation and L0 for the basis polynomial at 1.
Evaluate the quotient on the coset.

```text
Q = (G + alpha * (Z(wX) S - Z I) + alpha^2 * L0 * (Z - 1)) / (X^n - 1)
```

The largest numerator degree is at most `4(n + 320 - 1)`.
An honest quotient has degree at most `3n + 1276`, below 4n.
Commit Q together with an independent uniform extension polynomial
R of degree less than 4n. Use fresh OS randomness for every proof.
A failed read or exhausted rejection sampler is an error.

### FRI

Draw nine independent extension coefficients after committing Q and R.
With the four trace columns f in order A, B, C, Z, form

```text
delta = 4n - (n + 320)
F0 = R + lambda Q + sum_f (c_f + d_f X^delta) f
```

The unshifted and shifted terms test the ordinary and tighter degree
bounds together. Each fold halves both the domain and the degree
bound. For a new challenge eta, the value at x squared is

```text
(F(x) + F(-x))/2 + eta * (F(x) - F(-x))/(2x).
```

Use `log2(4n)` folds. Commit every intermediate layer before its
challenge. The last four values must equal one extension constant.
Absorb it before sampling 80 distinct initial pair indices. For
each index authenticate both signs of T, Z, shifted Z and the Q,R
pair. Check both quotient identities. Rebuild both F0 evaluations.
At each subsequent layer check the required sign against the
preceding fold and authenticate the pair. End at the same constant.
The [FRI paper](https://drops.dagstuhl.de/entities/document/10.4230/LIPIcs.ICALP.2018.14)
analyzes proximity to low-degree polynomials.

## Encoding and commitments

All outer integers are little endian. Field elements use four bytes
per coordinate, in basis order. Reject coordinates at least p.
A hash is 32 bytes. In hash inputs a word is four bytes and a field
has an eight-byte length followed by the exact bytes. The S3
image inside a field retains its original encoding.

- The [definition hash](../src/store/machine.c) starts with `V10D`.
  Include the number of definitions and visit every slot in order.
  Write the slot number, then fields for the interface name,
  registration, resolved source, signature and syntax. Text fields
  omit the terminating zero. Write the inferred and obligation counts,
  then the canonical checked image as a field. After the last slot
  write the exact guarded module as a field, the role count and the
  five certified graphs in export order. Write one if the replay
  step is present, zero otherwise. Include its graph when present.
  All numbers here are words.
- A graph starts with its name field. Write arity, instruction count,
  result index, host steps, words, locals, stack, operations and byte
  count. For each instruction in order write the operation, kind,
  operands a, b and c, then the eight words of its upper bound,
  least significant first. Use the [kernel tags](../src/kernel/kernel.h)
  for the operation and kind of each [instruction](../src/total/total.h).
  Reduce signed indices modulo 2^32. All numbers are words.
  No memory address, path, page placement, revision or proof
  attachment enters this digest. An ordinary display name contributes
  an empty string. A replay subject is also named in its public claim.
  An unrelated definition change can invalidate a proof even when
  the module bytes stay the same.
- The [public claim](../src/store/claim.c) is 216 bytes. Start with
  `VCL1`, one kind byte, one arity byte and two zero bytes. Kinds
  1 through 9 follow the table above in order. Use 64 bytes for a
  zero-terminated replay subject, two eight-byte result slots and
  sixteen eight-byte argument slots. Zero all padding, unused fields
  and hidden positions. The replay arity is zero. Each derived record
  has four low bits in the order tag high, tag low, face, observation.
- The statement hash uses the verifier function with `V10S`, three
  suite words, the definition digest, the claim and a field containing
  the decision bytes. The prover and verifier compute all shared
  commitments identically. A local `t3-` identity never serves as a
  proof.
- The 48-byte header is `VST1`, three suite bytes, a zero byte,
  active and padded row counts as words and the statement digest.
  Require byte equality with the independently constructed header.
  Next come the roots in commitment order and the final constant.
  No proof can select its own suite, layout or work limit.
- Tree tags are 1 for T, 2 for Z, 3 for Q,R and 3+j for FRI layer j,
  starting at j = 1. Use the trace hash for tags 1 through 3 and the
  verifier hash for the other trees. Each leaf has a fresh 32-byte
  salt followed by the two evaluations, positive first. T stores
  three base coordinates per sign. Z and each FRI layer store one
  extension element per sign. The third tree stores Q then R per sign.
  Hash `V10L` or `V10N`, tag, leaf count and heap index as words,
  then the leaf bytes or the left and right hashes. The root index
  is one. Leaf indices begin at the number of leaves.
- The [transcript](../src/stark/transcript.c) starts with a zero
  state of 32 bytes. Each update hashes `V10F`, a word tag, state
  and a framed field using the verifier hash. Absorb the header
  with tag 0 and roots with their tree tags. Draw beta and gamma
  after T, alpha after Z, nine batch scalars and eta zero after Q,R,
  then one eta per folded root. A draw advances with tag 100 and an
  empty field. Take the low 31 bits of consecutive words. Skip
  values at least p. Stop after four coordinates and discard the
  remainder. Fail on zero or after 16 unsuccessful blocks. Absorb
  the final constant with tag 101. With tag 102 and an empty field,
  take successive words modulo L/2. Skip duplicates. Limit sampling
  to 128 blocks.
- For each query, send the four initial openings in order T, Z,
  shifted Z, Q,R, then one per intermediate fold. Each opening
  contains the salted leaf and its sibling hashes from leaf to root.
  Indices follow from the transcript. The shifted pair advances
  16 rows and swaps signs if it crosses the midpoint. Reject any
  short input or trailer. The file read cap is 2 MiB.

| Rows | Folds | Proof bytes |
|---:|---:|---:|
| 2048 | 13 | 458144 |
| 4096 | 14 | 509376 |
| 8192 | 15 | 563168 |
| 16384 | 16 | 619520 |
| 32768 | 17 | 678432 |
| 65536 | 18 | 739904 |

For r folds let d = r + 1. Count 48 header bytes, 32(r+2) bytes
of roots and 16 bytes for the constant. Each of the 80 queries
takes 280 + 128d bytes for its first four openings, then
64 + 32(d-j) bytes at each j from 1 to r-1. These bounds apply
also to malformed proofs accepted for parsing. Proving uses space
linear in L. Verification rechecks the program and uses O(n) space
and O(80n) work for the public columns, in addition to the hash paths.

## Masking, leakage and security limits

This is a bounded implementation with experimental parameters.
There is no claim of zero knowledge, a concrete bit strength or
post-quantum soundness for VST1. There is no lattice assumption.

The public data includes the program, claim, result, trace length,
entry, visibility mode and the replay subject and decisions when
applicable. A proof exposes its commitments, the final constant,
sampled evaluations, salts and hash paths. The result can itself
identify a witness on a small domain. There is no protection against
a local reader of input files or process memory. Timings, refusals,
access patterns and proof generation failures can leak information.
The prover needs fresh independent randomness on every run.

For fixed distinct off-domain points, evaluating r at up to 320
points is surjective by interpolation. The vanishing factor is
nonzero there. Thus fresh uniform coefficients hide the original
column at those points. T opens at most 160 distinct points
per column. Z opens at most 320 with the shifts. The exposed quotient
values are fixed by these openings and the public constraints.
Merkle leaves also have independent salts.

Masking just the local openings would leave linear information in
the FRI folds. For fixed independent batch challenges, R makes F0
uniform in the degree space for an honest trace. Given sampled F0
and the other local values, the opened R values follow by subtraction.
All subsequent folds use that masked F0. See
[A note on adding zero-knowledge to STARKs](https://eprint.iacr.org/2024/1037)
for the two masking problems. This argument for fixed challenges
does not simulate the adaptive hash transcript or its unopened
commitments.

For exact bounded polynomials, unequal copies give different formal
products over all labels. Their difference has total degree at most
3n in beta and gamma. With independent uniform extension challenges
it vanishes with probability at most 3n divided by the field size.
The same bound covers the event that one of the 3n denominators is
zero. A nonzero constraint at a fixed row has at most two roots in
alpha when the previous commitments are fixed. Conditioning draws
to be nonzero replaces the field size in these individual bounds
by `p^4 - 1`. The honest prover aborts on an all-zero extension draw.
A fixed set of b bad initial pairs out of M = L/2 evades independent
uniform sampling without replacement with probability
`choose(M-b,80) / choose(M,80)`.

These are local calculations. They do not bound b for arbitrary
committed words. The batching, proximity test, joint openings,
transcript and possible retries need an end-to-end analysis.
[On the Concrete Security of Non-interactive FRI](https://eprint.iacr.org/2024/1161)
explains why query counts alone are insufficient. For quantum
adversaries see
[Succinct Arguments in the Quantum Random Oracle Model](https://eprint.iacr.org/2019/834).
Its BCS result needs a public-coin interactive oracle proof with
round-by-round soundness. Applying it here would require a bound for
this exact composed protocol and a reduction for the transcript,
sampling and commitments. A quantum random oracle model does not
prove a property of these concrete hash functions. Those obligations
and a full privacy simulator remain open.

## Hash choice and first measurement

Run the slot 42 model first with the pinned TinyCC build.

```text
build/store bench-source build/s10/complete.lang forecast 484 0 1 1 1 1 0 0 0 1 0
```

The benchmark uses the same checked program and claim in each trial.
Each row generates and verifies a new proof in memory. The verifier
rebuilds the public trace and recomputes the statement. The benchmark
does not register a proof. The first run had 1334 definitions, 2126
active rows, 4096 padded rows and 2077 wires. All six proofs were
509376 bytes. Shared admission took 2.657 CPU seconds and constructing
both traces took 0.002 seconds including the satisfaction check.
The whole run took 329.25 seconds elapsed and peaked at 192184320
resident bytes. The table gives process CPU seconds, one sample per
assignment on AArch64 Darwin. Bind includes the program and statement
hashes. Rebind repeats both for verification.

This first experiment included every display name in the program
digest. The final encoding keeps the interface names and stable
references so that a metadata rename does not invalidate a proof.
Development proofs from the first experiment do not transfer.

| Definition | Trace | Verifier | Bind | Prove | Rebind | Verify |
|---|---|---|---:|---:|---:|---:|
| SHA-256 | SHA3-256 | Keccak-256 | 0.278 | 3.298 | 0.257 | 0.214 |
| SHA-256 | Keccak-256 | SHA3-256 | 0.281 | 3.076 | 0.248 | 0.202 |
| SHA3-256 | SHA-256 | Keccak-256 | 0.489 | 2.227 | 0.479 | 0.174 |
| SHA3-256 | Keccak-256 | SHA-256 | 0.482 | 2.631 | 0.447 | 0.149 |
| Keccak-256 | SHA-256 | SHA3-256 | 0.442 | 2.087 | 0.427 | 0.163 |
| Keccak-256 | SHA3-256 | SHA-256 | 0.426 | 2.569 | 0.454 | 0.138 |

After this measurement S10 fixed SHA3-256 for definitions, SHA-256
for trace trees and Keccak-256 for the verifier transcript and FRI
trees. Their identifiers are 2, 1 and 3. SHA-256 on the trace gave
the two lowest combined CPU costs. The selected row took 3.369
seconds combined, 0.251 seconds above the lowest sample. It keeps
[KECCAK256](https://ethereum.org/developers/docs/evm/opcodes/) on
the verifier path. [S11](EVM.md) measures gas separately. It keeps
the proof bytes and checks extra public openings on both targets.
The two sponge functions share the permutation and
use distinct suffix bytes 06 and 01 in hex. See
[FIPS 202](https://csrc.nist.gov/pubs/fips/202/final) and the
[Keccak specification](https://keccak.team/keccak_specs_summary.html).

With the final name encoding all six assignments verified again.
The chosen row took 0.811, 3.453, 0.804 and 0.285 CPU seconds for
binding, proving, rebinding and verification respectively. Admission
took 3.392 seconds and both traces took 0.003 seconds. Counts and
proof sizes stayed the same. The six trials together took 202.55
seconds elapsed and peaked at 142655488 resident bytes. These are
individual measurements under variable load. They give no latency
guarantee.
