"""v7.6.33: extract graded forecast shots from PATH lines for tests/arrival_replay.cpp.

One row per PATH SHOT whose truth is known (a later update of his past the shot's server time): session, target,
age (ticks since his update reached me), elapsed ticks (shot server time - his update's simulation time), the
true packet count (his accepted updates with simulation time in (update, shot]), the lead, the fire real time and
his last 32 group lengths. Sessions are deduplicated by header; v7.6.1 sessions are left out.

    python -I tests/arrival_replay_extract.py OUT.txt LOG [LOG ...]
"""
import sys,re,collections
from pathlib import Path
UPDATE = re.compile(r"PATH UPDATE -> #(\d+) \| seq (\d+) \| sim ([\d.-]+) \| real ([\d.-]+) \| ticks (\d+)")
SHOT = re.compile(r"PATH SHOT   -> #(\d+) \| serial (\d+) \| server ([\d.-]+) \| real ([\d.-]+) \| interval ([\d.]+).*lead ([\d.-]+) \| mode (\d) \| chance ([\d.-]+)")
SESSION = re.compile(r"=== Session (\S+ \S+)")
out=open(sys.argv[1],'w'); seen=set(); n=0
for f in sys.argv[2:]:
    sessions=[]; cur=None
    for l in Path(f).read_text(encoding='utf-8',errors='replace').splitlines():
        m=SESSION.search(l)
        if m: cur={'name':m[1],'ups':collections.defaultdict(list),'shots':[],'ver':None}; sessions.append(cur); continue
        if cur is None: continue
        if cur['ver'] is None:
            v=re.search(r'COMPITATOR (v[\d.]+)',l)
            if v: cur['ver']=v[1]
        if 'PATH RESET' in l:
            t=int(re.search(r'#(\d+)',l)[1]); cur['ups'][t].append(None); continue
        m=UPDATE.search(l)
        if m: cur['ups'][int(m[1])].append((float(m[4]),float(m[3]),int(m[2]),int(m[5]))); continue
        m=SHOT.search(l)
        if m: cur['shots'].append((int(m[1]),float(m[3]),float(m[4]),float(m[5]),float(m[6])))
    for s in sessions:
        if s['name'] in seen or s['ver']=='v7.6.1': continue
        seen.add(s['name'])
        for t,server,real,iv,lead in s['shots']:
            seq=s['ups'][t]
            # last life segment before the shot
            known=[]; later=[]
            for u in seq:
                if u is None:
                    if not later: known=[]
                    continue
                (known if u[0]<=real+1e-4 else later).append(u)
            if len(known)<9: continue
            s0=known[-1][1]
            fut=[u for u in later if u[1]>s0]
            if not fut or max(u[1] for u in fut)<=server: continue
            K=sum(1 for u in fut if u[1]<=server+0.0005)
            groups=[]
            for a,b in zip(known,known[1:]):
                tk=round((b[1]-a[1])/iv)
                if b[1]>a[1] and 0<tk<=24: groups.append(tk)
            if len(groups)<8: continue
            age=(real-known[-1][0])/iv; el=round((server-s0)/iv)
            out.write(f"{s['name'].replace(' ','_')} {t} {age:.3f} {el} {K} {lead:.3f} {real:.4f} {len(groups)} {' '.join(map(str,groups[-32:]))}\n"); n+=1
print('rows',n)
