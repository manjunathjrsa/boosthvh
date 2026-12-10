import os
import sys,math,statistics,random
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from rec_replay import load
TICK=0.01
def wrap(a): return (a+math.pi)%(2*math.pi)-math.pi
def hd(a,b): return math.atan2(b[3][1]-a[3][1],b[3][0]-a[3][0])
def arc(c,speed,heading,turn,t):
    if abs(turn)<1e-3: return c[3][0]+speed*math.cos(heading)*t, c[3][1]+speed*math.sin(heading)*t
    return (c[3][0]+speed/turn*(math.sin(heading+turn*t)-math.sin(heading)), c[3][1]-speed/turn*(math.cos(heading+turn*t)-math.cos(heading)))
def gticks(h,i): return round((h[i][0]-h[i-1][0])/TICK)
def predict_gaps(gs, n):
    """pattern schedule: try period p=1..4 matching the last 2p gaps exactly, else median"""
    for p in (1,2,3,4):
        if len(gs)>=2*p and gs[-p:]==gs[-2*p:-p]:
            cyc=gs[-p:]; return [cyc[k%p] for k in range(n)]
    m=statistics.median(gs[-5:]); return [m]*n
def predict_gaps_tol(gs,n):
    for p in (1,2,3,4):
        if len(gs)>=3*p and gs[-p:]==gs[-2*p:-p]==gs[-3*p:-2*p]:
            cyc=gs[-p:]; return [cyc[k%p] for k in range(n)]
    for p in (1,2,3):
        if len(gs)>=2*p and gs[-p:]==gs[-2*p:-p]:
            cyc=gs[-p:]; return [cyc[k%p] for k in range(n)]
    m=statistics.median(gs[-5:]); return [m]*n
def cases(files,who,offsets):
    out=[]
    for fi,fn in enumerate(files):
        ups,shots,_=load(fn,who)
        if who: slots={s['slot'] for s in shots if s['owner']==who}
        else: slots=set(ups.keys())
        # delivery delay D from shots: lead - (real - c.real)
        Ds=[]
        for s in shots:
            h=ups[s['slot']]; kn=[u for u in h if u[1]<=s['real']+1e-4]
            if kn and 0<s['server']-kn[-1][0]<0.5 and 0<=s['real']-kn[-1][1]<0.3: Ds.append((s['server']-kn[-1][0])-(s['real']-kn[-1][1]))
        if len(Ds)<10: continue
        D=statistics.median(Ds); print('file',fi,'D %.3f'%D)
        for sl in slots:
            h=ups[sl]
            for i in range(8,len(h)-6):
                c,b,a=h[i],h[i-1],h[i-2]
                if not(h[i-7][0]<a[0]<b[0]<c[0]) or c[0]-h[i-7][0]>1.0: continue
                gap_next=h[i+1][1]-c[1]
                sp=math.hypot(c[3][0]-b[3][0],c[3][1]-b[3][1])/(c[0]-b[0])
                if sp<300: continue
                h1=hd(a,b);h2=hd(b,c); turn=wrap(h2-h1)/((c[0]-a[0])/2); heading=h2+turn*(c[0]-b[0])/2
                gs=[gticks(h,k) for k in range(i-6,i+1)]
                t1=turn; hz=h[i-3]; t0=wrap(hd(hz,a)-hd(h[i-4],hz))/((a[0]-h[i-4][0])/2)
                feats=dict(dturn=abs(math.degrees(wrap(h2-h1)/((c[0]-a[0])/2)-wrap(h1-hd(hz,a))/((b[0]-hz[0])/2))),gapvar=max(gs[-5:])-min(gs[-5:]),turn=abs(math.degrees(turn)),speed=sp)
                for r in offsets:
                    if r>gap_next: continue   # a newer packet would have arrived
                    S=c[0]+D+r
                    upto=[u for u in h[i:i+12] if u[0]<=S+1e-4]
                    if not upto or len(upto)>=12 or i+len(upto)>=len(h): continue
                    truth=upto[-1]
                    if h[i+len(upto)][0]-truth[0]>0.3: continue
                    tt=truth[0]-c[0]
                    g=statistics.median([x*TICK for x in gs[-5:]])
                    tr=math.floor((S-c[0])/g+1e-3)*g if g>0 else S-c[0]
                    def sch(fn_):
                        pg=fn_(gs,12); t=0
                        for x in pg:
                            if t+x*TICK>S-c[0]+1e-4: break
                            t+=x*TICK
                        return t
                    tp=sch(predict_gaps); tp2=sch(predict_gaps_tol)
                    e=lambda t:math.hypot(arc(c,sp,heading,turn,t)[0]-truth[3][0],arc(c,sp,heading,turn,t)[1]-truth[3][1])
                    t0v=wrap(h1-hd(hz,a))/((b[0]-hz[0])/2)
                    def em(tu,t):
                        hh=h2+tu*(c[0]-b[0])/2; q=arc(c,sp,hh,tu,t); return math.hypot(q[0]-truth[3][0],q[1]-truth[3][1])
                    extra=dict(m_avg=em((turn+t0v)/2,tr),m_trend=em(turn+(turn-t0v)*0.5,tr),m_trend1=em(turn+(turn-t0v),tr),m_straight=em(0.0,tr),m_half=em(turn*0.5,tr),m_avg3=em((turn+t0v+wrap(hd(hz,a)-hd(h[i-4],hz))/((a[0]-h[i-4][0])/2))/3,tr))
                    out.append(dict(**extra,tt=tt,tr=tr,tp=tp,L=S-c[0],g=g,gs=tuple(gs),file=fi,slot=sl,i=i,r=r,real=c[1],rhythm=e(tr),pattern=e(tp),pattern2=e(tp2),true=e(tt),tim_r=abs(tr-tt)<1e-4,tim_p=abs(tp-tt)<1e-4,tim_p2=abs(tp2-tt)<1e-4,**feats))
    return out
def rep(C,keys=('rhythm','pattern','pattern2','true')):
    n=len(C)
    if not n: return 'n=0'
    s='n=%d '%n
    for lim in (4,8,16): s+=' | w%d '%lim+' '.join('%s %.1f'%(k[:4],100*sum(c[k]<=lim for c in C)/n) for k in keys)
    s+=' | timing exact: rhythm %.1f pattern %.1f pattern2 %.1f'%(100*sum(c['tim_r'] for c in C)/n,100*sum(c['tim_p'] for c in C)/n,100*sum(c['tim_p2'] for c in C)/n)
    return s
if __name__=='__main__':
    who=sys.argv[1] if sys.argv[1]!='-' else None
    C=cases(sys.argv[2:],who,[0.0,0.02,0.04,0.06,0.08])
    print('ALL',rep(C))
    for par in (0,1): print('half',par,rep([c for c in C if c['file']%2==par]))
