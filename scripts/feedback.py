from pathlib import Path
import csv, numpy as np

def load(folder, end_frame=None):
    with (folder/'moves.csv').open() as f:
        sent={(r['frame'],r['sequence']):r for r in csv.DictReader(f) if r['status']=='sent'}
    data=[]
    with (folder/'frames.csv').open() as f:
        for r in csv.DictReader(f):
            if end_frame is not None and int(r['frame'])>end_frame: break
            m=sent.get((r['frame'],r['sequence']),{})
            data.append([float(r[k] or 'nan') for k in ('frame','ready_ms','decision_ms','dt_ms','error_x','error_y','aim','armed','detections','red_x','blue_x','path','sensitivity','smoothing','boost','y_scale','cap','jitter')]+[float(m.get(k,0)) for k in ('sent_x','sent_y','send_ms')]+[float(r['accumulated'])])
    return np.array(data)

def fit(a):
    models=[]
    gap=a[:,10]-a[:,9];good=(a[:,8]==1)&np.isfinite(gap)&(a[:,6]==1)
    t=np.nonzero(good[1:] & good[:-1] & (abs(np.diff(gap))<=8))[0]+1
    t=t[t>14];ix=t[:,None]-np.arange(1,15)
    age=a[t,1,None]-a[ix,20];step=a[t,1,None]-a[t-1,1,None]
    for axis in [0,1]:
        u=a[ix,18+axis];dy=a[t-1,4+axis]-a[t,4+axis];results=[]
        for center in range(14,71,2):
            for width in (12,24,36,48,60):
                now=np.clip((age-center)/width+.5,0,1);prev=np.clip((age-step-center)/width+.5,0,1)
                pred=(u*(now-prev)).sum(axis=1)
                k=1.
                for _ in range(6):
                    w=1/np.maximum(10,abs(dy-pred*k)); k=(pred*dy*w).sum()/max(1e-5,(pred*pred*w).sum())
                results.append((np.mean(abs(dy-pred*k)),center,width,k))
        print('axis',axis,len(t),np.mean(abs(dy)),np.round(sorted(results)[:4],3))
        models.append(min(results)[1:])
    return models
if __name__=='__main__':
    for name in ('2026-12-31-20*','2026-12-31-02*'):
        p=next(Path('runs/trace').glob(name));a=load(p);print(p,len(a),np.unique(a[a[:,20]>0,11:18],axis=0)[:4]);fit(a[a[:,0]<80874] if '20-03' in p.name else a)
