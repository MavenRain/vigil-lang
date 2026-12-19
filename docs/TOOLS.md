# Checking and formatting Vigil source

Run the public compiler from the checkout root. The CLI and MCP
source tools parse the whole input, check declarations in order,
derive the scalar bounds and construct the checked module in memory.
An error stops admission. A proof or unused entry can refuse a file.
Neither interface adds definitions to the [store](STORE.md).

## One example

```text
build/langc check --json examples/skill/g1.lang
build/langc fmt examples/skill/g1.lang
build/langc fmt --check examples/skill/g1.lang
```

The first command writes one line to standard output.

```json
{"schema":"vigil-check-v1","ok":true,"counts":{"parsed":2,"typed":2,"laws_discharged":1},"diagnostics":[]}
```

Try `build/langc check --json test/s13/refuse/partial.lang`.
Four definitions parse. Two check, including one law. The third
definition, `wrong`, tries to prove that 1 equals 2 by reflexivity.
Expect `PATH_REFL` at line 3, column 29. Check the two endpoints
against the intended claim before choosing a different proof.

## Reading a check result

| Field | Meaning |
|---|---|
| `ok` | True only when admission succeeds for the whole source. |
| `counts.parsed` | Complete declarations. Lexing precedes parsing, so a lexical error gives zero. A parse error preserves the completed prefix. |
| `counts.typed` | Checked definitions accepted into the context before any error. A later bound failure can leave this equal to the parsed count. |
| `counts.laws_discharged` | Checked definitions whose exposed result is a path. Follow function binders and type aliases. Count both `Path` and `PathP`. A pair of proofs has a pair result and contributes zero. |
| `counts.laws_complete` | Present and false only if exposing result types exhausted the remaining checker budget. In that case the law count is a lower bound. Collecting it cannot grant admission. |
| `diagnostics` | Empty on success. On failure the first error includes `code`, `def`, `line`, `col`, `message` and `hint`. |

Locations start at one and count bytes. An entry error without a
term location uses the declaration. Zero means no position is
available. The definition is `-` for a file error. Use the code for
decisions. Message text and suggestions can change.

| Exit | Meaning |
|---|---|
| 0 | Admission succeeded. |
| 1 | The source failed, or `fmt --check` reported `FMT_DIFF`. |
| 2 | A file, size or usage error prevented the requested action. |

A normal check prints `ok` on success. Both check modes keep the
same text diagnostic on standard error. The JSON mode also reports
file errors in its output. Bad command syntax prints usage without
a JSON result. Source files are limited to 1 MiB and cannot contain
NUL bytes.

## Canonical source

`fmt` writes a view of admitted syntax. It omits comments, keeps
names and declaration order, prints literals in decimal and separates
definitions with a blank line. Review the output before saving it.
`fmt --check` compares every byte, including the final newline.
Neither command edits the input. A refusal produces no source.
A canonical view over 1 MiB gives `FMT_SIZE`.

| Input spellings | Canonical spelling |
|---|---|
| `Flag`, `flagYes`, `flagNo`, `flagIf` | `Bool`, `true`, `false`, `boolIf` |
| `pack`, `witness`, `payload` | `pair`, `first`, `second` |
| `Eq`, `symm`, `hcomp` | `Path`, `inv`, `hcom` |
| `0`, `1` checked as equality dimensions | `i0`, `i1` |
| `(x : A) * B` | `Sigma (x : A) B` |

Application associates to the left and function arrows to the right.
A compound argument needs parentheses. Retain a binder group such as
`(x y : A)` so its shared domain is checked in the original scope.
Numeric naturals stay numbers. Formatting does not reduce arbitrary
terms or rename bound variables. The [positive fixture](../test/s13/accepted.lang)
and [canonical output](../test/s13/canonical.lang) show these choices.

## MCP on stdio

Start `build/langc mcp` with the checkout as its working directory.
The server uses the MCP [2025-06-18 lifecycle](https://modelcontextprotocol.io/specification/2025-06-18/basic/lifecycle)
and [stdio transport](https://modelcontextprotocol.io/specification/2025-06-18/basic/transports).
Send one UTF-8 JSON-RPC object per line. For this example, wait for
the first response and check the negotiated version before sending
the initialized notification. The notification has no response.

```jsonl
{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-06-18","capabilities":{},"clientInfo":{"name":"example","version":"1"}}}
{"jsonrpc":"2.0","method":"notifications/initialized"}
{"jsonrpc":"2.0","id":2,"method":"tools/list"}
{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"check_json","arguments":{"source":"def stable : Path Nat 42 42 := refl"}}}
```

All [tools](https://modelcontextprotocol.io/specification/2025-06-18/server/tools)
take exactly one argument, a `source` string. Each uses a fresh
kernel. The server accepts no path, shell command or database handle.

| Tool | Text in `result.content[0].text` |
|---|---|
| `check` | `ok` with a newline, or a diagnostic. |
| `check_json` | A complete `vigil-check-v1` line, including on refusal. Parse this text as JSON. |
| `fmt` | Canonical source or a diagnostic. |

A tool refusal sets `result.isError` to true. A bad request, unknown
method or incorrect tool arguments give a JSON-RPC error. The server
answers `ping`, flushes each response and exits on end of input.

The decoded source limit is 1 MiB. Input frames allow 7 MiB and
responses allow 8 MiB. The reader bounds nesting at depth 32, with
the root at zero, 2048 JSON nodes including keys and 128 keys per
object. Duplicate keys, invalid UTF-8 and unpaired surrogate escapes
fail. IDs may be integers or strings up to 4096 bytes. An oversized
frame is drained through its newline. The next request can proceed.
