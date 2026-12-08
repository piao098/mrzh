"""Build a chronological, portable review page from detector boxes (no SAM2)."""
from __future__ import annotations

import argparse
import csv
import hashlib
import html
import json
import math
import re
import shutil
from datetime import datetime, timedelta
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCES = ((1, "auto_fire"), (2, "auto_fire"), (3, "auto_fire_34"), (4, "auto_fire_34"))
DETECTORS = {"person": "人物提示", "game": "游戏角色提示", "legacy": "MRZH 原模型"}
OLD_REVIEWS = {3: (1, 30, "review_decisions.json"),
               4: (1, 60, "review_decisions (1).json")}


def old_choices(number, labels):
    """Import only known reviewed pages; never infer review from a default checkbox."""
    if number not in OLD_REVIEWS:
        return {}, {}
    first, last, name = OLD_REVIEWS[number]
    path = Path.home() / "Desktop" / name
    if not path.is_file():
        return {}, {}
    decisions = json.loads(path.read_text(encoding="utf-8-sig"))["decisions"]
    page = (labels / "review.html").read_text(encoding="utf-8")
    frame_choices, box_choices = {}, {}
    for match in re.finditer(r'<article data-page-item data-rank="(\d+)".*?</article>', page, re.S):
        rank = int(match.group(1))
        stem_match = re.search(r'data-key="([^"]+):frame"', match.group(0))
        if not stem_match or not first <= rank <= last:
            continue
        stem = stem_match.group(1)
        if stem + ":frame" in decisions:
            frame_choices[stem] = bool(decisions[stem + ":frame"]["keep"])
        prefix = stem + ":box:"
        box_choices[stem] = [value for key, value in decisions.items()
                             if key.startswith(prefix) and value.get("box")]
    return frame_choices, box_choices


def iou(a, b):
    intersection = max(0, min(a[2], b[2]) - max(a[0], b[0])) * max(
        0, min(a[3], b[3]) - max(a[1], b[1]))
    return intersection / max((a[2] - a[0]) * (a[3] - a[1]) +
                              (b[2] - b[0]) * (b[3] - b[1]) - intersection, 1e-9)


def recording_start(name):
    match = re.search(r"(\d{4})\.(\d{2})\.(\d{2}) - (\d{2})\.(\d{2})\.(\d{2})", name)
    if not match:
        raise ValueError(f"无法从文件名读取录制时间: {name}")
    return datetime(*map(int, match.groups()))


def collect(threshold):
    frames, summaries, missing = [], [], []
    for number, run in SOURCES:
        directory = ROOT / "runs" / run / f"video{number:02}"
        dataset = directory / "crops"
        labels = directory / "labels"
        extraction = json.loads((dataset / "extraction.json").read_text(encoding="utf-8-sig"))
        video = Path(extraction["video"]).name
        start = recording_start(video)
        prior_frames, prior_boxes = old_choices(number, labels)
        with (dataset / "candidates.csv").open(encoding="utf-8-sig", newline="") as stream:
            rows = list(csv.DictReader(stream))
        selected, raw_count = [], 0
        for row in rows:
            stem = Path(row["crop"]).stem
            detections = []
            for detector, name in DETECTORS.items():
                path = labels / detector / f"{stem}.json"
                if not path.is_file():
                    missing.append(str(path))
                    continue
                result = json.loads(path.read_text(encoding="utf-8-sig"))
                for index, obj in enumerate(result["objects"]):
                    # Never consume mask_box, source_mask_box, accepted or sam_quality.
                    score = float(obj["dino_score"])
                    if not math.isfinite(score) or score <= threshold:
                        continue
                    box = list(map(float, obj["dino_box"]))
                    size = result["size"]
                    if len(box) != 4 or not all(math.isfinite(v) for v in box):
                        raise ValueError(f"无效检测框: {path}")
                    box = [max(0, min(size[i % 2], v)) for i, v in enumerate(box)]
                    if box[2] <= box[0] or box[3] <= box[1]:
                        raise ValueError(f"检测框面积无效: {path}")
                    detections.append({"box": box, "score": score, "model": detector,
                                       "name": name, "index": index,
                                       "class": obj.get("phrase", "")})
            raw_count += len(detections)
            # Same-target detections share one review checkbox; retain every source score.
            groups = []
            for detection in sorted(detections, key=lambda item: -item["score"]):
                match = next((group for group in groups if
                              iou(group["box"], detection["box"]) >= .5), None)
                if match is None:
                    groups.append({"box": detection["box"], "score": detection["score"],
                                   "sources": [detection]})
                else:
                    match["sources"].append(detection)
            if not groups:
                continue
            offset = [int(row["crop_x"]), int(row["crop_y"])]
            for group in groups:
                source_box = [v + offset[i % 2] for i, v in enumerate(group["box"])]
                exact = [choice for choice in prior_boxes.get(stem, []) if
                         all(abs(float(a) - float(b)) < .001 for a, b in zip(choice["box"], source_box))]
                group["prior_keep"] = exact[0]["keep"] if exact else None
            image = dataset / "crops" / f"{stem}.png"
            if not image.is_file():
                raise FileNotFoundError(image)
            groups.sort(key=lambda item: (item["box"][0], item["box"][1]))
            moment = float(row["timestamp_s"])
            frame_id = f"v{number:02}_{stem}"
            actual = start + timedelta(seconds=moment)
            selected.append({"id": frame_id, "video": number, "filename": video,
                             "timestamp": moment, "recording_start": start.isoformat(),
                             "time": actual.isoformat(timespec="milliseconds"),
                             "size": [int(row["crop_size"])] * 2,
                             "crop_origin": [int(row["crop_x"]), int(row["crop_y"])],
                             "previous_page_reviewed": stem in prior_frames,
                             "prior_frame_keep": prior_frames.get(stem),
                             "image": f"images/{frame_id}.png", "groups": groups,
                             "source_image": str(image)})
        selected.sort(key=lambda item: (item["timestamp"], item["id"]))
        summaries.append({"video": number, "recording": video, "candidates": len(rows),
                          "photos": len(selected), "raw_boxes_above_threshold": raw_count,
                          "review_boxes": sum(len(item["groups"]) for item in selected)})
        frames.extend(selected)
    if missing:
        raise RuntimeError(f"尚缺 {len(missing)} 份检测结果，不能当作空检测: {missing[:3]}")
    frames.sort(key=lambda item: (item["recording_start"], item["timestamp"], item["id"]))
    return frames, summaries


PAGE = r'''<!doctype html>
<html lang="zh-CN"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>1–4 号视频审核</title><style>
*{box-sizing:border-box}body{margin:0;background:#15191f;color:#eef2f6;font:16px system-ui,"Microsoft YaHei",sans-serif}
header{position:sticky;top:0;z-index:10;background:#1c222bea;padding:14px 24px;backdrop-filter:blur(12px);border-bottom:1px solid #566273}
h1{font-size:23px;margin:0 0 8px}p{margin:6px 0;line-height:1.6}button,select{font:inherit;cursor:pointer;background:#303b4a;border:1px solid #7c8ba0;border-radius:5px;color:white;padding:8px 13px;margin:5px 7px 0 0}
button.primary{background:#155eaa}button:disabled{opacity:.35;cursor:default}#status{margin-left:12px;color:#b9d5ff}
main{max-width:1000px;margin:auto;padding:8px 24px}.card{border-bottom:2px solid #536074;padding:16px 0 28px}.card h2{font-size:20px;margin:8px 0}.meta{color:#b5c4d5;font-size:14px}
.stage{max-width:640px;width:100%;background:#080b10;margin:12px 0}.stage canvas{width:100%;height:auto;display:block}.choices{max-width:760px;display:grid;gap:7px}
.choice{display:flex;align-items:center;gap:9px;cursor:pointer;padding:10px;border:2px solid var(--c);border-left-width:9px;border-radius:5px;background:#222b36}.choice:hover,.choice:focus-within{background:#394b60}
.choice input,.frame input{width:19px;height:19px;flex:none}.badge{font-weight:800;color:#10151d;background:var(--c);padding:2px 7px;border-radius:3px}.source{font-size:13px;color:#c7d5e4}.choice.off{opacity:.5}
.frame{display:flex;gap:8px;align-items:center;padding:8px 0;font-weight:700;cursor:pointer}.done{font-size:13px;color:#7ee7af;margin-left:12px}.warning{color:#ffce82}
.tools{display:flex;align-items:center;flex-wrap:wrap}.hide{display:none}
</style></head><body>
<header><h1>1–4 号视频 · 按时间审核</h1><p id="summary"></p><p class="meta">每个目标用不同颜色和编号，粗彩框外加黑白描边。移到框选项上可单独高亮。点击“完成本页并下一页”确认本页；导出仅包含明确审核的图片。</p>
<div class="tools"><button id="prev">上一页</button><button id="next">下一页</button><button id="complete" class="primary">完成本页并下一页</button><select id="pages" aria-label="跳转页码"></select><button id="export">导出已审核结果</button><span id="status"></span></div><p id="storage" class="warning hide">浏览器无法保存进度，请在关闭页面前导出审核结果。</p></header><main id="cards"></main>
<script id="data" type="application/json">__DATA__</script>
<script>
'use strict';
const dataset=JSON.parse(document.getElementById('data').textContent),frames=dataset.frames,size=30;
const palette=['#00e5ff','#ffdb28','#ff57bc','#7cff57','#ff9347','#ba94ff','#f8fafc','#37e3a1'];
const storageKey='mrzh-review-'+dataset.id;let state={version:2,dataset:dataset.id,frames:{},page:0};
try{const saved=JSON.parse(localStorage.getItem(storageKey)||'null');if(saved&&saved.dataset===dataset.id&&saved.frames)state=saved}catch{}
const maxPage=Math.max(0,Math.ceil(frames.length/size)-1);state.page=Math.max(0,Math.min(maxPage,Number(state.page)||0));
function getState(f){if(!state.frames[f.id])state.frames[f.id]={keep:f.prior_frame_keep??true,reviewed:false,boxes:f.groups.map(g=>g.prior_keep??true)};return state.frames[f.id]}
function save(){try{localStorage.setItem(storageKey,JSON.stringify(state))}catch{document.getElementById('storage').classList.remove('hide')}}
const byId=id=>document.getElementById(id);byId('summary').textContent=`只看检测置信度 > ${dataset.threshold}；共 ${frames.length} 张图、${dataset.boxes} 个待审核框。顺序：1 → 2 → 3 → 4，各视频内时间递增。`;
for(let p=0;p<=maxPage;p++){const o=document.createElement('option');o.value=p;o.textContent=`第 ${p+1} / ${maxPage+1} 页`;byId('pages').append(o)}
function updateStatus(){let reviewed=0;for(const f of frames)if(state.frames[f.id]?.reviewed)reviewed++;byId('status').textContent=`已确认 ${reviewed} / ${frames.length} 张`;byId('pages').value=state.page;byId('prev').disabled=state.page===0;byId('next').disabled=state.page===maxPage}
function draw(canvas,image,f,active=-1){const ctx=canvas.getContext('2d'),s=getState(f),tags=[];ctx.clearRect(0,0,canvas.width,canvas.height);if(!image.complete||!image.naturalWidth)return;ctx.drawImage(image,0,0,canvas.width,canvas.height);
 f.groups.forEach((g,i)=>{const [x1,y1,x2,y2]=g.box,color=palette[i%palette.length],w=x2-x1,h=y2-y1;
  ctx.save();ctx.globalAlpha=(active>=0&&active!==i) ? .16 : (s.boxes[i] ? 1 : .27);if(!s.boxes[i])ctx.setLineDash([10,7]);ctx.lineWidth=10;ctx.strokeStyle='#000';ctx.strokeRect(x1,y1,w,h);ctx.lineWidth=7;ctx.strokeStyle='#fff';ctx.strokeRect(x1,y1,w,h);ctx.lineWidth=active===i?6:4;ctx.strokeStyle=color;ctx.strokeRect(x1,y1,w,h);
  ctx.setLineDash([]);const tag=`#${i+1}  ${g.score.toFixed(3)}`;ctx.font='bold 16px sans-serif';const tw=ctx.measureText(tag).width+14;const tx=Math.max(1,Math.min(x1,canvas.width-tw-1));let ty=y1>=29?y1-28:Math.min(y2,canvas.height-29);
  const candidates=[ty];for(let step=1;step<24;step++){candidates.push(ty-step*29,ty+step*29)};const free=candidates.find(y=>y>=1&&y+26<canvas.height&&!tags.some(t=>tx<t.x+t.w+3&&tx+tw+3>t.x&&y<t.y+29&&y+29>t.y));if(free!==undefined)ty=free;
  tags.push({x:tx,y:ty,w:tw,text:tag,color,alpha:ctx.globalAlpha});ctx.restore()});
 for(const t of tags){ctx.save();ctx.globalAlpha=t.alpha;ctx.font='bold 16px sans-serif';ctx.fillStyle='#080b10';ctx.fillRect(t.x,t.y,t.w,26);ctx.lineWidth=2;ctx.strokeStyle=t.color;ctx.strokeRect(t.x,t.y,t.w,26);ctx.fillStyle=t.color;ctx.fillText(t.text,t.x+7,t.y+19);ctx.restore()}}
function render(){byId('cards').replaceChildren();const current=frames.slice(state.page*size,(state.page+1)*size);current.forEach((f,pos)=>{const s=getState(f),card=document.createElement('article');card.className='card';
 const h=document.createElement('h2');h.textContent=`${state.page*size+pos+1}. ${f.video} 号 · ${f.timestamp.toFixed(2)} 秒`;card.append(h);
 const meta=document.createElement('p');meta.className='meta';meta.textContent=f.filename+(f.previous_page_reviewed?' · 旧页已审核，沿用相同坐标的选择，请确认新检测框':'');card.append(meta);
 const frame=document.createElement('label');frame.className='frame';const fc=document.createElement('input');fc.type='checkbox';fc.checked=s.keep;frame.append(fc,document.createTextNode('保留此图'));const badge=document.createElement('span');badge.className='done';badge.textContent=s.reviewed?'已确认':'';frame.append(badge);card.append(frame);
 const stage=document.createElement('div');stage.className='stage';const canvas=document.createElement('canvas');canvas.width=f.size[0];canvas.height=f.size[1];stage.append(canvas);card.append(stage);
 const image=new Image();image.onload=()=>draw(canvas,image,f);image.onerror=()=>{stage.textContent='图片读取失败，请保持 index.html 与 images 文件夹放在一起。'};image.src=f.image;
 fc.onchange=()=>{s.keep=fc.checked;s.reviewed=true;badge.textContent='已确认';save();updateStatus()};const choices=document.createElement('div');choices.className='choices';
 f.groups.forEach((g,i)=>{const label=document.createElement('label');label.className='choice'+(s.boxes[i]?'':' off');label.style.setProperty('--c',palette[i%palette.length]);const check=document.createElement('input');check.type='checkbox';check.checked=s.boxes[i];const b=document.createElement('span');b.className='badge';b.textContent='#'+(i+1);const text=document.createElement('span');const title=document.createElement('div');title.textContent=`保留此框 · ${g.score.toFixed(3)}`;const sources=document.createElement('div');sources.className='source';sources.textContent=g.sources.map(x=>`${x.name} ${x.score.toFixed(3)}`).join(' / ');text.append(title,sources);label.append(check,b,text);
 check.onchange=()=>{s.boxes[i]=check.checked;s.reviewed=true;badge.textContent='已确认';label.classList.toggle('off',!check.checked);save();updateStatus();draw(canvas,image,f,i)};
 label.onmouseenter=label.onfocusin=()=>draw(canvas,image,f,i);label.onmouseleave=label.onfocusout=()=>draw(canvas,image,f);choices.append(label)});
 card.append(choices);const hint=document.createElement('p');hint.className='meta';hint.textContent='保留图片但取消全部框：确认此图作为空标签负样本。';card.append(hint);byId('cards').append(card)});save();updateStatus()}
function go(p){state.page=Math.max(0,Math.min(maxPage,p));save();render();window.scrollTo(0,0)}
byId('prev').onclick=()=>go(state.page-1);byId('next').onclick=()=>go(state.page+1);byId('pages').onchange=e=>go(Number(e.target.value));
byId('complete').onclick=()=>{for(const f of frames.slice(state.page*size,(state.page+1)*size))getState(f).reviewed=true;save();if(state.page<maxPage)go(state.page+1);else render()};
byId('export').onclick=()=>{const selected=frames.filter(f=>state.frames[f.id]?.reviewed).map(f=>{const s=state.frames[f.id];return{id:f.id,video:f.video,timestamp_s:f.timestamp,image:f.image,crop_origin:f.crop_origin,size:f.size,keep:s.keep,reviewed:true,boxes:f.groups.map((g,i)=>({index:i,keep:s.boxes[i],box:g.box,confidence:g.score,sources:g.sources}))}});const result={version:2,dataset:dataset.id,threshold:dataset.threshold,coordinate_space:'crop_xyxy_pixels',reviewed_images:selected.length,frames:selected};const blob=new Blob([JSON.stringify(result,null,2)],{type:'application/json'});const a=document.createElement('a');a.href=URL.createObjectURL(blob);a.download='review_all.json';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),1000)};
render();
</script></body></html>'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=Path.home() / "Desktop" / "审核1-4")
    parser.add_argument("--threshold", type=float, default=.87)
    args = parser.parse_args()
    if not 0 < args.threshold < 1:
        parser.error("阈值必须介于 0 和 1")
    output = args.output.resolve()
    if output.exists():
        parser.error(f"输出已存在，不覆盖审核数据: {output}")
    frames, summaries = collect(args.threshold)
    if not frames:
        parser.error("没有符合阈值的图片")
    (output / "images").mkdir(parents=True)
    for frame in frames:
        shutil.copy2(frame.pop("source_image"), output / frame["image"])
    fingerprint = hashlib.sha256(json.dumps(frames, sort_keys=True).encode()).hexdigest()[:16]
    data = {"id": fingerprint, "threshold": args.threshold, "frames": frames,
            "boxes": sum(len(f["groups"]) for f in frames)}
    encoded = json.dumps(data, ensure_ascii=False).replace("<", "\\u003c")
    (output / "index.html").write_text(PAGE.replace("__DATA__", encoded), encoding="utf-8")
    summary = {"dataset": fingerprint, "threshold_exclusive": args.threshold, "sam2_used": False,
               "images": len(frames), "boxes": data["boxes"], "videos": summaries,
               "sort": "recording_start then timestamp_s ascending", "page_size": 30,
               "review_rule": "export only explicitly reviewed images; unchecked boxes on retained reviewed images are negatives"}
    (output / "summary.json").write_text(json.dumps(summary, ensure_ascii=False, indent=2), encoding="utf-8")
    with (output / "manifest.csv").open("w", encoding="utf-8-sig", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["rank", "video", "timestamp_s", "image", "boxes"])
        writer.writerows((i, f["video"], f["timestamp"], f["image"], len(f["groups"]))
                         for i, f in enumerate(frames, 1))
    print(json.dumps(summary, ensure_ascii=False, indent=2), flush=True)
    print(f"审核入口: {output / 'index.html'}", flush=True)


if __name__ == "__main__":
    main()
