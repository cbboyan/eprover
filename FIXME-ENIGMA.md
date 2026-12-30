# Open ENIGMA correctness issues

None currently tracked.

# Closed

## Symbol caching changed typed features

`symbol_string` now caches names separately for each combination of `anonymous` and `use_types`. On typed THF input, the clause block matched its standalone control for all 16 combinations of clause and theory settings.

On `PROVER/BOO001-1+rm_eq_rstfp.lop`, compare `#GEN#` lines from `--training-examples=3 --record-parent-clauses --enigmatic-gen-features='M(v,t,h):F'` with and without `--enigmatic-sel-features='C(v,h,a)'`. All 12 rows matched after the fix. Previously all six rows with parents differed.

## THF type declarations counted as problem clauses

Both ENIGMA input paths now check `WFormulaCell.is_type_decl`. With two declarations (`a:$i` and `p:$i>$o`) and two axioms (`p @ a` and `~(p @ a)`), `enigmatic-features -f 'C(v,t):P' -p example.p example.p` reports two clauses and two literals. Adding a genuine `$true` axiom raises both counts and the row count to three. Adding an unused type declaration leaves `C(v,t):T(v,t):P` output unchanged.

## The P block read uninitialized problem statistics

`EnigmaticProblem` now calls `SpecFeaturesCompute` before `SpecFeaturesAddEval`. With `C(v,t):P`, output matched byte for byte under `MALLOC_PERTURB_=42` and `99`. Two CNF clauses (`p(a)` and `~p(X) | q(X)`) gave two clauses and three literals. Two quantified THF axioms without type declarations gave two clauses and two literals.

## Vector cleanup read freed parameters

`EnigmaticVectorFree` now releases clause blocks before their feature specifications. Normal builds and functional checks passed for `enigmatic-features` on typed THF input and for LightGBM selection in the prover.

## Generation-only feature map crashed

`ProofStateTrain` now writes the selection feature specification when present and falls back to the generation feature specification otherwise. This preserves selection-only behavior and lets generation-only runs write their map.

## Concatenated feature rows carried over between pairs

`enigmatic-features --concat` now uses C for the first clause and an implicit M
with the same settings for the second. Both reset after each pair. With
`C(v,h)` and `C(v,h):T(v,h)`, repeated pairs produced identical rows and
swapping the clauses exchanged only their two blocks.
