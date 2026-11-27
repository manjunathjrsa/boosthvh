"""Export arrival replay rows with the time feedback became available.

Input must be a deduplicated canonical log. Target reset/sequence rewind and
missing-update guards come from path_replay.load; baseline v7.6.1 is excluded.
"""
import argparse
from pathlib import Path
import re
from path_replay import load


def rows(path):
    version, session = {}, None
    for line in path.read_text(encoding='utf-8', errors='replace').splitlines():
        header = re.search(r'=== Session (\S+ \S+)', line)
        if header:
            session = header[1]
        match = re.search(r'COMPITATOR (v[\d.]+)', line)
        if match and session:
            version[session] = match[1]
    for shot in load([path]):
        h, iv = shot['history'], shot['interval']
        if version.get(shot['session']) == 'v7.6.1' or len(h) < 9 or iv <= 0:
            continue
        if not 0 <= shot['grade_real'] - shot['real'] <= 1.5:
            continue
        groups = [round((b['sim']-a['sim'])/iv) for a, b in zip(h, h[1:])]
        groups = [g for g in groups if 0 < g <= 24][-32:]
        if len(groups) < 8:
            continue
        yield (shot, (shot['real']-h[-1]['real'])/iv,
               round((shot['server']-h[-1]['sim'])/iv), groups)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('canonical', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    exported = []
    for shot, age, elapsed, groups in rows(args.canonical):
        exported.append(f"{shot['session'].replace(' ', '_')} {shot['target']} {age:.4f} {elapsed} "
                        f"{shot['packet_count']} {shot['real']:.4f} {shot['grade_real']:.4f} "
                        f"{len(groups)} {' '.join(map(str, groups))}")
    args.output.write_text('\n'.join(exported)+'\n', encoding='utf-8')
    print(f'Exported {len(exported)} rows with feedback availability and life guards.')
