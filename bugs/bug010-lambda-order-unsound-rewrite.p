% bug010: satisfiable (f := lambda X. X is a model), yet eprover-ho reports
% Unsatisfiable with --ho-order-kind=lambda --unif-mode=multi --no-eq-unfolding.
thf(f_type, type, f: ($o > $o > $o) > $o > $o > $o).
thf(f_id, axiom, ![X: $o > $o > $o]: ((f @ X) = X)).
