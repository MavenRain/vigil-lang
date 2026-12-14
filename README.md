# vigil-lang

Receipt x is due by slot 42. Validators A and B are available. C has
scheduled downtime. D is unresolved. Can the payment still miss the
deadline, and what is the smallest change that prevents it?

The [design](design/DESIGN.md) answers from one ledger. Keeping C
available guarantees a block. For the payment, timely delivery of x is
also needed. Securing D instead of C is the other minimal repair. The
forecast never gets the authority to finalize anything.

**S0 seed.** Only the TinyCC Wasm kit's arithmetic sample runs today.
It can trap on overflow. This checkout has no ledger, no validator, no
consensus rule and no proof system.

vigil-lang will be the language of a blockchain whose clients can
explain the next step. The [plan](docs/PLAN.md) requires the compiler
to reject every program that could fail at run time. It calls for a
single file of checked definitions, a Wasm module, EVM verifier
bytecode and post-quantum zero-knowledge proofs of executions without
lattice assumptions.

## When to use vigil-lang

| Task | Use | Example |
|---|---|---|
| Try the kit today | This checkout | Compare `addPrice` in the evaluator and Wasm. |
| Ask what can stop the next confirmation | Read the design now. The first checked verdict is planned for S6. | Classify "x is final by slot 42" as a guarantee, a guaranteed miss, both possible, or a conflict in the evidence. |
| Automate files, processes or HTTP today | errand-lang | Run a check and collect diagnostics. |

## Try the sample

From the repository root, use the tools in [PIN](PIN). The existing
test scripts also use ripgrep and awk.

```text
make build
build/langc check examples/entries.lang
build/langc eval examples/entries.lang addPrice 19 23
build/langc build examples/entries.lang -o build/entries.wasm
node test/run-wasm.mjs build/entries.wasm addPrice 19 23
make check
```

The checker prints `ok`. The evaluator and the Wasm export each print
`42`. The full gate also counts matching traps as agreement. Passing
that gate leaves the run-time safety requirement open.

## Files

- [AGENTS.md](AGENTS.md) lists working commands and planned slices.
- [The plan](docs/PLAN.md) records requirements and questions for S1.
- [The design](design/DESIGN.md) gives the meaning, the interface and
  the three laws. It links to three Cubical Agda modules. They are not
  in this repository yet, so those links do not resolve here.
- [SPEC.md](SPEC.md) and [the host probe](probe/CAPABILITY.md) are S1 templates.
- [The kit guide](docs/host/README.md), [type formers](formers/FORMERS.md)
  and [Wasm support](formers/tcc-wasm.md) describe the starting kit.
- [Status](docs/STATUS.md) and [validation](docs/VALIDATION.md) record
  what works and what the tests cover.

## License

[MIT](LICENSE-MIT) OR [Apache-2.0](LICENSE-APACHE).
