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
and `λZ0 Z1. $true` does not match `λZ0 Z1. Z0`. As printed, the bound variable
`Z0` has been matched by the constant `$true`; the full trace below shows the
real parent clause is a different one.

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
example `~($true)` left unnormalized in `c_0_12` as printed. The full trace
(next section) shows why: the printed parent is not the clause actually used.

## The full trace: the printed proof hides the real parent

The derivation printed with `-l4` (every inference, as it happens) shows the
step behind `c_0_14` differently from the proof object:

```
thf(c_0_62, plain, ![X4:$o, X5:$o, X6:$o]:(((f @ (^[Z0:$o, Z1:$o]:((X4))) @ ((X5)) @ ((X6)))|~((X4)))),inference(pm,[status(thm)],[c_0_57,c_0_13])).
thf(c_0_66, plain, ($true),inference(rw, [status(thm)],[c_0_42,c_0_62])).
thf(c_0_67, plain, ~(($true)),inference(rw, [status(thm)],[c_0_43,c_0_62])).
thf(c_0_68, plain, ($false),inference(cn,[status(thm)],[c_0_67])).
```

Here `c_0_42`/`c_0_43` contain `f (λZ0 Z1. Z0) (X4 = $true) (X5 = $true)`.
So the rewrite rule is `c_0_62`: `f (λZ0 Z1. X4) X5 X6 | ~X4`. That is a
**two-literal** clause, with the free variable `X4` under the lambda (`c_0_62`
itself is sound). Two things are wrong at once:

- a non-unit clause is used as a demodulator, as if `~X4` were absent;
- its left-hand side `f (λZ0 Z1. X4) _ _` is matched onto `f (λZ0 Z1. Z0) _ _`,
  which needs `X4 := Z0`, a bound variable escaping its binder (capture).

The proof object prints that parent as the unit `c_0_13`
`f (λZ0 Z1. $true) X4 X5`. This looks like `X4` printed through a stale binding
to `$true`, left from an earlier inference. That makes the printed proof look
like a wrong match of `$true` against `Z0`, which it is not.

Direct tests of the capture alone are **not** refuted (E gives up, correctly),
with and without the three options:

```
thf(g_type, type, g: ($o > $o > $o) > $o).
thf(unit, axiom, ![X: $o]: (g @ (^[Z0: $o, Z1: $o]: X))).
thf(neg, axiom, ~ (g @ (^[Z0: $o, Z1: $o]: Z0))).
```

and the same with `$i` and one bound variable. Nor is giving E the clauses
`c_0_10`–`c_0_13` from the proof object. So the fault needs the clause state of
the real run: a variable of type `$o` that is both a literal (`~X4`) and the
body of a lambda, plausibly simplified or instantiated during
`--unif-mode=multi` and then indexed as a unit. Next step: break in the
demodulator index insertion (`ccl_pdtrees.c`) for this clause, or bisect with
the other boolean options.

## How it was found

In a solverpy evaluation of Isabelle/Sledgehammer TH0 exports, one tuned
strategy with these three options solved dozens of problems as
`ContradictoryAxioms` with proofs that cite a single fact, such as
`sup_bot.right_neutral` (`∀A : $o>$o>$o. sup A bot = A`) or `Rel_def`
(`rel = λX. X` at `$o > $o > $o`). Each such fact is satisfiable on its own.
The full original problems reproduce it locally with the original strategy;
the options were then reduced by deletion to the three above, and the fact to
the axiom here.
