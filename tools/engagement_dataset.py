"""Deduplicated session-level opponent evidence; no inferred authoritative poses."""
import argparse
from collections import Counter, defaultdict
import hashlib
import json
from pathlib import Path
import re
import sys
import statistics

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tests'))
from path_replay import load
from offense_path_replay import metadata
from opponent_capture_report import identity, summarize as capture_summary

SESSION=re.compile(r'=+ Session ([\d-]+ [\d:]+) =+')
NAMED=re.compile(r'(MY SHOT|SHOT AT ME|HURT BY|KILLED BY)\s*-> (.*?) \(#(\d+)\)')

def canonical_sessions(paths):
    sessions={};duplicates=0;conflicts=[]
    for path in sorted(map(Path,paths)):
        raw=path.read_bytes();text=raw.decode('utf-16' if raw[:2] in (b'\xff\xfe',b'\xfe\xff') else 'utf-8-sig',errors='replace')
        current=None;lines=[]
        def keep(key,rows):
            nonlocal duplicates
            if key is None:return
            body='\n'.join(rows)+'\n'
            if key in sessions:
                prior=sessions[key]['text'];duplicates+=1
                if prior==body or prior.startswith(body):return
                if not body.startswith(prior):conflicts.append({'session':key,'sources':[sessions[key]['source'],str(path)]})
                if len(body)<=len(prior):return
            sessions[key]={'text':body,'source':str(path),'sha256':hashlib.sha256(body.encode()).hexdigest()}
        for line in text.splitlines():
            match=SESSION.search(line)
            if match:keep(current,lines);current=match[1];lines=[]
            if current:lines.append(line)
        keep(current,lines)
    return sessions,duplicates,conflicts

def partition(keys):
    keys=sorted(set(keys));n=len(keys)
    if n<3:return {k:'insufficient-sessions' for k in keys}
    dev=max(1,int(n*.6));validation=max(dev+1,int(n*.8));validation=min(validation,n-1)
    return {k:'development' if i<dev else 'validation' if i<validation else 'final' for i,k in enumerate(keys)}

def pattern_features(samples):
    previous={};deltas=[];pitch_switches=0;alternations=0;eligible_pairs=0
    for row in sorted(samples,key=lambda r:r['real']):
        key=identity(row);old=previous.get(key)
        if old:
            prior,previous_delta=old
            if row['real']>prior['real'] and row['real']-prior['real']<=1.5:
                delta=(row['yaw']-prior['yaw']+180)%360-180;deltas.append(abs(delta))
                pitch_switches+=abs((row['pitch']-prior['pitch']+180)%360-180)>.36
                if previous_delta is not None and abs(delta)>=10 and abs(previous_delta)>=10:
                    eligible_pairs+=1;alternations+=delta*previous_delta<0
            else:delta=None
        else:delta=None
        previous[key]=(row,delta)
    return {'angle_transition_samples':len(deltas),'median_abs_yaw_change':statistics.median(deltas) if deltas else None,
        'pitch_family_transitions':pitch_switches,'alternating_turn_pairs':alternations,'eligible_turn_pairs':eligible_pairs,
        'interpretation':'Received fresh snapshots only; not private commands, authoritative desync, or resolver code.'}

def build(paths,out):
    out.mkdir(parents=True,exist_ok=True);sessions,duplicates,conflicts=canonical_sessions(paths)
    overview=[];names_by_session={};all_shots=[]
    for session,entry in sorted(sessions.items()):
        rows=entry['text'].splitlines();names={};shot_rows=[];captures=[];incoming=[]
        for line in rows:
            match=NAMED.search(line)
            if match:
                name=match[2];target=int(match[3]);names[target]=name
                if match[1]=='MY SHOT':
                    parts=[p.strip() for p in line.split('|')]
                    result=parts[3] if len(parts)>3 else ''
                    shot_rows.append({'name':name,'slot':target,'result':result,'head':'HIT head' in result,
                        'kill':'KILL' in result,'unknown':result.startswith('UNKNOWN'),'forecast':'EXTRAPOLATED' in line})
            if 'OPP CAP JSON -> ' in line:
                try:captures.append(json.loads(line.split('OPP CAP JSON -> ',1)[1]))
                except ValueError:pass
            if 'DEFENSE FEEDBACK ->' in line:incoming.append(line)
        canonical=out/('session-'+session.replace(' ','_').replace(':','-')+'.log')
        canonical.write_text(entry['text'],encoding='utf-8')
        matched={s['name'] for s in shot_rows}
        summary={'session':session,'source':entry['source'],'sha256':entry['sha256'],
            'canonical':str(canonical),'version':next((re.search(r'COMPITATOR (\S+) ->',l)[1] for l in rows if re.search(r'COMPITATOR (\S+) ->',l)),None),
            'shots':shot_rows,'names':sorted(matched),'captures':len(captures),'incoming_bundles':len(incoming),
            'incoming_head_bundles':sum('head 1 ' in l for l in incoming),'opponents':{}}
        for focus in ['maxpro','night1717']:
            selected=[s for s in shot_rows if focus in s['name'].casefold()]
            focus_keys={identity(r) for r in captures if focus in r.get('name','').casefold()}
            detailed=[r for r in captures if identity(r) in focus_keys]
            if selected or detailed:
                snapshots=[r for r in detailed if r.get('kind')=='snapshot']
                fresh=[r for r in snapshots if not r.get('pitch_preserved')]
                summary['opponents'][focus]={'shots':len(selected),'head_hits':sum(s['head'] for s in selected),
                    'kills':sum(s['kill'] for s in selected),'unknown':sum(s['unknown'] for s in selected),
                    'capture_records':len(detailed),'fresh_angle_samples':len(fresh),
                    'received_pitch_degrees':dict(Counter(str(round(r['pitch'],1)) for r in fresh)),
                    'relative_yaw_sectors':dict(Counter(str(round(r['yaw_to_me']/45)*45) for r in fresh if r.get('to_me_valid')))}
                summary['opponents'][focus]['patterns']=pattern_features(fresh)
                summary['opponents'][focus]['capture_report']=capture_summary(captures,focus)
        overview.append(summary);names_by_session[session]=names
        associations=metadata(entry['text'])
        disputed={c['session'] for c in conflicts}
        for shot in ([] if session in disputed else load([canonical])):
            key=(shot['session'],shot['target'],shot['serial'],round(shot['real'],4))
            # Require agreeing preceding/following identity observations. A
            # later occupant or rename must not label an earlier player's shot.
            shot['name']=associations.get(key,{}).get('name') or 'unknown';shot['source_session_file']=str(canonical)
            all_shots.append(shot)
    splits={focus:partition(s['session'] for s in overview if focus in s['opponents']) for focus in ['maxpro','night1717']}
    for s in overview:
        for focus,info in s['opponents'].items():info['partition']=splits[focus][s['session']]
    for shot in all_shots:
        focus=next((f for f in splits if f in shot['name'].casefold()),None)
        shot['partition']=splits[focus].get(shot['session'],'insufficient-sessions') if focus else 'generalization'
    (out/'forecast-shots.jsonl').write_text(''.join(json.dumps(s,separators=(',',':'))+'\n' for s in all_shots),encoding='utf-8')
    report={'session_count':len(overview),'duplicate_session_entries':duplicates,'conflicting_session_entries':conflicts,
        'sessions':overview,'forecast_cases':len(all_shots),'partitions':splits,
        'limits':['Version/setting cohorts are separate; aggregate outcomes are descriptive.',
            'Bracketing positions are reconstructed from client observations, not server acknowledgements.',
            'Missing historical head geometry and ambiguous event associations remain unknown.',
            'Session/slot labels cannot prove cross-session player identity. No policy is selected by name.']}
    (out/'engagements.json').write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
    return report

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('logs',nargs='*',type=Path)
    parser.add_argument('--output',type=Path,default=ROOT/'build/review/r12-10/dataset');args=parser.parse_args()
    report=build(args.logs or list((ROOT/'Release').glob('Compitator_Ware_Log*.txt')),args.output)
    print(json.dumps({k:report[k] for k in ['session_count','duplicate_session_entries','forecast_cases','partitions']},indent=2))
if __name__=='__main__':main()
