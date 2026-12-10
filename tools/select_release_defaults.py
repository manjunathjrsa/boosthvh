"""Select defaults from qualifying evidence; missing/failed gates retain baseline."""
import argparse
import json
from pathlib import Path
import re

ROOT=Path(__file__).resolve().parents[1]
def select(forecast,server,comparison):
    modes={'Prediction_Model_Mode':0,'AA_Model_Prefix_Mode':0,'AA_Adaptation_Mode':0}
    reasons=[]
    if forecast.get('kind')=='full-native-shot-comparison' and forecast.get('baseline')=='r12.9.9' and forecast.get('all_gates_passed'):
        modes['Prediction_Model_Mode']=2
    else:reasons.append('Forecast control did not qualify: full native shot comparison and all forecast/cadence gates are required.')
    if server.get('status')=='complete' and server.get('authoritative_fixtures',0)>=32 and comparison.get('kind')=='server-reference-policy-comparison':
        if comparison.get('prefix_all_gates_passed'):modes['AA_Model_Prefix_Mode']=2
        if comparison.get('hybrid_all_gates_passed'):modes['AA_Adaptation_Mode']=2
    if not modes['AA_Model_Prefix_Mode']:reasons.append('Prefix control retains the baseline: no passing authoritative head-contact comparison.')
    if not modes['AA_Adaptation_Mode']:reasons.append('Shared AA selected: hybrid has no passing authoritative/held-out non-regression comparison.')
    return {'modes':modes,'reasons':reasons,'awaiting_confirmation':False}

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--apply',action='store_true');args=parser.parse_args()
    def read(path):return json.loads(path.read_text(encoding='utf-8')) if path.exists() else {}
    out=ROOT/'build/review/r12-10';out.mkdir(parents=True,exist_ok=True)
    result=select(read(out/'forecast-evaluation.json'),read(ROOT/'build/offline-v34/report.json'),read(out/'server-policy-comparison.json'))
    if args.apply:
        source=ROOT/'src/core/Extended_Interface.hpp';text=source.read_text(encoding='utf-8')
        for key,value in result['modes'].items():
            pattern=r'(Create_Interface\(Pointer_Name\(Interface_'+re.escape(key)+r'\),\s*\(char\*\)")[012](", nullptr\);)'
            text,n=re.subn(pattern,lambda m:m[1]+str(value)+m[2],text)
            if n!=1:raise RuntimeError('missing or duplicate registration: '+key)
        source.write_text(text,encoding='utf-8')
        profile=ROOT/'Release/Profiles/default.ini';text=profile.read_text(encoding='utf-8-sig');lines=text.splitlines();done=set();updated=[];inside=False
        for line in lines:
            if line.startswith('['):
                if inside:
                    updated.extend(f'{k}={v}' for k,v in result['modes'].items() if k not in done)
                inside=line=='[Settings]'
            key=line.split('=',1)[0]
            if inside and key in result['modes']:line=f'{key}={result["modes"][key]}';done.add(key)
            updated.append(line)
        if inside:updated.extend(f'{k}={v}' for k,v in result['modes'].items() if k not in done)
        profile.write_text('\n'.join(updated)+'\n',encoding='ascii')
    (out/'release-selection.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
