# Code map: src/anti_aim

Written through codemap_write. One entry per --- block; values are JSON. Freshness is computed when read, never stored here.

---
file: "src/anti_aim/Anti_Aim_Classic.hpp"
symbol: "Classic_Classify_Send"
ordinal: 0
kind: "how"
text: "Diagnostic-only classic send classifier: full-choke target wins regardless of distance/cap; distance-path sub-cap send counts as break, distance-path cap send counts as cap. Fakelag_Decide uses it for FAKELAG BREAK counters, not packet decisions."
hash: "span2:27a2adb9b899cb1b"
written: "2026-12-11"
commit: "b488531"
by: "coder"
---

---
file: "src/anti_aim/Fakelag.hpp"
symbol: "Fakelag_Decide"
ordinal: 0
kind: "trap"
text: "In classic full-choke mode 2, FAKELAG BREAK counts every Classic.Send at Choked_Commands < Classic_Maximum as 'sends past 64 units', even when Classic_Full_Choke_Decide sent at target and displacement is 0; count is not proof of a lag-comp break. Distinguish Classic_Full / Classic_Group_Fast before interpreting the counter."
evidence: "`if (Choked_Commands < Classic_Maximum)`"
hash: "span2:8a9ad1918f31c91a"
quote: "quote:b8b2be97803907d6"
written: "2026-12-11"
commit: "b488531"
by: "researcher"
retired: true
reason: "Diagnostic fixed: full target sends now have separate counter; sub-cap alone no longer implies break."
retired_by: "coder"
retired_at: "2026-12-11"
---
