# Bug: unsound rewrite with `--ho-order-kind=lambda` refutes a satisfiable problem

**File:** `bugs/bug010-lambda-order-unsound-rewrite.p`: two lines, one type
declaration and one axiom, `∀X. f X = X` for `f : ($o > $o > $o) > $o > $o > $o`.

**Trigger:** `bash bugs/bug010-lambda-order-unsound-rewrite.sh`, i.e. `-s` plus
`--no-eq-unfolding --ho-order-kind=lambda --unif-mode=multi`. Deterministic: three of
three runs give the same proof, in a few milliseconds.

**Status:** NOT ROOT-CAUSED. Minimized and confirmed only.

**Build:** `E 3.6.3-ho Singell (a23af4cec528f49fa54f3dc543cfc4c9fbef0d7b)`.

## Symptom

The problem is satisfiable: `f := λX. X` is a model (the axiom is just that
definition). E reports `SZS status Unsatisfiable` with this proof:

```
% SZS output start CNFRefutation
thf(decl_23, type, f: ($o > $o > $o) > $o > $o > $o).
thf(f_id, axiom, ![X1:$o > $o > $o]:(((f @ X1)=(X1))), file('bug010-lambda-order-unsound-rewrite.p', f_id)).
thf(c_0_1, plain, ![X3:$o > $o > $o]:(((f @ X3)=(X3))), inference(variable_rename,[status(thm)],[f_id])).
thf(c_0_2, plain, ![X1:$o > $o > $o]:(((f @ X1)=(X1))), inference(split_conjunct,[status(thm)],[c_0_1])).
thf(c_0_3, plain, ![X1:$o > $o > $o, X4:$o]:(((f @ X1 @ ((X4)))=(X1 @ ((X4))))), inference(arg_cong,[status(thm)],[c_0_2])).
thf(c_0_4, plain, ![X4:$o, X5:$o]:(((f @ (^[Z0:$o, Z1:$o]:((Z0))) @ ((X4)))=(f @ (^[Z0:$o, Z1:$o]:((X4))) @ ((X5))))), inference(pm,[status(thm)],[c_0_3, c_0_3])).
thf(c_0_5, plain, ![X4:$o, X5:$o, X6:$o]:(((f @ (^[Z0:$o, Z1:$o]:((X4))) @ ((X5)))=(f @ (^[Z0:$o, Z1:$o]:((X4))) @ ((X6))))), inference(pm,[status(thm)],[c_0_4, c_0_4])).
thf(c_0_6, plain, ![X4:$o]:(((f @ (^[Z0:$o, Z1:$o]:((Z0))) @ ((X4)))=(^[Z0:$o]:((X4))))), inference(pm,[status(thm)],[c_0_3, c_0_4])).
thf(c_0_7, plain, ![X4:$o, X5:$o, X27:$o, X6:$o]:(((f @ (^[Z0:$o, Z1:$o]:((X4))) @ ((X5)) @ ((X27)))<=>(f @ (^[Z0:$o, Z1:$o]:((X4))) @ ((X6)) @ ((X27))))), inference(arg_cong,[status(thm)],[c_0_5])).
thf(c_0_8, plain, ![X1:$o > $o > $o, X4:$o, X5:$o]:(((f @ X1 @ ((X4)) @ ((X5)))<=>(X1 @ ((X4)) @ ((X5))))), inference(arg_cong,[status(thm)],[c_0_2])).
thf(c_0_9, plain, ![X4:$o, X20:$o]:(((f @ (^[Z0:$o, Z1:$o]:((Z0))) @ ((X4)) @ ((X20)))<=>(X4))), inference(arg_cong,[status(thm)],[c_0_6])).
thf(c_0_10, plain, ![X4:$o, X5:$o, X6:$o, X7:$o]:(((f @ (^[Z0:$o, Z1:$o]:((X4))) @ ((X5)) @ ((X6)))|~((f @ (^[Z0:$o, Z1:$o]:((X4))) @ ((X7)) @ ((X6)))))), inference(dynamic_cnf,[status(thm)],[c_0_7])).
thf(c_0_11, plain, ![X1:$o > $o > $o, X4:$o, X5:$o]:(((f @ X1 @ ((X4)) @ ((X5)))|~((X1 @ ((X4)) @ ((X5)))))), inference(dynamic_cnf,[status(thm)],[c_0_8])).
thf(c_0_12, plain, ![X4:$o]:(~((f @ (^[Z0:$o, Z1:$o]:((Z0))) @ (~($true)) @ ((X4))))), inference(dynamic_cnf,[status(thm)],[c_0_9])).
thf(c_0_13, plain, ![X4:$o, X5:$o]:((f @ (^[Z0:$o, Z1:$o]:(($true))) @ ((X4)) @ ((X5)))), inference(cn,[status(thm)],[inference(cn,[status(thm)],[inference(pm,[status(thm)],[c_0_10, c_0_11])])])).
thf(c_0_14, plain, ($false), inference(cn,[status(thm)],[inference(rw,[status(thm)],[c_0_12, c_0_13])]), ['proof']).
% SZS output end CNFRefutation
```

Every step up to `c_0_13` is sound: `c_0_12` is `c_0_9` at `X4 := $false`, and
`c_0_13` is `f (λZ0 Z1. $true) X4 X5`, which holds in the model. The bad step is
`c_0_14`: it rewrites `c_0_12`, `~ f (λZ0 Z1. Z0) $false X4`, with the unit
`c_0_13`. That needs `f (λZ0 Z1. $true) _ _` to *match* `f (λZ0 Z1. Z0) $false X4`,
and `λZ0 Z1. $true` does not match `λZ0 Z1. Z0`: the bound variable `Z0` has been
matched by the constant `$true`.

## Option dependence

Each of the three options is needed. Without any one of them E reports `GaveUp`,
which is correct here. Plain `-s` and `--auto` also give up.

Variants of the axiom with other argument types of `f`'s functional argument:

| type of `X` | result |
|---|---|
| `$o > $o > $o` | Unsatisfiable (this bug) |
| `$o > $i > $o` | Unsatisfiable (this bug) |
| `$o > $o` | GaveUp |
| `$i > $i > $o`, `$i > $o > $o` | GaveUp |
| `$o > $o > $i` | ResourceOut |

So the first argument of the functional variable has to be `$o`: then the
bound variable `Z0` has the type `$o`, the same type as `$true`.

## Not reproduced from the printed clauses

Giving E the printed clauses `c_0_12` and `c_0_13` (or `c_0_10`, `c_0_11` and
`c_0_12`) as axioms does **not** reproduce the bad rewrite: E gives up. The
wrong match depends on how the clauses look inside E when they are derived, for
example `~($true)` left unnormalized in `c_0_12` as printed. This points at
matching or indexing (`SubstComputeMatchHO`, or the perfect discrimination tree
in `ccl_pdtrees.c`) for a term whose lambda body is a de Bruijn variable of type
`$o` against `$true`. This is a guess, not checked.

## How it was found

In a solverpy evaluation of Isabelle/Sledgehammer TH0 exports, one tuned
strategy with these three options solved dozens of problems as
`ContradictoryAxioms` with proofs that cite a single fact, such as
`sup_bot.right_neutral` (`∀A : $o>$o>$o. sup A bot = A`) or `Rel_def`
(`rel = λX. X` at `$o > $o > $o`). Each such fact is satisfiable on its own.
The full original problems reproduce it locally with the original strategy;
the options were then reduced by deletion to the three above, and the fact to
the axiom here.
