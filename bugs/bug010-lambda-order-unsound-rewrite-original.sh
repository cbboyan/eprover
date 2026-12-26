#!/usr/bin/env bash
# bug010 on the original problem, with the full strategy it was found with: a tuned
# strategy whose relevant options are --no-eq-unfolding --ho-order-kind=lambda
# --unif-mode=multi. Before the fix: ContradictoryAxioms, with a proof citing the single
# satisfiable fact fact_138_Rel__def. After: no proof (ResourceOut at the time limit).
cd "$(dirname "$0")" || exit 1
output=$(../PROVER/eprover-ho -s -p -R --print-statistics --proof-statistics --tstp-format \
  --memory-limit=2048 --soft-cpu-limit=10 --cpu-limit=20 \
  --delete-bad-limit=2000000000 --presat-simplify --forward-context-sr \
  --no-eq-unfolding --literal-selection-strategy=SelectComplexG \
  --term-ordering=KBO6 --order-precedence-generation=invfreq \
  --order-weight-generation=precrank10 --definitional-cnf=2 \
  --order-constant-weight=1 --simul-paramod --destructive-er \
  --destructive-er-aggressive --strong-destructive-er --fool-unroll=false \
  --ho-order-kind=lambda --satcheck=ConjMinMinFreq \
  --satcheck-proc-interval=5000 \
  '--define-heuristic=(1*OrientLMaxWeight(ConstPrio,2,1,2,1,1),3*ConjectureRelativeSymbolWeight(PreferEasyHO,0.1,100,100,100,100,1.5,1.5,1.5),2*ConjectureRelativeSymbolWeight(ByDerivationDepth,0.1,100,100,100,100,1.5,1.5,1.5),3*ConjectureTermPrefixWeight(PreferGroundGoals,0,3,0,10,1,1,1.5,1.5),2*ConjectureRelativeSymbolWeight(PreferGround,0.5,100,100,100,100,1.5,1.5,1))' \
  --unif-mode=multi --max-unifiers=2 --pattern-oracle=false \
  --literal-comparison=TFOEqMin \
  bug010-lambda-order-unsound-rewrite-original.p)
printf '%s\n' "$output" | grep -E '^% SZS status'
! grep -qE '^% SZS status (ContradictoryAxioms|Unsatisfiable|Theorem)' <<< "$output"
