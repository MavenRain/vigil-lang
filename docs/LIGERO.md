# Two proofs of one execution

The slot 42 forecast returns 484. A STARK proof of this run uses
509376 bytes. A Ligero proof uses 92728 bytes. They bind the same
checked program, public inputs and result. The two formats have
different checks and different open security questions.

## Try the forecast

Start at the repository root with the [pinned SQLite sources](VALIDATION.md#s3-on-aarch64-darwin).
Use a fresh example directory. Pin the Ligero proof in slot 2, then
prove the same forecast with STARK and pin it in slot 1. The audit
checks both proofs in one portable copy.

```text
make build/store check-s12-laws
mkdir build/s12/example
build/store prove-ligero-source build/s10/complete.lang build/s12/example/payment.vlg forecast 484 0 1 1 1 1 0 0 0 1 0
build/store init build/s12/example/live.db
build/store put build/s12/example/live.db build/s10/complete.lang
build/store verify-ligero build/s12/example/live.db build/s12/example/payment.vlg forecast 484 0 1 1 1 1 0 0 0 1 0
build/store pin-ligero build/s12/example/live.db 2 build/s12/example/payment.vlg forecast 484 0 1 1 1 1 0 0 0 1 0
build/store prove build/s12/example/live.db build/s12/example/payment.vst forecast 484 0 1 1 1 1 0 0 0 1 0
build/store pin-proof build/s12/example/live.db 1 build/s12/example/payment.vst forecast 484 0 1 1 1 1 0 0 0 1 0
build/store snapshot build/s12/example/live.db build/s12/example/copy.db
build/store audit build/s12/example/copy.db
build/store verify build/s12/example/live.db build/s12/example/copy.db
build/store export-proof build/s12/example/copy.db 1 build/s12/example/export.vst
build/store verify-source build/s10/complete.lang build/s12/example/export.vst forecast 484 0 1 1 1 1 0 0 0 1 0
build/store export-ligero build/s12/example/copy.db 2 build/s12/example/export.vlg
build/store verify-ligero-source build/s10/complete.lang build/s12/example/export.vlg forecast 484 0 1 1 1 1 0 0 0 1 0
```

Both source checks should print `verified`. Each export must match
the corresponding payment file byte for byte. Use new output paths
for another run.

Use `prove-ligero DB FILE CLAIM` to generate from stored definitions.
Use `unpin-ligero DB SLOT FILE` with an exact copy to release a slot.
The [claim syntax](STARK.md#relation) applies to both systems. Only
the prover takes a delivery file for a private claim. The verifier
rejects an extra argument. Require exit zero and the expected output.

## What the verifier checks

Both sides admit the complete [S10 program](STARK.md#the-machine).
Adding the S12 law files gives a different program. The store
checks history, loads the current view, rebuilds the guarded roles
and checks every attachment in the same transaction. It computes
`definitions` from the admitted namespace. It computes `statement`
with that digest, the public claim and the ordered replay records.
The kernel repeats each primitive observation before tracing the
guest replay fold. It never reads a list of verdicts from the prover.

The trace has 2048 to 65536 rows, padded to a power of two. The
verifier uses the selectors, dimensions and wire numbers. Only the
prover needs the private values. A joint node and light execution
uses the same four delivery inputs. The claim stores zeroes in
those positions. It still binds the visibility, both results and
the public veto.

### From a trace to columns

The construction adapts the interleaved Reed-Solomon checks in
[Ligero, sections 4.2 through 4.7](https://eprint.iacr.org/2022/1608.pdf#page=17)
to the S10 arithmetic rows. Work in the field of order 2013265921.
Split the trace into groups of 256 consecutive rows. Use the 256th
roots of unity for messages. Use 31 times the 4096th roots of unity
for columns. These domains are disjoint.

Each group has lanes A, B, C and D. At each message point D is A
times B. Interpolate each lane with degree below 256. Add a fresh
random polynomial of degree below 256 times `X^256 - 1`. This keeps
the message and gives a polynomial of degree below 512. At a code
point the opened D can differ from the product of the opened A and B.

The prover commits to all lanes and three additional mask rows.
Each column starts with the masks in code, linear and quadratic
order. Each group follows in A, B, C, D order. The code mask has
512 free coefficients. The linear mask has 767 coefficients and
sums to zero on the message domain. The quadratic mask has 1023
coefficients and vanishes at each message point. The prover samples
fresh field elements from the operating system. It rejects a 32-bit
draw at or above twice the modulus and stops after 32 failed draws
for one field element.

### Three responses

The verifier recomputes weights from the commitment. For each row
it weights the linear equation
`qm D + ql A + qr B + qo C + qc = 0`.
It accumulates the public constants separately. For each later
occurrence of a wire, add one weight at that position and subtract
it at the first occurrence. Include wire zero, its anchor and all
padded cells. Interpolate these lane weights on the message domain.

| Response | Coefficients | Value at a queried column |
|---|---:|---|
| Code | 512 | Code mask plus one weighted sum of all opened lanes |
| Linear | 767 | Linear mask plus the dot product of the evaluated weights and opened lanes |
| Quadratic | 1023 | Quadratic mask plus one weighted `A B - D` difference per group |

The linear response must sum to zero on the message domain after
adding the public constant once. The quadratic response must vanish
at every message point. At every queried index, authenticate one
complete column and compare all three sums to the three polynomial
evaluations at that index. A missing or failed check rejects the proof.

### Transcript and bytes

Use the S10 hash choices. SHA3-256 binds definitions. SHA-256
commits to columns. Keccak-256 binds the statement and transcript.
The [host](../src/ligero/protocol.c) uses separate tags for the
following inputs. Counts, indices and field elements use little-endian
32-bit words. Hash length prefixes use two such words with the low
word first. Field elements must be strictly below the modulus.

1. Hash each index and its length-prefixed column under `V12L`.
   Hash each parent number and its ordered children under `V12N`.
2. Under `V12T`, bind the three algorithm numbers, S10 statement,
   header and root, then every row's five selectors and three wires.
   Under `V12R`, expand the seed with a counter starting at zero.
   Draw code weights, product weights, then row and copy weights in
   trace order. Use the same bounded field sampling rule as above.
3. Under `V12W`, bind the seed, accumulated constant, product weights
   and each lane's code weight and interpolated linear coefficients.
4. Under `V12Q`, bind that digest and the three length-prefixed
   responses in order. Expand with `V12R`. Take the low 12 bits
   of each word and keep the first 128 distinct indices in order.
   Reject if 512 attempts do not suffice.

| Offset in bytes | Contents |
|---:|---|
| 0 | `VLG1`, padded rows, used rows, wires, 256, 512, 4096, 128 |
| 32 | Column tree root, 32 bytes |
| 64 | Code, linear and quadratic coefficients, low degree first, including high zeroes |
| 9272 | 128 openings in query order. Each carries the column and 12 sibling digests from leaf to root. |

For G groups an opening takes `4*(3+4*G)+32*12` bytes. The verifier
derives G and the exact file length from the public circuit. The
largest proof takes 584248 bytes. Indices are implicit. Reject every
length mismatch, including trailing bytes. The [store](STORE.md#attach-an-execution-proof)
retains the 2 MiB input cap and eight slots across both formats.
Only VST1 can supply the execution proof for [S11](EVM.md).

## Guest and host responsibilities

The [guest](../lib/s12/) uses the S4 fixed observation of two bits
for a lane. Its domain has four representatives with the identity
observation, a stationary dual and a round trip. The bound counts
labels. The [laws](../test/s12/) cover gate lifting, both copy signs,
transcript order, degree counts, mask restrictions, message checks,
query order and the common opening. A small example uses residues
modulo 11. It checks that changing the program or claim changes
acceptance. A quadratic change that preserves both example openings
still fails the message check.

The guest takes field operations, layout, hashes, authentication
and sampling as parameters. The C code supplies them and the byte
reader. The guest has no new primitive or scalar entry. The tests
check examples of the correspondence. A proof of refinement for
the C implementation remains open.

## Costs and limits

The [comparison](../test/s12/compare.c) admits the source and builds
a second execution from the public claim. It poisons every private
cell before verification. It checks both formats on the same
statement, rejects swapped encodings and checks changes to the
program digest and result. Use `build/s12/compare` with the S10
source and prover claim. The optional leading arguments
`--frozen VST1 NEW_VLG1` reuse an existing STARK proof and save
a fresh Ligero proof.

These were single TinyCC runs on AArch64 Darwin. Times are process
CPU seconds for the individual calls with fresh proofs. They exclude
source admission, trace construction and file I/O outside those
calls. The two protocols have different security parameters.

| Claim | Used / padded rows | VST1 bytes | Prove | Verify | VLG1 bytes | Prove | Verify |
|---|---:|---:|---:|---:|---:|---:|---:|
| Slot 42 | 2126 / 4096 | 509376 | 1.433928 | 0.114093 | 92728 | 0.161015 | 0.069384 |
| Replay, 87 observations | 2320 / 4096 | 509376 | 1.429362 | 0.117490 | 92728 | 0.159456 | 0.068270 |
| Node | 22365 / 32768 | 678432 | 13.521744 | 0.513701 | 322104 | 1.251704 | 0.484167 |
| Light | 22357 / 32768 | 678432 | 13.323540 | 0.484263 | 322104 | 1.154664 | 0.444808 |
| Joint | 44161 / 65536 | 739904 | 26.396413 | 0.902960 | 584248 | 2.166741 | 0.871981 |

VLG1 uses one repetition in the base field. The 128 queries give
no established bit security level. The public statement, dimensions,
commitment, responses and opened columns are visible. Independent
masks alone do not establish zero knowledge. A simulation, soundness
analysis for this transcript and concrete parameters, and justification
against quantum adversaries remain open. The ruling against lattice
assumptions stands.

Neither system proves host honesty or the execution of the proof
kernel. Keep the [protocol conditions](PROTOCOL.md) for distinct
eligible votes on one proposal, the active authority, epoch, slot,
prefix, locks and faults. The intended checkpoint and the handoff
need separate authorization. A proof of a role result supplies no
evidence of actual delivery to every synchronized client.

The [forecast](FORECAST.md) still needs coverage. The [service
guarantee](SERVICE.md) needs readiness and the actual fault threshold
throughout the inclusive window. Pending requests need retention or
readmission and each applicable deadline. A warning cannot predict
failure. The optional premise uses only p, q, V and V*. There is no
price rebound premise or bound on reaching restoration.
