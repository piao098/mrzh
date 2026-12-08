"""Create a chronological segment review page for local tracking proposals."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path


PAGE = r'''<!doctype html><html lang="zh-CN"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>连续追踪审核</title>
<style>*{box-sizing:border-box}body{margin:0;background:#141922;color:#ecf1f8;font:16px system-ui,"Microsoft YaHei",sans-serif}header{position:sticky;top:0;background:#1d2531ee;z-index:5;padding:14px 20px;border-bottom:1px solid #667285}h1{font-size:23px;margin:0}p{line-height:1.5;margin:7px 0}button{font:inherit;background:#344357;color:#fff;border:1px solid #91a2b7;border-radius:5px;padding:8px 12px;margin:4px;cursor:pointer}button.primary{background:#145fa8}main{padding:16px;max-width:1450px;margin:auto}.segment{padding:16px;margin:12px 0;border:1px solid #657183;border-radius:9px;background:#202936}.segment h2{font-size:19px;margin:0 0 8px}.row{display:flex;gap:10px;overflow:auto;padding:12px 0}.frame{flex:0 0 210px;border:2px solid #708398;border-radius:5px;padding:5px;background:#111721}.frame.off{opacity:.4}.frame.human{border-color:#7dea89}.frame canvas{width:192px;height:192px;display:block;cursor:zoom-in}.frame label{display:block;font-size:13px;margin:4px 0;cursor:pointer}.frame input{accent-color:#2ca8ed}.badge{color:#7dea89}.meta{font-size:13px;color:#bfcbd9}.modal{position:fixed;inset:0;background:#000e;z-index:10;display:none;align-items:center;justify-content:center;flex-direction:column}.modal.open{display:flex}.modal img{max-height:85vh;max-width:95vw;object-fit:contain}.modal p{color:white}</style></head><body>
<header><h1>连续追踪候选审核</h1><p id="intro"></p><p>绿色边框是已有人工确认帧；蓝框是新候选。黄框表示当帧有 MRZH 检测支持，青框表示仅靠追踪（如有）。点击缩略图可放大。整段操作也会标记该段为已审核；只导出已审核帧。</p><button id="prev">上一段</button><button id="next">下一段</button><button id="keep" class="primary">保留并确认整段</button><button id="reject">剔除并确认整段</button><button id="export">导出审核结果</button><span id="status"></span></header>
<main id="main"></main><div id="modal" class="modal"><canvas width="640" height="640" style="max-height:85vh;max-width:95vw;object-fit:contain"></canvas><p>单击关闭</p></div><script id="data" type="application/json">__DATA__</script>
<script>'use strict';const data=JSON.parse(document.querySelector('#data').textContent),frames=data.frames,segments=data.segments,key='mrzh-track-review-'+data.id;let state={id:data.id,index:0,items:{}};try{const old=JSON.parse(localStorage.getItem(key)||'null');if(old&&old.id===data.id)state=old}catch{}
const $=x=>document.getElementById(x);$('intro').textContent=`候选 ${frames.length} 张，原人工确认 ${data.human} 张，分 ${segments.length} 段；${data.min_confidence===null?'':`MRZH 置信度至少 ${data.min_confidence.toFixed(2)}；`}${data.require_detector?'新增框要求当帧检测支持；':''}先检查追踪质量再决定是否纳入训练。`;
function get(f){if(!state.items[f.id])state.items[f.id]={keep:true,reviewed:f.human_confirmed,boxes:f.boxes.map(()=>true)};return state.items[f.id]}
for(const f of frames)if(f.human_confirmed)get(f);
function save(){try{localStorage.setItem(key,JSON.stringify(state))}catch{alert('进度无法保存，请先导出审核结果')}}
function draw(canvas,image,f){if(!image.complete||!image.naturalWidth)return;const ctx=canvas.getContext('2d');ctx.drawImage(image,0,0,640,640);const s=get(f);f.boxes.forEach((b,i)=>{const [x1,y1,x2,y2]=b.box;ctx.globalAlpha=s.boxes[i]?1:.3;ctx.strokeStyle='#000';ctx.lineWidth=9;ctx.strokeRect(x1,y1,x2-x1,y2-y1);ctx.strokeStyle=b.detector_confidence!==null?'#ffd330':'#00e3ff';ctx.lineWidth=5;ctx.strokeRect(x1,y1,x2-x1,y2-y1);ctx.fillStyle='#000';ctx.fillRect(x1,Math.max(0,y1-23),Math.max(64,ctx.measureText('#'+(i+1)).width+12),22);ctx.fillStyle='#fff';ctx.font='bold 16px sans-serif';ctx.fillText('#'+(i+1),x1+5,Math.max(18,y1-6))});ctx.globalAlpha=1}
function render(){const index=Math.max(0,Math.min(state.index,segments.length-1));state.index=index;const seg=segments[index];$('main').replaceChildren();const panel=document.createElement('section');panel.className='segment';const title=document.createElement('h2');title.textContent=`第 ${index+1}/${segments.length} 段 · ${seg.video} 号视频 · ${seg.start.toFixed(2)}–${seg.end.toFixed(2)} 秒 · ${seg.count} 帧`;panel.append(title);const row=document.createElement('div');row.className='row';for(let i=seg.from;i<seg.to;i++){const f=frames[i],s=get(f),card=document.createElement('div');card.className='frame'+(f.human_confirmed?' human':'')+(s.keep?'':' off');const label=document.createElement('label');const check=document.createElement('input');check.type='checkbox';check.checked=s.keep;label.append(check,document.createTextNode(`保留 ${f.timestamp_s.toFixed(2)} 秒`));card.append(label);const canvas=document.createElement('canvas');canvas.width=640;canvas.height=640;card.append(canvas);const image=new Image();image.onload=()=>draw(canvas,image,f);image.src=f.image;canvas.onclick=()=>{draw($('modal').querySelector('canvas'),image,f);$('modal').classList.add('open')};check.onchange=()=>{s.keep=check.checked;s.reviewed=true;card.classList.toggle('off',!s.keep);save();status()};for(let j=0;j<f.boxes.length;j++){const b=f.boxes[j],l=document.createElement('label'),c=document.createElement('input');c.type='checkbox';c.checked=s.boxes[j];l.append(c,document.createTextNode(`框 #${j+1} · ${b.detector_confidence===null?'追踪':'MRZH '+b.detector_confidence.toFixed(2)}`));card.append(l);c.onchange=()=>{s.boxes[j]=c.checked;s.reviewed=true;draw(canvas,image,f);save();status()}}const info=document.createElement('div');info.className='meta';info.textContent=f.human_confirmed?'人工确认起点':'追踪候选';card.append(info);row.append(card)}panel.append(row);$('main').append(panel);$('prev').disabled=index===0;$('next').disabled=index===segments.length-1;status();save()}
function status(){let reviewed=0,accepted=0;for(const f of frames){const s=state.items[f.id];if(s?.reviewed){reviewed++;if(s.keep&&s.boxes.some(Boolean))accepted++}}$('status').textContent=`已审核 ${reviewed}/${frames.length} 张 · 暂保留 ${accepted} 张`}
function move(step){state.index+=step;render();window.scrollTo(0,0)}$('prev').onclick=()=>move(-1);$('next').onclick=()=>move(1);$('modal').onclick=()=>$('modal').classList.remove('open');
for(const [id,keep] of [['keep',true],['reject',false]])$(id).onclick=()=>{const seg=segments[state.index];for(let i=seg.from;i<seg.to;i++){const f=frames[i],s=get(f);s.keep=keep;s.reviewed=true}save();render()};
$('export').onclick=()=>{const selected=frames.filter(f=>state.items[f.id]?.reviewed).map(f=>({id:f.id,video:f.video,frame_index:f.frame_index,timestamp_s:f.timestamp_s,image:f.image,crop_origin:f.crop_origin,size:f.size,keep:get(f).keep,boxes:f.boxes.map((b,i)=>({...b,keep:get(f).boxes[i]}))}));const blob=new Blob([JSON.stringify({version:1,source:data.id,coordinate_space:'crop_xyxy_pixels',frames:selected},null,2)],{type:'application/json'});const a=document.createElement('a');a.href=URL.createObjectURL(blob);a.download='review_tracks.json';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),1000)};render();</script></body></html>'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tracks", type=Path, required=True)
    args = parser.parse_args()
    path = args.tracks.resolve()
    content = path.read_bytes()
    data = json.loads(content.decode("utf-8-sig"))
    frames = data["frames"]
    segments = []
    for index, frame in enumerate(frames):
        if (not segments or frame["video"] != segments[-1]["video"] or
                frame["frame_index"] - frames[index-1]["frame_index"] > 12):
            segments.append({"from": index, "to": index+1, "video": frame["video"],
                             "start": frame["timestamp_s"], "end": frame["timestamp_s"], "count": 1})
        else:
            segments[-1]["to"] = index+1
            segments[-1]["end"] = frame["timestamp_s"]
            segments[-1]["count"] += 1
    digest = hashlib.sha256(content).hexdigest()[:16]
    payload = {"id": digest, "frames": frames, "segments": segments,
               "human": sum(f["human_confirmed"] for f in frames),
               "min_confidence": data.get("summary", {}).get(
                   "min_detector_confidence"),
               "require_detector": data.get("summary", {}).get(
                   "require_detector_on_candidate_frame", False)}
    (path.parent / "review.html").write_text(
        PAGE.replace("__DATA__", json.dumps(payload, ensure_ascii=False).replace("<", "\\u003c")),
        encoding="utf-8")
    print(json.dumps({"frames": len(frames), "segments": len(segments),
                      "page": str(path.parent / "review.html")}, ensure_ascii=False))


if __name__ == "__main__":
    main()
