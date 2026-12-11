"""Summarize OPP CAP JSON records without claiming access to hidden cheat code."""
import argparse
import collections
import json
import math
from pathlib import Path

if __package__:
    from .opponent_aliases import diagnostic_names
else:
    from opponent_aliases import diagnostic_names

def identity(row):
    return row.get("run", "unknown"), row["session"], row["slot"], row["generation"]


def read_records(path):
    data = Path(path).read_bytes()
    text = data.decode("utf-16" if data[:2] in (b"\xff\xfe", b"\xfe\xff") else "utf-8-sig", errors="replace")
    rows, rejected = [], 0
    for line in text.splitlines():
        if "OPP CAP JSON -> " not in line:
            continue
        try:
            row = json.loads(line.split("OPP CAP JSON -> ", 1)[1])
            identity(row)
            if "kind" not in row or not math.isfinite(row["real"]):
                raise ValueError("invalid capture")
            rows.append(row)
        except (ValueError, KeyError, TypeError):
            rejected += 1
    return rows, rejected


def histogram(rows, field):
    return dict(sorted(collections.Counter(str(round(row[field])) for row in rows
                                           if isinstance(row.get(field), (float, int)) and math.isfinite(row[field])).items(),
                       key=lambda item: float(item[0])))


def summarize(rows, name="Maxpro", rejected=0):
    names = diagnostic_names(name)
    keys = {identity(row) for row in rows
            if any(alias.casefold() in row.get("name", "").casefold() for alias in names)}
    selected = [row for row in rows if identity(row) in keys]
    samples = [row for row in selected if row["kind"] == "snapshot"]
    events = [row for row in selected if row["kind"] != "snapshot"]
    incoming = [row for row in events if row["kind"] == "player_hurt" and row["victim"] == row["local"] and row["attacker"] != row["local"]]
    outgoing = [row for row in events if row["kind"] == "player_hurt" and row["attacker"] == row["local"] and row["victim"] != row["local"]]
    deaths = [row for row in events if row["kind"] == "player_death" and row["victim"] == row["local"]]

    def contacts(records):
        heads = sum(row.get("hitgroup") == 1 for row in records)
        return {"hurt_events": len(records), "head_hurt_events": heads,
                "head_share_of_hurt_events_percent": round(100 * heads / len(records), 2) if records else None}

    conditions = collections.defaultdict(list)
    for row in incoming:
        if row.get("my_history"):
            key = f"movement={row['my_movement']},model={row['my_model']},guided={row['my_guided']},firing={row['my_firing']},mixed={row.get('my_mixed','unknown')}"
            conditions[key].append(row)
    rays = []
    for row in events:
        if row["kind"] != "bullet_impact" or not row.get("impact_valid") or not row.get("eye_valid"):
            continue
        direction = [a - b for a, b in zip(row["impact"], row["eye_estimate"])]
        if len(direction) != 3 or not all(math.isfinite(x) for x in direction) or math.hypot(*direction) < .001:
            continue
        rays.append({"identity": identity(row), "event_seq": row["seq"], "real": row["real"],
                     "pitch_estimate": -math.degrees(math.atan2(direction[2], math.hypot(direction[0], direction[1]))),
                     "yaw_estimate": math.degrees(math.atan2(direction[1], direction[0])),
                     "latest_fire_hint": row["latest_fire"], "fire_age": row["fire_age"]})
    snapshots_by_connection = collections.defaultdict(list)
    for position, sample in enumerate(selected):
        if sample['kind'] == 'snapshot':
            snapshots_by_connection[identity(sample)].append((position, sample))
    sequence_gaps = 0
    for values in snapshots_by_connection.values():
        seqs = sorted({sample["seq"] for _, sample in values})
        sequence_gaps += sum(max(0, b - a - 1) for a, b in zip(seqs, seqs[1:]))
    paired = []
    for position, event in enumerate(selected):
        if event["kind"] != "weapon_fire":
            continue
        preceding = [sample for sample_position, sample in snapshots_by_connection[identity(event)]
                     if sample_position < position and 0 <= event["real"] - sample["real"] <= .3]
        if preceding:
            sample = max(preceding, key=lambda item: item["real"])
            paired.append({"identity": identity(event), "event_seq": event["seq"],
                           "snapshot_seq": sample["seq"], "age": event["real"] - sample["real"],
                           "pitch": sample["pitch"], "yaw": sample["yaw"]})
    return {
        "focus": name, "diagnostic_aliases": names, "connections": len(keys), "aliases": sorted({row["name"] for row in selected}),
        "snapshots": len(samples), "rejected_json_records": rejected,
        "snapshot_sequence_gaps": sequence_gaps,
        "snapshot_pitch_preserved_from_network_cache": sum(bool(row.get("pitch_preserved")) for row in samples),
        "records_by_kind": dict(collections.Counter(row["kind"] for row in selected)),
        "maximum_reported_dropped_records": max((row.get("dropped", 0) for row in selected), default=0),
        "received_or_preserved_pitch_degrees": histogram(samples, "pitch"),
        "received_yaw_degrees": histogram(samples, "yaw"),
        "received_yaw_relative_to_me_degrees": histogram([row for row in samples if row.get("to_me_valid")], "yaw_to_me"),
        "simulation_gap_ticks": histogram(samples, "sim_gap_ticks"),
        "all_observed_weapon_fire_events": sum(row["kind"] == "weapon_fire" for row in events),
        "incoming": contacts(incoming), "outgoing": contacts(outgoing),
        "incoming_by_weapon": {weapon: contacts([row for row in incoming if row.get("weapon", "unknown") == weapon])
                               for weapon in sorted({row.get("weapon", "unknown") for row in incoming})},
        "my_death_events": len(deaths), "my_headshot_death_events": sum(bool(row.get("headshot")) for row in deaths),
        "incoming_by_estimated_historical_aa": {key: contacts(value) for key, value in sorted(conditions.items())},
        "preceding_snapshot_fire_pairs": paired, "impact_ray_estimates": rays,
        "opponent_resolver_internals_known": False,
        "limits": ["Received eyes omit untransmitted commands; local reconstructed feet/render yaw are not his authoritative body yaw.",
                   "Simulation gaps can include loss or dormancy, not just choking.",
                   "Impact rays use a reconstructed client eye position; snapshot/fire pairing and our historical AA timing are estimates.",
                   "Weapon-fire events may target other players. Head share uses hurt events, never all fire events as an at-me denominator.",
                   "Observed success or changes do not identify his resolver code. Candidate ideas must be validated globally before adoption."],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--name", default="Maxpro")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    rows, rejected = read_records(args.log)
    report = summarize(rows, args.name, rejected)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2, allow_nan=False), encoding="utf-8")
    print(f"{report['snapshots']} snapshots across {report['connections']} connections; {len(report['impact_ray_estimates'])} impact-ray estimates.")
    print(f"Incoming head contacts: {report['incoming']['head_hurt_events']} of {report['incoming']['hurt_events']} hurt events. Resolver internals are not observable.")


if __name__ == "__main__":
    main()
