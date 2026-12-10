import re,sys,math,collections,bisect
UPD=re.compile(r'PATH UPDATE -> #(\d+) \| seq \d+ \| sim ([\d.]+) \| real ([\d.]+) \| ticks (\d+) \| pos (\S+) (\S+) (\S+) \| ground (\d)')
SHOT=re.compile(r'PATH SHOT   -> #(\d+) \| serial (\d+) \| server ([\d.]+) \| real ([\d.]+) \|.*?latency ([\d.]+).*?feet (\S+) (\S+) (\S+) \| lead ([\d.]+)')
NAME=re.compile(r'(?:MY SHOT|SHOT AT ME|HURT BY|KILLED BY)\s+-> (\S.*?) \(#(\d+)\)')
def d3(a,b): return math.dist(a,b)
def d2(a,b): return math.hypot(a[0]-b[0],a[1]-b[1])
def load(fn,who):
    ups=collections.defaultdict(list); shots=[]; owner={}  # slot -> name (latest)
    myshot=[]
    for ln,line in enumerate(open(fn,encoding='utf-8',errors='replace')):
        if 'PATH UPDATE ->' in line:
            m=UPD.search(line)
            if m: ups[m.group(1)].append((float(m.group(2)),float(m.group(3)),int(m.group(4)),(float(m.group(5)),float(m.group(6)),float(m.group(7))),int(m.group(8))))
        elif 'PATH SHOT   ->' in line:
            m=SHOT.search(line)
            if m: shots.append(dict(slot=m.group(1),serial=int(m.group(2)),server=float(m.group(3)),real=float(m.group(4)),lat=float(m.group(5)),feet=(float(m.group(6)),float(m.group(7)),float(m.group(8))),lead=float(m.group(9)),owner=owner.get(m.group(1)),ln=ln))
        else:
            m=NAME.search(line)
            if m: owner[m.group(2)]=m.group(1)
            if 'MY SHOT' in line and m: myshot.append((ln,m.group(1),line))
    # owner at shot time is latest name seen before; also fix with next name seen after (for first shots)
    return ups,shots,myshot
def analyse(files,who,thr=64.0):
    out=[]
    for fi,fn in enumerate(files):
        ups,shots,myshot=load(fn,who)
        # attach following MY SHOT line (result) to each PATH SHOT by order: next MY SHOT after ln with same name
        for s in shots:
            nm=s['owner']
            if who and nm!=who: continue
            h=ups[s['slot']]
            known=[u for u in h if u[1]<=s['real']+1e-4]
            if len(known)<4: continue
            c=known[-1]; b=known[-2]
            if s['real']-c[1]>0.5: continue
            upto=[u for u in h if u[0]<=s['server']+1e-4]
            after=[u for u in h if u[0]>s['server']+1e-4]
            if not upto or not after: continue
            truth=upto[-1]
            if truth[0]<c[0]-1e-4: continue
            chain=[u for u in h if c[0]-1e-4<=u[0]<=s['server']+1e-4]
            hops=[d3(chain[i][3],chain[i+1][3]) for i in range(len(chain)-1)]
            restored=all(x<=thr for x in hops)
            rec_err=0.0 if restored else d2(c[3],truth[3])
            live=d2(s['feet'],truth[3])
            last_moved=d3(b[3],c[3])
            recent=[d3(known[i][3],known[i+1][3]) for i in range(len(known)-5,len(known)-1)]
            speed=d2(b[3],c[3])/max(1e-3,c[0]-b[0])
            out.append(dict(file=fi,restored=restored,rec=rec_err,live=live,last=last_moved,maxrec=max(recent),ticks=c[2],speed=speed,
                            age=s['server']-c[0],nhops=len(hops),ground=c[4],slot=s['slot']))
    return out
if __name__=='__main__':
    who=sys.argv[1] if sys.argv[1]!='-' else None
    rows=analyse(sys.argv[2:],who)
    print('shots',len(rows))
    fast=[r for r in rows if r['speed']>=300]
    print('fast',len(fast))
    def rate(rs,k,lim): return 100*sum(r[k]<=lim for r in rs)/max(1,len(rs))
    print('restored if record shot: %.1f%%'%(100*sum(r['restored'] for r in fast)/max(1,len(fast))))
    for lim in (4,8,16):
        print(' within %d: record %.1f%%  extrap(live) %.1f%%'%(lim,rate(fast,'rec',lim),rate(fast,'live',lim)))
    print('by last packet moved:')
    for lo,hi in ((0,40),(40,48),(48,52),(52,56),(56,60),(60,64),(64,999)):
        p=[r for r in fast if lo<=r['last']<hi]
        if p: print(' %3d-%3d n=%4d restored %5.1f%% | within8 rec %5.1f live %5.1f'%(lo,hi,len(p),100*sum(r['restored'] for r in p)/len(p),rate(p,'rec',8),rate(p,'live',8)))
    print('by max of last 4 hops:')
    for lo,hi in ((0,48),(48,56),(56,60),(60,64),(64,999)):
        p=[r for r in fast if lo<=r['maxrec']<hi]
        if p: print(' %3d-%3d n=%4d restored %5.1f%% | within8 rec %5.1f live %5.1f'%(lo,hi,len(p),100*sum(r['restored'] for r in p)/len(p),rate(p,'rec',8),rate(p,'live',8)))
