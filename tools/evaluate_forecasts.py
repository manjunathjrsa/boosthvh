"""Evaluate same-timing horizontal path counterfactuals using shipped C++ code."""
import argparse
from collections import defaultdict, Counter
import json
import os
from pathlib import Path
import statistics
import subprocess

ROOT=Path(__file__).resolve().parents[1]
def summarize(rows):
    if not rows:return {'cases':0,'gate':False}
    before=[r['before'] for r in rows];after=[r['after'] for r in rows]
    percentile=lambda x:sorted(x)[min(len(x)-1,int(.95*(len(x)-1)))]
    b,a=statistics.median(before),statistics.median(after)
    return {'cases':len(rows),'changed':sum(r['model']!=0 for r in rows),'median_before':b,'median_after':a,
        'p95_before':percentile(before),'p95_after':percentile(after),
        'gate':a<=b*.85 and percentile(after)<=percentile(before)}

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--dataset',type=Path,default=ROOT/'build/review/r12-10/dataset')
    args=parser.parse_args();out=args.dataset.parent;out.mkdir(parents=True,exist_ok=True)
    vswhere=Path(os.environ['ProgramFiles(x86)'])/'Microsoft Visual Studio/Installer/vswhere.exe'
    vs=subprocess.check_output([str(vswhere),'-latest','-products','*','-property','installationPath'],text=True).strip()
    clang=Path(vs)/'VC/Tools/Llvm/bin/clang-cl.exe';exe=out/'forecast_replay.exe'
    build=subprocess.run([str(clang),'--target=i686-pc-windows-msvc','-fuse-ld=lld','/nologo','/std:c++latest','/O2','/fp:fast','/arch:SSE2','/EHsc','/MD',
        str(ROOT/'tools/forecast_replay.cpp'),'/Fo'+str(out/'forecast_replay.obj'),'/Fe'+str(exe)],capture_output=True,text=True)
    (out/'forecast-build.log').write_text(build.stdout+build.stderr,encoding='utf-8')
    if build.returncode:raise RuntimeError(build.stdout+build.stderr)
    rows=[];payload=[];excluded=Counter()
    for line in (args.dataset/'forecast-shots.jsonl').read_text(encoding='utf-8').splitlines():
        shot=json.loads(line);history=shot['history']
        if len(history)<3 or not 0.<shot['lead']<=1.:
            excluded['insufficient_history_or_horizon']+=1;continue
        if any(b['sim']<=a['sim'] for a,b in zip(history,history[1:])):
            excluded['stalled_or_reversed_simulation_clock']+=1;continue
        horizon=round(shot['lead']/shot['interval'])
        if not 1<=horizon<=100:continue
        index=len(rows);rows.append(shot)
        payload.append(' '.join(map(str,[index,len(history),horizon,shot['interval'],shot['lead'],shot['real'],*shot['feet'],*shot['truth']])))
        for u in history:payload.append(' '.join(map(str,[u['sim'],u['real'],*u['pos'],int(u['ground'])])))
    raw='\n'.join(payload)+'\n';(out/'forecast-input.txt').write_text(raw,encoding='ascii')
    run=subprocess.run([str(exe)],input=raw,capture_output=True,text=True)
    if run.returncode:raise RuntimeError('C++ replay failed: '+str(run.returncode)+' '+run.stderr)
    cases=[]
    for line in run.stdout.splitlines():
        i,model,before,after,completed=line.split();shot=rows[int(i)]
        cases.append({'session':shot['session'],'target':shot['target'],'name':shot['name'],'partition':shot['partition'],
            'model':int(model),'before':float(before),'after':float(after),'completed':int(completed)})
    groups=defaultdict(list)
    for case in cases:
        focus=next((x for x in ['maxpro','night1717'] if x in case['name'].casefold()),'other')
        groups[focus+'/'+case['partition']].append(case)
    report={'kind':'same-timing-path-counterfactual','excluded':dict(excluded),'overall':summarize(cases),'groups':{k:summarize(v) for k,v in groups.items()},
        'cases':cases,'limits':['Keeps logged shot timing and geometry; does not rerun aim-point selection or weapon firing.',
            'Error uses client-reconstructed bracketing positions, not authoritative remote headboxes.',
            'Prospective model comparisons use only pre-shot observations at the evaluated horizon.',
            'This test alone cannot establish head-hit, kill-rate or firing-opportunity improvement.']}
    (out/'forecast-evaluation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps({k:v for k,v in report.items() if k not in ['cases']},indent=2))
if __name__=='__main__':main()
