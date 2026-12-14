# vigil-lang domain design

> Paste the domain design below the line, verbatim. Do not edit it.

This file is the only source of the core types and the core operations of
vigil-lang. `SPEC.md` sections 5 and 6 cite its sections. Do not add a core
type or a core operation that this file does not give.

When the design changes, paste the new version. Then record the change as an
open item in `SPEC.md` section 9.

---

# A blockchain that can explain its next step

**What has finalized, what could stop the next confirmation, and what
would be sufficient to restore it?** These are three observations of
one ledger. A client can answer them without giving a forecast the
authority to finalize anything.

> **Receipt x · slot 41 · due by slot 42**  
> A and B are available. C has scheduled downtime. D's participation
> and delivery of x are unresolved. The block and the payment can both
> still miss the deadline. Keeping C available guarantees a block under
> these assumptions. For the payment, establish timely delivery of x as
> well. Securing D instead of C gives the other minimal repair.  
> **Next observation after securing C** · Did the proposer receive x
> before the cutoff?

This example assumes one proposal opportunity, three distinct votes out
of four, and a rule that includes x if delivered in time. A scheduled
commitment means the corresponding condition is secured. Asking someone
to cooperate leaves refusal possible.

## Choose the meaning first

Follow [Conal Elliott's denotational design](https://conal.net/papers/type-class-morphisms/).
Fix a client, its finite observation history h, the current slot t and a
public model. Use the following compact notation for the checked types
in [Progress](Progress.lagda.md).

```text
Observer E A       = List E → A
K h                = type of continuations compatible with h
Plan h             = interventions available now, including waiting
run h              : Plan h → K h → World
Goal               = World → Type

⟦chain⟧ h          = (ledger h, λ a g → λ u → g (run h a u))
by x d w           = Final (paid x) (at chain w client d)
grows d w          = height (ledger h) < height (at chain w client d)

May  G             = Σ u ∶ K h. G u
Must G             = K h × (Π u ∶ K h. G u)
```

Here d is an absolute deadline. The Agda operation `Outlook.by` takes
the remaining delay and adds it to t. All plans must preserve the
observed past. Future answers are indexed by the **same** continuation,
so mutually exclusive outcomes cannot be combined as if they co-occurred.
The first projection is causal. The second describes alternatives rather
than selecting a privileged future.

The interface follows from that meaning.

| Operation | Semantic law or evidence returned |
| --- | --- |
| Consume a prefix u | `after u o v ≡ o (u ++ v)` |
| Combine two questions | `pairQ f g w ≡ (f w , g w)` |
| Add evidence for a fixed query | Intersect compatible worlds. Preserve nonempty universal guarantees. |
| Warn | Supply a compatible continuation in which the goal fails. |
| Explain a blocker | Show the condition is feasible and excludes success wherever it holds. |
| Recommend a repair | Choose one plan that works in every remaining continuation. Exhibit a miss for each smaller plan. |
| Request information | Find an observation whose identical answers force identical goal outcomes. |

For a decidable question on a searchable domain, `classify` returns a
guarantee, a guaranteed miss, witnesses for both outcomes, or a conflict
in the evidence. An unfinished search gets no such verdict. A forecast is
conditional on its domain covering the actual continuations. A simulation
sample cannot establish a universal guarantee by itself.

## Three laws with different premises

1. **Safety.** Within one execution, honest clients' confirmed histories
   agree wherever both have blocks. Each client's history only extends.
   A new authority must start from a checkpoint extending *all* prior
   confirmations. Cubical transport carries a receipt along the path
   identifying the old block with the block in the extended history.
2. **Economic liveness.** Suppose crossing the protocol's service fault
   threshold implies `q V ≤ p V*`, with ε = p/q and a positive reference
   value V*. If `q V > p V*` and the technical service premises hold
   **throughout** [t, t + Δ], the service theorem delivers every eligible
   request admitted at t by t + Δ. A miss refutes the conjunction. A
   failed premise alone cannot predict a miss.
3. **Recoverability.** Let r be the first synchronized slot after trusted
   restoration. If service assumptions hold thereafter, eligible requests
   at t ≥ r get deadline t + Δ. A frozen request gets r + Δ only if it
   remains eligible and is retained or readmitted. No price rebound is
   required. The model does not bound the time taken to obtain restoration.

The value axiom is explicit and optional. It is much stronger than a
historical correlation or an expected drop *after* an attack. The
threshold must be the one needed for service. Majority capture alone
does not cover every way to lose a quorum. A rational-delay bound would
add a separate premise about the coalition's **incremental** losses while
stalling and its outside benefits. A loss already suffered on capture
cannot be charged again as a cost of each further hour.

## Read or check the construction

| Literate Cubical Agda module | Central results |
| --- | --- |
| [Progress](Progress.lagda.md) | Observer laws, stable histories, receipt transport, service and recovery, four-way verdicts, timed diagnosis |
| [NextBlock](NextBlock.lagda.md) | Two clients, a higher inductive type for evidence, four-bit observational quotient, eight plans, minimal blockers and repairs |
| [RecoveryTrace](RecoveryTrace.lagda.md) | A partition at full value, a halt at 20%, and a safe restart at the same 20% |

The examples are finite witnesses. A deployment must separately justify
its certificate uniqueness, workload and delivery assumptions, market
model, observation coverage, and authenticated recovery authority.
The four-bit quotient applies only to the four futures of the fixed
slot-42 question. Provenance and the full ledger remain outside it.

Each Markdown file is also its module. From this directory, with Agda
2.8.0 and its builtins, check the two examples. Both import the core.
The source enables `--safe` and `--cubical`.

```text
agda --ignore-all-interfaces --no-libraries -Werror NextBlock.lagda.md
agda --ignore-all-interfaces --no-libraries -Werror RecoveryTrace.lagda.md
```

For background, see the [Cubical Agda notation](https://agda.readthedocs.io/en/v2.8.0/language/cubical.html),
[Budish's treatment of partial price loss, §5](https://ericbudish.org/wp-content/uploads/2023/09/Trust-at-Scale-The-Economic-Limits-of-Cryptocurrencies-Dec-2023.pdf),
and [Sridhar, Zindros and Tse on safe recovery](https://arxiv.org/abs/2310.06338).
The modules here develop a separate specification and small models.
