"""Replay a path-10 trace with a fixed target sequence and recorded prediction."""
import argparse
import csv
import io
from pathlib import Path
import subprocess
import numpy as np


def inputs(folder):
    with (folder/'moves.csv').open() as f:
        moves = {int(r['frame']): r for r in csv.DictReader(f) if r['status']=='sent'}
    rows = []
    with (folder/'frames.csv').open() as f:
        for r in csv.DictReader(f):
            if r['aim']!='1' or r['armed']!='1' or r.get('probe')=='1' or not r['error_x']:
                continue
            if r['path']!='10' or not np.allclose([float(r[k]) for k in
                    ('sensitivity','ema','smoothing','boost','floor','y_scale','cap','jitter')],
                    [.68,1,1,4,2,1,200,0]):
                raise ValueError('Expected default sync controls')
            frame = int(r['frame'])
            m = moves.get(frame, {})
            rows.append([frame,r['lock_state'],r['ready_ms'],m.get('send_ms',r['decision_ms']),
                         r['dt_ms'],r['lock_ms'],*[r[k+'_'+a] for k in
                         ('error','lead','velocity','hand_pending') for a in 'xy'],
                         m.get('sent_x',0),m.get('sent_y',0)])
    return np.array(rows,dtype=float)


def report(data,result):
    state,t = data[:,1:3].T
    start = np.maximum.accumulate(np.where(state!=2,np.arange(len(t)),0))
    radius = np.linalg.norm(result[:,:2],axis=1)
    out = result[:,2:]
    turns = 0
    for axis in out.T:
        ids = np.flatnonzero(abs(axis)>=5)
        i,j = ids[:-1],ids[1:]
        turns += np.sum((start[i]==start[j]) & (t[j]-t[i]<=80) & (axis[i]*axis[j]<0))
    print('travel, reversals, peak step:',int(abs(out).sum()),turns,int(abs(out).max()))
    for key,mask in [('all',state>0),('first',state!=2),('sustained',t-t[start]>=150)]:
        if mask.any():
            d = radius[mask]
            print(key,len(d),'mean/p95/within20%/step L1',np.round([d.mean(),np.percentile(d,95),
                  100*np.mean(d<=20),abs(out[mask]).sum(axis=1).mean()],2))


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('folder',type=Path)
    cli.add_argument('--measured',type=float,nargs=4,required=True,metavar=('X','Y','MS','WIDTH'))
    cli.add_argument('--exe',default='build/sync_replay.exe')
    cli.add_argument('--last',type=int)
    args=cli.parse_args()
    data=inputs(args.folder)
    if args.last:
        data=data[data[:,0]<=args.last]
    print('logged')
    report(data,data[:,[6,7,-2,-1]])
    for actual in (args.measured,[.5,.65,50,20]):
        stream=io.StringIO()
        print(*args.measured,*actual,file=stream)
        np.savetxt(stream,data[:,1:],fmt='%.12g')
        text=subprocess.check_output([args.exe,'--policy'],input=stream.getvalue(),text=True)
        result=np.loadtxt(io.StringIO(text),ndmin=2)
        assert len(result)==len(data)
        print('model',actual,'same sends',np.sum((result[:,2:]==data[:,-2:]).all(axis=1)))
        report(data,result)
