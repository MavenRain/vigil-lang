# Local checkpoint and execution verifiers

S11 adds two compiler commands. Each verifier checks one public
statement. The compiler emits EVM runtime bytecode and a Wasm
module together. The code needs no contract storage. The two
targets share an admitted program and a bounded instruction graph.

The tests run locally with Sepolia and Adiri chain IDs. They do
not connect to a node, send transactions or deploy code. Running
the verifier and fitting it in a transaction are separate checks.
See the [gas accounting](#gas-accounting) and [limits](#chain-limits).

## Build and use

Run these commands separately from the checkout. Use [the pins](../PIN)
and the SQLite files from [the store guide](STORE.md). Use fresh
output names.

```text
make build/store check-s11-laws
build/langc verifier build/s11/complete.lang build/s11/after checkpoint 2
build/store prove-source build/s10/complete.lang build/s11/fee.vst forecast 484 0 1 1 1 1 0 0 0 1 0
build/langc verifier build/s10/complete.lang build/s11/payment forecast 484 0 1 1 1 1 0 0 0 1 0
build/langc calldata build/s10/complete.lang build/s11/payment.hex build/s11/fee.vst forecast 484 0 1 1 1 1 0 0 0 1 0
```

The execution example uses the exact S10 definitions that produced
the proof. Even adding a law can change the program digest. The
checkpoint program also contains the S11 interface and its path.

Use `verifier FILE STEM CLAIM` or `calldata FILE OUTPUT PROOF CLAIM`
after `build/langc`. Use the same forms after `build/store` with a
database in place of the source file. Both read the definitions
through the checker. The store checks its history, images, roles
and pinned proofs in one read transaction. A portable snapshot
works too. No store identity serves as evidence.

- `verifier` takes no proof bytes. It prints `emitted` after creating
  `STEM.evm`, `STEM.wasm` and `STEM.abi`. The first is lowercase hex
  with a final newline. Decode it as EVM runtime code. The second
  is binary. The third describes the input and resource bounds.
- `calldata` prints `packed` after writing the execution argument as
  lowercase hex with a final newline. It locates the public openings
  without a private input file. It checks the size, header and
  transcript needed for that task. Packing gives no proof verdict.
  Use the raw decoded bytes on both targets.
- Check the exit and diagnostics too. Existing outputs cause an
  error. The compiler removes new partial outputs on write failure.
  Run [the validation gate](VALIDATION.md) to generate and check
  complete examples on both targets.

## Calling convention

The EVM takes raw calldata without a method selector. It checks
`CHAINID` against 11155111 and 2017. It returns exactly 32 bytes,
one unsigned big-endian integer. Require a successful return and
the expected word. Empty output, an exception and a trap all fail.

The verification module has no imports. It exports `memory` and
`verify(i64 chain, i32 size) -> i64`. Copy the argument to byte
655360 of the 27 fixed 64 KiB pages. Call with the actual chain ID
and length. The result is the same integer. A length or chain
mismatch returns zero before a read. Each full call clears scratch
and the query table. The [S9 role module](ROLES.md) still exports
its original five entries with the single guard import.

Both chain IDs are allowed on the same code. Neither the chain
selection nor a successful check protects against reusing a message.
Pin the program, claim, active phase and state independently. Enforce
any application policy about chain binding, replay and finalization.

## Checkpoints

Choose `checkpoint 0`, `checkpoint 1` or `checkpoint 2`. The
[guest](../lib/s11/checkpoint.lang) projects the light client's
receipt word from its full result. The compiler rechecks the S9
interface, contract and bounds. It also checks the checkpoint
path and compares both functions on fresh arguments across all
16 inputs. A few agreeing frames cannot justify the projection.

The frame has exactly 164 bytes.

| Offset | Bytes | Meaning |
|---:|---:|---|
| 0 | 4 | ASCII `VCP1` |
| 4 | 32 | Raw SHA3-256 program digest from the ABI |
| 36 | 80 | Phase, network, authority, epoch, slot, height, prefix bits, choice, next epoch and synchronization slot |
| 116 | 32 | Four delivery words |
| 148 | 8 | Fault bound for the active board |
| 156 | 8 | Host veto |

All 16 integers are unsigned 64-bit big-endian words. The
[protocol frames](ROLES.md#protocol-frames) define the exact
proposals, rosters and packet numbers. Network 17 in the example
is independent of the EVM chain ID. The phase must also equal the
one chosen at compilation. The code preserves the carry in the
comparison of `n + faults` with `2k`. A nonzero veto forces zero.

| Phase | Checked evidence | Receipt word |
|---:|---|---:|
| 0 | Three eligible votes on the slot 42 proposal | 112 |
| 1 | Two authorized seals on the frozen checkpoint and intended handoff | 210 |
| 2 | The handoff seals and both successor votes on the first payment | 312 |

Zero rejects. Signed messages and ordered keys come from closed
SLH-DSA instances checked at admission. The caller supplies packet
numbers and arrival slots. The verifier counts timely eligible
positions once. New packets, keys or messages require fresh checks.
The two quorums have different messages and authorities. The
[receipt laws](../test/s11/checkpoint.lang) retain the old payment
at index zero and the new payment at index one for every synchronized
reader.

The veto is the explicit final word of the checked function. The
host must obtain it from an authenticated, current snapshot. Passing
zero alone proves nothing about the snapshot. The host still owns
the active authority, phase changes, fault and delivery information,
durable locks, signing and retirement. A receipt code never grants
permission to sign or install a checkpoint.

## Execution arguments

Use a public [S10 claim](STARK.md#relation) without a private witness
file. Specialization admits the program, reconstructs the public
circuit, binds the result and computes the statement header.
Replay uses the kernel to reconstruct the requested observations.
Only the decision fold enters the trace. Hidden delivery words stay
witnesses. The node and light client share wires in a joint proof.

The [checked verifier](../lib/s11/verifier.lang) is a compiler input.
It is checked with its [point and fold laws](../test/s11/relation.lang)
and [schedule law](../test/s11/program.lang). The compiler applies it
to fresh operations. It reads back the opening order, transcript
bounds and field expressions. It refuses unsupported shapes. Both
back ends lower the resulting bounded loops and arithmetic. The
user program being proved is a separate input. Compiling a verifier
never accepts an execution from a claimed result.

The argument begins with the exact VST1 proof, including its original
header, roots, constant, salts and all paths. The header binds the
checked program and public statement. Keep SHA3-256 for definitions,
SHA-256 for the first three trees and Keccak-256 for the transcript
and FRI trees. The original transcript never includes the extra
bytes described below.

The compiler derives a fourth public commitment from the same eight
selector and wiring polynomials used for the S10 quotient. This
avoids evaluating the full public circuit at each query on the EVM.
Use the same coset and the same paired indices. A leaf holds the five
gate coefficients and three permutation labels at the positive point,
then at the negative point. Each coordinate is a canonical little-endian
32-bit field word. This 64-byte public leaf needs no salt. Hash it and
its ancestors with Keccak-256 and the S10 `V10L` and `V10N` frames.
Use tag zero, the leaf count and the heap index. No VST1 tree uses
that tag. The verifier pins the root in its code.

For a trace padded to `n` rows, the tree has `8n` leaves and depth
`d = log2(8n)`. Append exactly 80 openings in query order. Each is
the leaf followed by `d` sibling digests, starting at the leaf.
There is no supplied index or root. The argument length is

```text
proof_bytes + 80 * (64 + 32 * d)
```

A valid proof returns one. An invalid proof returns zero, even if
its public result claims a successful action. A valid proof of a
checked refusal can return one. Check the public result too.

## Work bounds

- The only new former observes the kind of paired opening and its
  side. It uses the S4 product of `Through 4` and `Bits 1`. The
  observation is fixed. Its stationary dual keeps the whole question.
  The [laws](../test/s11/opening.lang) check the bound of 32 and
  round trip on every member of that domain.
- The host caps the padded trace at 65536 rows. The input is at most
  793664 bytes. Exact lengths apply per instance. Both targets check
  canonical field words and reduce invalid ones before any further
  arithmetic. A failure remains set through the final result.
- The transcript uses at most 16 blocks per extension challenge
  and 128 blocks for 80 distinct query indices. After a completed
  challenge the extra hashes go to a spare slot. After sampling,
  extra candidates cannot change the chosen indices. Exhaustion
  rejects. Every full input takes the same number of steps.
- Each query authenticates the trace, product, shifted product,
  quotient and FRI mask, and the public columns. It checks the
  gate, copy, boundary, quotient and batching equations on both
  sides. It checks every FRI layer and the final constant. There
  are at most 18 folds. Both byte cursors must end exactly.
- All loops have positive static counts or a checked immediate
  depth. All calls go to earlier routines. There is no recursive
  call or indirect jump from input data. An index has at most
  19 bits. Constant powers use binary squaring and multiplication.
  Variable powers consume exactly the index width.
- Wasm uses bounded addresses for inputs, registers and the seen
  table. The largest scratch region ends before byte 655360.
  Even the input mask of 1048575 plus a 96-byte copy from the
  input base fits in the fixed memory. The only remainders have
  the constant nonzero divisor 2013265921. Wasm computes both
  hashes in the module.
- The EVM stack is checked against 1024 words, including callees.
  Runtime code is capped at 24576 bytes. Each extension product
  coordinate sums four terms below `31 * 2013265921^2`. The sum
  fits in 69 bits. The EVM can therefore reduce at the coordinate
  store. Wasm reduces intermediate products to stay within 64 bits.

## Gas accounting

[The emitter](../src/verifier/evm.c) charges each opcode as it
writes it. Use the Berlin schedule for the opcodes in this program.
The length and chain guard has one short exit. The other path
expands memory once to cover all registers and a full load at the
end of the seen table. For `w` 32-byte words, expansion costs
`3w + floor(w*w/512)`. The result is independent of the indices.

For a block of `b` bytes let `u = ceil(b/32)`. Charge `3 + 3u`
for calldata copy and `30 + 6u` for Keccak. SHA-256 uses a warm
static call to address 2. Charge 100 for the call and `60 + 12u`
for the precompile. The 256 gas request covers the largest block
of 112 bytes. Require success and a 32-byte response. There are no
other calls outside the code, storage changes, value transfers or
refunds.

Count the loop body, counter and back edge once per iteration.
Use the immediate depth for a path. Include each callee and return
in the cost of its caller. The ABI gives the common total for the
full path as `gas = fixed + 80 * query`. The fixed part includes
loop control outside the query procedure. Checkpoints have zero
query cost. The separate `reject` field applies to a wrong length
or chain. The caller must supply enough gas. Out of gas is never a
proof result.

For a plain call with no access list, let `T` be the number of zero
bytes plus four times the number of other bytes. The local Prague
calldata model uses

```text
21000 + max(gas + 4*T, 10*T)
```

The ABI's `transaction` bound uses `T = 4 * bytes`. An all-ones
input attains it even though it fails verification. An overlong
input takes the short exit. Its calldata cost still depends on
the bytes sent. The host must enforce the cap before transmission.
The figures exclude creation, wrappers and any extra work by a
caller.

## Chain limits

The [local profiles](../test/s11/) use Sepolia 11155111 and Adiri
2017 with London enabled. Geth meters the executed opcodes. The
driver sets the gas in the prestate and on the command line. It
checks the exact returned word and measured gas. Selected controls
give the same input one gas less and require out of gas. The
transaction accounting and limits are separate calculations.

The Sepolia model applies the Osaka transaction cap of 16777216
gas. The Adiri model applies a 30000000 gas batch limit and a
1000000 byte batch size. Each is an upper bound for a transaction
in an otherwise empty batch. The encoded transaction must also
fit. A node may have smaller pool limits for gas or encoded size.
These are local reference configurations. Live node policy,
inclusion and finalization have not been tested.

### Worst cases by trace size

The [cost test](../test/s11/check.c) emits a verifier for every
supported row count. It uses a zero trace for this calculation.
The code size can change with the constants. The opcode charges
and loop bounds depend only on the padded size. To reproduce the
table after building the test, run `build/s11/host-check costs`.
The columns below use gas units except for rows and bytes.

| Rows | Bytes | Fixed | Per query | Execution | Full transaction |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 2048 | 499104 | 1174326 | 149550 | 13138326 | 21144990 |
| 4096 | 552896 | 1215661 | 159206 | 13952141 | 22819477 |
| 8192 | 609248 | 1267244 | 169125 | 14797244 | 24566212 |
| 16384 | 668160 | 1348539 | 179307 | 15693099 | 26747400 |
| 32768 | 729632 | 1526122 | 189752 | 16706282 | 29206280 |
| 65536 | 793664 | 2043737 | 200460 | 18080537 | 31767560 |

For example, the slot 42 proof takes 13952141 gas to execute.
At the maximum byte price the ordinary charge is 22819477.
The calldata floor is 22136840. The larger charge applies.
For the largest proof the floor wins. Even a wrong-length input
can incur the floor despite the 61 gas guard. The bound assumes
the caller enforces the byte cap before sending any data.

Every row exceeds the Sepolia limit at the maximum byte price.
The first five rows fit the Adiri batch gas budget at that price.
The joint proof uses the sixth row, which exceeds both budgets.
Use the measured byte counts for any particular proof. In
particular, a proof containing zero bytes costs less to send.
A receipt frame is much smaller. See [validation](VALIDATION.md)
for the local measurements.

The model uses [EIP-7623](https://eips.ethereum.org/EIPS/eip-7623)
for calldata and [EIP-7825](https://eips.ethereum.org/EIPS/eip-7825)
for the Sepolia cap. The [Adiri rules](https://docs.telcoin.network/evm-compatibility.html)
include Prague. The [batch bounds](https://github.com/Telcoin-Association/telcoin-network/blob/33bf2a2068c540eece494c53596b241f99cf9264/crates/types/src/worker/sealed_batch.rs#L239-L256)
apply to the whole batch. The EVM runner meters execution only.
A successful local return says nothing about a node's pool policy.

## Scope of the evidence

Keep the [protocol assumptions](PROTOCOL.md) and [service conditions](SERVICE.md).
The forecast requires actual coverage. Readiness and the actual
threshold must hold throughout the inclusive window. A pending
request needs retention or timely readmission and the applicable
deadline. A warning cannot predict failure. The optional premise
uses only p, q, V and V*. There is no price rebound premise or
bound on reaching restoration.

No verifier establishes delivery, host honesty, coverage or kernel
execution. The public opening tree adds a binding assumption.
[The STARK limits](STARK.md#masking-leakage-and-security-limits)
still apply. The trace and FRI masks do not establish zero knowledge
or post-quantum soundness. The analysis of the composed protocol
remains open. Lattice assumptions remain excluded.
