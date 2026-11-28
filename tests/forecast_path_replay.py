"""Chronological open-space sensitivity check; no inferred hits or kills.

Uses only pre-shot PATH history and logged lead. The actual runtime integrator
compares continuation and half-turn hypotheses in a collision-free diagnostic.
It does not reproduce map traces, timing selection or head-pose ranking.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import statistics
import subprocess
from path_replay import load


def replay(path, executable, split):
    rows, inputs = [], []
    for shot in load([path]):
        history = shot['history']
        if len(history) < 4 or shot['lead'] <= 0 or shot['lead'] > .5:
            continue
        recent = history[-4:]
        if any(u['ground'] for u in recent):
            continue  # horizontal airborne diagnostic only
        velocities, durations = [], []
        for first, last in zip(recent, recent[1:]):
            duration = last['sim']-first['sim']
            if not .005 <= duration <= .24:
                break
            velocities.append([(b-a)/duration for a,b in zip(first['pos'],last['pos'])])
            durations.append(duration)
        if len(velocities) != 3:
            continue
        angles = [math.atan2(v[1],v[0]) for v in velocities]
        turns = [math.remainder(b-a,2*math.pi)/((da+db)*.5)
                 for a,b,da,db in zip(angles,angles[1:],durations,durations[1:])]
        # A coherent turn requirement avoids inventing a curve on reversals.
        if turns[0]*turns[1] <= 0 or abs(turns[1]) < .1 or abs(turns[1]) > 4.8:
            continue
        values = recent[-1]['pos'] + velocities[-1] + [durations[-1],turns[-1],shot['lead'],shot['interval']]
        inputs.append(' '.join(map(str,values)))
        rows.append(shot)
    result = subprocess.run([str(executable.resolve())],input='\n'.join(inputs)+'\n',text=True,capture_output=True,check=True)
    predictions = [list(map(float,line.split())) for line in result.stdout.splitlines()]
    if len(predictions) != len(rows):
        raise ValueError('Runtime integrator row count mismatch')
    errors = []
    for shot, prediction in zip(rows,predictions):
        truth = shot['truth'][:2]
        errors.append((shot['session'],math.dist(prediction[:2],truth),math.dist(prediction[2:],truth),math.dist(shot['feet'][:2],truth)))
    cohorts = {}
    for name, selected in [('earlier',[r for r in errors if r[0]<split]),('later',[r for r in errors if r[0]>=split])]:
        cohorts[name] = {'shots':len(selected)}
        if selected:
            cohorts[name].update({
                'full_turn_median_horizontal_error':statistics.median(r[1] for r in selected),
                'half_turn_median_horizontal_error':statistics.median(r[2] for r in selected),
                'logged_client_median_horizontal_error':statistics.median(r[3] for r in selected),
                'half_turn_closer_fraction':sum(r[2]<r[1] for r in selected)/len(selected),
            })
    return {'source':str(path),'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'chronological_split':split,
            'cohorts':cohorts,'limits':['No parameter fitting or future history is used.',
            'Flat/open-space horizontal sensitivity only; map collision, poses and joint runtime selection are absent.',
            'Kaise has no raw PATH series; these rows concern other opponents.',
            'Alternative closer fraction is not a policy gain or a head-hit improvement.']}


if __name__ == '__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log',type=Path)
    parser.add_argument('--executable',type=Path,required=True)
    parser.add_argument('--split',default='2026-11-27 21:51:41')
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args()
    result=replay(args.log,args.executable,args.split)
    args.output.write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result,indent=2))
