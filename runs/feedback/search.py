import csv,numpy as np,itertools,json
from pathlib import Path
p=Path('G:/code base/mod creater/mrzh/runs/trace/2026-12-31-20-03-06.817154_7160')
with (p/'frames.csv').open() as f: rows=[r for r in csv.DictReader(f) if 70573<=int(r['frame'])<=91174]
with (p/'moves.csv').open() as f:m={(r['frame'],r['sequence']):r for r in csv.DictReader(f) if r['status']=='sent'}
rows=rows[:6000]
e=np.array([[float(r['error_x'] or 0),float(r['error_y'] or 0)] for r in rows]);active=np.array([int(r['aim']) and int(r['armed']) and int(r['detections']) and int(r['sequence']) for r in rows],bool);tm=np.array([float(r['ready_ms']) for r in rows]); dt=np.array([max(.001,float(r['dt_ms'])/1000) for r in rows])
u=np.array([[float(m.get((r['frame'],r['sequence']),{}).get('sent_x',0)),float(m.get((r['frame'],r['sequence']),{}).get('sent_y',0))] for r in rows]);n=len(e);L=6;valid=active[:-1]&active[1:] & (np.linalg.norm(e[1:]-e[:-1],axis=1)<90);h=np.zeros((2,L));D=np.zeros((n-1,2))
for axis in range(2):
 H=np.array([[u[t-l,axis] if t-l>=0 else 0 for l in range(1,L+1)] for t in range(n-1)]);k=valid&(np.abs(H).sum(1)>0);coef=np.linalg.lstsq(np.c_[np.ones(k.sum()),H[k]],(e[1:,axis]-e[:-1,axis])[k],rcond=None)[0];h[axis]=-coef[1:];D[:,axis]=e[1:,axis]-e[:-1,axis]+H@h[axis]
def cmdcurve(err,sens,boost):
 progress=1-sens;t=progress+.2;factor=t*t*t
 out=[]
 for z in err:
  raw=z*factor;out.append(np.copysign(max(abs(raw),min(abs(z),2)),z) if z else 0)
 return np.array(out)
def sim(sens,boost,smooth,gx,gy,full,fade):
 filtered=np.zeros(2);rem=np.zeros(2);direction=np.zeros(2);hist=[];up=np.zeros((n,2));ep=np.zeros_like(e);abses=[];revs=overs=0
 for t in range(n):
  if t==0 or not active[t] or not active[t-1]:ep[t]=e[t];filtered[:]=0;rem[:]=0;direction[:]=0;hist=[];continue
  ep[t]=ep[t-1]+D[t-1]-sum(h[:,l-1]*up[t-l] for l in range(1,L+1) if t-l>=0)
  unseen=np.zeros(2)
  for ts,d in reversed(hist):
   age=tm[t]-ts
   if age>=full+fade:break
   frac=max(0,min(1,(full+fade-age)/fade))
   unseen += d*np.array([gx,gy])*frac
  residual=ep[t]-np.clip(unseen,np.minimum(0,ep[t]),np.maximum(0,ep[t]))
  raw=cmdcurve(residual,sens,boost)
  frames=min(4,max(0,60*dt[t]));
  for a in range(2):
   err=residual[a];direc=int(err>0)-int(err<0)
   if abs(err)<=.5: filtered[a]=rem[a]=0;direction[a]=0; val=0
   else:
    if direc!=direction[a]:filtered[a]=rem[a]=0;direction[a]=direc
    speed=max(0,min(raw[a]*direc,abs(err)))
    if filtered[a]==0 or speed==0 or smooth>=1: filtered[a]=speed
    else: filtered[a]+=(1-(1-smooth)**frames)*(speed-filtered[a])
    jl=0;adjusted=filtered[a];ratio=min(1.0,max(0.0,adjusted/abs(err)));delta=adjusted if frames==1 else abs(err)*(1-(1-ratio)**frames)
    desired=min(abs(err)+.5,max(1,150*frames),delta+rem[a]);val=int(desired);rem[a]=desired-val;val*=direc
   up[t,a]=val
   distance=min(abs(residual[a])/160,1.0)
   gain=1+(boost-1)*distance*distance*(3-2*distance)
   up[t,a]=np.clip(round(up[t,a]*gain),-600,600)
  if np.any(up[t]*up[t-1]<0):revs+=1
  if np.any(ep[t]*ep[t-1]<0):overs+=1
  if np.any(up[t]):hist.append((tm[t],up[t].copy()))
  abses.append(abs(ep[t]))
 aa=np.array(abses);return dict(mae=aa.mean(0),p95=np.percentile(aa,95,0),over20=int((aa>20).any(1).sum()),reversals=revs,overs=overs,cmdp95=np.percentile(abs(up[active]),95,0),cm=abs(up[active]).mean(0))
base=sim(.8,9.9,.4,0,0,0,24);print('base',base)
best=[]
for sens,boost,smooth,gx,gy,full,fade in itertools.product([.55,.65,.75],[1.4,1.8,2.4],[.55,.7],[.35,.5,.65],[.35,.5,.65],[30,40],[20,28]):
 r=sim(sens,boost,smooth,gx,gy,full,fade);score=r['mae'].mean()+0.015*r['over20']+0.1*r['reversals']
 best.append((score,sens,boost,smooth,gx,gy,full,fade,r))
for b in sorted(best)[:12]:print(round(b[0],2),b[1:8],{k:np.round(v,2).tolist() if hasattr(v,'tolist') else v for k,v in b[8].items()})
Path('runs/feedback/search.json').write_text(json.dumps([{**{'score':float(b[0]),'params':b[1:8]},**{k:(v.tolist() if hasattr(v,'tolist') else v) for k,v in b[8].items()}} for b in sorted(best)[:30]],indent=2))
