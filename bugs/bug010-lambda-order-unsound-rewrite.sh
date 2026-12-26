#!/usr/bin/env bash
# The identity model rules out a refutation. E reports GaveUp for HO saturation.
cd "$(dirname "$0")" || exit 1
output=$(../PROVER/eprover-ho -s -p --tstp-format --cpu-limit=10 \
  --no-eq-unfolding --ho-order-kind=lambda --unif-mode=multi \
  bug010-lambda-order-unsound-rewrite.p)
status=$?
printf '%s\n' "$output"
[[ $status == 10 ]] && grep -qx '% SZS status GaveUp' <<< "$output"
