# The checked codebase

The local store holds Vigil definitions. It has no chain state.
`build/store` links the same kernel and scalar checks as `build/langc`.
The comparison kit has no role in admission.

The [finite library](FINITE.md) uses existing term and conversion
records. The store checks the evidence inside each `Former` as part
of its body. A signature query lists definitions at that type. An
edit to a case, action or observer must still pass the affected proofs
and the scalar checks. The local identities, file format and snapshot
rules stay the same.

The [ledger](LEDGER.md) uses the same store. Replacing the spelling
of a coercion in [carry](../test/s5/edits/same-carry.lang) changes its
identity. The store checks the dependent receipt proof and callers.
An [incompatible new log](../test/s5/edits/new.lang) breaks the handoff.
The failed transaction leaves the checked snapshot current.

S6 [forecasts](FORECAST.md) add six term tags after the previous
last tag. The encoding gives `Evidence` and `evNone` zero children,
`evAdd` and `evRetry` two, `evSwap` three and `evInd` six. Both
the stored derivation reader and the structural check use these
arities. The earlier tag numbers and local identity scheme stay
fixed. An older checker cannot read a term with a new tag.

An [edit to meaning](../test/s6/edits/same-meaning.lang) changes the
step while preserving its computation. It triggers replay through
the verdicts and their dependent paths. A [missing retry law](../test/s6/edits/no-retry.lang)
fails before publication to the live database. After successful
edits, a [new client](../test/s6/client.lang) checks refinement,
incomplete search and dependent composition against the saved terms.

[S8](PROTOCOL.md) appends `slhVote` with four children and
`slhRecover` with six. The structural reader and the derivation
reader check both arities. Signature literals expand into ordinary
pairs and numerals. Keep every operand and dependency. Replaying a
conversion can force verification. A cached Boolean cannot replace
the checked term. Earlier tags and the local digest format stay fixed.
One `put` transaction allows at most 256 verifications in total.
Full-store `audit`, `snapshot`, `verify` and `signature` query checks
reset that limit for each definition, for scalar admission and for
each query candidate. Each reset invalidates cached verification
results. Each actual verification also charges `MAX_WORK`. Separate
commits then pass `audit`, `snapshot`, `verify` and `signature` query
checks.

An [equivalent count](../test/s8/edits/same-count.lang) replays
quorum and service proofs. Replacing a signature with
[damaged evidence](../test/s8/edits/damaged.lang) invalidates the
dependent vote law. Neither the old snapshot nor a `t3-` identifier
can confer protocol authority. A store `signature` query matches a
type. For example, query `Book` for the three example rosters.

## Try an edit

Supply the unmodified SQLite 3.54.1 files under `build/sqlite/` as in
[the probe](../probe/CAPABILITY.md#12-sqlite-and-portable-snapshots).
The build checks [both pins](../probe/sqlite.sha256). It fetches
nothing. Run these commands at the repository root with fresh paths.

```text
make check-s3
build/store init build/example.db
build/store put build/example.db test/s3/base.lang
build/store query build/example.db type calc__charge
build/store query build/example.db callers core__rate
build/store query build/example.db dependents core__rate
build/store query build/example.db signature 'Nat -> Nat'
build/store rename build/example.db core__rate prices__unit
build/store query build/example.db id prices__unit
build/store query build/example.db role qa__contract_cap
build/store snapshot build/example.db build/example-copy.db
build/store verify build/example.db build/example-copy.db
build/store audit build/example-copy.db
```

The [example](../test/s3/base.lang) has eleven definitions. Only
`calc__charge` directly uses `core__rate`. Six definitions depend on
it, including a test, a contract and two proofs. References in types
also count. The signature query checks the supplied type, then uses
kernel conversion. It finds four functions here. Results use current
names in name order. The printer avoids capture by local binders.

After the rename, put a file containing `def prices__unit : Nat := suc 0`.
The result still computes to one. The new syntax changes the identity.
The store checks five definitions, reuses two derivations and replays
25 obligations. All eight scalar entries pass admission.

Try `def prices__unit : Nat := 2` instead. The test
`qa__test_example` now computes to false. The command fails with
`TEST_FALSE`, the name and a detail ID. For a failed put, run
`build/store detail DB FILE ID` with the same input and database.
It repeats the edit under rollback and reports the work up to the
failure. It refuses a different diagnostic. The ID covers the code,
name and message. The store keeps no failed edits. Use
`build/store stamp DB` before and after to compare committed content.

## Names and roles

Use one Vigil identifier per name. Separate namespace components with
`__`. Resolve the whole name exactly. A binder can shadow a global.
Each name has a stable slot. Two slots can name the same content
without sharing future updates. A rename changes one indexed name
and the revision. It never walks callers or rewrites proofs.

The last component assigns a role on first insertion. A `test_`
definition must have type Bool and compute to true. A `contract_`
or `proof_` definition must end in a Path, possibly under functions.
Other definitions concluding in a Path also register as proofs.
Changing a name cannot turn off these checks.

## Identity

The [resolver](../src/store/resolve.c) gives local variables names
by binding depth and replaces each global reference with its target
identity. The resolved signature and body preserve applications,
binders and grouping. Source positions and namespace names do not
enter the identity.

The [term encoding](../src/store/terms.c) records the checked type and
value, the inferred types in the derivation, and the conversion record.
Children precede parents. The encoding uses indices, never addresses.
It canonicalizes sharing and replaces slot references with identities.
Both uses of an alias therefore give the same content. A saved recipe
keeps the actual slots so a later edit follows the right name.

For local tests, prefix the hexadecimal SHA-256 digest with `t3-`.
Each field starts with its byte length as eight big-endian bytes.
The definition fields in order are `vigil.s3.definition`, the resolved
signature, the resolved body, the term encoding and one field with
two 32-bit counts for inferred types and obligations. On a repeated
key, compare the complete immutable record. Recipes, bindings,
diagnostics and snapshot stamps each have separate domains.

These are local format checks. They do not authenticate a database.
The [S10 measurement](STARK.md#hash-choice-and-first-measurement)
selects separate functions for execution proofs. The S3 identities
and existing objects keep their original encoding.

## One writer, two views

`put` starts a SQLite immediate transaction. It checks saved content,
resolves the edit and walks the resulting graph in dependency order.
Only existing names and earlier new declarations are in scope.
Cycles, forward references to new names and duplicate edits fail.

1. Check each edited declaration in the kernel. Record inferred types,
   comparisons, their outcomes and face restrictions. Record the head
   shapes used to select typing rules. Closed global references retain
   their slots. Reduction looks through them.
2. For an affected value with the same resolved signature, substitute
   the proposed references in its saved derivation. Replay the checks
   against the new bodies. A failed conversion names the definition
   and obligation. If an exposed head changes, discard that derivation
   and check again. Propagate a changed signature or head through all
   callers, even past an unchanged result type. Refresh saved bindings
   when a change of slot keeps the same identity.
3. Rehash with the new target identities. Recheck affected tests,
   contracts and proofs from their terms. For example, changing a Nat
   from one to two invalidates a proof that it equals one. A matching
   Nat signature alone says nothing about that proof.
4. Run [scalar admission](SAFETY.md) on every entry again. Rebuild
   closed fold optimizations from their operands. A change that makes
   a bound too large fails the transaction.
5. Save immutable objects and edges, repoint names, update recipes and
   links, and advance the revision. Read back the pending rows before
   commit. Any failure rolls back. A reader holding an old view can
   finish it. Its next transaction sees the new state after commit.

This implementation loads the active graph for an edit. It saves
kernel work on reuse. Only rename promises work independent of the
number of callers. The checker limits still apply. The store accepts
at most 2,048 definitions, a 1 MiB input, 63-byte names, dependency
depth up to 384 and at most 500,000 nodes per saved graph. Buffers
for a stored image are limited to 16 MiB.

## Compare the role module

`build/store match-roles DB FILE` opens a read-only transaction.
It checks integrity and history, reloads the definitions and
rechecks their derivations, contracts, tests and proofs. Only
then does it map each checked slot to its current public name.
Renaming a required entry away makes the profile unavailable.
The ordinary audit still accepts a consistent rename.

Run scalar admission and the [role checks](ROLES.md) with the
same verification budget and retry rule as an audit. Compare
the emitted bytes in chunks of at most 4096 and require EOF.
A short file, a differing byte or a trailer gives `ROLE_MISMATCH`.
The operation accepts a portable copy as DB. It compares code.
Use `verify` separately to check revision freshness. An equivalent
edit can preserve the module while invalidating an old snapshot.
No definition or transaction hash authorizes a role.

## Attach an execution proof

The [execution commands](STARK.md) use this same checker. Source
commands build a new namespace in memory. Database commands load
the checked view inside a transaction. Both recheck the whole
program, including the five guarded roles. They bind resolved
source and checked images. A stored identity alone cannot prove a
result. A fresh audit reuses the byte capacity of each consumed
recipe and image. Each pass writes the full new logical contents.
The checker retains its 256 MiB arena limit.

Start with new paths after `make build/store check-s10-laws`.

```text
build/store init build/s10/example.db
build/store put build/s10/example.db build/s10/complete.lang
build/store prove build/s10/example.db build/s10/answer.vst forecast 484 0 1 1 1 1 0 0 0 1 0
build/store pin-proof build/s10/example.db 1 build/s10/answer.vst forecast 484 0 1 1 1 1 0 0 0 1 0
build/store snapshot build/s10/example.db build/s10/example-copy.db
build/store verify build/s10/example.db build/s10/example-copy.db
build/store export-proof build/s10/example-copy.db 1 build/s10/export.vst
build/store verify-source build/s10/complete.lang build/s10/export.vst forecast 484 0 1 1 1 1 0 0 0 1 0
```

Existing files stay at version 3 until the first successful pin.
That writer adds exactly one strict table and sets the user version
to 4. The table has eight numbered slots, each with a canonical
216-byte claim and a complete proof of at most 2 MiB. Hidden inputs
are absent. Require a vacant slot. A failed pin rolls back the schema,
data and revision. A proof file is never overwritten.

The [snapshot stamp](#a-portable-file) includes the schema and all
execution bytes in slot order. Audit and export reverify every pin.
A definition edit must still satisfy every attachment after ordinary
replay and before commit. Even an equivalent edit can change the
program digest. To remove a pin, supply an exact copy of the proof.
Use `unpin-proof DB SLOT FILE` for VST1 and `unpin-ligero DB SLOT FILE`
for VLG1. An empty version 4 database stays at version 4. Both pin
and unpin advance the revision.

A name change checks the fixed role and replay interfaces and reads
at most eight claim records. A pinned replay protects its subject
name. Other display labels can move without traversing callers or
changing the proof. Every successful rename still changes the
snapshot stamp. This store provides consistency checks. It cannot
authenticate an external copy or establish the truth of host inputs.

### Mix proof formats

The [Ligero commands](LIGERO.md#try-the-forecast) use the same
slots, public claim and version 4 table. A VLG1 proof can be the
first attachment. No schema change is needed for an existing VST1
store. Choose the command that matches the proof.

| Operation | VST1 | VLG1 |
|---|---|---|
| Prove from source | `prove-source` | `prove-ligero-source` |
| Verify against source | `verify-source` | `verify-ligero-source` |
| Prove from storage | `prove` | `prove-ligero` |
| Verify against storage | `verify-proof` | `verify-ligero` |
| Attach | `pin-proof` | `pin-ligero` |
| Export | `export-proof` | `export-ligero` |
| Remove | `unpin-proof` | `unpin-ligero` |

Each stored proof starts with its format. The audit reconstructs
the public execution, selects one verifier by those four bytes and
checks the full proof. Unknown prefixes and failed checks reject
the transaction. An explicit command refuses the other format,
including on export and removal. S11 still takes VST1 only.

## A portable file

The working database created by `init` uses a write-ahead log (WAL).
The CLI preserves the existing journal mode on edits, renames and
pin changes. A refused write to a portable copy must leave it usable
as a single file. A successful write advances its revision.
Keep the working database's sidecars with it. A read of the live
database may need directory write access for SQLite shared memory.
Export with `snapshot DB FILE` to a fresh path on a filesystem that
supports hard links.

The first read pins a transaction. Its stamp covers the ordered
schema, revision, immutable history, names, recipes, both edge
tables and any attached claims and proofs. The SQLite backup API
copies this view, including committed
WAL pages. The store finishes the backup, switches the private output
to DELETE journal mode and closes it. It requires one regular file
without a journal, WAL or shared memory file.

An independent read-only connection checks SQLite integrity and
foreign keys. It checks historical identities and edges, then derives
every live definition again, including the choice between aliases.
The stamp must equal the pinned stamp. Only then does the store
install the file without replacing an existing destination.

`audit FILE` checks internal consistency. `verify DB FILE` also checks
freshness against a read of DB. An earlier valid snapshot can pass
audit and fail verification. Even equal revision numbers can hide a
different body. See the [validation results](VALIDATION.md).
