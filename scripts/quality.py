"""Distance-stratified tracking metrics. Run only against saved sync traces."""
import argparse
import csv
import io
import json
from pathlib import Path
import subprocess
import numpy as np


def load(folder, last=None, *, ages=False):
    with (folder/'moves.csv').open() as f:
        sends = {int(r['frame']): r for r in csv.DictReader(f) if r.get('status')=='sent'}
    rows = []
    with (folder/'frames.csv').open() as f:
        for r in csv.DictReader(f):
            if last and int(r['frame'])>last:
                break
            if not r.get('error_x') or r['aim']!='1' or r['armed']!='1' or r.get('probe')=='1' or r['fresh']!='1':
                continue
            if r['path']!='10' or [float(r[k]) for k in ('sensitivity','ema','smoothing','boost','floor','y_scale','cap','jitter','lock_radius','single_lock')] != [.68,1,1,4,2,1,200,0,112,1]:
                raise ValueError('Expected standard sync settings')
            m = sends.get(int(r['frame']), {})
            extra=[r['present_age_ms']] if ages or 'ring' in r else []
            if 'ring' in r:
                extra.append(r['ring'])
            rows.append([r['lock_state'],r['ready_ms'],m.get('send_ms',r['decision_ms']),r['dt_ms'],
                         int(r['blue_x'])-int(r['red_x']),r['error_x'],r['error_y'],r['hand_x'],r['hand_y'],
                         r['hand_pending_x'],r['hand_pending_y'],r['hint_x'],r['hint_y'],
                         m.get('sent_x',0),m.get('sent_y',0),r['camera_x'],r['camera_y']] + extra)
    if not rows:
        raise ValueError('No active tracking points')
    return np.array(rows,float)


def replay(rows, exe, hand, estimate, scene, retime=False, mode=None, turn=False, timing=None, bench=False, policy='balanced'):
    data=rows[:,:15].copy()
    t=data[:,1]
    counts=data[:,7:9].copy()
    if retime:
        # Old traces lack per-event manual timestamps. Approximate them from
        # snapshots only for the changed hand response, never across gaps.
        times=t[:,None]-hand[2]+np.arange(-2,3)*hand[3]/5
        for axis in (0,1):
            visible=np.interp(times,t,counts[:,axis]).mean(axis=1)
            data[:,9+axis]=(counts[:,axis]-visible)*hand[axis]
        starts=np.maximum.accumulate(np.where(data[:,0]!=2,np.arange(len(t)),0))
        fresh=t-t[starts]<hand[2]+hand[3]/2
        data[fresh,9:11]=rows[fresh,9:11]
    data[:,7:9]=counts*hand[:2]-data[:,9:11]
    if mode=='--forecast':
        data[:,7:9]=np.cumsum(rows[:,15:17],axis=0)
    stream=io.StringIO()
    print(*estimate,*scene,file=stream)
    if timing is not None:
        mode='--timing'
        print(*timing,file=stream)
        data=np.c_[data,rows[:,17]]
    if rows.shape[1]>=19:
        data=np.c_[data,rows[:,18]]
    np.savetxt(stream,data,fmt='%.12g')
    command=[str(exe)]
    if mode or rows.shape[1]>=19:
        command.append(mode or '')
    if turn:
        command.append('--turn')
    if rows.shape[1]>=19:
        command.append('--badges')
    if bench:
        command.append('--bench')
    if policy!='balanced':
        if not mode and rows.shape[1]<19:
            command.append('')
        command.append('--'+policy)
    text=subprocess.check_output(command,input=stream.getvalue(),text=True)
    result=np.loadtxt(io.StringIO(text),ndmin=2)
    assert len(result)==len(rows)
    return result


def score(rows, result):
    state,t,gap=rows[:,0],rows[:,1],rows[:,4]
    idx=np.arange(len(t))
    start=np.maximum.accumulate(np.where(state!=2,idx,0))
    stop=np.minimum.accumulate(np.where(np.r_[state[1:]!=2,True],idx,len(t))[::-1])[::-1]
    dt=np.where(idx<stop,np.diff(t,append=t[-1]),0.)
    age=t-t[start]
    # Mark time only between observations in the same uninterrupted segment.
    error=result[:,:2]
    radius=np.linalg.norm(error,axis=1)
    seen=result[:,4]>0
    tight=seen & (radius<=20)
    begin=np.maximum.accumulate(np.where((state!=2)|~tight|~np.r_[False,tight[:-1]],idx,0))
    end=np.minimum.accumulate(np.where((idx==stop)|~tight|~np.r_[tight[1:],False],idx,len(t))[::-1])[::-1]
    hold=tight & (t[end]+dt[end]-t[begin]>=100)
    flips=np.zeros(len(t),int)
    for z in result[:,2:4].T:
        active=idx[abs(z)>=5]
        u,v=active[:-1],active[1:]
        flips[v]+=((start[u]==start[v]) & (t[v]-t[u]<=80) & (z[u]*z[v]<0))
    # Identical starting opportunities for every version; do not count a
    # broken segment as a successful return or an instantaneous recovery.
    opportunities=(idx==start)&(np.linalg.norm(rows[:,5:7],axis=1)>40)&(t[stop]-t>=200)
    hit=np.minimum.accumulate(np.where(tight,t,np.inf)[::-1])[::-1]-t
    # Use identical slow-motion windows for all trials. Camera compensation
    # comes from the recording, not from each controller's own output.
    prior=np.maximum(start,np.searchsorted(t,t-64,side='right')-1)
    world=rows[:,5:7]+np.cumsum(rows[:,15:17],axis=0)
    slow=(t-t[prior]>=64)&(np.linalg.norm(world-world[prior],axis=1)<=.2*(t-t[prior]))
    out={}
    distance=gap/np.where(rows[:,18]>0,.9,1.) if rows.shape[1]>=19 else gap
    for name,mask in [('all',gap>0),('far',distance<240),('mid',(distance>=240)&(distance<440)),('near',distance>=440),('slow',slow)]:
        active=mask&(age>=150)
        duration=dt[active].sum()
        if duration<=0:
            continue
        def pct(test):
            return round(100*dt[active & test].sum()/duration,2)
        trials=mask & opportunities
        out[name]=dict(n=int(active.sum()),seconds=round(duration/1000,2),inside20=pct(tight),
                       inside40=pct(seen & (radius<=40)),
                       held100=pct(hold),within_scale=pct(seen & (radius<=.1*gap)),
                       reversals_s=round(flips[active].sum()*1000/duration,2),
                       y_over40=pct((abs(error[:,1])>40)|~seen),miss=pct(~seen),
                       reached200=int(sum(trials & (hit<=200))),opportunities=int(trials.sum()))
        if name=='slow':
            del out[name]['reached200'],out[name]['opportunities']
        if name=='near':
            # Count sustained same-side offsets only inside one observed segment.
            for axis,z in zip('xy',error.T):
                behind=active & seen & (abs(z)>30)
                linked=(state==2) & behind & np.roll(behind,1) & (z*np.roll(z,1)>0)
                linked[0]=False
                durations=t[behind & ~np.roll(linked,-1)]-t[behind & ~linked]
                out[name]['lag_seconds_'+axis]=round(durations[durations>=150].sum()/1000,3)
    return out


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('folder',type=Path)
    cli.add_argument('--last',type=int)
    cli.add_argument('--ring',action='store_true',help='Treat untagged legacy recordings as rings')
    cli.add_argument('--bench',action='store_true',help='Time native control in the current replay driver')
    cli.add_argument('--policy',choices=['near2','balanced','tight','hold'],default='balanced')
    cli.add_argument('--exe',default='build/tracking.exe')
    cli.add_argument('--previous',help='Same replay driver linked with 0683492')
    cli.add_argument('--prior',help='Same replay driver linked with c4b17a3')
    cli.add_argument('--prior-log',action='store_true',help='Trace recorded before recalibration')
    cli.add_argument('--hand',type=float,nargs=4,default=[.408236,.336678,22,10])
    cli.add_argument('--auto',type=float,nargs=4,default=[.267821,.360911,32,30])
    cli.add_argument('--scene',type=float,nargs=4,help='Simulated camera response: X Y delay spread')
    args=cli.parse_args()
    old_hand=[.408236,.297760,30,25]
    old_auto=[.5,.65,50,20]
    scene=args.scene or args.auto
    if any(min(values)<=0 or not np.isfinite(values).all() for values in (args.hand,args.auto,scene)):
        cli.error('Expected positive finite camera settings')
    rows=load(args.folder,args.last,ages=True)
    if args.ring and rows.shape[1]==18:
        rows=np.c_[rows,np.ones(len(rows))]
    recorded=np.c_[rows[:,5:7],rows[:,13:15],np.ones(len(rows))]
    report=dict(folder=str(args.folder),last=args.last,points=len(rows),scene=scene,
                logged=score(rows,recorded))
    for name,exe,prior in [('prior',args.prior,True),('settings_only',args.previous,True),
                           ('previous',args.previous,False),('range',args.exe,False)]:
        if not exe:
            continue
        hand,auto=(old_hand,old_auto) if prior else (args.hand,args.auto)
        current=name=='range'
        result=replay(rows if current else rows[:,:18],exe,hand,auto,scene,retime=prior!=args.prior_log,
                      timing=(.25,0,2) if current and (args.bench or rows.shape[1]>=19) else None,
                      bench=current and args.bench,policy=args.policy if current else 'balanced')
        report[name]=dict(hand=hand,auto=auto,policy=args.policy if current else 'previous',same_sends=int(np.all(result[:,2:4]==rows[:,13:15],axis=1).sum()),
                          **score(rows,result))
    print(json.dumps(report,indent=2))
