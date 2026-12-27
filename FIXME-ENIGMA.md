# Open ENIGMA correctness issues

These observations were verified on `c1579c20`. The separate premature-saturation bug during frozen-clause revival was fixed in `1a28c1b7`.

## Symbol caching changes typed features

In `HEURISTICS/che_enigmaticvectors.c`, `symbol_string` caches a rendered name by symbol code. The rendering also depends on the block's anonymous and typed flags. Context and clause blocks can share the cache. Training also shares one `EnigmaticInfo` between selection and generation output.

For a small THF problem, compare the clause block from `C(v,t)` with the same block from `C(v,t):T(v,a)`. Initializing the theory block changes the typed clause hashes. In training, compare `--enigmatic-gen-features='M(v,t,h):F'` alone and together with `--enigmatic-sel-features='C(v,h,a)'`. The additional selection output changed parent-bearing generation rows.

Scope cached strings to their rendering settings. Check that the clause block and generation rows each match their standalone controls with mixed settings.

## The P block reads uninitialized problem statistics

In `HEURISTICS/che_enigmaticvectors.c`, `EnigmaticProblem` allocates a `SpecFeatureCell` and calls `SpecFeaturesAddEval` before computing the statistics for the supplied clause set. Changing the allocator fill pattern changed the emitted `P` values on identical THF input.

Compute the base statistics before deriving the classifications. Test known clause and literal counts as well as deterministic output for `C(v,t):P` under different allocator fill patterns.

# Closed

## Vector cleanup read freed parameters

`EnigmaticVectorFree` now releases clause blocks before their feature specifications. Normal builds and functional checks passed for `enigmatic-features` on typed THF input and for LightGBM selection in the prover.

## Generation-only feature map crashed

`ProofStateTrain` now writes the selection feature specification when present and falls back to the generation feature specification otherwise. This preserves selection-only behavior and lets generation-only runs write their map.

## Concatenated feature rows carried over between pairs

`enigmatic-features --concat` now uses C for the first clause and an implicit M
with the same settings for the second. Both reset after each pair. With
`C(v,h)` and `C(v,h):T(v,h)`, repeated pairs produced identical rows and
swapping the clauses exchanged only their two blocks.
