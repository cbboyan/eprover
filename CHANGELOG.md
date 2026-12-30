# Changelog

## Unreleased

- Fixed ENIGMA symbol caching across blocks and training outputs with
  different anonymous or typed settings. Regenerate affected vectors.

- ENIGMA now skips type declarations in both clause and problem input
  while retaining genuine `$true` axioms. Regenerate affected theory and
  problem vectors.

- Fixed uninitialized ENIGMA `P` block statistics. Regenerate vectors that use `P`.

- Fixed `enigmatic-features --concat` to emit separate clause blocks and
  shared context. Regenerate pair maps and vectors together.

- Fixed feature-map output crashing when only generation features are configured.

- Fixed premature saturation when parental guidance revives a clause and
  aggressive equality resolution produces a replacement, including the empty clause.

- Fixed ENIGMA feature defaults leaking between selection and generation
  models. Blocks within one feature specification still share defaults.

- Fixed leaks when reapplying ENIGMA feature options and using generation
  features alone. Fixed proof log cleanup and an assertion failure in
  debug builds without --proof-log-debug.

- Updated ENIGMA to E 3.6.6. The top-level build now builds both
  ENIGMA tools. Adapted clause guidance, training output and proof
  logging to the new feature vectors and derivation records.

- Fixed unsound higher-order pattern matching when a de Bruijn index
  coincided with a rigid symbol code, causing false refutations (bug010).
