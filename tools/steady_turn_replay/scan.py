import os
import sys,pickle,collections
D=os.path.dirname(os.path.abspath(__file__))+'/'
def prep(who):
    C=pickle.load(open(D+'cases_%s.pkl'%who,'rb'))
    T=collections.defaultdict(list)
    for c in C: T[(c['file'],c['slot'])].append(c)
    for k in T: T[k].sort(key=lambda c:c['real']+c['r'])
    return T
def sim(T,rule,lim=4,parity=None):
    shots=hits=0; dur=0.0
    for key,seq in T.items():
        if parity is not None and key[0]%2!=parity: continue
        ready=-1e9; ammo=30; want=None; prev=None
        for m in seq:
            t=m['real']+m['r']
            if prev is not None and t-prev>0.5: want=None; ready=min(ready,t)
            if prev is not None: dur+=min(t-prev,0.1)
            prev=t
            if t<ready: continue
            if want is None: want=t
            if rule(m,t-want):
                shots+=1; hits+=m['rhythm']<=lim; ready=t+0.1; ammo-=1; want=None
                if ammo==0: ready=t+2.5; ammo=30
    return shots,hits,dur
TA=prep('amd'); TL=prep('all')
b={}
for nm,T in (('amd',TA),('all',TL)):
    s,h,d=sim(T,lambda m,w:True); b[nm]=(h/s,h/d)
print('baseline amd %.1f%% %.3f/s | all %.1f%% %.3f/s'%(100*b['amd'][0],b['amd'][1],100*b['all'][0],b['all'][1]))
rules={}
for th in (8,10,12,15,18,23):
    for W in (0.3,0.6,1.0,99):
        rules['dturn<%d W%.1f'%(th,W)]=(lambda th,W:lambda m,w:m['dturn']<th or w>=W)(th,W)
for base in (5,8,10):
    for slope in (20,40,80,160):
        rules['relax %d+%d*wait'%(base,slope)]=(lambda base,slope:lambda m,w:m['dturn']<base+slope*w)(base,slope)
for base in (8,10,15):
    rules['dturn<%d|gap0&dturn<%d W1'%(base,base*2)]=(lambda base:lambda m,w:m['dturn']<base or (m['gapvar']==0 and m['dturn']<2*base) or w>=1.0)(base)
res=[]
for name,r in rules.items():
    out=[]
    for nm,T in (('amd',TA),('all',TL)):
        s,h,d=sim(T,r); s0,h0,_=sim(T,r,4,0); s1,h1,_=sim(T,r,4,1)
        out.append((h/s/b[nm][0],h/d/b[nm][1],100*h0/max(1,s0),100*h1/max(1,s1),100*h/s))
    res.append((name,out))
for name,out in res:
    print('%-28s amd: shot %.2fx (%.1f%%; halves %.1f/%.1f) time %.2fx | all: shot %.2fx (%.1f%%; halves %.1f/%.1f) time %.2fx'%(name,out[0][0],out[0][4],out[0][2],out[0][3],out[0][1],out[1][0],out[1][4],out[1][2],out[1][3],out[1][1]))
