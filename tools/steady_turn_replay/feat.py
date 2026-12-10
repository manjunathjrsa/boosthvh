import os
import sys,math,statistics,glob
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from rec_replay import load
def wrap(a): return (a+math.pi)%(2*math.pi)-math.pi
def head(a,b): return math.atan2(b[3][1]-a[3][1],b[3][0]-a[3][0])
def rows(files,who):
    R=[]
    for fi,fn in enumerate(files):
        ups,shots,_=load(fn,who)
        for s in shots:
            if who and s['owner']!=who: continue
            h=ups[s['slot']]
            known=[u for u in h if u[1]<=s['real']+1e-4]
            upto=[u for u in h if u[0]<=s['server']+1e-4]; after=[u for u in h if u[0]>s['server']+1e-4]
            if len(known)<8 or not upto or not after: continue
            t=upto[-1]; c=known[-1]; b=known[-2]; a=known[-3]; z=known[-4]; y=known[-5]
            if s['real']-c[1]>0.3 or not(y[0]<z[0]<a[0]<b[0]<c[0]) or c[0]-y[0]>0.8: continue
            sp=math.hypot(c[3][0]-b[3][0],c[3][1]-b[3][1])/(c[0]-b[0])
            if sp<300: continue
            live=math.hypot(s['feet'][0]-t[3][0],s['feet'][1]-t[3][1])
            if live>500: continue
            t1=wrap(head(b,c)-head(a,b))/((c[0]-a[0])/2); t0=wrap(head(z,a)-head(y,z))/((a[0]-y[0])/2)
            t0b=wrap(head(a,b)-head(z,a))/((b[0]-z[0])/2)
            gaps=[known[i+1][0]-known[i][0] for i in range(len(known)-6,len(known)-1)]
            R.append(dict(file=fi,live=live,lead=s['server']-c[0],turn=abs(math.degrees(t1)),dturn=abs(math.degrees(t1-t0b)),jerk2=abs(math.degrees(t1-t0)),
                speed=sp,ground=c[4],ticks=c[2],gapvar=(max(gaps)-min(gaps))*100,phase=((s['server']-c[0])%statistics.median(gaps))/statistics.median(gaps),
                dist=0))
    return R
def show(R,key,edges,lim=8):
    print(' %s:'%key)
    for lo,hi in zip(edges,edges[1:]):
        p=[r for r in R if lo<=r[key]<hi]
        if len(p)>=8: print('   %7.2f-%-7.2f n=%4d within%d %5.1f%%  within4 %5.1f%%'%(lo,hi,len(p),lim,100*sum(r['live']<=lim for r in p)/len(p),100*sum(r['live']<=4 for r in p)/len(p)))
if __name__=='__main__':
    who=sys.argv[1] if sys.argv[1]!='-' else None
    R=rows(sys.argv[2:],who); print('n',len(R),'within8 %.1f%%'%(100*sum(r['live']<=8 for r in R)/len(R)))
    show(R,'lead',[0,.1,.15,.2,.25,.3,.4,1])
    show(R,'turn',[0,20,50,100,150,200,300,2000])
    show(R,'dturn',[0,10,25,50,100,200,5000])
    show(R,'jerk2',[0,10,25,50,100,200,5000])
    show(R,'speed',[300,800,1000,1200,1270,1300,5000])
    show(R,'ground',[0,1,2])
    show(R,'ticks',[0,3,5,7,9,13,30])
    show(R,'gapvar',[0,1,3,6,10,100])
