# Code map: src/network

Written through codemap_write. One entry per --- block; values are JSON. Freshness is computed when read, never stored here.

---
file: "src/network/Copy_Command.hpp"
symbol: "Redirected_Copy_Command"
ordinal: 0
kind: "how"
text: "Fakelag_Decide sets a provisional Send_Packet, then jump fix, Aimbot (including Hide Shot), and burst logic may override it. The final decision is used by FAKELAG SENDS/FAKELAG BREAK diagnostics near the end, immediately before writing Send_Packet to the caller frame. Classic cause is carried in Fakelag_Structure and gated by final Send_Packet and reason 1."
see_also: "src/anti_aim/Fakelag.hpp :: Fakelag_Decide; src/anti_aim/Anti_Aim_Classic.hpp :: Classic_Final_Send_Cause"
hash: "span2:3b97196e4d8c2427"
written: "2026-12-11"
commit: "b488531"
by: "coder"
---
