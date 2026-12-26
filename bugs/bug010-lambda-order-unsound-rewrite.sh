# Satisfiable two-line problem refuted by eprover-ho: an unsound rewrite step.
# Needs all three options; drop any one and E gives up (correctly) instead.
setarch $(uname -m) -R eprover-ho -s -p --tstp-format --cpu-limit=10 \
  --no-eq-unfolding --ho-order-kind=lambda --unif-mode=multi \
  bug010-lambda-order-unsound-rewrite.p
