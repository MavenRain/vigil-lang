# S2 scalar execution

Run `build/langc abi test/s2/wide.lang` for a bound per export.
Use `ir` in place of `abi` to see the premises of each bound.
For example, `bad` adds one to the largest input word. Its bound
is 18446744073709551616. The host prints this decimal integer.
Wasm returns the words 0 and 1.

## Admission

The scalar commands and [source tools](TOOLS.md) in
[the driver](../src/vigil.c) check the complete source,
derive the graph bounds and construct the checked module
in memory. Only then can `build` open its output file. A refusal
fails the whole input. There is no mode that executes the kit.

1. Check all types and bodies in order. Only earlier definitions are
   in scope. Check both cases of Bool, the Unit case, an Empty
   elimination and the base and successor cases of Nat as applicable.
   The successor case receives the predecessor and the answer there.
   It has no reference to the definition under construction.
2. Inspect each signature after reduction. Instantiate each scalar
   domain with a fresh input, or the sole Unit value. If all domains
   and the result are scalars, require an entry certificate. Other
   signatures have no runtime ABI. Their definitions still participate
   in checking and reduction when used.
3. [Lower](../src/total/lower.c) the instantiated body. Follow
   references, applications and projections to weak head form.
   Share identical nodes. A known case needs only its chosen arm.
   A residual case needs its test and both arms. A proof may compute
   a scalar, for example by transport. The result must pass the same
   checks. There is no rule that turns a proof into an arbitrary word.
4. [Reconstruct](../src/total/certificate.c) the types, bounds and
   costs in instruction order. Check the identity of each input,
   the link to each reduced operand, both arms of a choice, and the
   final source and result type. Successor adds a checked literal one.
   Each reference must point strictly backwards. Refuse an unknown
   operation, an unsupported residual value or a residual recursion.
5. [Encode](../src/total/wasm.c) every graph. Measure the actual
   instructions, operand types and storage. Evaluation and export
   use the same admitted graph. Neither runs the source reducer.

Closed natural recursion unfolds for at most 1024 numeral steps.
For a fold with step `x -> x + c`, check that the increment has no
free occurrence of the fresh accumulator. The other order of addition
works too. At zero the result is the base b. If at n the answer is
`b + n*c`, adding c gives `b + (n+1)*c`. For a pair, check the rule
independently for each projection. The increment must be independent
of the whole pair. Keep the original structural fold for any other
projection. An unused projection needs no target code. A demanded
one must reduce to a bounded graph. The lowered arithmetic itself
must fit. No input-dependent loop reaches an entry.

The [guest induction](../test/s2/translation.lang) proves projection
for any step and specializes it to both fields and argument orders.
It derives the closed form separately from recursive definitions of
addition and multiplication. The compiler checks the syntactic
premises in [fold_nat](../src/kernel/check.c). Agreement of the digit
algorithms with natural arithmetic relies on the argument below.

The [finite library](FINITE.md) uses ordinary definitions. A bound on
the number of answers does not bound a history or its traversal.
`maskAt` reduces a representative and a query to a scalar graph.
The [residual fold](../test/s4/refuse/residual.lang) fails admission.
The [wide edit](../test/s4/edits/width.lang) keeps the contract at
40 but exceeds the word limit on other inputs. The store rejects it.

The [ledger examples](../test/s5/scalar.lang) project a block and
a transferred receipt index from checked records. Adding that index
to the maximum input needs two words. An [unbounded log entry](../test/s5/refuse/residual.lang)
leaves a projection without a total lowering. The [amount edit](../test/s5/edits/bound.lang)
still returns two at one, but exceeds the width limit on other inputs.
Both fail admission.

### Signed evidence

S8 keeps verification on the admission side. An [SLH-DSA check](KERNEL.md#protocol-evidence)
with closed arguments can reduce to a constant in a scalar entry.
The verifier has a separate [work limit](PROTOCOL.md#verification-cost).
The entry ABI has no signature argument. A residual verification
cannot become a host call or a Wasm import.
Leave the signer index open in an [ordinary vote](../test/s8/refuse/open-vote.lang)
or a [recovery check](../test/s8/refuse/open-seal.lang). Both attempted
scalar entries must fail with `SAFETY_REP`.

For example, `credit` accepts a Boolean and one input word. On true
and the largest word, the exact answer is 2^64. Its Wasm result is
the validity word 1, then 0 and 1. An invalid Boolean gives three
zero words. The [ABI](../test/s8/library.abi) gives bounds for
every protocol scalar, including both sides of the quorum tests.

## Range proof

Write H for an upper bound. Assume every earlier instruction evaluates
to its source value in the interval from zero to its H. The following
rules give the induction step. Literals and input positions are the
base cases.

| Instruction | H | Reason |
|---|---|---|
| Nat, Bool, Unit input | 2^64 - 1, 1, 0 respectively | Decoder checks the domain. |
| Literal | its value | The checker reads the reduced source. |
| Add or multiply | sum or product of the bounds | Both are monotone on naturals. |
| Truncated subtraction | left bound | A borrow gives zero. Otherwise the difference is at most the minuend. |
| Equality, less, less or equal | 1 | Each returns one of the two Bool values. |
| Select | larger arm bound | Both arms are already safe and have the same scalar type. |

Reject any unrepresentable bound, even when correlations might make
the true answer smaller. The result index designates the checked body.
Induction therefore covers every executed node and all input tuples.
No testing assumption enters this derivation.

The [host arithmetic](../src/kernel/wide.c) uses eight base B digits
with B = 2^32. Each digit is in [0,B). The largest addition with carry
is 2B - 1. One product, a digit and a carry sum to at most
`(B-1)^2 + 2*(B-1) = B^2-1`. These fit unsigned 64 bits. Taking the
low digit and carrying the high digit preserves the partial sum.
A nonzero higher column or final carry in bound computation refuses
the program. All partial products are nonnegative. For an admitted
product the omitted columns in Wasm must therefore be zero.

A digit difference with borrow lies between -B and B-1. The low 32
bits give its residue. The host compares before subtracting. In Wasm
bit 63 of the unsigned difference gives the same borrow. A final
borrow clears all digits. Comparison uses the most significant
unequal digit. Wasm visits low digits first and replaces the decision
at each unequal higher digit. Packing adjacent digits in one i64 is
exact. The declared width is the number of 64-bit words in the
result bound, with at least one word.

## Boundary contract

- A source literal fits one unsigned word. Compute larger constants
  with checked operations. The evaluator accepts a name of 1 to 63
  bytes and exactly the declared number of arguments. Each has 1 to
  20 ASCII decimal digits. Before a multiply by ten and addition of d,
  check `n <= (2^64-1-d)/10`. Reject an out-of-domain word or wrong
  arity with `EVAL_ARGS` and exit 2. A missing export gives
  `EVAL_ENTRY` and exit 1.
- Wasm takes one i64 per input, interpreted as unsigned. Every bit
  pattern is a valid Nat. Bool allows 0 and 1. Unit allows 0. For any
  restricted input the first output is an extra i64 validity bit.
  Check the original arguments and combine all checks with AND. Mask
  each restricted input to its domain even on rejection. Thus the
  same bound applies on invalid words. A zero tag forces every output
  word to zero. A valid call returns the data low word first. The
  module signature fixes arity and types before invocation.

The [S6 entries](../lib/s6/entries.lang) use this boundary.
`forecast42` has eight Bool arguments. A valid call returns tag 1
and a word at most 3. A conflict has tag 1 and value 0. An invalid
argument gives tag 0 and value 0. The [guest contract](../test/s6/runtime.lang)
relates the result to exhaustive search. It uses the two existence
bits proved by [headlineCorrect](../lib/s6/headline.lang). A verdict,
a receipt and a value of Evidence have no scalar ABI. A closed
computation using them may reduce to a scalar. Every remaining
operation still needs the ordinary bound.

## Resources

| Resource | Limit or derivation |
|---|---|
| Entries per module, arguments per entry | 128 and 16 |
| Graph values per entry | 512, including arguments and branch results |
| Host value array | 512 * 8 * 4 = 16384 bytes |
| Host decimal conversion | Two 80-byte arrays. A 256-bit integer has at most 78 digits. |
| Wasm locals including parameters | arity + 8 * values + 3, at most 4096 |
| Wasm operand slots | Measured peak at most 16 |
| Wasm instructions | At most 131072, including decoding, output and end |
| Wasm function body, module | At most 1 MiB and 16 MiB respectively |

The [host](../src/total/eval.c) allocates no data-dependent storage
during evaluation. Its call paths have fixed depth. From `evaluate`
the longest paths go through `run_instruction`, a wide operation
and `number`. Decoding and formatting also use fixed-size locals.
The ABI reports loop visits, including one dispatch per graph value.
Name checking and lookup cost at most `65*(128+1)`. Decimal output
costs at most `80*(2*8+3)` for long division, zero checks, digit
iteration and copying. Together these cost 9905. Charge 30 per
input for dispatch, 21 decimal positions and 8 bound checks. Charge
9 per other node for dispatch and the bound check. Add 8 for a sum,
difference or comparison, or 72 for the 8 rows and 64 columns of
multiplication. Thus `host <= 9905 + 512*81 = 51377`. The `decode`
field shows the decimal positions alone.

Wasm gives each value fresh zeroed locals. The three scratch locals
hold carry, an intermediate and validity. The encoder checks local
indices and every pop and push. Each graph instruction leaves an
empty stack. Only the declared i64 results remain at the end.
Ordinary entries have no calls or imports. The instruction set has
no branches, loops, linear memory access, division or trap instruction.
Each entry uses at most 4112 logical 64-bit slots for locals and
operands. The instruction count includes both arms of each select.

The encoder checks the stream once to count bytes and again to write
it. The first pass enforces the 16 MiB limit. Allocate exactly the
measured length from the checker arena for the second pass. Check
each byte before writing. Patching a length needs five reserved bytes
within that prefix. Reject a different final size.

The [S9 profile](ROLES.md) admits all entries first. It then checks
five named signatures, the full paths for erasure and the nonzero
veto rule. It exposes one fewer input per function and assigns that
slot as a local. The adapter pushes four i64 arguments and calls
the only import at index zero. The encoder checks its signature,
the argument indices, the call count and the i64 result. It stores
the result in the reserved slot and checks the empty stack before
the ordinary graph. Count the call and its setup in the entry cost.
The host supplies one more bounded leaf frame. The guest has no
other way to call out. The same work applies on rejection.

These are source operations and abstract Wasm slots. Native frame
layout, process startup, engine overhead, I/O availability and gas
are outside this model. The host must supply the stated resources.
Checking itself has [separate limits](KERNEL.md). The argument above
relies on the kernel, certificate checker, encoder and host primitives.
A machine-checked refinement proof of their C implementations remains
open. See [validation](VALIDATION.md) for the independent comparisons.
