"""Offline replay of the yaw resolver (Bruteforce_Adaptive) over the game logs, for comparing resolver policies.

    python tests/resolver_policy_replay.py [--adverse] [--policies r11,r16,...] LOG [LOG ...]

Every head-aimed MY SHOT with a resolver angle is replayed in time order across all logs. Each policy keeps its own
counters (src/aim/Bruteforce.hpp: per-angle global and per-context shots/head hits, context failures halving at 4,
everything halving past 40 shots, Resolver_Score with the four-shot prior and the exploration term) and picks the
angle it would fire (Bruteforce_Next_Angle with the current angle included). Every policy learns from the same logged
outcomes, at the logged angle, under the same relevance rules as Statistics_Finalize_Shot (head hits; misses that are
not timing, penetration or prediction; no full safe-point coverage; extrapolated shots only when they hit).

A pick is scored two ways:
  replay      the logged result, on the shots where the pick equals the angle actually fired (head hits / matches)
  model       his head-hit rate at the picked angle in hindsight: his shots at that angle and pitch kind, shrunk to
              his all-pitch rate at that angle (weight 8), which is shrunk to everyone's rate at that angle (weight 4)
"first" restricts both to the first relevant shot of each encounter (20 s without a shot at him, or a new session).

Not in the logs, so the same for every policy: his yaw state (Bruteforce_Yaw_*), pending shots in flight, the
memorized angle after a headshot kill, airborne (counted as moving).
"""
import argparse
import math
import re
import sys
from collections import defaultdict
from dataclasses import dataclass, field, replace
from datetime import datetime, timedelta

ANGLES = [0.0, 90.0, 45.0, -90.0, 135.0]
SESSION = re.compile(r"^=+ Session (\d{4}-\d\d-\d\d \d\d:\d\d:\d\d) =+")
STAMP = re.compile(r"^\[(\d\d):(\d\d):(\d\d)\] ")
NAMED = re.compile(r"-> (.+?) \(#(\d+)\)")
RESET = re.compile(r"OPPONENT RESET -> #(\d+) connected")
BUILD = re.compile(r"COMPITATOR (v[\w.\-]+) ->")
PROBE = re.compile(r"RESOLVER PROBE -> #(\d+) \| selected (-?[\d.]+) instead")
SHOT = re.compile(r"MY SHOT +-> (.+?) \(#(\d+)\) \| aim head.*?\| resolver angle (-?[\d.]+) \| (.+?) \| his pitch ([\d.]+)( \(pitch arm: aimed as (-?\d+)\))?")
CHOKE = re.compile(r"his choke (\d+), moved (\d+) units")
SAFE = re.compile(r"safe point (\d+)/(\d+)")
BACK = re.compile(r"lag record (\d+) back")


@dataclass
class Shot:
    time: datetime
    session: int
    name: str
    slot: int
    angle: int          # index into ANGLES
    head: bool
    relevant: bool
    pitch: float
    arm: int
    choke: int
    moving: int
    first: bool = False
    probe: bool = False
    burst: int = 0
    build: str = "?"
    after_probe: bool = False     # fired within 2 s after a probe at him, at the probe's angle


def classify(result, line, choke, moved):
    """Statistics_Finalize_Shot: (registered, head hit, resolver relevant)"""
    if result.startswith("UNKNOWN") or result.startswith("UNREGISTERED"):
        return False, False, False
    extrapolated = "EXTRAPOLATED" in line
    hit = result.startswith("HIT")
    head = result.startswith("HIT head")
    if extrapolated:
        return True, head, hit
    if head:
        return True, True, True
    safe = SAFE.search(line)
    covered, total = (int(safe.group(1)), int(safe.group(2))) if safe else (0, 0)
    record = "no record" not in line
    if record and total > 0 and covered >= total:
        return True, False, False
    if result.startswith("MISS"):
        reason = result[4:].strip()
        return True, False, not (reason.startswith("(record timing") or reason.startswith("(penetration") or reason.startswith("(prediction"))
    # A body hit from a head aim: Classify_Miss on the shot's record
    back = BACK.search(line)
    stale_moving = "stale record" in line and moved / max(choke + 1, 1) > 0.25
    if stale_moving or (back and int(back.group(1)) > 0) or "THROUGH WALL" in line:
        return True, False, False
    return True, False, True


def read_logs(paths):
    """Chronological events: ('session',), ('reset', slot), ('bind', name, slot), ('shot', Shot)"""
    files = []
    for path in paths:
        text = open(path, encoding="utf-8", errors="replace").read().splitlines()
        first = next((SESSION.match(l).group(1) for l in text if SESSION.match(l)), "9999")
        files.append((first, text))
    files.sort(key=lambda f: f[0])
    events, session, base, last = [], 0, None, None
    probes, last_fire, build, probe_fired = {}, {}, "?", {}
    for _, text in files:
        for line in text:
            m = SESSION.match(line)
            if m:
                session += 1
                base = datetime.strptime(m.group(1), "%Y-%m-%d %H:%M:%S")
                last = base
                events.append(("session",))
                continue
            m = STAMP.match(line)
            if not m or base is None:
                continue
            t = base.replace(hour=int(m.group(1)), minute=int(m.group(2)), second=int(m.group(3)))
            while t < last - timedelta(hours=1):
                t += timedelta(days=1)
            last = t
            r = RESET.search(line)
            if r:
                events.append(("reset", int(r.group(1))))
                continue
            r = BUILD.search(line)
            if r:
                build = r.group(1)
                continue
            r = PROBE.search(line)
            if r:
                probes[int(r.group(1))] = float(r.group(2))
                continue
            s = SHOT.search(line)
            if s:
                angle = float(s.group(3))
                c = CHOKE.search(line)
                choke, moved = (int(c.group(1)), int(c.group(2))) if c else (0, 0)
                registered, head, relevant = classify(s.group(4), line, choke, moved)
                arm = 1 if s.group(7) == "-90" else 0
                # 100-tick server: under 20 u/s is standing (Post_Data_Update.hpp Movement_Context; airborne unknown)
                moving = 1 if moved / max(choke + 1, 1) / 0.01 >= 20.0 else 0
                slot = int(s.group(2))
                events.append(("bind", s.group(1), slot))
                probe = probes.pop(slot, None) == angle
                previous = last_fire.get(s.group(1))
                last_probe = probe_fired.get(s.group(1))
                after_probe = (not probe and last_probe is not None and last_probe[0] == session
                               and (t - last_probe[1]).total_seconds() <= 2 and last_probe[2] == angle)
                if probe:
                    probe_fired[s.group(1)] = (session, t, angle)
                burst = previous[1] + 1 if previous and previous[0] == session and (t - previous[2]).total_seconds() <= 1 else 0
                last_fire[s.group(1)] = (session, burst, t)
                if registered and angle in ANGLES:
                    events.append(("shot", Shot(t, session, s.group(1), slot, ANGLES.index(angle), head, relevant,
                                                float(s.group(5)), arm, choke, moving, probe=probe, burst=burst, build=build,
                                                after_probe=after_probe)))
                continue
            n = NAMED.search(line)
            if n and ("ENEMY YAW" in line or "SHOT AT ME" in line or "HURT BY" in line):
                events.append(("bind", n.group(1), int(n.group(2))))
    # First relevant shot of each encounter
    previous = {}
    for event in events:
        if event[0] == "shot" and event[1].relevant:
            shot = event[1]
            key = shot.name
            gap = previous.get(key)
            shot.first = gap is None or gap[0] != shot.session or (shot.time - gap[1]).total_seconds() > 20
            previous[key] = (shot.session, shot.time)
    return events


def pitch_kind(pitch, arm):
    """Boost_Combat_Policy::Resolver_Context's pitch kind; arm 1 is kind 2 with Resolver_Pitch_Context"""
    if arm == 1:
        return 2
    p = math.remainder(pitch, 360.0)
    return 1 if abs(p) > 135 else (2 if p < -45 else 0)


def choke_bucket(choke):
    return 0 if choke <= 2 else (1 if choke <= 9 else 2)


@dataclass
class Policy:
    name: str
    wipe: bool = True             # r11: a connect zeroes the slot's last player's memory
    pitch_context: bool = False   # r16 Resolver_Pitch_Context
    prior_weight: float = 4.0
    explore: float = 0.16
    halve_total: float = 40.0
    fail_halve: int = 4
    population: float = 0.0       # weight of everyone's rate at this angle and pitch kind in his global prior
    kind_prior: float = 0.0       # weight of his own rate over all contexts of this pitch kind
    context_choke: bool = True
    context_move: bool = True


@dataclass
class Counters:
    shots: list = field(default_factory=lambda: [0.0] * len(ANGLES))
    hits: list = field(default_factory=lambda: [0.0] * len(ANGLES))
    ctx_shots: dict = field(default_factory=lambda: defaultdict(lambda: [0.0] * len(ANGLES)))
    ctx_hits: dict = field(default_factory=lambda: defaultdict(lambda: [0.0] * len(ANGLES)))
    fails: dict = field(default_factory=lambda: defaultdict(int))


class Learner:
    def __init__(self, policy):
        self.p = policy
        self.memory = defaultdict(Counters)
        self.slot_name = {}
        self.current = defaultdict(int)
        self.pop_shots = defaultdict(lambda: [0.0] * len(ANGLES))
        self.pop_hits = defaultdict(lambda: [0.0] * len(ANGLES))

    def context(self, shot):
        arm = shot.arm if self.p.pitch_context else 0
        kind = pitch_kind(shot.pitch, arm)
        return (choke_bucket(shot.choke) if self.p.context_choke else 0, kind, shot.moving if self.p.context_move else 0)

    def session(self):
        self.slot_name.clear()

    def bind(self, name, slot):
        for other, bound in list(self.slot_name.items()):
            if bound == name and other != slot:
                del self.slot_name[other]
        self.slot_name[slot] = name

    def reset(self, slot):
        name = self.slot_name.pop(slot, None)
        if name is not None and self.p.wipe:
            self.memory[name] = Counters()

    def score(self, c, ctx, index, total, kind):
        shots, hits = c.shots[index], c.hits[index]
        prior = (hits + 1.0) / (shots + 2.0)
        if self.p.population > 0:
            ps, ph = self.pop_shots[kind][index], self.pop_hits[kind][index]
            pop = (ph + 1.0) / (ps + 2.0)
            prior = (hits + self.p.population * pop) / (shots + self.p.population)
        if self.p.kind_prior > 0:
            ks = sum(c.ctx_shots[k][index] for k in c.ctx_shots if k[1] == kind)
            kh = sum(c.ctx_hits[k][index] for k in c.ctx_hits if k[1] == kind)
            prior = (kh + self.p.kind_prior * prior) / (ks + self.p.kind_prior)
        cs, ch = c.ctx_shots[ctx][index], c.ctx_hits[ctx][index]
        mean = (ch + prior * self.p.prior_weight) / (cs + self.p.prior_weight)
        return mean + self.p.explore * math.sqrt(math.log(total + 2.0) / (cs + 1.0))

    def pick(self, shot):
        c = self.memory[shot.name]
        ctx = self.context(shot)
        total = sum(c.ctx_shots[ctx])
        current = self.current[shot.name]
        best, best_score = (current + 1) % len(ANGLES), -1.0
        for step in range(1, len(ANGLES) + 1):
            index = (current + step) % len(ANGLES)
            s = self.score(c, ctx, index, total, ctx[1])
            if s > best_score + 1e-4:
                best, best_score = index, s
        return best

    def learn(self, shot, picked):
        c = self.memory[shot.name]
        ctx = self.context(shot)
        head = 1.0 if shot.head else 0.0
        c.fails[ctx] = 0 if shot.head else min(c.fails[ctx] + 1, 5)
        if self.p.fail_halve and c.fails[ctx] == self.p.fail_halve:
            c.ctx_shots[ctx] = [v * 0.5 for v in c.ctx_shots[ctx]]
            c.ctx_hits[ctx] = [v * 0.5 for v in c.ctx_hits[ctx]]
        i = shot.angle
        c.shots[i] += 1
        c.hits[i] += head
        c.ctx_shots[ctx][i] += 1
        c.ctx_hits[ctx][i] += head
        self.pop_shots[ctx[1]][i] += 1
        self.pop_hits[ctx[1]][i] += head
        if self.p.halve_total and sum(c.shots) > self.p.halve_total:
            c.shots = [v * 0.5 for v in c.shots]
            c.hits = [v * 0.5 for v in c.hits]
            for k in c.ctx_shots:
                c.ctx_shots[k] = [v * 0.5 for v in c.ctx_shots[k]]
                c.ctx_hits[k] = [v * 0.5 for v in c.ctx_hits[k]]
        # Event_Processor: a head hit goes back to the angle that hit; a miss picks again (Bruteforce_On_Result)
        self.current[shot.name] = i if shot.head else picked


def truth_model(shots):
    """His head-hit rate per (name, pitch kind used, angle), shrunk to his all-pitch rate, shrunk to everyone's"""
    g = defaultdict(lambda: [0.0, 0.0])
    o = defaultdict(lambda: [0.0, 0.0])
    k = defaultdict(lambda: [0.0, 0.0])
    for s in shots:
        kind = pitch_kind(s.pitch, s.arm)
        for table, key in ((g, s.angle), (o, (s.name, s.angle)), (k, (s.name, kind, s.angle))):
            table[key][0] += 1
            table[key][1] += s.head

    def rate(name, kind, angle, shot):
        # Leave one out: the shot being scored is not part of the rate it is scored with (its own miss would
        # otherwise count against the angle that was actually fired)
        own = 1.0 if shot.angle == angle else 0.0
        head = own * shot.head
        gs, gh = g[angle]
        pg = (gh - head + 1) / (gs - own + 2)
        os_, oh = o[(name, angle)]
        po = (oh - head + 4 * pg) / (os_ - own + 4)
        ks, kh = k[(name, kind, angle)]
        return (kh - head + 8 * po) / (ks - own + 8)
    return rate


def run(events, policies, scope):
    shots = [e[1] for e in events if e[0] == "shot" and e[1].relevant]
    rate = truth_model(shots)
    learners = [Learner(p) for p in policies]
    stats = [defaultdict(float) for _ in policies]
    for event in events:
        for learner, st in zip(learners, stats):
            if event[0] == "session":
                learner.session()
            elif event[0] == "reset":
                learner.reset(event[1])
            elif event[0] == "bind":
                learner.bind(event[1], event[2])
            else:
                shot = event[1]
                if not shot.relevant:
                    continue
                picked = learner.pick(shot)
                if scope(shot):
                    kind = pitch_kind(shot.pitch, shot.arm)
                    for tag in ("all", "first") if shot.first else ("all",):
                        st[tag + "_n"] += 1
                        st[tag + "_model"] += rate(shot.name, kind, picked, shot)
                        st[tag + "_logged"] += rate(shot.name, kind, shot.angle, shot)
                        st[tag + "_actual"] += shot.head
                        if picked == shot.angle:
                            st[tag + "_match"] += 1
                            st[tag + "_match_head"] += shot.head
                learner.learn(shot, picked)
    return stats


POLICIES = {
    "r11": Policy("r11"),
    "r16": Policy("r16", wipe=False, pitch_context=True),
    "keep_only": Policy("keep_only", wipe=False),
    "pitch_only": Policy("pitch_only", pitch_context=True),
}


def report(stats, policies, out=sys.stdout):
    base = stats[0]
    out.write(f"{'policy':22}{'model head%':>12}{'vs r11':>8}{'replay head%':>13}{'matches':>9}"
              f"{'first model%':>13}{'vs r11':>8}{'first replay%':>14}{'f.match':>8}\n")
    for p, st in zip(policies, stats):
        def pct(a, b):
            return 100.0 * st[a] / st[b] if st[b] else 0.0
        out.write(f"{p.name:22}{pct('all_model', 'all_n'):12.2f}{pct('all_model', 'all_n') - 100 * base['all_model'] / base['all_n']:+8.2f}"
                  f"{pct('all_match_head', 'all_match'):13.2f}{st['all_match']:9.0f}"
                  f"{pct('first_model', 'first_n'):13.2f}{pct('first_model', 'first_n') - 100 * base['first_model'] / base['first_n']:+8.2f}"
                  f"{pct('first_match_head', 'first_match'):14.2f}{st['first_match']:8.0f}\n")
    out.write(f"logged angles: model {100 * base['all_logged'] / base['all_n']:.2f}%, actual {100 * base['all_actual'] / base['all_n']:.2f}% "
              f"over {base['all_n']:.0f} relevant shots ({base['first_n']:.0f} first of an encounter: model "
              f"{100 * base['first_logged'] / base['first_n']:.2f}%, actual {100 * base['first_actual'] / base['first_n']:.2f}%)\n")


def diagnose(events, policy, scope, out=sys.stdout):
    """Where the angles actually fired lose against what the policy's learner would pick on the same shots"""
    shots = [e[1] for e in events if e[0] == "shot" and e[1].relevant]
    rate = truth_model(shots)
    learner = Learner(policy)
    table = defaultdict(lambda: [0.0, 0.0, 0.0, 0.0, 0.0])
    for event in events:
        if event[0] == "session":
            learner.session()
        elif event[0] == "reset":
            learner.reset(event[1])
        elif event[0] == "bind":
            learner.bind(event[1], event[2])
        elif event[1].relevant:
            shot = event[1]
            picked = learner.pick(shot)
            if scope(shot):
                kind = pitch_kind(shot.pitch, shot.arm)
                era = "r11+" if shot.build.startswith("v7.6.1-r1") and shot.build[8:9].isdigit() and shot.build >= "v7.6.1-r11" else (
                    "r5-r10" if shot.build.startswith("v7.6.1-r") else "pre-r5")
                cats = ["all", "probe" if shot.probe else "not probe", f"burst {min(shot.burst, 3)}",
                        f"build {era}", f"build {era} " + ("probe" if shot.probe else "after probe, its angle" if shot.after_probe else "normal"),
                        "no choke, moving, at 0" if shot.choke == 0 and shot.moving and ANGLES[shot.angle] == 0 else "other choke"]
                for cat in cats:
                    row = table[cat]
                    row[0] += 1
                    row[1] += shot.head
                    row[2] += rate(shot.name, kind, shot.angle, shot)
                    row[3] += rate(shot.name, kind, picked, shot)
                    row[4] += picked == shot.angle
            learner.learn(shot, picked)
    out.write(f"{'shots':24}{'n':>6}{'actual head%':>13}{'fired (model)':>14}{policy.name + ' pick (model)':>20}{'gap':>7}{'same':>7}\n")
    for cat, (n, h, fired, pick, same) in sorted(table.items()):
        out.write(f"{cat:24}{n:6.0f}{100*h/n:13.2f}{100*fired/n:14.2f}{100*pick/n:20.2f}{100*(pick-fired)/n:+7.2f}{100*same/n:6.0f}%\n")


def probe_report(events, policy, scope, out=sys.stdout):
    """Logged probe shots by the policy learner's belief when they were fired (Probe_Evidence) and the shots fired
    after a probe at its angle (Probe_Isolate), against normal shots"""
    learner = Learner(policy)
    table = defaultdict(lambda: [0.0, 0.0])

    def mean(c, ctx, i):
        prior = (c.hits[i] + 1.0) / (c.shots[i] + 2.0)
        return (c.ctx_hits[ctx][i] + 4 * prior) / (c.ctx_shots[ctx][i] + 4)

    for event in events:
        if event[0] == "session":
            learner.session()
        elif event[0] == "reset":
            learner.reset(event[1])
        elif event[0] == "bind":
            learner.bind(event[1], event[2])
        elif event[1].relevant:
            shot = event[1]
            picked = learner.pick(shot)
            if scope(shot):
                if shot.probe:
                    c, ctx = learner.memory[shot.name], learner.context(shot)
                    means = [mean(c, ctx, i) for i in range(len(ANGLES))]
                    ranked = means[shot.angle] >= max(m for i, m in enumerate(means) if i != picked) - 1e-6
                    weak = means[shot.angle] < 0.6 * max(means)
                    key = ("probe, evidence-ranked" if ranked else "probe, rotating") + (" under 0.6" if weak else " 0.6 or more")
                else:
                    key = "after a probe, at its angle" if shot.after_probe else "normal"
                table[key][0] += 1
                table[key][1] += shot.head
            learner.learn(shot, picked)
    out.write(f"{'shots':36}{'n':>6}{'head%':>8}\n")
    for key, (n, h) in sorted(table.items()):
        out.write(f"{key:36}{n:6.0f}{100 * h / n:8.1f}\n")


def adverse_names(paths):
    kills, deaths = defaultdict(int), defaultdict(int)
    for path in paths:
        for line in open(path, encoding="utf-8", errors="replace"):
            m = re.match(r"\[[\d:]+\] (MY SHOT|KILLED BY) +-> (.+?) \(#\d+\)", line)
            if not m:
                continue
            if m.group(1) == "KILLED BY":
                deaths[m.group(2)] += 1
            elif "HIT" in line and "KILL" in line:
                kills[m.group(2)] += 1
    return {n for n in deaths if deaths[n] > kills[n] and deaths[n] >= 3}


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    parser = argparse.ArgumentParser()
    parser.add_argument("logs", nargs="+")
    parser.add_argument("--adverse", action="store_true", help="score only players who killed me more than I killed them")
    parser.add_argument("--policies", default=",".join(POLICIES))
    parser.add_argument("--diagnose", help="policy name: break the fired angles down against its picks")
    parser.add_argument("--probes", action="store_true", help="probe shots by evidence, and shots after a probe")
    args = parser.parse_args()
    events = read_logs(args.logs)
    policies = [POLICIES[n] for n in args.policies.split(",")]
    names = adverse_names(args.logs) if args.adverse else None
    scope = (lambda s: s.name in names) if names else (lambda s: True)
    if args.probes:
        probe_report(events, POLICIES["r11"], scope)
        return
    if args.diagnose:
        diagnose(events, POLICIES[args.diagnose], scope)
        return
    report(run(events, policies, scope), policies)


if __name__ == "__main__":
    main()
