# Code map: src/aim

Written through codemap_write. One entry per --- block; values are JSON. Freshness is computed when read, never stored here.

---
file: "src/aim/Boost_Combat_Policy.hpp"
symbol: "Resolver_Extrapolated_Relevant"
ordinal: 0
kind: "how"
text: "Extrapolated resolver feedback accepts only registered head hits on head-aimed shots. Statistics_Finalize_Shot passes Damage and Head_Hit; body hits and misses are excluded before Bruteforce_Learn_Extrapolated. Record-path feedback remains on Resolver_Feedback_Relevant."
see_also: "src/diagnostics/Statistics.hpp :: Statistics_Finalize_Shot"
hash: "span2:1c6f9a70c94ffc9a"
written: "2026-12-11"
commit: "b488531"
by: "coder"
---
