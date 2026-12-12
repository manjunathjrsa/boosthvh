# Code map: src/diagnostics

Written through codemap_write. One entry per --- block; values are JSON. Freshness is computed when read, never stored here.

---
file: "src/diagnostics/Statistics.hpp"
symbol: "Statistics_Format_My_State"
ordinal: 0
kind: "how"
text: "With a non-null local player whose byte at +308 is zero, formats cached alive-state text only when Real_Time minus Statistics_Alive_State_Real_Time is within [0,1.5] seconds. The printed cached sample age is that difference in milliseconds, not a death timestamp difference. Otherwise delegates to Statistics_Format_My_State_Now."
hash: "span2:dc7d5cdf3bba74a3"
written: "2026-12-12"
commit: "b488531"
by: "coder"
---
