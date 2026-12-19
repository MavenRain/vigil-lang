# Validation

## S13 on AArch64 Darwin

Use the [pinned tools](../PIN) and this checkout's public compiler.
Run the targets separately. The [tool guide](TOOLS.md) gives the
JSON schema, canonical spellings and MCP limits.

```text
make check-s13
make check-s13-sanitize
```

The first target is included in `make check`. The [CLI tests](../test/s13/tools.c)
compare exact canonical text, count laws under binders and aliases,
and distinguish paths from pairs of proofs. A failed proof leaves
the checked prefix visible. A scalar bound can fail after all the
definitions have checked. The [refusals](../test/s13/refuse/) cover
both cases, an unknown name and an unfinished declaration. The
[S2 refusal list](../test/s2/refuse/expect.txt) supplies 100 more
cases. Each must return the expected code and the same diagnostic
on standard error from the text check, JSON check and formatter.
Missing arguments to `verifier` or `calldata` must keep the S11
usage line. The general usage message lists the S13 commands.

The formatter distinguishes numeric endpoints from ordinary naturals.
It reaches a fixed point on all 25 S2 guest programs and preserves
their emitted Wasm bytes. The S12 suite has 1395 definitions and 271
discharged paths, including six contracts. Its canonical view has
the same check report, the same five role signatures and bounds, and
the same 172237-byte Wasm module.

The [stdio tests](../test/s13/tools.c) exercise initialization,
discovery, calls, errors and recovery on the same stream. They cover
escaped IDs and source, embedded NUL, duplicate decoded keys, invalid
UTF-8, a bad surrogate, the 1 MiB source boundary and an oversized
frame followed by a ping. The sanitizer target instruments the test
client and the compiler with AddressSanitizer and UndefinedBehaviorSanitizer.

The [four graded examples](../SKILL.md) each have one law. The two
[comparison programs](TOKENS.md) check separate laws. Use the optional
`make check-s13-tokens` target with the specified tokenizer and
reference trees to reproduce all eight counts.

## S12 on AArch64 Darwin

Use the [pinned tools](../PIN), the S3 SQLite sources and an
absolute path to the errand-lang compiler. Run each target in
a separate make process. Use `check-s12` for the three ordinary
checks together. The optional `S12_OUT` names an existing writable
parent for temporary store directories. They expire at driver exit.

```text
make check-s12-guest ERRANDC=/path/to/errand-langc
make check-s12-host
make check-s12-store ERRANDC=/path/to/errand-langc
make check-s12-sanitize ERRANDC=/path/to/errand-langc
```

The [guest gate](../tools/s12.lang) checks 36 refusals against the
file list and exact diagnostic names in both source and storage.
The integrated suite has 1395 definitions, two tests, six contracts,
265 proofs and 59 entries. The five role exports have the same ABI
and module bytes as S9. The snapshot still audits and verifies
after the rejected edits.

The [host checks](../test/s12/host.c) run one small trace with STARK
and then Ligero. They change a result, copy wiring and the padded
suffix. They poison private values for verification. VLG1 runs cover
all six padded sizes, copies across groups, noncanonical residues,
wrong lengths, headers, masks, response coefficients, indices and
paths. A changed product can agree at opened points and still fail
the message check. The [comparison](LIGERO.md#costs-and-limits)
uses the same S10 definitions and statement for both proofs.

The [store gate](../tools/s12-store.lang) proves a forecast from
source and verifies it from storage. It reverses the direction for
replay and the joint private claim. It rejects swapped formats, a
different program, changed public inputs, extra private arguments
and trailing bytes. The first Ligero pin upgrades a version 3 store.
Rejected changes leave the earlier snapshot current. An occupied
slot cannot be replaced. An output file cannot be overwritten.

The mixed snapshot contains VST1 and VLG1 forecasts, a VLG1 replay
of 87 kernel observations and a joint VLG1 decision in slot 8.
The [C fixture](../test/s12/store.c) checks the audit independently
on in-memory copies. It changes a prefix, root, size, result, replay
proof and last claim, checks each refusal and restores the original
stamp. A separate portable copy rejects a program edit, a protected
rename and incorrect removals. Both exports match byte for byte.
After all pins are removed, the same edit passes, reuses derivations
and replays obligations. The old proofs fail on the edited program.

The sanitizer gate repeats the host, guest and store tests with
Clang AddressSanitizer and UndefinedBehaviorSanitizer. The ordinary
store uses TinyCC and the pinned SQLite. The instrumented binaries
use system SQLite. The [limits](LIGERO.md#costs-and-limits) apply
to all results.

## S11 on AArch64 Darwin

Use the tools in [PIN](../PIN) and the S3 SQLite files. Keep the
earlier gates below. The EVM tool is the local Geth `evm` executable.
Supply absolute paths for all three tools. Run each target separately.

```text
make check-s11-laws
make check-s11 ERRANDC=/path/to/errand-langc INTERP=/path/to/wasm-interp EVM=/path/to/evm
make check-s11-sanitize ERRANDC=/path/to/errand-langc INTERP=/path/to/wasm-interp EVM=/path/to/evm
```

Give each run a different, new absolute `S11_OUT` directory to
retain the inputs and target files. Its parent must exist.
`S11_TMP` sets the temporary directory. Use `check-s11-frames`
or `check-s11-proofs` with the same tools to isolate either group.

- `make check` includes the [guest laws](../test/s11/). Check the
  point equation, fold and opening order. Check the finite opening
  window, the light projection, the receipts and the client. Submit
  the delivery examples separately. Compare the S9 role ABI and
  Wasm bytes before and after adding the S11 definitions.
- The combined source has 1356 definitions, three tests, seven
  contracts and 253 proofs. Check all 19 refusals both from source
  and in the store. Reject the three invalid edits. Reopen the
  portable snapshot. Check the stale snapshot after a valid edit.
- Compare the source and stored ABI, EVM bytes, Wasm module and
  arguments. Reusing an output name must fail without changing the
  original files. Check each phase against the light result. Exercise
  stale fields, repeated votes, the two authorizations, wrong chains,
  short and long inputs, the largest fault word and the host veto.
- Reconstruct the public columns in two ways. Compare the guest
  arithmetic with 128 extension field examples. Move a copy constraint
  and rebuild its public tree. Reject the original proof even with
  openings from the changed tree. Change the program, claim and
  result. Check the old bytes and a replaced header in each case.
  Check pinning, failed edits, rollback, export and unpinning.
- For every measured run, require the exact return word and EVM
  gas count. Check the Wasm return from the same argument. Reject a
  trap or unexpected output. For the gas controls, also run with
  one gas less. The prestate and command line must agree on the
  gas limit. The expected out-of-gas error belongs only to those
  controls.

### Local measurements

See [gas accounting](EVM.md#gas-accounting) for the distinction
between execution and a full transaction. The latter includes the
calldata floor. The proof rows use the preserved S10 proof bytes.
Fresh masks can change the number of zero bytes and the transaction
cost. The local checks do not submit transactions.

| Statement | Argument bytes | Execution gas | Transaction gas | Worst transaction gas |
| --- | ---: | ---: | ---: | ---: |
| Checkpoint phase 2 | 164 | 18232 | 40512 | 41856 |
| Slot 42 | 552896 | 13952141 | 22792813 | 22819477 |
| Replay | 552896 | 13952141 | 22794025 | 22819477 |
| Private node | 729632 | 16706282 | 29117060 | 29206280 |
| Private light client | 729632 | 16706282 | 29112920 | 29206280 |
| Joint proof | 793664 | 18080537 | 31676330 | 31767560 |

The [trace size table](EVM.md#worst-cases-by-trace-size) covers
all six supported dimensions. A bad length or chain uses 61 gas
before transaction costs. At the correct length, all bytes set to
`ff` attain the worst price and the verifier returns zero. The
checkpoint fits both reference budgets. The execution examples
exceed the Sepolia cap. The joint proof also exceeds the Adiri
batch gas limit. The remaining [proof assumptions](STARK.md#masking-leakage-and-security-limits)
and [host obligations](ROLES.md#host-contract) still apply.

## S10 on AArch64 Darwin

Keep every gate below. Use [PIN](../PIN), the same SQLite files,
the local guest compiler and the local store. Pass both absolute
paths to each driver. The comparison kit has no admission role.

```text
make check-s10 ERRANDC=/path/to/errand-langc INTERP=/path/to/wasm-interp
make check-s10-sanitize ERRANDC=/path/to/errand-langc INTERP=/path/to/wasm-interp
```

`make check` includes `check-s10-laws`. Check the [machine and
claims](../lib/s10/), the [guest laws and reader](../test/s10/)
and the wide arithmetic fixture. The complete source has 1334
definitions, two tests, six contracts and 242 proofs. The role
profile keeps the five S9 exports, the interface bytes and the
172237 byte module. Compare the role results with both the guest
evaluator and the interpreter.

The [driver](../tools/s10.lang) checks 18 guest refusals and four
failed edits by code and subject. Run each refusal through the
store too. Prove from source and verify from stored definitions.
Prove a veto, a joint decision with private deliveries and checker
replay from storage. Verify each from source. Reject a changed
result, input, mode or replay subject. Reject malformed witnesses.

Pin a verified forecast. Check the saved transaction and a separate
portable copy. Audit the copy. Export the proof and compare all its
bytes. Test bad slots, a mismatched unpin, a protected name and an
edit that would invalidate the proof. Each failure must roll back.
Repeat the edit and rename on the portable copy. It must still pass
verification as one closed file in DELETE journal mode.
A metadata rename preserves the proof. After explicit removal an
equivalent edit must check new work, reuse and replay old work and
keep the module. The old proof must fail on the new program and
still verify on the saved one.

The [host checks](../test/s10/check.c) cover the fields, hash
vectors, mask degrees, wide carries and independent proof draws.
Refuse inconsistent values and padding. Clear witness values before
verification. Change a public constraint, a copy cycle and a padding
row while keeping the proof fixed. Change statement bytes, openings,
lengths and paths. Mutate claim and proof bytes separately in copies
of the snapshot. Check both the stamp and the audit. Run the host
checks and the driver again with address and undefined behavior
sanitizers. Keep the store and S4 through S9 sanitizer gates.

See [the slot 42 experiment](STARK.md#hash-choice-and-first-measurement)
for costs and the hash choice. The checks do not establish zero
knowledge, quantum soundness or external coverage.

## S9 on AArch64 Darwin

Use [PIN](../PIN), the pinned SQLite 3.54.1 sources and both
absolute tool paths. Keep every earlier gate below. For Node and
Wasmtime the driver uses absolute paths from PATH. Set `NODE` and
`WASMTIME` explicitly to override them.

```text
make check-s9 ERRANDC=/path/to/errand-langc INTERP=/path/to/wasm-interp
make check-s9-sanitize ERRANDC=/path/to/errand-langc INTERP=/path/to/wasm-interp
```

`make check` includes `check-s9-laws`. Check the [roles](../lib/s9/),
[suite](../test/s9/), independent reader and coverage proofs. All four
emit the same 172237 bytes. Compare the [interface](../test/s9/expected.abi)
including all bounds. The largest body uses 23258 instructions,
3515 locals and four operand slots. There is one import, five
exports and no linear memory. See [the host obligations](ROLES.md).

The [Errand driver](../tools/s9.lang) checks 22 guest refusals, eight
failed edits and eight role profile refusals. The latter sources pass
ordinary admission. They lack a role, have the wrong word interface,
fail to justify erasure or fail to close on a veto. Check the code
and definition for each. Failed builds preserve a sentinel. Failed
transactions leave the saved revision current. A rename can remove
and restore an export. Truncation, a trailer and a different module
fail the audited byte comparison.

| Fresh audit | Definitions | Tests | Contracts | Proofs | Scalar entries | Role exports |
|---|---:|---:|---:|---:|---:|---:|
| Roles | 1246 | 0 | 5 | 181 | 51 | 5 |
| Suite | 1280 | 1 | 5 | 210 | 52 | 5 |
| Reader | 1282 | 1 | 5 | 212 | 52 | 5 |
| Coverage and service | 1296 | 1 | 5 | 220 | 52 | 5 |

The equivalent lock edit checks 7 definitions, reuses 3 and replays
437 obligations. The row edit checks 14, reuses 11 and replays
1128. The old snapshot becomes stale while the module stays equal.
Recheck the independent reader, copy its snapshot to a different
directory and audit it there. Compare the complete program again
after adding the coverage and recovery proofs. The sanitizer target
uses the system SQLite and compares instrumented compiler output
with the TinyCC bytes.

The source evaluator, WABT interpreter, Node and Wasmtime agree on
[98 calls](../test/s9/cases.txt). Each has an expected result. Check
the complete interpreter trace, including the guard arguments and
return. Check ten more guarded calls with the evaluator, Node and
Wasmtime. Run two seven-call sequences on Node, each in one instance.
They exercise the transition, retired authority and missing seals.
Reject traps, unexpected diagnostics, excess output and bad exits.
Allow the two pinned Wasmtime invocation warnings together.
Out-of-range decimal arguments and bad arity fail in the evaluator.
The role path of the existing Node runner also rejects short and
long calls, negative or oversized integers and nondecimal text.
This prevents coercion before the module receives the bits.

The local run exercised Node 23.10.0, Wasmtime 48.0.1 and WABT
1.0.39. The browser target uses the standard i64 BigInt interface.
The module validated with SIMD, multiple results, bulk memory,
reference types, mutable global imports, sign extension and saturating
float conversions disabled. No browser session was exercised.

## S8 on AArch64 Darwin

Use [PIN](../PIN), the pinned SQLite 3.54.1 sources and both absolute
tool paths. Keep the earlier gates below. Read the
[protocol assumptions and encoding](PROTOCOL.md) before interpreting
the results.

```text
make check-s8 ERRANDC=/path/to/errand-langc INTERP=/path/to/wasm-interp
make check-s8-sanitize ERRANDC=/path/to/errand-langc INTERP=/path/to/wasm-interp
```

`make check` includes `check-s8-laws`. Check the [library](../lib/s8/),
[suite](../test/s8/) and [client](../test/s8/client.lang) in order.
Compute the bounds and validate the three Wasm modules. The client
must leave the suite module unchanged. The
[driver](../tools/s8.lang) checks the [library ABI](../test/s8/library.abi)
and [extra exports](../test/s8/extra.abi) byte for byte.

| Program in the store | Definitions | Proofs | Tests | Contracts | Entries |
|---|---:|---:|---:|---:|---:|
| S8 library including S4 through S7 | 1041 | 147 | 0 | 0 | 23 |
| Separate verification limit case | 1056 | 148 | 0 | 0 | 23 |
| Limit case after one incremental proof | 1057 | 149 | 0 | 0 | 23 |
| Library and S8 suite | 1237 | 235 | 5 | 4 | 34 |
| With the client after replay | 1241 | 238 | 5 | 4 | 34 |

| Evidence | Check |
|---|---|
| [Quorums](../test/s8/quorum.lang) and [safety](../test/s8/safety.lang) | Recover a common honest index, apply the lock and compare logs. Exhibit a split and a faulty intersection at equality. |
| [Signature vectors](../test/s8/crypto.lang) and [bounds](../test/s8/limits.lang) | Verify independently signed messages. Change the key at a fixed signer index, change the signer index or change the message body. Change the first or last signature byte, or set a high bit beyond the encoding. Exercise the 32nd position, 64 packets, valid aliased-roster collision signatures and the high bit of a full prefix. |
| [Ballots](../test/s8/ballots.lang) and [origins](../test/s8/origins.lang) | Ignore retries, missing, disabled, late and misdirected votes. Recover an in-bounds delivery. Check the old prefix and the appended receipt. |
| [Binding](../test/s8/binding.lang), [trust](../test/s8/trust.lang) and [handoff](../test/s8/handoff.lang) | Change each part of the trusted scope, require distinct recovery seals, install the signed cut and exclude old votes. Check the separate recovery agreement assumptions. |
| [Service](../test/s8/service.lang), [shortfall](../test/s8/missing.lang) and [queue](../test/s8/queued.lang) | Check all slots through the deadline, receipt transport, retention and readmission. Verify the payment from the new keys for every client. |
| [Windows](../test/s8/windows.lang), [runtime](../test/s8/runtime.lang) and [client](../test/s8/client.lang) | Pin observation bounds and distinguish a choice from its evidence. Connect each protocol scalar predicate to its typed form with `BothWays` and `sum8EqAdd32`. Relate the slot 42 count to S6 for every plan and weather. |

In a fresh context [256 verifications](../test/s8/budget/maximum.lang)
succeed, and [25,900 duplicate-key checks](../test/s8/budget/reuse.lang)
reuse pooled scratch slots across votes and recovery rosters without
exhausting the arena. The [next attempt](../test/s8/refuse/limit.lang)
must give `SLH_LIMIT`. After the 256-verification transaction, commit
one [incremental proof](../test/s8/budget/extra.lang). The store still
passes `audit`, `signature` query and portable `snapshot` checks. The driver checks 52 [refusals](../test/s8/refuse/expect.txt)
in source checking, build and stored submission. Check the code and
definition in each case. Rejected builds preserve a sentinel. The
[22 refused edits](../test/s8/edits/expect.txt) include damaged votes,
a duplicate seal, a changed epoch, a false test, broken proofs and a
width failure. Verify the saved transaction after both groups.
Require sorted names and exact manifest counts.

| Equivalent edit | Checked | Reused | Replayed | Tests | Contracts | Proofs |
|---|---:|---:|---:|---:|---:|---:|
| [Credit](../test/s8/edits/same-credit.lang) | 169 | 33 | 1773 | 3 | 0 | 89 |
| [Count](../test/s8/edits/same-count.lang) | 153 | 15 | 737 | 2 | 0 | 80 |
| [Slot](../test/s8/edits/same-slot.lang) | 102 | 18 | 847 | 2 | 0 | 50 |
| [Limits](../test/s8/edits/same-limits.lang) | 32 | 5 | 194 | 4 | 4 | 5 |

Query types, proof roles, callers and matching signatures. Check
that the old snapshot still audits and has become stale. Submit
the separate client after rollback. Audit a portable copy and check
freshness against the selected transaction.

Compare host results with Wasm for every added export. Include
zero and maximal inputs, invalid thresholds and counts, the strict
lock boundary, service shortfalls, every C and D case, the carry
word of `credit` and invalid Boolean tags. A trap, timeout, wrong
word order or missing result fails. The sanitizer run uses Clang,
the system SQLite and both absolute tools. It compares each Wasm
file with the TinyCC build and runs the same driver.

## S7 on AArch64 Darwin

Use [PIN](../PIN), both absolute paths and the S3 SQLite files.
Keep the earlier gates below. The [service guide](SERVICE.md)
describes the premises and the four runs.

```text
make check-s7 ERRANDC=/path/to/errand-langc INTERP=/path/to/wasm-interp
make check-s7-sanitize ERRANDC=/path/to/errand-langc INTERP=/path/to/wasm-interp
```

`make check` includes `check-s7-laws`. It checks the [library](../lib/s7/),
[suite](../test/s7/) and separate [client](../test/s7/client.lang).
It computes the bounds, builds and validates all three Wasm modules
and compares the suite and client modules byte for byte. Unlisted
sources fail this gate. The [driver](../tools/s7.lang) adds exact
checks of the [library ABI](../test/s7/library.abi) and the
[additional exports](../test/s7/extra.abi) of both larger modules.

| Program in the store | Definitions | Proofs | Tests | Contracts | Entries |
|---|---:|---:|---:|---:|---:|
| S7 library including S4 through S6 | 808 | 117 | 0 | 0 | 16 |
| With the S7 suite | 945 | 198 | 5 | 7 | 22 |
| With the client after replay | 950 | 201 | 5 | 7 | 22 |

| Guest checks | Required result |
|---|---|
| [Slots](../test/s7/slots.lang) and [audit](../test/s7/audit.lang) | Include both endpoints, a singleton and interior hits. Retain the bounds and the indexed Gap. Check both decisions, diagnosis and bounded `partialClear`/`partialDiagnose` over an abstract type outside the window. |
| [Service](../test/s7/service.lang) and [restart](../test/s7/restart.lang) | Check the record fields, the whole window, exact products, retention, readmission and receipt transport. |
| [Trace](../test/s7/trace.lang) and [runs](../test/s7/runs.lang) | Check the ordered histories, the four cases at every slot and agreement for any two clients. |
| [Warnings](../test/s7/warnings.lang), [interruption model](../test/s7/interrupt.lang) and [counterexample](../test/s7/counter.lang) | Distinguish full-value partition from low-value capture. Verify a payment despite an interior warning. Refuse a decision if a later sample is missing. |
| [Recovery](../test/s7/recovery.lang) | Preserve index 0 through the handoff. Obtain index 1 by slot 3 with no rebound. Check both full forecasts against that deadline. |
| [Observations](../test/s7/windows.lang) and [execution](../test/s7/runtime.lang) | Check the eight bounds, loss of run identity in both warning and report windows, three-way quote proofs, pinned warning words, payment and stage contracts, forecast words and both directions of the receipt test. |

The driver checks 55 [refusals](../test/s7/refuse/expect.txt) by
diagnostic and definition in `check`, `build` and stored `put`.
The build output sentinel stays intact. The 19
[failed edits](../test/s7/edits/expect.txt) cover invalidated
dependents, a false test and a product outside the width bound.
The manifest counts and sorted names must match. Each group leaves
the pinned transaction unchanged.

| Equivalent edit | Checked | Reused | Replayed | Tests | Contracts | Proofs |
|---|---:|---:|---:|---:|---:|---:|
| [Deadline](../test/s7/edits/same-clock.lang) | 125 | 9 | 400 | 3 | 2 | 44 |
| [Payment](../test/s7/edits/same-payment.lang) | 106 | 10 | 630 | 3 | 2 | 36 |
| [Product](../test/s7/edits/same-product.lang) | 99 | 11 | 619 | 3 | 3 | 36 |

The driver checks types, callers, signatures and roles. The original
snapshot still audits after these edits. Verification against the
live database returns `STALE`. After the failed edits the client
adds five definitions, including three proofs. Its submission also
makes the preceding snapshot stale. A fresh reader audits a copy of
each new snapshot and checks it against the selected transaction.

Host evaluation and Wasm agree on all four runs at slots 0, 1,
2, 3 and the largest input word. The gate checks the two forecasts,
receipt indices, payment tests, stage test, every extra export and
representative smoke cases (including invalid Booleans and oversized
naturals) on the six inherited S6 exports in the S7 suite module.
Price cases include a zero baseline, invalid ratios, equality and
products one apart near the two-word limit. Check word order and
validity tags. A trap, missing output or timeout fails the run.
The sanitizer gate uses Clang and system SQLite. It compares all
three emitted modules with the TinyCC results and repeats the driver.

## S6 on AArch64 Darwin

Use the tools in [PIN](../PIN) and the S3 SQLite files. Run the
earlier gates below. For S6 use both absolute paths.

```text
make check-s6 ERRANDC=/path/to/errand-langc INTERP=/path/to/wasm-interp
make check-s6-sanitize ERRANDC=/path/to/errand-langc INTERP=/path/to/wasm-interp
```

`make check` includes `check-s6-laws`. The gate checks the
[library](../lib/s6/), [suite](../test/s6/) and an additional
[client](../test/s6/client.lang) in dependency order. It also checks
the scalar bounds, validates the emitted Wasm for all three modules
and verifies that the client module matches the suite module. An
unlisted input or a mismatch between a manifest and the files
fails its gate.

| Program in the store | Definitions | Proofs | Tests | Contracts | Entries |
|---|---:|---:|---:|---:|---:|
| S6 library including S4 and S5 | 565 | 111 | 0 | 0 | 6 |
| With the S6 suite | 679 | 186 | 4 | 6 | 15 |
| With the client after replay | 705 | 195 | 4 | 6 | 15 |

| Guest check | What the checker requires |
|---|---|
| [Sums](../test/s6/sums.lang) and [search](../test/s6/search.lang) | Indexed payloads survive elimination. The four computed verdicts carry the required reasons. An inconsistent domain cannot give a guarantee. |
| [Questions](../test/s6/questions.lang) and [client](../test/s6/client.lang) | Joint success has one witness. Refinement keeps the plan and deadline. Missing either decision leaves the search incomplete. |
| [Slot](../test/s6/slot.lang) and [forecasts](../test/s6/forecasts.lang) | Check both directions of growth and payment, delivery to two clients, the eight plans, six histories, conflicting reports and a refused request. |
| [Remedies](../test/s6/remedies.lang) | Both cuts are feasible. Each relaxation permits success. Keep the same weather in a counterfactual. Concrete strict subplans inhabit Smaller and refute minimality of securing all three levers. Both repairs are minimal and every repair includes one of them. Check which observations settle payment. |
| [Evidence](../test/s6/evidence.lang) and [boundaries](../test/s6/bounds.lang) | Check exchange, retry and both dependent reports. Test open dimensions, constant transport and box composition. The client also checks a varying motive. |
| [Windows](../test/s6/windows.lang) and [domains](../test/s6/domains.lang) | Check all eleven bounds, the two outlooks, log factorization, prefix actions and the external coverage premise. |
| [Runtime](../test/s6/runtime.lang) | Connect the scalar forecast headline to the Boolean report and to the ledger-level growth and payment verdicts. |

The [driver](../tools/s6.lang) checks exact outputs, errors and
exits. It checks the standalone six-entry library ABI and 55
[refusals](../test/s6/refuse/expect.txt) in `check`, `build` and `put`
at the named definition and code. A sentinel must survive every
refused build. The [15 bad edits](../test/s6/edits/expect.txt)
include a failed test, a wrong proof, invalidated conversions, a
missing path law and an excessive scalar bound. Failed transactions
leave the saved snapshot current.

| Equivalent edit | Checked | Reused | Replayed | Tests | Contracts | Proofs |
|---|---:|---:|---:|---:|---:|---:|
| [Deadline](../test/s6/edits/same-due.lang) | 2 | 0 | 0 | 0 | 1 | 0 |
| [Payment](../test/s6/edits/same-payment.lang) | 71 | 14 | 522 | 3 | 3 | 27 |
| [Meaning](../test/s6/edits/same-meaning.lang) | 25 | 2 | 53 | 1 | 1 | 18 |

The driver checks signatures, callers, types and roles. It expects
`STALE` on the old snapshot after the edits and again on the edited
snapshot after adding the client. Each current snapshot must pass
audit and verification after a single-file copy to a fresh directory.
Store commands have a 180-second limit. Any timeout fails the gate.

The 338 valid host and Wasm comparisons include 256 forecast calls,
64 calls for growth and payment at a single world, four calls to
the other Boolean entries, eight closed answers and six wide results.
Ten malformed Boolean inputs require host exit 2 and zero tag and
payload in Wasm. The host also rejects an oversized word and two
nonentries. A trap fails the comparison. The sanitizer gate checks
the same cases with Clang, AddressSanitizer, UndefinedBehaviorSanitizer
and system SQLite. It compares the module bytes with the TinyCC build.

These checks apply to the [finite forecast](FORECAST.md). They
grant no protocol authority or Q10 hash choice. The S3 portable
snapshot rule remains in force.

## S5 on AArch64 Darwin

Use the versions in [PIN](../PIN) and the S3 SQLite sources. From
the repository root, run the S2, S3 and S4 gates below. Then run
the following commands with both absolute paths.

```text
make check-s5 ERRANDC=/path/to/errand-langc INTERP=/path/to/wasm-interp
make check-s5-sanitize ERRANDC=/path/to/errand-langc INTERP=/path/to/wasm-interp
```

`make check` includes `check-s5-laws`. It checks the [ledger library](LEDGER.md)
and the combined [guest suite](../test/s5/), prints the ABI and validates
the emitted Wasm. Unlisted source files fail the gate. The library
includes S4 and enters the store as 292 definitions with 76 proofs
and no scalar entries. The suite has 380 definitions, 118 proofs,
three tests, five contracts and 12 scalar entries.

| Check | Result |
|---|---|
| [Observers](../test/s5/observer.lang) | The machine satisfies its output and step equations. Induction gives uniqueness. Prefix order matters. |
| [Order](../test/s5/order.lang) and [logs](../test/s5/log.lang) | The successor equations hold on open inputs. The log retains every bounded lookup. The checkpoint square uses the same bound on both sides. |
| [Chains](../test/s5/chain.lang) and [executions](../test/s5/executions.lang) | All five fields compute. Equal histories imply equal logs. Two clients at different slots agree within an execution. Different executions can disagree. |
| [Receipts](../test/s5/receipt.lang), [models](../test/s5/models.lang) and [executions](../test/s5/executions.lang) | The dependent result includes the extended bound and transported test. Empty logs and failed tests have no receipt. Two carries keep index 1 across heights 2, 3 and 4. A fork or lag can rule out every handoff. |
| [One-bit window](../test/s5/window.lang) | Both classes have representatives. Every next prefix preserves the observation. Explicit refutations show the bit loses block content, exact height, logs and receipt existence. |
| [Refusals](../test/s5/refuse/expect.txt) | All 48 files fail at the listed code and name in check, build and put. A sentinel output survives the refused builds. |
| [Edits](../test/s5/edits/expect.txt) | Three equivalent changes pass. Fourteen changes fail, including a caller of a valid empty chain, a constant payment predicate, a shortened head, a failed test and a bound above 256 bits. |

The [driver](../tools/s5.lang) uses the S4 process checks and adds
an S5 entry. Its 259 process checks include empty ABI output and
standalone store import of the library, plus 31 pairs of exact host
and Wasm results. They cover all Boolean tuples and both words of
the largest input plus one. Four invalid Boolean calls give host
exit 2 and two zero words in Wasm. The host also rejects an oversized
decimal word and attempts to execute a proof and a receipt function.
Any trap fails. The sanitizer gate uses Clang, AddressSanitizer,
UndefinedBehaviorSanitizer and the system SQLite. The module matches
the TinyCC build byte for byte.

Store queries check the types, roles, callers and matching signatures.
The [index edit](../test/s5/edits/same-index.lang) reused two derivations
and replayed 23 checks. The [transport edit](../test/s5/edits/same-carry.lang)
reused four, replayed 251 and reran five proofs, two tests and two
contracts. The earlier snapshot passed audit but failed freshness
verification with `STALE`. After the refusals the later snapshot still
matched. The driver copies that single file into a second temporary
directory and passes a fresh audit and verification on the copy.
Verification opens a separate read-only SQLite connection that checks
rollback-journal format with no sidecars, integrity `ok` and zero
foreign key violations.

These checks use local test identities. They select no Q10 hash.
The guest proofs take the safety assumptions as inputs. S6 uses
them for slot 42. Recovery and protocol checks remain separate.

## S4 on AArch64 Darwin

Run the S2 and S3 commands below with the versions in [PIN](../PIN)
and the same two SQLite sources. Supply both executable paths for
the full S4 driver. Run from a checkout with a physical path so SQLite
can refuse symlinks when opening a snapshot.

```text
make check-s4 ERRANDC=/path/to/errand-langc INTERP=/path/to/wasm-interp
make check-s4-sanitize ERRANDC=/path/to/errand-langc INTERP=/path/to/wasm-interp
```

`make check` now includes `check-s4-laws`. It checks the
[library](FINITE.md) and the combined [guest suite](../test/s4/),
prints the scalar ABI, emits Wasm and validates the module. Unlisted
guest files fail this gate. The library alone enters a fresh store as
228 definitions with 63 proofs and no scalar entries. The combined
suite has 333 definitions, 143 proofs, three tests, three contracts
and seven scalar entries.

| Check | Result |
|---|---|
| [History](../test/s4/history.lang) and [cases](../test/s4/enums.lang) | Dependent list computation, ordered append, both units, bind associativity, both counits, prefix composition, coassociativity and the five enumerations. |
| [Packages](../test/s4/packages.lang), [quotients](../test/s4/quotient.lang) and [codes](../test/s4/image.lang) | Polymorphic signature laws, both source and class round trips, a width bound, a reachable encoding, exactness, stability, factorization and answers after steps. A spare string has no reachability proof. |
| [Fixed window](../test/s4/worlds.lang) and [evidence](../test/s4/evidence.lang) | All 16 masks have representatives. A differing world separates each distinct pair. Check both directions of the all-tail relation, exchange, retry and dependent paths. |
| [Twisted products](../test/s4/twist.lang), [contexts](../test/s4/contexts.lang) and [observations](../test/s4/observations.lang) | Polymorphic unit, composition, reversal, involution and two-sided closure. A noncommuting example has 256 contexts and four observed classes. |
| [Refusals](../test/s4/refuse/expect.txt) | Each of 40 files fails at the expected definition and diagnostic in `check`, `build` and a stored edit. A per-run sentinel output file stays byte-identical. |
| [Edits](../test/s4/edits/expect.txt) | Two equivalent body changes succeed. Eleven false edits fail, including an invalidated path, a false test and a change exceeding the scalar width. |
| [Comparisons](../tools/s4.lang) | 74 exact host and Wasm pairs. These cover 64 mask queries, four conjunctions, three arithmetic cases and three closed tests. An invalid Bool gives host exit 2 and a rejected Wasm tag. A proof has no scalar entry. |

The driver checks the type and signature queries, proof and contract
roles and a caller. The `charge` edit reused two definitions and
replayed 49 checks. The `anyWorld` edit reused five, replayed 153
and reran 33 proofs, two contracts and a test. The earlier snapshot
still passed audit. Verification against the new revision returned
`STALE`. After each group of refusals, the later snapshot still
matched the live database. A fresh audit rechecked the suite.

The [S2](#s2-on-aarch64-darwin) comparisons and the
[S3](#s3-on-aarch64-darwin) store gates below passed again.
Both sanitizer targets passed. The S4 target instruments the Vigil
compiler, the C refusal checks and the store with Clang, AddressSanitizer
and UndefinedBehaviorSanitizer. Like the S3 sanitizer it links system
SQLite. The ordinary store uses TinyCC and the pinned amalgamation.

S4 establishes the indicated paths under a fixed observation. It
does not prove equality of histories, safety of a protocol, or the
correctness of the compiler for all programs.

## S3 on AArch64 Darwin

Run both S2 commands below. Then supply the [pinned SQLite
sources](../probe/CAPABILITY.md#12-sqlite-and-portable-snapshots) and
run the store checks from the same directory.

```text
make check-s3
make check-store-sanitize
```

The first command uses TinyCC and SQLite 3.54.1. Clang checks the
store and tests with warnings as errors. The second command uses
Clang with AddressSanitizer, UndefinedBehaviorSanitizer and the system
SQLite. It repeats the three C test programs, including the CLI driver.
All guest terms are Vigil.

| Gate | Coverage |
|---|---|
| `make check` | The S2 gate below plus 15 positive [store files](../test/s3/) checked with `build/langc`. |
| `make check-compare` | The same 1,699 exact comparisons and refusal driver as S2. |
| [Store corpus](../test/s3/corpus.c) | 25 S2 files, the fiber proof and 15 S3 files. Each enters a new database. Reopen, query by signature and check a snapshot. All 100 S2 refusals give the expected code and leave an empty store. |
| [Transactions](../test/s3/store.c) | 461 checks in S3 and 468 after the S4 closed-root parity checks. They cover the host API, incremental replay, depth and height bounds, schema and history audit, query validation, progress-handler interrupts, WAL autocheckpoint bounds and snapshot isolation. The [14 refusal files](../test/s3/refuse/expect.txt) must each fail at the named definition with the listed code. |
| [CLI](../test/s3/cli.c) | 127 end-to-end `build/store` checks across all 9 verbs, `USAGE` and `detail` preservation of DELETE-mode snapshots, read-only and `IO_SIZE` exit status 2, and invalid path rejection. |

The tests change a body at the same type, invalidate an old path,
replay open and face-restricted conversions, flip speculative branch
guards, preserve open fold accumulator types, drop transitive global
references across slot orders, enforce slot-independent 384 dependency
depth and 1024 term height bounds, change an inferred domain and migrate
a type with its callers. A wider entry and an expensive fold must pass
the S2 bounds again. Two equal definitions in different namespaces can
diverge later. Callers follow the new type alias even when its identity
stays the same. A rename with 128 callers writes two rows. All 128
proofs run on the next body change.

Two connections check a reader spanning commit, a competing writer,
and rollback after an error late in the write. A skipped recipe write
also fails. A child exits during an uncommitted write. Reopening shows
the previous content. The tests also tamper with recipes, sqlite_schema,
column affinities, retired objects, and query rows in private copies.
Audit, open, and query reject every tampered copy.

Connections default to `wal_autocheckpoint=1000` to bound WAL growth.
The [snapshot](STORE.md#a-portable-file) test temporarily disables
autocheckpoint to keep a fresh commit in the WAL. The exported file
holds `wall = 6` in DELETE journal mode with no sidecars while a stale
control holds `wall = 5`. Verification rejects the stale control even
when its revision matches. A fresh audit of the export rechecks every
active definition and scalar entry.

These tests cover specific schedules and bounded inputs. They do not
establish a general crash theorem or select any protocol hash.

## S2 on AArch64 Darwin

Use the versions in [PIN](../PIN) from the repository root.

```text
make check
make check-compare ERRANDC=/path/to/errand-langc INTERP=/path/to/wasm-interp
```

Supply the two local executables for the second command. It checks
and runs the [comparison](../tools/compare.lang) and
[refusal](../tools/refuse.lang) drivers in errand-lang. The guest
sources always go to this checkout's `build/langc`.

The standard gate builds with TinyCC, checks C with Clang and runs a
repository-wide ASCII and dash check outside the frozen design. It
checks 25 positive [guest files](../test/s2/) and the embedded
[fiber proof](../src/kernel/fiber.lang). It builds and validates
32 public modules, including seven kit files accepted by S2.
It compares the original overflow result and a malformed tagged
call byte for byte. The separate kit gate still uses all the S1
inputs and assertions below. Its 813 agreements include traps.
Every trap fails the S2 comparison.

### Design obligations

| Source | Checked guest witness |
|---|---|
| P152-156 | [via and reverseSquare](../test/s2/design.lang) fill the common-checkpoint square and the inverse. |
| P203-214 | [extend, keepIndex and transLe](../test/s2/carry.lang) grow the bound at the same index and transport payment evidence. |
| N163-175 | [through, extendSame and current](../test/s2/design.lang) fill in both directions with a fixed tail, then use the empty tail. |
| N399-407 | [reportPath and exchangeReport](../test/s2/design.lang) follow the moving index in the full report family. |
| N628-631 | [different](../test/s2/design.lang) transports Unit to Empty along a hypothetical path from true to false. |
| Q4, Q7, Q8, Q9 | [parameters](../test/s2/parameters.lang) checks 0 < k <= n, bounded indices, distinct vote and recovery premises and the public value inequality. Four and three give one instance. |

These are polymorphic witnesses with visible premises. The external
design modules remain read-only references. No signature checker,
ledger, forecast or recovery implementation is claimed here.

### Independent kernel checks

- [Base](../test/s2/base.lang) and [conversion](../test/s2/conversion.lang)
  cover the levels, elimination, beta, eta, scope and open systems.
  [Translation](../test/s2/translation.lang) proves the induction
  behind projected folds with ordinary Nat recursion.
- [Boxes](../test/s2/box.lang), [directed dimensions](../test/s2/directed.lang)
  and [restricted types](../test/s2/restricted.lang) check meet, join,
  double reversal, the two mixed substitution orders and composition.
  `composeOpen` expands a mixed box without fixing either dimension.
  [A false split](../test/s2/refuse/directed-split.lang) tests that
  a directed join can reach d1 even if neither input does so alone.
  The original five finite observations and their counterexamples
  remain controls for the kit.
- [Open transport](../test/s2/transport-open.lang), [Glue](../test/s2/glue.lang),
  [extension](../test/s2/extension.lang) and [partial data](../test/s2/partial.lang)
  exercise dependent functions, pairs, paths, face agreement and
  equivalences. [Universe boxes](../test/s2/universe.lang),
  [large boxes](../test/s2/large-box.lang), [cancellation](../test/s2/cancellation.lang)
  and [degeneracy](../test/s2/degenerate.lang) check specialization
  in the universe, including an initially unknown diagonal.
- [Univalence](../test/s2/univalence.lang) and [its inverse laws](../test/s2/univalence-inverse.lang)
  check computation and both composites. [Truncation](../test/s2/trunc.lang)
  and [formal boxes](../test/s2/trunc-box.lang) check points, paths,
  transport and elimination into a supplied proposition.

### Scalar comparisons

Each row needs exit 0, empty standard error, exact decimal output and
the expected unsigned words in order, including any validity word.
The independent oracle uses arbitrary precision integers.

| Inputs | Scalar exports | Comparisons |
|---|---:|---:|
| entries, equality, functions, sigma | 19 | 650 + 2 + 23 + 2 |
| lazy, proof-trap | 5 | 10 + 40 |
| base, glue, wide, partial, trunc, limits | 40 | 7 + 8 + 565 + 10 + 2 + 380 |
| Total | 64 | 1699 |

The first two rows cover the 719 original cases on supported inputs
and four more high words each for square and lazy. The universes
example has no scalar export. Of the other kit programs, algebra,
laws and spine need List. Monad uses Option. Inventory uses Item.
Formers binds the reserved name `both`. Their 94 comparison inputs
remain in the kit only.

The closed S1 example `bad` originally checked, built and validated.
The evaluator and Wasm runner both printed `trap` and exited 0.
The same input now gives 18446744073709551616 and words 0, 1.
The result bound is exactly 2^64. Its 24-byte body uses 13 instructions,
11 locals and at most 4 operands. [Limits](../test/s2/limits.lang)
also exercises 2^256 - 1, 16 inputs, 1024 iterations and a 511-value
graph using 4092 locals. See [the proof and ABI](SAFETY.md).

### Refusals

The [manifest](../test/s2/refuse/expect.txt) pairs every negative
file with one expected diagnostic. The gate fails on an omitted,
duplicate or unexpected fixture. These counts cover 100 files.

| Diagnostic | Count |
|---|---:|
| REFUSE_AXIOM, REFUSE_DATA, REFUSE_REC, REFUSE_NAME | 1, 1, 2, 3 |
| NAME_UNKNOWN, LEX_NAT_RANGE | 7, 1 |
| TYPE_LEVEL, TYPE_MISMATCH, TYPE_APPLY, ELIM_ARITY | 5, 24, 1, 1 |
| PATH_REFL, PATH_BOUNDARY, PATH_FAMILY | 22, 2, 1 |
| DIM_KIND, FACE_CAP, FACE_OVERLAP, GLUE_FACE | 5, 2, 2, 1 |
| CHECK_DEPTH, SAFETY_ARITY, SAFETY_MEMORY, SAFETY_REP | 1, 1, 2, 1 |
| SAFETY_WIDTH, SAFETY_STEPS | 7, 7 |

The CLI driver requires the code, empty standard output and exit 1
from both `check` and `build` on every fixture. It compares an existing
output file before and after the refused builds. Nine malformed words
and two arity errors give `EVAL_ARGS` with exit 2. Naming a proof
gives `EVAL_ENTRY` with exit 1. Five invalid Bool or Unit combinations
give `EVAL_ARGS` on the host and a zero tag with four zero words in
Wasm. These are 222 process checks in addition to the valid rows.

In a separate copy, the full guest proof was retained under another
name and a well-typed `contractFiber : Unit` was added. The file
checked by itself. A compiler built with that copy rejected the Glue
example with `CORE_PROOF` for the wrong contraction signature.

The tests establish these observations on the pinned tools. The
[kernel guide](KERNEL.md) lists open proof obligations.

## S1 baseline

On 2026-12-14, `make check` passed at the unmodified seed
`13276dc198c512ce8c969256a3c3f9ffab616d9a`. Its tree was
`e6d774e14cb44492b5e117a004dd58f3632b04e3`. On AArch64 Darwin,
`make -B check` rebuilt the compiler and front-end tool with TinyCC,
checked C syntax with Clang and passed the extended gate. See
[PIN](../PIN) for the kit versions.

| Check | Result |
|---|---|
| Sample programs | 10 checked, 0 failures |
| Expected parser refusals | 9 checked |
| Expected checker refusals | 19 checked |
| Evaluations | 32 checked |
| Lowering | 10 cases |
| Wasm modules | 13 validated |
| Evaluator compared with Wasm | 813 cases, 0 mismatches |
| Review and domain regressions | Both passed |
| S1 interval examples | Five laws in one guest file passed |
| S1 word probe | Widths and unsigned 64-bit checks passed |

### What the S1 baseline gate established

In the S1 seed kit (`build/kit/build/langc`), the interval guest file
checked endpoints, double reversal, sort-separated coordinate expansion
and De Morgan duality, the four sides of a particular square and
two-prefix composition. Separate temporary changes to each of these
five behaviors gave `TYPE_REFL` at the corresponding law. A proposed
complement law failed at (0,0), as required. The S1 seed checker
reported `NAME_UNKNOWN` for `Path` and `hcomp`. Those finite examples
did not establish cubical composition or transport.

In a separate S1 probe, evaluating and running `addPrice 19 23` gave
42. Both S1 tools also printed `trap` on the largest Nat plus one. Even
a closed overflowing definition passed S1 checking, emission and Wasm
validation. The S1 evaluator reported `EVAL_OVERFLOW`. In the S1 kit
gate, matching traps counted as agreement and R1 remained open at S1
(S2 enforces zero-trap scalar execution; see the S2 section above and
[SAFETY.md](SAFETY.md)). See the [host report](../probe/CAPABILITY.md)
for the source, resource limits and measured costs.

## Portable database experiment

`make check-snapshot` is optional and separate. It passed with the
[pinned SQLite 3.54.1 sources](../probe/sqlite.sha256) compiled by
TinyCC. The [reproduction steps](../probe/CAPABILITY.md#12-sqlite-and-portable-snapshots)
use the kit guard with a 3,072 MiB limit and 90-second timeout.

In one transaction, the writer saw 2,1 halfway through updating
two rows. A fresh reader saw 1,1. A reader pinned before commit saw
1,1 after it, then 2,2 on a fresh read. A later rollback left 2,2.
With 4,152 bytes in the live WAL, the main file copied in isolation
read 1,1 and passed integrity checks. The closed backup had no
sidecars. It read 2,2 on its own, including with a second SQLite
version. The probe tests the storage mechanism. It does not implement
Vigil's definition store or prove transaction correctness in general.

## Design references

The [design](../design/DESIGN.md) retains the seed's 13-line preface.
Its 122 lines from the first domain heading onward match the original
design text. Their SHA-256 is
`f67b71908e13a8058e3ea9dcf091a9ac3c5a211925e009de31e68de14a80063c`.

The [specification](../SPEC.md) uses one-based lines in these external
literate modules, including prose and fences. The frozen relative links
remain unresolved in this checkout by Q3. The modules provided source
evidence. S1 did not run an Agda checker or implement these models in
Vigil.

| Key | External source | Lines | SHA-256 |
|---|---|---|---|
| P | `Progress.lagda.md` | 643 | `5b68d079e754c003669a82542874f9727b9629556fb237116dbef948fed061fc` |
| N | `NextBlock.lagda.md` | 676 | `b841d29d19bd22f536403e17279fe50923440739b4ee985890412c961d1341c0` |
| T | `RecoveryTrace.lagda.md` | 300 | `c437fdd8b955bf3943a9251c246e092769950c26f3abee238c116e1c1204978b` |
