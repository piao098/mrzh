"""Read-only A/D experiment. Start with AD.cmd, or reanalyse a saved run."""
import argparse
import csv
from datetime import datetime
import json
from pathlib import Path
import subprocess

import cv2 as cv
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
TILES = [(20, 12), (748, 12), (20, 222), (748, 222)]


def shifts(previous, frame, window):
    # Exclude the crosshair and central avatar. A flat, textured wall gives
    # a common depth to all four tiles, so translation should agree.
    values = []
    for x, y in TILES:
        a = previous[y:y+144, x:x+192].astype(np.float32)
        b = frame[y:y+144, x:x+192].astype(np.float32)
        if a.std() < 4 or b.std() < 4:
            values.append((0., 0., 0.))
            continue
        (dx, dy), q = cv.phaseCorrelate(a-a.mean(), b-b.mean(), window)
        values.append((dx, dy, q))
    arr = np.array(values)
    use = np.isfinite(arr).all(axis=1) & (arr[:, 2] >= .35) & (abs(arr[:, 0]) < 56) & (abs(arr[:, 1]) < 24)
    if use.any():
        middle = np.median(arr[use, 0])
        use &= abs(arr[:, 0]-middle) <= max(1.5, .3*abs(middle))
    # D normally makes the scenery move left. Report camera motion to the right.
    dx, dy = -np.median(arr[use, :2], axis=0) if use.sum() >= 2 else (np.nan, np.nan)
    return [dx, dy, int(use.sum()), *arr.ravel()]


def record(folder):
    print('请在 90 秒内切回游戏，面向纹理清晰的墙面，鼠标保持不动。')
    print('静止 2 秒后开始按 A/D。首次按键后记录 60 秒，F12 或切出游戏提前结束。', flush=True)
    exe = ROOT/'build/strafe.exe'
    cv.setNumThreads(1)
    window = cv.createHanningWindow((192, 144), cv.CV_32F)
    previous = None
    cmd = [str(exe), '--observe', str((folder/'keys.csv').relative_to(ROOT))]
    with (folder/'scene.csv').open('w', newline='') as f, subprocess.Popen(cmd, cwd=ROOT, stdout=subprocess.PIPE) as proc:
        writer = csv.writer(f)
        writer.writerow(['present_ms','ready_ms','accumulated','dx','dy','tiles'] +
                        [f'{k}{n}' for n in range(4) for k in ('x','y','q')])
        while True:
            packet = proc.stdout.read(24+960*480)
            if not packet:
                break
            if len(packet) != 24+960*480:
                raise ValueError('采集数据不完整')
            header = np.frombuffer(packet, '<f8', 3)
            frame = np.frombuffer(packet, np.uint8, offset=24).reshape(480, 960)
            if previous is None:
                motion = [np.nan, np.nan, 0]+[0]*12
            else:
                motion = shifts(previous, frame, window)
            writer.writerow([*header, *motion])
            previous = frame
        code = proc.wait()
        if code:
            raise ValueError({3:'未等到游戏前台',4:'请让游戏覆盖配置显示器中心区域',
                              5:'按键记录写入失败',6:'画面采集中断，请重新开始'}.get(code, f'采集失败：{code}'))


def trajectory(t, edges, state, tau):
    # Integral of input speed after a first-order lag, exact for irregular
    # key times. tau=0 is the delayed, instantaneous-speed baseline.
    dt = np.diff(edges)
    area = np.r_[0., np.cumsum(dt*state[:-1])]
    index = np.searchsorted(edges, t, side='right')-1
    age = t-edges[index]
    position = area[index]+state[index]*age
    if tau:
        velocity = np.zeros(len(edges))
        for i, decay in enumerate(np.exp(-dt/tau)):
            velocity[i+1] = state[i]+(velocity[i]-state[i])*decay
        speed = state[index]+(velocity[index]-state[index])*np.exp(-np.maximum(age, 0)/tau)
        position -= tau*speed
    return np.where(index>=0, position, 0.)


def transitions(folder, edges, state, overlap, t, speed, gain):
    """First sustained response after isolated edges. Times refer to interval midpoints."""
    samples = {'start': [], 'stop': [], 'reverse': []}
    with (folder/'response.csv').open('w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(['edge_ms','kind','gap_ms','ms_to_threshold','result'])
        for i in range(1,len(edges)):
            j=i-1
            if overlap[j] or overlap[i]:
                continue
            if state[i] and not state[j] and j and not overlap[j-1] and state[j-1]==-state[i] and edges[i]-edges[j]<=50:
                j-=1
            if edges[j+1]-edges[j]<120:
                continue
            kind='stop' if not state[i] else ('reverse' if state[j] else 'start')
            end=edges[i+1] if i+1<len(edges) else t[-1]
            if end-edges[i]<120:
                continue
            gap=edges[i]-edges[j+1]
            local=(t>=edges[i])&(t<=min(end,edges[i]+240))
            rel=t[local]-edges[i]
            v=speed[local]/gain
            before=speed[(t>=edges[j+1]-60)&(t<edges[j+1])]/gain
            result='unclear_baseline'
            delay=''
            if len(before)>=2 and abs(np.median(before)-state[j])<.45:
                hit=abs(v)<.2 if kind=='stop' else v*state[i]>(0 if kind=='reverse' else .2)
                pairs=np.flatnonzero(hit[1:]&hit[:-1]&(np.diff(rel)<35))
                result='not_seen'
                if len(pairs):
                    delay=float(rel[pairs[0]])
                    samples[kind].append(delay)
                    result='ok'
            writer.writerow([edges[i],kind,gap,delay,result])
    return {k:dict(n=len(v),median_ms=float(np.median(v)) if v else None) for k,v in samples.items()}


def analyse(folder):
    keys = np.loadtxt(folder/'keys.csv', delimiter=',', skiprows=1, ndmin=2)
    scene = np.loadtxt(folder/'scene.csv', delimiter=',', skiprows=1, ndmin=2)
    if len(keys)<2 or len(scene)<20:
        raise ValueError('有效画面不足，请确认游戏在前台并重新测试')
    t, ready, _, dx, _, tiles = scene[:, :6].T
    if np.any(np.diff(t)<=0) or np.any(np.diff(keys[:, 0])<0):
        raise ValueError('时间戳顺序异常')
    idx = np.flatnonzero(np.r_[True, np.any(np.diff(keys[:,1:3], axis=0),axis=1)])
    edges = keys[idx,0]-.5*keys[idx,3]
    state = keys[idx,2]-keys[idx,1]
    overlap = keys[idx,1]+keys[idx,2]==2
    if len(idx)<3:
        raise ValueError('没有足够的 A/D 变化')
    # State 0 means neutral. Preserve overlap in the log and exclude those
    # windows from fitting; the game may prioritise the last key instead.
    with (folder/'events.csv').open('w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(['edge_ms','state','duration_ms','uncertainty_ms'])
        for j, i in enumerate(idx):
            label = 'AD' if overlap[j] else {0:'idle',-1:'A',1:'D'}[state[j]]
            end = edges[j+1] if j+1<len(edges) else keys[-1,0]
            writer.writerow([edges[j], label, end-edges[j], keys[i,3]/2])
    valid = (tiles>=2)&np.isfinite(dx)&(np.diff(t,prepend=t[0])<=50)
    # Fit displacements across short windows, not one-frame derivative spikes.
    left = np.maximum(0,np.searchsorted(t,t-18,side='right')-1)
    span = t-t[left]
    bad = np.cumsum(~valid)
    ok = (bad==bad[left])&(span>=17)&(span<=48)&(t>edges[1]-50)&(t<edges[-1]+400)
    for i in np.flatnonzero(overlap | (keys[idx,3]>12)):
        end = edges[i+1] if overlap[i] and i+1<len(edges) else (keys[-1,0] if overlap[i] else edges[i])
        ok &= (t<edges[i]) | (t[left]>end+240)
    if ok.sum()<70 or len(edges)<9 or not (np.any(state>0) and np.any(state<0)):
        raise ValueError('可分析片段不足：请左右各按至少 5 次，松开后再按另一个键，正对有纹理的墙面。')
    distance = np.cumsum(np.where(valid,dx,0))
    y = ((distance[ok]-distance[left[ok]])/span[ok])
    split = edges[round(.65*(len(edges)-1))]
    train, test = t[ok]<split, t[left[ok]]>split+200
    if min(train.sum(),test.sum())<30:
        raise ValueError('前后段可用样本不足，请延长测试并减少双键重叠。')
    scale = np.percentile(abs(y[train]),80)
    if scale<.025:
        raise ValueError('场景横移太小，请靠近墙面或延长单次横移。')
    delays = np.arange(0,181,3)
    stamps = t[:,None]-delays
    models = []
    for tau in (0, 4, 8, 12, 16, 24, 32, 48, 64, 80):
        pos = trajectory(stamps,edges,state,tau)
        x = (pos[ok]-pos[left[ok]])/span[ok,None]
        gain = (x[train]*y[train,None]).sum(axis=0)/np.maximum(1e-8,(x[train]**2).sum(axis=0))
        residual = abs(x*gain-y[:,None])
        loss = residual[train].mean(axis=0)
        i = loss.argmin()
        models.append(dict(delay_ms=int(delays[i]),tau_ms=tau,px_per_s=float(gain[i]*1000),
                           train_error=float(loss[i]),test_error=float(residual[test,i].mean())))
    base, lag = models[0], min(models[1:],key=lambda m:m['train_error'])
    reduction = 100*(1-lag['test_error']/max(1e-8,base['test_error']))
    agreement = 1-base['test_error']/max(1e-8,abs(y[test]).mean())
    frame_ms = float(np.median(np.diff(t)))
    if agreement<.3 or base['px_per_s']<=0:
        verdict = '按键与背景运动一致性不足，暂不判断。'
    elif reduction>=10 and lag['tau_ms']*2.2>frame_ms:
        verdict = '渐变模型更符合留出数据，画面可见缓动；仍需排除跟随镜头平滑。'
    else:
        verdict = '没有足够证据区分出额外缓动，不能据此认定零惯性。'
    responses=transitions(folder,edges,state,overlap,(t[ok]+t[left[ok]])/2,y,base['px_per_s']/1000) if base['px_per_s']>0 else {}
    return dict(frames=len(t),frame_ms=frame_ms,poll_p95_ms=float(np.percentile(keys[:,3],95)),responses=responses,
                capture_median_ms=float(np.median(ready-t)),valid_pct=float(100*valid.mean()),
                edges=len(edges)-1,overlap_ms=float(np.diff(np.r_[edges,keys[-1,0]])[overlap].sum()),
                train_n=int(train.sum()),test_n=int(test.sum()),immediate=base,gradual=lag,
                test_error_reduction_pct=reduction,agreement=agreement,verdict=verdict,models=models)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder',nargs='?',type=Path,help='Reanalyse existing CSV files only')
    args=parser.parse_args()
    folder=args.folder or ROOT/'runs'/'strafe'/datetime.now().strftime('%Y%m%d-%H%M%S')
    print('记录目录：',folder)
    if not args.folder:
        folder.mkdir(exist_ok=False,parents=True)
        record(folder)
    report=analyse(folder)
    (folder/'summary.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf8')
    print('有效画面比例：%.1f%%，画面更新间隔中位数：%.1f ms'%(report['valid_pct'],report['frame_ms']))
    print('立即变速模型：延迟 %d ms'%report['immediate']['delay_ms'])
    print('渐变模型：延迟 %d ms，速度完成约 63%% 变化用时 %d ms'%
          (report['gradual']['delay_ms'],report['gradual']['tau_ms']))
    print('渐变模型在后段的误差降低：%.1f%%'%report['test_error_reduction_pct'])
    print(report['verdict'])
    for key,label in [('start','起步'),('stop','停下'),('reverse','反向')]:
        r=report['responses'].get(key)
        if r and r['n']:
            print('%s：按键至背景响应中位数 %.1f ms（%d 次）'%(label,r['median_ms'],r['n']))


if __name__=='__main__':
    try:
        main()
    except (OSError,ValueError) as error:
        raise SystemExit(str(error))
