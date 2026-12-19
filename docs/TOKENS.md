# Token counts for two bounded tasks

Which part of the program costs tokens? On a checked comparison of
two products, the Vigil function took 83 tokens. The Python file
took 141 and the Rust file 172. On a clip constructor with a tagged
result, Vigil took 263 tokens. Python took 178 and Rust took 210.
The direction changes with the task.

## Measurements

The unit is one token under `o200k_base`. Numbers in parentheses are
file sizes in bytes. The last column includes the separate Vigil
laws concatenated after the source. The other columns exclude tests.

| Task | Vigil | Python | Rust | Vigil with laws |
|---|---:|---:|---:|---:|
| [Product comparison](../test/s13/tokens/health.lang) | 83 (255) | 141 (436) | 172 (566) | 176 (518) |
| [Clip constructor](../test/s13/tokens/clip.lang) | 263 (892) | 178 (664) | 210 (749) | 367 (1179) |
| Sum of the two counts | 346 | 319 | 382 | 543 |

Count each complete file independently, including whitespace, comments
and the final newline. No prompt, response, tool schema or compiler
output enters the count. Use [ttok](https://pypi.org/project/ttok/)
1.0 with tiktoken 0.14.0 and the `gpt-4o` encoding selection.
The [expected counts](../test/s13/tokens/expected.txt) follow the
first three columns in row order, then both values with laws.

## What the programs do

**Product comparison.** On unsigned 64-bit inputs, check that
`col * price * 100` and `debt * ratio` both fit in a word and that
the first is at least the second. A bound on the first product also
bounds `col * price`. Vigil computes with exact naturals and tests
the final bounds. Python checks three input ranges and has a default
ratio. Rust uses checked multiplication and includes a terms record
with defaults. Supply the same ratio for the comparison. The
[laws](../test/s13/tokens/health-laws.lang) cover equality, a shortfall
and overflow on either side.

**Clip constructor.** Use a common video ID and unsigned 64-bit
positions. Require both frames to name that video and the first
position to precede the second. Keep the whole result or return the
empty alternative. Construct a sample from 10 to 40 and test its
start. Vigil spells out the Boolean tag, its dependent payload and
the elimination rule. Python uses named tuples and an optional value.
Rust includes derives and an optional result. The
[laws](../test/s13/tokens/clip-laws.lang) keep the sample, mixed IDs
and equal positions under test.

Both comparisons use existing reference files unchanged. Their
defaults, imports and type declarations contribute to the totals.
The reference files were measured as text. The different input
types, interfaces and proof obligations limit the comparison. There
is no cross-language equivalence proof or general conclusion about
which language uses fewer tokens.

## Repeat the comparison

`make check-s13` format-checks the Vigil implementations and checks
both sets of laws. No tokenizer or other language checkout is needed
for that gate. For the optional measurement, use these read-only
reference trees at the listed revisions.

| Tree | Revision | Files under `test/tokens/` |
|---|---|---|
| covenant-lang | `682de04954dd779a36d79a01dfb9ce0a7262c9fb` | `t1-health.py`, `t1-health.rs` |
| payoff-lang | `cce52a3349a3d900bfffa7bdd70977348789dbcd` | `t4-frameorder.py`, `t4-frameorder.rs` |

From the Vigil root, point the target at the two trees and a local
tokenizer with the encoding data available. It reads the baselines
as data and compares all eight results byte for byte.

```text
make check-s13-tokens TTOK=/path/to/ttok COVENANT=/path/to/covenant-lang PAYOFF=/path/to/payoff-lang
```

The input SHA-256 digests in measurement order are below.

```text
5bb52a38f060dcff2f00930077f8010cc82129bb55290e81d706ffd2345fd99f  health.lang
1d0bf298c7d0dc364a1da63b274ce1d9da7bf1c6711e7979c5fc69b6308942c0  t1-health.py
6471df7186a1bfb90046322a93d3c0261b305379896e17e9458e6f5e33bf5726  t1-health.rs
c0a1854ef8d87c2be5b8abc16ac85f7ed2a72ebb4a82ffb7761ce2dce7dafc23  clip.lang
b490fba8f3d66221f15795278cddf4a01f1fd0139ad584cca1d72dbf601716ff  t4-frameorder.py
bb77e467193464fc0de38b39597910e2e7dc28923dabb1221663df2da11ba1cd  t4-frameorder.rs
c56e439e9ddb33973f0bb2b11f28984cab5939a9aeb12cc27da52055b222abac  build/s13/health.lang
e187ad357ace56b28e7d3ae090a69c50cf4a2ddef96d396f04b3546494db97c8  build/s13/clip.lang
```
