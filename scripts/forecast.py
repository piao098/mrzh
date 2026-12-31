"""Compare range1 and a causal IMM on the same recorded camera path, then simulate control."""
import argparse
import json
from pathlib import Path

import numpy as np
from quality import load, replay, score


def forecast(rows, pred, horizon):
    t=rows[:,1]
    world=rows[:,5:7]+np.cumsum(rows[:,15:17],axis=0)
    segment=np.cumsum((rows[:,0]!=2)|(np.diff(t,prepend=t[0])>48)|(pred[:,0]==0))
    def sample(offset):
        return np.column_stack([np.interp(t+offset,t,axis) for axis in world.T])
    left=np.searchsorted(t,t-64,side='right')-1
    right=np.searchsorted(t,t+horizon)
    valid=(left>=0)&(right<len(t))&(segment[left]==segment[right.clip(max=len(t)-1)])
    # Event labels are descriptive only. Both velocity windows end at or
    # before the prediction. Only the score uses the future observation.
    past=sample(-32)
    before=(past-sample(-64))/32
    recent=(world-past)/32
    fast=abs(before)>=.55
    groups={'all':valid,'far':rows[:,4]<240,'near':rows[:,4]>=440,
            'slow':np.linalg.norm(world-sample(-64),axis=1)<=12.8,
            'stop':(fast & (abs(recent)<.15)).any(axis=1),
            'turn':(fast & (abs(recent)>.35) & (recent*before<0)).any(axis=1),
            'vertical':(abs(recent[:,1])>=.6)&(abs(recent[:,1]-before[:,1])>=.6)}
    delta=sample(horizon)-world
    out={}
    for key,mask in groups.items():
        pick=valid & mask
        if not pick.any():
            continue
        group=out[key]={'n':int(pick.sum()),'segments':len(np.unique(segment[pick]))}
        for label,lead in [('none',np.zeros_like(delta)),('range',pred[:,1:3]),
                           ('imm',pred[:,3:5]),('blend',pred[:,-2:])]:
            error=np.linalg.norm((delta-lead)[pick],axis=1)
            group[label]=dict(median=round(float(np.median(error)),2),
                              p95=round(float(np.percentile(error,95)),2),
                              over20=round(100*float(np.mean(error>20)),2))
    return out


def compare(args):
    rows=load(args.folder,args.last)
    if args.prior_log:
        hand,auto=[.408236,.297760,30,25],[.5,.65,50,20]
    else:
        hand,auto=[.408236,.336678,22,10],[.267821,.360911,32,30]
    def run(mode):
        return replay(rows,args.exe,hand,auto,auto,mode=mode,turn=args.turn)
    pred=run('--forecast')
    if not np.isfinite(pred).all() or not np.allclose(pred[:,5:-3].reshape(-1,4).sum(axis=1),1):
        raise ValueError('Invalid model output or mode probabilities')
    if np.any(pred[rows[:,0]!=2,3:5]):
        raise ValueError('Nonzero prediction on a new segment')
    if args.csv:
        np.savetxt(args.csv,np.c_[rows[:,1],pred],delimiter=',',fmt='%.9g',comments='',
                   header='ready_ms,selected,range_x,range_y,imm_x,imm_y,stop_x,cruise_x,change_x,turn_x,stop_y,cruise_y,change_y,turn_y,ns,blend_x,blend_y')
    return dict(folder=str(args.folder),points=len(rows),last=args.last,hand=hand,auto=auto,turn=args.turn,
                rejected=int((pred[:,0]==0).sum()),
                mean_us=float(pred[:,-3].mean()/1000),p95_us=float(np.percentile(pred[:,-3],95)/1000),
                forecast=forecast(rows,pred,auto[2]),
                range=score(rows,replay(rows,args.exe,hand,auto,auto)),
                imm=score(rows,run('--imm')),blend=score(rows,run('--blend')),
                assist=score(rows,run('--assist')))


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('folder',type=Path)
    cli.add_argument('--last',type=int)
    cli.add_argument('--exe',default='build/tracking.exe')
    cli.add_argument('--turn',action='store_true',help='Include a fourth, explicit reversal mode')
    cli.add_argument('--prior-log',action='store_true',help='Use historical 50 ms calibration instead of 32 ms')
    cli.add_argument('--csv',type=Path,help='Save per-frame leads, model probabilities and cost')
    print(json.dumps(compare(cli.parse_args()),indent=2))
