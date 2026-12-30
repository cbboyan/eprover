# Open ENIGMA correctness issues

These observations were verified on `c1579c20`. The separate premature-saturation bug during frozen-clause revival was fixed in `1a28c1b7`.

## Symbol caching changes typed features

In `HEURISTICS/che_enigmaticvectors.c`, `symbol_string` caches a rendered name by symbol code. The rendering also depends on the block's anonymous and typed flags. Context and clause blocks can share the cache. Training also shares one `EnigmaticInfo` between selection and generation output.

For a small THF problem, compare the clause block from `C(v,t)` with the same block from `C(v,t):T(v,a)`. Initializing the theory block changes the typed clause hashes. In training, compare `--enigmatic-gen-features='M(v,t,h):F'` alone and together with `--enigmatic-sel-features='C(v,h,a)'`. The additional selection output changed parent-bearing generation rows.

Scope cached strings to their rendering settings. Check that the clause block and generation rows each match their standalone controls with mixed settings.

# Closed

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
