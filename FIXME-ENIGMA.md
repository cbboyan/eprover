# Open ENIGMA correctness issues

These observations were verified on `c1579c20`. The separate premature-saturation bug during frozen-clause revival was fixed in `1a28c1b7`.

## Symbol caching changes typed features

In `HEURISTICS/che_enigmaticvectors.c`, `symbol_string` caches a rendered name by symbol code. The rendering also depends on the block's anonymous and typed flags. Context and clause blocks can share the cache. Training also shares one `EnigmaticInfo` between selection and generation output.

For a small THF problem, compare the clause block from `C(v,t)` with the same block from `C(v,t):T(v,a)`. Initializing the theory block changes the typed clause hashes. In training, compare `--enigmatic-gen-features='M(v,t,h):F'` alone and together with `--enigmatic-sel-features='C(v,h,a)'`. The additional selection output changed parent-bearing generation rows.

Scope cached strings to their rendering settings. Check that the clause block and generation rows each match their standalone controls with mixed settings.

## The P block reads uninitialized problem statistics

In `HEURISTICS/che_enigmaticvectors.c`, `EnigmaticProblem` allocates a `SpecFeatureCell` and calls `SpecFeaturesAddEval` before computing the statistics for the supplied clause set. Changing the allocator fill pattern changed the emitted `P` values on identical THF input.

Compute the base statistics before deriving the classifications. Test known clause and literal counts as well as deterministic output for `C(v,t):P` under different allocator fill patterns.

## Writing a generation-only feature map crashes

In `CLAUSES/ccl_proofstate.c`, `ProofStateTrain` writes the map through `eni->sel->features` even when only the generation vector exists. On a solved problem, `--training-examples=3 --enigmatic-gen-features='M(v,h):F' --enigmatic-output-map=gen.map` reaches a null dereference.

Use the generation specification for generation-only output and preserve selection-only behavior. Test the map contents as well as successful exit.

## Concatenated feature rows carry over between pairs

In `SIMPLE_APPS/enigmatic-features.c`, the `--concat` path feeds both clauses into the same clause block and leaves it populated for the next pair. With `-f 'C(v,h)'`, two identical semicolon-terminated pairs yielded doubled hash counts in the second row.

Implement the advertised pair layout with distinct clause components and shared problem context. Check that repeated pairs produce identical rows and that swapping the two clauses swaps their components.

## Vector cleanup reads freed parameters

In `HEURISTICS/che_enigmaticdata.c`, `EnigmaticVectorFree` frees the feature specification before releasing the clause blocks. `EnigmaticClauseFree` then reads the freed parameter counts to release its histogram arrays. Allocation totals can still balance.

Release all dependent blocks before the specification. AddressSanitizer with `USE_SYSTEM_MEM` detected the invalid read both when exiting `enigmatic-features` on typed THF input and when cleaning up an `EnigmaticLgb` run. Exercise both paths with full cleanup enabled.
