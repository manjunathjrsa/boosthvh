"""Build the replay cases scan.py reads (r12.9.26 steady-turn hold).

  python tools/steady_turn_replay/build_cases.py amd Release/Compitator_Ware_Log.<a>.txt Release/Compitator_Ware_Log.<b>.txt
  python tools/steady_turn_replay/build_cases.py all Release/Compitator_Ware_Log.2026120[67]-*.txt
  python tools/steady_turn_replay/scan.py

Every PATH UPDATE of the named player (or every player: "all") is a moment his last packet is known; shots are
replayed 0-0.08 s after it arrives, at the server time the file's PATH SHOT lines imply. The arc forecast at the
rhythm lead is scored against the packet the server really had (feature: turn change = |Turn_Rate -
Previous_Turn_Rate|, the live Aimbot's own inputs). scan.py replays AK fights (10 shots/s, 30 rounds, 2.5 s reload)
under each hold rule and prints per-shot and per-second rates within 4 units, odd/even file halves.
"""
import os
import pickle
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sched import cases  # noqa: E402

who = sys.argv[1]
offsets = [0.0, 0.02, 0.04, 0.06, 0.08] if who != 'all' else [0.0, 0.03, 0.06]
C = cases(sys.argv[2:], None if who == 'all' else who, offsets)
pickle.dump(C, open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'cases_%s.pkl' % who), 'wb'))
print(len(C), 'moments')
