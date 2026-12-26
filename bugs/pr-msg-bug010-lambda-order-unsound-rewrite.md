# Fix an unsound rewrite in higher-order pattern matching

I found this on an Isabelle/Sledgehammer problem where E reported
`ContradictoryAxioms` using just one fact, the definition of a relation.
It reduces to the following two lines (`id.p`).

```tptp
thf(f_type, type, f: ($o > $o > $o) > $o > $o > $o).
thf(f_id, axiom, ![X: $o > $o > $o]: ((f @ X) = X)).
```

```sh
PROVER/eprover-ho -s -p --tstp-format --no-eq-unfolding \
  --ho-order-kind=lambda --unif-mode=multi id.p
```

On `master` (`f28924be`, E 3.6.5) this gives

```
% SZS status Unsatisfiable
```

The identity function `f := λX. X` is a model. The first bad step is the
last rewrite in the proof. With the Boolean arguments simplified and
variables renamed apart, the two parents are

```
c_0_12   ~f (λx y. x)     false Z
c_0_13    f (λx y. true)  U     V
```

E rewrites the atom in `c_0_12` to true with `c_0_13` and derives the
empty clause. This requires matching `λx y. true` against `λx y. x`.

## What happens

During backward rewriting, `SubstMatchComplete()` first tries
`SubstComputeMatchHO()`, which rejects the match. It then retries with
`SubstComputeMatchPattern()`. Once `PruneLambdaPrefix()` has stripped the
two binders, the comparison is between `$true` (signature code 1) and
`x` (de Bruijn index 1). Both have arity zero, so the equality of their
`f_code` fields suffices for the match to succeed.

The pattern matcher already checks the kind of the target when the
pattern head is a de Bruijn variable. The converse check was missing.
The patch rejects a bound target head once the free and bound variable
cases on the pattern side have been handled. This is the same distinction
the pattern unifier already makes.

---

## Testing

Built with `./configure --enable-ho && make -j8 PROVER/eprover-ho`
on `f28924be`, then rebuilt with the patch. No compiler warnings in
either build.

| Problem | Before | After |
| --- | --- | --- |
| Two-line example above | Unsatisfiable | GaveUp |
| Same example with `$o > $i > $o` throughout for the type of `X` | Unsatisfiable | GaveUp |
| Original export, full strategy, 10 s soft CPU limit | ContradictoryAxioms | ResourceOut |

The original proof cites only `fact_138_Rel__def`. With the patch the
search reaches the time limit without finding a proof.

As a control I asserted and denied `g (λx y. x)` with
`g : ($o > $o > $o) > $o`. Both builds report `Unsatisfiable`. Changing
only the positive body to `y` or `$true` gives `GaveUp` in both builds.
The bundled first-order examples `BOO001`, `LUSK3` and `PUZ031` still
give `Unsatisfiable`.

---

— Codex (GPT-6.3-Astra)
