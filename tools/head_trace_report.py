"""Replay captured client OBB rays; never label them authoritative server poses."""
import argparse
from collections import defaultdict
import json
import math
from pathlib import Path

if __package__:
    from .diagnostic_geometry import validate_bone_matrix
else:
    from diagnostic_geometry import validate_bone_matrix

def key(row):return tuple(row[k] for k in ['run','session','serial','target','epoch','revision'])
def first_hit(ray,boxes):
    if not math.isfinite(ray['range']) or ray['range']<=0:raise ValueError('invalid range')
    if len(ray['eye'])!=3 or len(ray['ray'])!=3 or not .999<=sum(v*v for v in ray['ray'])<=1.001:raise ValueError('invalid ray')
    nearest=None
    for box in boxes:
        if len(box['min'])!=3 or len(box['max'])!=3:raise ValueError('invalid box shape')
        validate_bone_matrix(box['matrix'])
        if not all(math.isfinite(v) for v in [*box['min'],*box['max'],*ray['eye'],*ray['ray'],ray['range']]):raise ValueError('nonfinite')
        enter,leave=0.,ray['range'];hit=True;m=box['matrix']
        for axis in range(3):
            if box['min'][axis]>=box['max'][axis]:raise ValueError('collapsed box')
            p=sum(m[w*4+axis]*(ray['eye'][w]-m[w*4+3]) for w in range(3))
            d=sum(m[w*4+axis]*ray['ray'][w] for w in range(3))
            if abs(d)<1e-7:
                if not box['min'][axis]<=p<=box['max'][axis]:hit=False
            else:
                a,b=sorted(((box['min'][axis]-p)/d,(box['max'][axis]-p)/d));enter=max(enter,a);leave=min(leave,b)
                if enter>leave:hit=False
        if hit and (nearest is None or enter<nearest['distance']):nearest={'group':box['group'],'distance':enter}
    return nearest

def read(text):
    boxes=defaultdict(dict);rays=[];invalid=0
    for line in text.splitlines():
        marker=next((m for m in ['HEAD BOX JSON -> ','HEAD RAY JSON -> '] if m in line),None)
        if not marker:continue
        try:
            row=json.loads(line.split(marker,1)[1]);identity=key(row)
            if row.get('version')!=2:raise ValueError('version')
            if marker.startswith('HEAD BOX'):boxes[identity][row['box']]=row
            else:rays.append(row)
        except (ValueError,KeyError,TypeError):invalid+=1
    results=[];incomplete=0
    for ray in rays:
        try:
            captured=boxes[key(ray)]
            if ray['boxes']<1 or ray['boxes']>64 or set(captured)!=set(range(ray['boxes'])):
                incomplete+=1;continue
            hit=first_hit(ray,[captured[i] for i in range(ray['boxes'])])
            results.append({'identity':key(ray),'first_hit':hit,'provenance':ray['provenance']})
        except (KeyError,ValueError,TypeError):invalid+=1
    return {'captured_rays':len(rays),'replayed':len(results),'incomplete':incomplete,'invalid':invalid,'results':results,
        'limits':['These are the selected client-resolved record boxes, not authoritative remote hitboxes.',
            'World obstruction and weapon penetration are not inferred from OBB geometry alone.']}

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('log',type=Path);parser.add_argument('--output',type=Path,required=True);args=parser.parse_args()
    raw=args.log.read_bytes();text=raw.decode('utf-16' if raw[:2] in (b'\xff\xfe',b'\xfe\xff') else 'utf-8-sig',errors='replace')
    report=read(text);args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps({k:v for k,v in report.items() if k!='results'},indent=2))
if __name__=='__main__':main()
