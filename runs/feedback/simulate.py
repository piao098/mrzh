from pathlib import Path
import csv,subprocess,numpy as np,json
p=Path('G:/code base/mod creater/mrzh/runs/trace/2026-12-31-20-03-06.817154_7160')
with (p/'frames.csv').open() as f: rows=[r for r in csv.DictReader(f) if 70573<=int(r['frame'])<=91174]
with (p/'moves.csv').open() as f:m={(r['frame'],r['sequence']):r for r in csv.DictReader(f) if r['status']=='sent'}
lines=['0.60 1.80 0.65']; actual=[]; active=[]; errors=[]
for r in rows:
    k=(r['frame'],r['sequence']); mv=m.get(k)
    active.append(bool(int(r['aim']) and int(r['armed']) and int(r['detections']) and int(r['sequence'])))
    errors.append([float(r['error_x'] or 0),float(r['error_y'] or 0)]);actual.append([float(mv['sent_x']) if mv else 0,float(mv['sent_y']) if mv else 0])
    lines.append(f"{int(active[-1])} 0 {r['ready_ms']} {mv['send_ms'] if mv else 0} {r['dt_ms']} {r['error_x'] or 0} {r['error_y'] or 0}")
cmd=np.array([[float(v) for v in l.split()] for l in subprocess.check_output(['build_feedback/motion_replay.exe'],input=('\n'.join(lines)+'\n').encode(),cwd='G:/code base/mod creater/mrzh-feedback').decode().splitlines()])
e=np.array(errors);u=np.array(actual);active=np.array(active);n=len(e);L=6;valid=active[:-1]&active[1:];valid &= np.linalg.norm(e[1:]-e[:-1],axis=1)<90
h=np.zeros((2,L));D=np.zeros((n-1,2))
for axis in range(2):
 H=np.array([[u[t-l,axis] if t-l>=0 else 0 for l in range(1,L+1)] for t in range(n-1)])
 k=valid & (np.sum(np.abs(H),axis=1)>0);coef=np.linalg.lstsq(np.c_[np.ones(k.sum()),H[k]],(e[1:,axis]-e[:-1,axis])[k],rcond=None)[0];h[axis]= -coef[1:];D[:,axis]=e[1:,axis]-e[:-1,axis]+H@h[axis];print('axis',axis,'h',np.round(h[axis],4),'fit',round(coef[0],3),'n',k.sum())
labels=['old','tuned','feedback'];metrics={}
for mode,idx in enumerate((2,6,10)):
 ep=np.zeros_like(e);up=np.zeros_like(u);reversals=overshoots=0;abses=[]
 for t in range(n):
  if t==0 or not active[t] or not active[t-1]:ep[t]=e[t];up[t]=0;continue
  ep[t]=ep[t-1]+D[t-1]-sum(h[:,l-1]*up[t-l] for l in range(1,L+1) if t-l>=0);up[t]=cmd[t,idx:idx+2];abses.append(np.abs(ep[t]))
  reversals+=int(np.any(up[t]*up[t-1]<0));overshoots+=int(np.any(ep[t]*ep[t-1]<0))
 aa=np.array(abses);metrics[labels[mode]]={'n':len(aa),'mae':np.round(aa.mean(0),3).tolist(),'p95':np.round(np.percentile(aa,95,axis=0),3).tolist(),'over_20':int((aa>20).any(1).sum()),'reversals':reversals,'state_overshoots':overshoots}
out={'h':h.tolist(),'metrics':metrics};print(json.dumps(out,indent=2));Path('runs/feedback/plant_sim.json').write_text(json.dumps(out,indent=2))
