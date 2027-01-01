# Testing

## 2027-01-02 标定适配 px1

04:54 / 04:55 右上场景标定：手动 X/Y 1.591511/1.119175，中心/宽度 20/40 ms；程序 1.686329/1.146398，22/30 ms，画面年龄参考 1.6963 ms。`scripts/test_all.ps1` 通过，含新倍率下首笔限额、在途和反向保护、近距上限与分轴换向。`scripts/run_cpp.ps1 --headless --frames 2` 重建 `build_diag`；05:08:53 日志确认以上标定及 `sync_units=px1`，输入、控制关闭。

本机 `runs/scale.py`、`runs/px_result.txt`：固定历史选中段，按每段累计镜头位移减去手动已生效位移，补回原程序运动；手动轨迹与在途量保留历史像素。新旧控制都按新程序标定模拟输出，避免把旧发送步数直接乘新倍率。对照 1 日 17:34、19:58 和 22:44、2 日 00:23、1 日 18:25，沿用复盘口径剔除已知击倒段。合计 63610 个点，原始环距 ≥396 时计 150.980 s，连续 150 ms 后计 83.267 s。数据也用于选参，不能代表独立实战或命中率。

| 指标 | 原控制+新标定 | px1+新标定 |
|---|---:|---:|
| 近距 40 px 内（含进场） | 52.94% | 53.16% |
| 进场前 150 ms / 稳定段 | 36.74% / 66.11% | 37.32% / 66.04% |
| 近距 40×35 半轴椭圆 | 50.09% | 50.27% |
| 中 / 远 40 px 内 | 64.88% / 85.56% | 64.61% / 85.26% |
| 近 / 远快速反向每秒 | 5.48 / 2.80 | 5.23 / 2.05 |
| 原生控制均值 / P95（微秒） | 0.724 / 1.0 | 0.739 / 1.0 |

快速反向统一按同段、同轴、80 ms 内前后两次 ≥5 px 的输出换向计，非直接测量画面抖动。两组近距含进场分别 61.21→61.52%、42.06→42.09%。缩短预留的候选在第二组降至 41.26%，未采用。若实际倍率比估计高 10% 且响应中心变为 30 ms，合计近距 45.48→44.95%；需新实战检验。控制计时不含检测和游戏响应。

## 2027-01-02 near3 近距 40 px 回放

复用 near2 的 2027-01-01 四场环标数据、50,538 个有效点、稳定近距 77.60 秒及 153 个进场机会。沿用原始间距 ≥396、连续段满 150 ms、按观测间隔计时。`inside40` 为选中且与估算胸口中心的欧氏距离 ≤40 px；未选中仍占分母。固定历史候选和手动输入，无法模拟玩家后续操作变化。四场都参与选型，不是独立实战验证。

|32 ms / 展开 30 ms|near2|balanced|tight|
|---|---:|---:|---:|
|近距 40 px 内|50.43%|61.03%|70.63%|
|17:34 / 18:25|54.56 / 38.45%|67.42 / 44.45%|76.83 / 55.17%|
|19:58 / 22:44|61.17 / 39.36%|61.39 / 49.13%|68.29 / 59.87%|
|20 px 内 / 连续 ≥100 ms|23.52 / 11.39%|31.11 / 13.78%|39.15 / 17.50%|
|200 ms 内进 20 px|101|125|132|
|Y 偏差 >40 px 或丢失|28.93%|23.89%|17.05%|
|较大反向 / 反向量 / 重复反向|145 / 1557 / 19|112 / 1101 / 10|1308 / 53235 / 799|
|跟踪点往返 / 未选中|234 / 0.12%|389 / 0.13%|883 / 0.11%|
|远 / 中距 20 px 内|65.94 / 30.90%|65.95 / 32.22%|65.98 / 32.73%|
|模拟 24 / 42 ms 近距 40 px 内|50.00 / 49.45%|61.91 / 53.61%|73.56 / 54.82%|

贴合档仅在标定条件下的汇总值达标，四场只有 17:34 超过 70%，该场占近距时长约 62%。两档跟踪点往返均增加；均衡档程序自身的反向次数、反向量更少。180 组模拟受控：解控后首 50 ms 平均绝对输出 136.12 / 138.78 / 142.14，平均最大过冲 0.21 / 0.51 / 2.62 px，回圈 115.92 / 101.83 / 96.24 ms。

`scripts/quality.py <trace> --bench --policy balanced`，另可选 `near2`、`tight`，17:34 追加 `--ring`。本机 `runs/r40/verify3.py`、`verify.log`、各档 `.npy` 及 `checks.log` 留存。正式回放器 32 ms 下 near2 与上次存档逐点一致，两档与对应实验版输出和选中状态差异均为零。各场控制段 P95：旧版 0.8–0.9 µs、均衡 1.0 µs、贴合 1.0–1.4 µs。`scripts/test_all.ps1` 通过；120 帧无输入桌面管线画面到决策均值 3.15 ms、P95 4.46 ms，非游戏端到端耗时。

1 月 1 日四场实战单项对照：19:58 稳定近距仅 6.16 秒，40 px 贴合 60.50%，20 px 贴合 26.17%，200 ms 内进 20 px 为 10/13，Y 偏差 >40 px 为 22.26%；17:34 的 20 px 持续占比 14.23%，跟踪点往返 109 次 / 48.06 秒。筛选表 `stable.csv`、`peak2.csv`、`blend.csv` 共 12,714 条候选记录（含重复），达到 70% 的候选最少也有 1,204 次较大反向；筛选只回放相关片段，最终结果以上表完整回放为准。

`build_diag` 无输入启动读到 `near3-balanced`，单帧正常结束。附加 12 帧检查超时。全套测试后增加了仅限有帧数限制的无输入采集等待日志，重新构建并复查：00:21:14 记录 `consecutive_timeouts=10 completed=1/12`，首帧已完成，等待 DXGI 给出下一帧；尚无证据确定桌面未返回新帧的原因。未验证本版实战。

## 2027-01-01 near2 纵向参数回放

17:34、19:58、22:44 两轮筛选 72 + 144 组，加入 18:25 复核，再比较 18 组仅改纵向的参数。四段均参与最终选型，非盲测。固定历史候选和手动输入，各段单独回放再按时长汇总。用下方 near1、guard1 的定义，50,538 点中稳定近距共 77.60 秒。模拟延迟 32 ms、展开 30 ms，`scripts/quality.py` 的 timing 为 `(0.25,0,2)`，17:34 补 `--ring`。以下两列均为回放，非实战命中率。

|指标|near1|near2|
|---|---:|---:|
|近距 20 px 内 / 连续 ≥100 ms|22.96% / 10.74%|23.52% / 11.39%|
|200 ms 内进入 20 px|98/153|101/153|
|较大反向 / 重复反向 / 反向量|158 / 26 / 2502|145 / 19 / 1557|
|跟踪点往返 / 未选中时长占比|227 / 0.02%|234 / 0.12%|
|持续落后 X / Y 秒|6.511 / 6.472|6.765 / 6.072|
|远 / 中距 20 px 内|65.94% / 30.48%|65.94% / 30.90%|
|22:44 近距 20 px 内 / 连续 ≥100 ms|12.49% / 1.99%|13.28% / 2.64%|

22:44 重复反向 13 → 7，但跟踪点往返都为 69，仍需实战观察。模拟延迟换成 24 / 42 ms，四段近距贴合分别 22.56 → 23.42%、23.08 → 23.40%，重复反向 25 → 20、22 → 16。沿用 guard1 的 180 组受控模拟，解控后首 50 ms 平均绝对输出 136.34 → 136.12，平均最大过冲 0.246 → 0.214 px，回圈 115.89 → 115.92 ms。

本机 `runs/tune22/` 留存 near1.exe、grid22.py、second.py、compare.py、ycheck.py（索引 9）、blocked.npz、validate.py 及结果。正式新旧回放器与各自候选逐点一致。`scripts/test_all.ps1` 通过，120 帧桌面管线画面到决策均值 3.08 ms、P95 4.09 ms。`scripts/run_cpp.ps1 --frames 12 --headless` 通过，确认 near2、arc24、控制与实际输入关闭。

## 2027-01-01 arc24 固定缺口回放

运行 `.venv\Scripts\python.exe scripts\ring_gaps.py "<15.53.22.01.mp4 原录像路径>" runs\arc.jsonl`。顺序解码 2560×1440、17,319 帧，中央 1280 方形，焦点 512×360，红蓝 0.79/0.64，按录像时间计时。只使用过去和当前帧检测；事后按旧检测连续空 3–17 帧、两端最近点均为环、胸口距离 ≤80 px、间距变化 ≤10% 选段。与原始 `trace.jsonl` 对照，严格结果及候选计数逐帧差异 0。

- 63 段 420 帧，其中 95 帧越界始终排除，补出 0。固定 325 帧：无红候选 261 找回 181，已有候选未配对 64 找回 52。剩 **92**（早期离线方案剩 122），44 段有改善，29 段整段补齐。全片有 561 帧补出，不能将该数字用在 325 帧的分母上。
- 全片共享识别函数平均/P95 2.842/5.601 ms，不含解码和采集；其中 1,897 次补检平均/P95 1.062/1.758 ms，全片摊销约 0.116 ms/帧。此为内部分项计时，同期有构建负载。原生 `build_diag/pair_replay.exe --steady` 在片段之间送 4 张空图清除旧模拟锁，再送原始两端和中间图，420 帧数量、坐标差异 0，困难帧均值/P95 4.209/7.000 ms。若直接拼接片段，8 帧已检出但模拟锁尚未切换。
- 420 帧提取两色对比度，蓝通道分别上、下移 150 px，或分别清空一侧颜色，错行 0/840、单色 0/840 被补检接受。`scripts/test_all.ps1` 通过，含多人歧义、过期不续、单侧缺失、实心圆和模拟原生回放。`scripts/run_cpp.ps1 --frames 12 --headless` 通过，日志 122 列，控制关闭。测试材料在本地 `runs/chime/`。本录像参与开发，未独立标注身份或验证实战命中率。

## 2027-01-01 开启提示与短中断

`scripts/test_all.ps1` 通过，模拟按键覆盖开关、长按、双击抵消、标定和急停。120 帧无输入桌面管线画面到决策均值 3.062 ms、P95 3.707 ms，不含实际播放。`scripts/run_cpp.ps1 --frames 12 --headless` 通过，控制和输入关闭。核对 build 版 WAV 资源字节一致；未人工试听。日志在本地 `runs/chime/`。

`python scripts/gaps.py [--ring] <含 frames.csv 的目录...>`：有效授权、已开启、非标定的新帧，采集间隔超过 50 ms 切段；双次检测之间连续空缺 50 至不足 300 ms 计一次，分母为上一个新帧有检测的时长。相似两端要求误差点相距 ≤80 px，标距变化 ≤10%，不能证明同一目标。均为 512×360、0.79/0.64。场景不同，不等同于召回率。

|场次|可见秒数|短中断次数 / 每10秒|相似两端次数 / 每10秒|已检出但未锁|
|---|---:|---:|---:|---:|
|骷髅 02:18、14:16、15:15|316.06|519 / 16.42|230 / 7.28|2283 / 27761|
|环标 17:34、18:25、19:58|443.32|677 / 15.27|289 / 6.52|3594 / 44150|
|其中 19:58|118.60|153 / 12.90|73 / 6.16|902 / 11363|

环标相似两端 3316 个缺失帧：无红候选 2228、未配对 965、范围外 123。另对 15:53 录像顺序解码两遍，核对检测结果。17,319 帧中按相似两端、连续缺失 3–17 帧筛得 63 段 420 帧，分别 261 / 64 / 95。放宽到 0.65/0.50 仅 3 帧重新检出。无红候选时，单独查蓝环（上次蓝环 100 px 内、直径 ±15%、分数 ≥0.64），227 帧有候选，未核实身份。`runs/chime/examples/index.html` 保留 #2581、2552、5911、7587、2628 等对照；帧号从 0 开始。并非 19:58 实况。

19:58 的 10,461 个有效点用于 24 组参数回放。近距稳定段只有 6.16 秒。32 ms 假设下，纵向追赶/进场收力/反向收力由 80/90/0.95 改为 95/90/0.80，近距 20 px 内占比 25.99% → 31.77%，但三场重复反向 13 → 40。95/60/0.95 为 29.64%，三场重复反向持平，200 ms 进圈 77 → 76。保留 near1，回放不能代替实际命中率。

## 2027-01-01 近距环标 near1

沿用下节两次进程和统计定义，分别回放后汇总，30,095 点。近距为环标间距 ≥396 px，稳定指同段满 150 ms，共 54.80 s（48.06 + 6.74）。进圈机会取起始偏差 >40 px、可看满 200 ms 的近距段。两段均参与选型，非盲测，固定历史候选和手动输入；无射击和命中真值。

|近距回放，32 ms|guard1|near1|
|---|---:|---:|
|稳定段 20 / 40 px 内|23.22% / 48.78%|25.80% / 51.95%|
|含进场 20 / 40 px 内|17.19% / 38.64%|19.55% / 41.77%|
|200 ms 内进圈（两场）|43/85 + 12/19|57/85 + 10/19|
|纵向 >40 px|33.31%|26.97%|
|持续落后 X / Y 秒|4.384 / 10.261|4.449 / 4.903|
|较大反向 / 重复反向 / 反向量|196 / 30 / 2002|85 / 10 / 1343|
|跟踪点往返 / 连续贴合 ≥100 ms|136 / 13.92%|138 / 13.59%|

进场立即加反向收力时仅 59/104，延后 60、90 ms 分别为 66、67 次，选 90 ms。两场稳定近距 20 px 内分别 24.43→27.20%、14.66→15.76%。中距 30.22→31.13%，远距 66.33→66.30%。近距含进场绝对输出计数 254009→288583。改变模拟延迟到 24 / 42 ms，进圈分别 54→67、54→66；跟踪点往返 134→132、133→151，未选中时间 0.03→0.24%、0.22→0.49%。输出反向减少不等于画面抖动减少。180 组受控模拟沿用下节设置，解控后 50 ms 绝对输出 136.97→136.34，平均最大过冲 0.27→0.25 px，回圈 121.02→115.89 ms。

本地 `runs/near/` 保存旧版 guard1.exe、selected.npz、selected.log、blocked.npz、release.py、fresh.py、blocked.py、full.log 和 entry.log。以 acq/fresh 全新编译的实验程序为准；acq/build 增量构建漏编头文件依赖，基准不匹配，已弃用。正式版全部 30,095 个点误差、选择和输出与候选一致。控制均值 648–685 ns，P95 800–900 ns。`scripts/test_all.ps1` 全套通过，120 帧无输入桌面管线画面到决策均值 2.58 ms、P95 2.98 ms，非实战延迟。`scripts/run_cpp.ps1 --frames 12 --headless` 验证 near1、输入和控制关闭，12 行与表头均 119 列。

## 2027-01-01 guard1：反向收力和无响应保护

17:34 的 17,701 点用于筛选；18:25 的 12,394 点单独复核（之前已用来探索路线，非盲测）。两次进程分别按实战顺序回放，再按连续观测 ≥150 ms 计时，共 174.28 s。保持原始手动输入、环标和已选候选，自动通道模拟响应 32±15 ms，timing=(.25,0,2)。较大反向定义沿用 `quality.py`，相同连续段同轴 160 ms 内第二次较大反向计为重复；反向量为两侧较小绝对计数之和。跟踪点往返指单轴绝对偏差 ≥10 px 的观测在 120 ms 内穿越零点后 160 ms 内再穿越一次。实际目标也会变向。

|回放|20 px 内|连续 ≥100 ms|200 ms 追回|反向|重复反向|反向量|跟踪点往返|纵向 >40 px|
|---|---:|---:|---:|---:|---:|---:|---:|---:|
|全部 lag1|44.60%|31.65%|159/237|522|136|5073|427|15.48%|
|全部 guard1|44.52%|31.65%|159/237|432|68|3785|409|15.64%|
|18:25 lag1|56.04%|41.90%|67/90|225|71|2037|193|10.90%|
|18:25 guard1|56.04%|41.90%|67/90|172|30|1404|177|11.10%|

反向强度 {30,50,70}%，时间上限 {140,200,260} ms、偏差上限 {50,65,80} px，共 27 组。优先保住追回次数和连续贴合，减少重复反向和反向量，选 70% / 260 ms / 80 px。另测保护尺度 {12,20,32,50,80} px × 对原有提前和追赶削弱 {0,50,100}%，选 20 px、只撤额外加力。在 24 组固定偏差场景下，20 px 时完全削弱原有提前和追赶要 156.67 ms 回圈，只撤额外加力需 129.58 ms；50、80 px 有残余增益，12 px 正常轨迹触发更多。全部历史近距连续贴合 13.77% → 13.92%，近距纵向大偏差 32.86% → 33.31%。

扩展验证：受控时模拟已发动作被丢弃，解控后按标定恢复；单轴正偏差 {24,32,60,100,150} px × XY × 持续 {200,350,500} ms × 采样 {6,10,16} ms × 正弦位置扰动 {0,2} px，共 180 组。受控末 60 ms 平均额外系数 15.13 → 0.024 /s；解控后首 50 ms 绝对发送量 165.70 → 136.97，平均最大越过中心距离 1.11 → 0.27 px，首次回到 20 px 内 95.54 → 121.02 ms。非真实游戏受控实验；不覆盖移动对手和解控后补发被拦截输入。

本机 `runs/review1841/tune/` 保留 turn.csv、stall.csv、check.npz、freeze.npz、离线实验程序和脚本（grid.py、stall.py、check.py、verify.py），含前版 lag1.exe 回放器。正式 `build/tracking.exe` 的模拟输出、误差和选择标志与候选逐点一致。交叉计时两轮两份日志，控制均值 lag1 632–690 ns、guard1 655–691 ns，P95 均 800–900 ns。`scripts/test_all.ps1` 通过，120 帧无输入管线画面到决策 4.47 ms / P95 7.20 ms；`scripts/run_cpp.ps1 --frames 12 --headless` 验证 guard1，真实输入和控制关闭。

## 2027-01-01 近距追赶记忆 lag1

17:34:18 会话 17,701 个有效跟踪点，旧记录按环标处理。`scripts/quality.py runs/review1734 --ring --bench`。三版使用相同已选目标、手动输入、32 ms 模拟响应及 `timing=(.25,0,2)`，按间距 ≥396 px、同段满 150 ms 统计近距 48.06 秒。落后时间指单轴同侧偏差 >30 px 连续 ≥150 ms 的各段首末观测时间差之和，两轴可重叠。

|回放|横向落后 s|纵向落后 s|20 px 内|连续 ≥100 ms 贴合时间占比|200 ms 追回|较大反向/秒|
|---|---:|---:|---:|---:|---:|---:|
|far2|5.887|10.247|23.29%|14.21%|41/85|3.66|
|仅环标近距和时间权重校正|5.142|9.685|23.92%|14.38%|42/85|3.83|
|lag1|3.896|8.210|24.60%|15.03%|43/85|3.83|

远距反向 1.26 → 1.26 次/秒，圈内 65.78% → 65.66%。近距反向略增，实战需复核。用原始间距算时间权重或遇反向速度就清除记忆两种试验分别为 4.04、3.95 次/秒，未选用。这是用于选型的单候选回放，不能测实际命中、多人切换或真实游戏响应。

Release 控制计时：对 `a28f38b` 加相同 `--timing --bench` 计时区间（从轨迹重置判断前至模拟输出记录，含跟踪、预测、控制和预算，不含文本读写、检测和系统发送）。交替 10 轮，各 177,010 点；各轮均值的平均 632 → 651 ns，P95 的中位数均为 800 ns。原始数值在本机 `runs/lag/times.json`。18:20 无目标桌面旧新新旧各 180 帧，含重复帧，呈现到决策均值 3.73 → 3.35 ms，P95 6.05 → 5.35 ms；新画面数 62/54，不能据此认定加速。

`scripts/test_all.ps1` 通过，含追赶上限、在途限制、收力与重置、双标桥接、采集恢复。`scripts/run_cpp.ps1 --headless --frames 12` 确认启动 `lag1`、辅助及真实输入关闭。保留现场配置，未进行新版本实战。

## 2027-01-01 环标胸口曲线

- `lifeafter 2027.01.01 - 15.53.22.01.mp4`，2560×1440，零起始每 12 帧取一帧，中心裁剪原点 (640,80)。对候选按双标间距归一化，查看肩线与胸部，以间距百分数估读向下偏移并取整。`data/chest.csv` 坐标为全屏像素，105 个可辨认样本是目测参考，不是人工确认训练标签。按 `(frame // 300) % 4 == 2` 留出 23 点，其余 82 点拟合对数直线。未把原有骷髅数据作为环标真值。
- `.venv\Scripts\python.exe scripts/chest.py`：相同验证间距下，纵向有符号偏差（正值偏低）8.15 → 2.76 px，绝对误差平均 16.89 → 13.75 px，P95 53.07 → 44.74 px。基线是把旧 curve394 用到新间距，不是上一张图的人体框中心。
- 命令追加原录像路径：原始解码 1,444 帧中 440 帧有环标配对，40 帧多对，共 483 对，骷髅 0。105 个选样全部重新匹配，按实际整数坐标计算留出 23 点误差平均 13.74 / P95 44.60 px。因样本先从候选中选出，不代表全部目标召回率。原生桥同入口 BGRA `live_trace`（1280×1280、512×360、完整高度 1440）均值 3.238 / P95 6.365 ms，不含解码、裁剪、色彩转换、控制与显示。
- 另用人体模型在约 1.6 倍间距的局部方框内取可匹配的身体框，43 个参考框相对新绿点的纵向差中位数 24 px。个例 #7944 仍偏低，#4368 偏高。`runs/chest/compare.png` 为本机可视对照，橙叉是框中心，绿十字是新预测。
- `scripts/test_all.ps1` 首轮置顶断言失败，单独复测和完整重跑通过。覆盖新旧图标、盾牌、跨行、实心圆干扰、原生模拟回放、采集恢复。120 帧无界面桌面管线从画面呈现到决策 5.89 / P95 8.22 ms；启动日志确认 `ring_chest82+curve394`、输入及辅助关闭。未实战验证。

## 2027-01-01 只保留 Caps Lock 位移提示

`scripts/test_all.ps1` 全部通过（`runs/caps-test.log`）。匀速模拟 1000 新帧和 1000 重复帧，每 7 帧插入旧空格位、每 11 帧插入 Caps Lock，识别 91 次按下，断锁和指令差异均为 0。急减速模拟中空格与无按键的两轴提前量一致，Caps Lock 仍可收短两轴预测，长按不续期。标定测试确认旧空格位不再排除样本。

`scripts/run_cpp.ps1 --headless --frames 12` 重建桌面原入口 `build_diag/mrzh_live.exe`，日志确认 `sync_policy=far2 motion_keys=caps`，禁用输入，正常结束（`runs/caps-entry.log`）。本次未做实战测试。

## 2027-01-01 远距横向 75%（far2）与近距进圈诊断

沿用下节 4 场 5 段，在固定 32 ms 场景下重新比较 `5dd1245` 的 `runs/far/far1.exe` 和桌面构建的 `build_diag/tracking.exe`。远距较大反向 4.51 → 4.10 次/秒，屏幕偏差过中心 12.13 → 11.99 次/秒，连续贴合 29.32% → 29.64%，200 ms 追回 46/53 → 45/53。仅看 14:16 场次回放，远距较大反向 4.12 → 3.77 次/秒，200 ms 追回均为 20/22。五段近距连续贴合均值仍为 7.09%。这是调参数据复核，不代表实战效果。

以下为原始实战观测，不是 `far2` 测试。用 `quality.load` 取相同 5 段；在同一连续轨迹满 150 ms、标间距 ≥440 px 时，从上一点半径 >20 px 到当前 ≤20 px 记作一次进圈。要求此后同段可观察 ≥100 ms，按进圈时距离分组；多次进圈可来自同一目标。到首个圈外观测计为停留时长，100 ms 截止。出圈后追回要求出圈前后均在稳定近距，且有后续 100 ms 可观察。首次追回沿用 `quality.score` 的独立起始条件。

|近距实测|14:16 场次|四场合计|
|---|---:|---:|
|初始偏差 >40 px，200 ms 内进圈|40/77|52/114|
|进圈后停留中位数|26.0 ms|29.1 ms|
|进圈后 ≤32 ms 出圈|75/125|97/184|
|进圈后连续留圈 ≥100 ms|8/125|20/184|
|出圈后 100 ms 内再次进圈|55/118|76/173|

在 14:16 场次，以进圈点与向前至少 32 ms 的最近样本间的二维偏差变化量除以耗时，估计相对速度。按一个响应周期移动一个半径（20/32 = 0.625 px/ms）分组，快组 2/85、慢组 6/40 持续贴合 ≥100 ms。这是相关性，不能据此判断过冲由程序、玩家、目标本身或检测跳动导致。四场 58.48 秒稳定近距里，14.05 秒所在跟踪段尚未进圈，35.03 秒此前进过圈但当前在外，9.40 秒在圈内。

本机 `runs/far/` 中 `profile2.py`、`entries.py`、`approach.py` 用于复核上述统计。`scripts/test_all.ps1` 通过核心、标定、检测检查后仍在 `test_overlay.cpp:36` 置顶标记失败，单独复核同样失败。剩余采集、流水线、启动及恢复均单独通过；桌面入口无输入 12 帧确认 `far2`，无日志丢失或写错。见 `far2-test.log`、`far2-rest.log`、`far2-desktop.log` 与 `far2.json`。

## 2027-01-01 远距分轴减力（far1）

最新实战为 14:16:18–14:37:33 的 `range1`，13930 个有效观测点中，稳定跟踪的远距样本 1364 点、14.32 秒。实测远/中/近距较大反向为 4.68/3.89/5.21 次每秒。后半段远距为 5.05 次每秒。不能从这些数值分离游戏辅瞄的贡献。

复用下节 4 场 5 段、23889 点的复现代码，旧程序替换为 `066573c` 构建的 `runs/far/before.exe`，新程序为 `build_diag/tracking.exe`。远距按标间距 <240 px，连续跟踪满 150 ms 计时，共 36.12 秒。32 ms 模拟下，全程远距双轴最多减 15% / 20% 时，200 ms 内追回分别为 45 / 42 次；仅在中心附近按 `SentMotion::proximity` 减 20% 时，连续贴合降至 28.01%。最终选择保留首帧与恢复帧，后续横向最多减 15%、纵向最多减 7.5%。

|远距指标，32 ms 闭环回放|hold1 → far1（五段）|仅 14:16 场次回放|
|---|---:|---:|
|较大反向/秒（每侧 ≥5 个鼠标计数）|5.10 → 4.51|4.82 → 4.12|
|含小动作反向/秒（每侧 ≥1）|10.38 → 9.88|9.70 → 9.56|
|偏差越过中心/秒（每侧 ≥5 px）|12.15 → 12.13|10.89 → 11.10|
|连续贴合|28.95% → 29.32%|19.82% → 20.52%|
|纵向偏差 >40 px 或拒选|9.06% → 9.49%|7.84% → 8.62%|
|200 ms 内追回|46/53 → 46/53|20/22 → 20/22|

反向与过中心都按 `quality.score` 的同轴 80 ms 窗口，过中心改用位置偏差；各轴求和。近距连续贴合 7.09% → 7.09%。模拟响应为 26 ms、38 ms、随画面年龄变化时，远距较大反向分别为 5.20 → 4.76、4.96 → 4.46、5.04 → 4.49 次/秒，但 200 ms 追回分别少 2、1、1 次。输出更轻，画面抖动改善尚未证实。本机对照结果 `runs/far/final.json`。

新单测验证距离过渡、首帧和恢复帧、近距两轴输出。`scripts/test_all.ps1` 两次在既有 `test_overlay.cpp:36` 离屏置顶标记断言失败，单独复核也失败，未修改该测试。其前面的控制、标定和检测检查通过；后续采集、流水线、无输入启动和采集恢复单独通过。桌面入口 `--headless --frames 12` 核对 `sync_policy=far1`，无真实输入。日志见 `runs/far/` 下的 `recheck.log`、`capture.log`、`remaining.log`、`desktop.log`。

## 2027-01-01 刚贴住后脱离（hold1）

14:16:18 场次前 4677 点，要求相邻两点都在连续跟踪满 150 ms 后、标间距 ≥440 px。实际偏差从半径 20 px 内到外共 53 次；以离开时绝对偏差较大的轴为准，29 次与向前回看至少 32 ms 的最近样本异号。跨中心既可能是运动也可能是过冲，不能据此判断换人或玩家意图。尝试一律压低反向预测，后段近距连续贴合从 3.06% 降至 2.50%，未采用。后段随后参与了选型，不能作为独立盲测。

比较 `5c15917` 与桌面构建 `hold1`。4 场分 5 段，23889 个有效点；去掉每段连续跟踪的前 150 ms 后计时 136.96 秒，其中近距 58.49 秒。沿用 `scripts/quality.py`：连续贴合指半径 20 px 内连续至少 100 ms 的区间占有效时间的比例。反向指同轴输出绝对值 ≥5、间隔 ≤80 ms 且方向相反，不等同于肉眼可见抖动。下表是固定 32 ms 响应的同轨迹闭环模拟，不是新版实战。

|指标|各段按有效时间加权或合计|14:16 前段|14:16 后段|
|---|---:|---:|---:|
|整体连续贴合|15.20% → 15.45%|12.06% → 12.11%|8.28% → 8.70%|
|近距连续贴合|6.85% → 7.09%|6.05% → 6.23%|3.06% → 3.56%|
|近距在 20 px 内|17.36% → 17.75%|18.75% → 19.37%|13.90% → 14.36%|
|近距纵向偏差 >40 px 或拒选|33.85% → 33.85%|28.04% → 28.18%|35.50% → 35.73%|
|近距反向/秒|4.79 → 4.93|4.40 → 4.10|5.53 → 5.77|
|低速反向/秒|0.44 → 0.51|0 → 0|0.44 → 0.58|
|200 ms 内首次追回|均为 172/268|均为 36/46|均为 65/111|

固定旧版近距出圈时刻对比：取同一连续跟踪段内 ≥64 ms 后的第一个点，有样本的 205 次中仍在圈外或拒选为 168 → 169 次。因此连续贴合的微小收益不能解释为出圈后更快追回。单段效果也不一致：01:52 近距连续贴合 14.67% → 14.61%，02:18 和 01:30 持平。把模拟响应改为 26 ms、38 ms、随画面年龄变化时，近距连续贴合分别为 6.14% → 6.37%、6.85% → 7.18%、6.50% → 6.88%。回放固定已记录的手动输入和候选轨迹，无法模拟玩家改变操作、多人换选和真实游戏延迟。

复现：在项目根目录，将 `5c15917` 编译的 `tracking.exe` 留作 `runs/hold/before.exe`。下面代码用项目 Python 执行，按各组 `seconds` 加权，次数直接求和。本机分段结果 `runs/hold/result.json`。

```python
import sys
from pathlib import Path
sys.path.insert(0, 'scripts')
from quality import load, replay, score

def read(stamp, last=None):
    return load(next(Path('runs/trace').glob('2027-01-01-'+stamp+'-*')), last, ages=True)

x = read('14-16')
parts = [x[:4677], read('02-18', 67255), read('01-52'), read('01-30'), x[4677:]]
hand, auto = [.408236,.336678,22,10], [.267821,.360911,32,30]
for scene, delay in [(0,32), (1,32), (0,26), (0,38)]:
    for exe in ['runs/hold/before.exe', 'build_diag/tracking.exe']:
        for i, rows in enumerate(parts):
            y = replay(rows, exe, hand, auto, auto[:2]+[delay,30],
                       retime=i==3, timing=(.25,scene,2))
            print(scene, delay, exe, i, score(rows, y))
```

`scripts/test_all.ps1` 最终通过，见 `runs/hold/complete.log`。此前两次在离屏覆盖层 `test_overlay.cpp:36` 置顶标记断言失败；未改覆盖层及用例，单测和整套重跑均通过。新增控制测试覆盖短暂停顿、首次追赶、丢点重置、同向穿越、折返和孤立跳点。桌面入口无输入运行 12 帧，111 列对齐，零丢失、零写错。120 帧桌面采集到决策（从呈现计）均值/P95 为 4.05/6.27 ms，检测为 1.90/2.92 ms，不代表实战或鼠标到画面响应。

## 2027-01-01 画面年龄与控制

运行 `.venv\Scripts\python.exe scripts/latency.py > runs/clock4.json`。01:52 的 640 次程序动作逐条核对，沿用原倍率和 32/30 ms，固定比较相同的位移窗口。前 19.5 秒和 19.7 秒以后分别统计，原倍率已用过这批样本。32 ms 窗口后段 294 对，统一使用 25% 修正时二维位移误差均值/P95 从 0.859/2.975 到 0.808/2.685 px。这是标定模型验证，不含实战中按距离、速度减弱修正的部分。

三场 9959 点，使用下文分距离回放口径。两种模拟场景分别假定镜头按固定响应、按完整画面年龄差响应。每种比较 0、25%、50%、75%、100% 五档及三种用法（结果键后缀 0=仅程序输入，1=同时修正轨迹时钟，2=再按距离和速度加权）。选择 `0.25-2`。按有效时长加权，表中为固定控制基线→新控制。

|指标|固定响应场景|随画面年龄变化的场景|
|---|---:|---:|
|近距 20 px 内持续 ≥100 ms 的时间占比|10.49→11.27%|10.29→10.39%|
|近距 20 px 内时间占比|20.18→20.48%|19.98→20.11%|
|远距反向/秒|5.28→5.28|5.14→5.14|
|慢速反向/秒|0.59→0.59|0.78→0.72|
|近距纵向大偏差时间占比|34.44→34.56%|34.41→34.73%|
|全场反向/秒|4.69→4.71|4.67→4.72|

另用 01:29 的 281 点复核（旧手动参数按 01:30 方法重算），有效时长仅 0.94 秒，连续贴合均为零，不能证明改善。结果见 `runs/clock-holdout.json`。两次 A/D 数据均缺足够按键变化，未用于调参。

`scripts/test_all.ps1` 通过，`runs/age-suite.log`。桌面旧 `build_diag` 与新 `build` 按旧新新旧各跑 240 帧 `--headless --test-latest-pipeline`，呈现至决策均值/P95 依次为 4.103/7.029、3.858/6.551、3.268/4.471、3.441/5.376 ms。新版采集后交接平均 0.143、0.095 ms，跳过 558、234 次光标事件。桌面内容和有效呈现样本并不相同，不能推出实战节省量。见 `runs/age-ab.log`。之后 `scripts/run_cpp.ps1 --headless --frames 12` 重建桌面入口并通过，输入与辅瞄关闭，109 列，零丢记录、零写入错误。未改现场配置。

## 横移实验及程序通道的时序复核

- `tests/test_strafe.py` 以 1 ms 步长模拟按键与运动，叠加不均匀取样和位移噪声。纯延迟 36 ms 的样本恢复 36 ms；延迟 36 ms 加 32 ms 渐变的样本恢复 36/32 ms，后段误差比只拟合延迟低 89.26%。单独只拟合延迟会报 57 ms。已验证中心区域受遮挡时背景水平平移 6 px 的符号及精度。模拟结果在 `runs/strafe-sim`。前两次全套测试中既有离屏覆盖层用例第 36 行失败，未改该用例；最终 `scripts/test_all.ps1` 通过，见 `runs/strafe-final.log`。未代替用户采集游戏实测。
- 复核 `2027-01-01-01-52-59.834411_40848/calibration-34532840.csv`：按累计程序输入的 640 次变化与 `moves.csv` 的成功发送求时钟偏移 34362604.0185 ms，逐一匹配 `frames.csv` 的 `ready_ms`。请求到发送中位数 0.0232 ms，发送到完成 0.29525 ms，合计中位数/P95 为 0.33645/0.84037 ms。请求到发送发生在拟合起点之前，不能从 32 ms 中扣除。
- 2194 次标定观测中，1942 次具有有效 `present_age_ms`，中位数 6.00 ms、P95 10.76 ms。仅保留这 1942 次仍覆盖 640 次发送，`python_test.camera.fit` 按就绪时间拟合中心/宽度 32/30 ms；同一批将第 0 列时间减去画面年龄，拟合为 27/15 ms。两个终点不同，不能把差值当成已经实现的加速，也没有网络往返或服务器处理时长观测。未替换现场参数。

## IMM 预测和控制分开评估（离线）

```powershell
.venv\Scripts\python.exe scripts/forecast.py runs/trace/2027-01-01-02-18-34.311912_36680 --csv runs/imm-02-18.csv
```

同下节三场，01:52 同样参数，01:30 加 `--prior-log`；每场另加 `--turn` 复测。报告见本机 `runs/imm-*.json`、`runs/turn-*.json` 和对应 CSV。共 9959 个已选观测，三个场次各用录制时的镜头参数（延迟 32、32、50 ms），与下节全用新响应的对比口径不同。双轴三模型更新平均 0.345 µs、P95 0.4 µs，四模型 0.464 µs、0.6 µs，仅计更新与外推，不含检测、控制或读写。`scripts/test_all.ps1` 通过（`runs/imm-suite.log`）；验证模型概率归一、新段无旧提前量，固定轨迹无关联拒选。

使用同段至少 64 ms 历史且有完整预测期的 6463 点。预测时不使用未来数据；评分以实测镜头补偿后的轨迹插值得到未来位置。相邻两个 32 ms 窗口内任一轴速度由 ≥0.55 降到 <0.15 px/ms 记为急停，由 ≥0.55 变为反向且 >0.35 记为换向（均取绝对值）；纵轴近期速度和速度改变量均 ≥0.6 记为纵向突变。各组可重叠，点数不是独立事件数，不能证明实际动作类型。

|二维预测误差 >20 px 的观测占比|不预测|range1|三模型|四模型|三模型混合|
|---|---:|---:|---:|---:|---:|
|全部 6463|49.53%|48.55%|50.75%|51.59%|48.01%|
|急停 548|59.49%|59.67%|60.95%|62.77%|58.76%|
|换向 610|60.98%|62.46%|71.80%|73.28%|62.62%|
|纵向突变 890|68.76%|69.21%|72.70%|73.48%|68.99%|

模拟输出按下节时长口径汇总。近距有效 23.35 秒，低速 15.40 秒。预测表比较原始 IMM，控制仍有收力、方向和在途限制。没有模拟玩家反应和候选重选。三场参与过方案比较，并非盲测。

|控制策略|整体连续贴合|近距连续贴合|近距纵向大偏差|近距反向/秒|低速反向/秒|
|---|---:|---:|---:|---:|---:|
|range1|20.34%|9.08%|38.05%|3.30|0.20|
|三模型直接替换|21.84%|11.33%|33.82%|4.03|0.45|
|三模型混合|20.58%|9.85%|35.43%|3.60|0.33|
|三模型纵向辅助|20.32%|9.47%|36.84%|3.34|0.20|
|四模型直接替换|20.60%|9.19%|33.90%|4.28|0.45|

02:18 / 01:52 / 01:30 三场近距连续贴合：range1 为 1.86% / 14.71% / 8.69%，三模型直接替换为 3.67% / 16.53% / 11.62%，但三场近距反向均增加。混合与仅纵向辅助在 02:18 均为 0%。现阶段保留原实机控制。

## 分距离与低速纠偏（range1，模拟输出）

使用同一 `app/tests/tracking.cpp` 分别链接 `c4b17a3`（标定前）、`0683492`（收力版）、当前版的 `core.cpp`、`sync.cpp` 及对应头文件。前两版从 Git 取上述文件以及 `core.hpp`、`sync.hpp`、`feedback.hpp`，以 C++20 独立编译。当前版随 `scripts/test_all.ps1` 构建。复核命令：

```powershell
.venv\Scripts\python.exe scripts/quality.py runs/trace/2027-01-01-02-18-34.311912_36680 --last 67255 --prior runs/bench-c4b17a3/build/tracking.exe --previous runs/bench-0683492/build/tracking.exe
```

另测 `2027-01-01-01-52-59.834411_40848`（不截帧）和 `2027-01-01-01-30-41.352825_37116`（不截帧，加 `--prior-log`）。旧手动/程序响应分别为 `.408236 .297760 30 25` / `.50 .65 50 20`，新值 `.408236 .336678 22 10` / `.267821 .360911 32 30`。下表统一按新程序响应模拟。每格顺序为 **旧代码旧标定 → 0683492 新标定 → 分距离新标定**。

|指标|02:18（4261 点）|01:52（2625 点）|01:30（3073 点）|
|---|---|---|---|
|远距反向次数/秒|5.00 → 7.36 → 5.30|7.51 → 9.34 → 7.97|4.30 → 4.44 → 3.61|
|低速反向次数/秒|0.33 → 1.31 → 0.33|1.20 → 0.48 → 0|1.17 → 1.95 → 1.37|
|近距纵向大偏差时间 %|62.02 → 55.24 → 49.57|40.14 → 31.26 → 25.56|44.49 → 36.21 → 32.55|
|近距连续贴合时间 %|0 → 0 → 1.86|6.63 → 11.45 → 14.71|11.25 → 11.94 → 12.35|
|近距反向次数/秒|2.32 → 3.82 → 3.98|2.87 → 4.90 → 4.90|2.12 → 3.13 → 3.24|
|整体连续贴合时间 %|14.68 → 18.01 → 18.18|18.65 → 21.84 → 23.83|22.81 → 23.58 → 22.56|
|起段 200 ms 内追回次数|24 → 28 → 29 / 50|19 → 19 → 21 / 36|15 → 20 → 20 / 25|

- 仅统计连续跟踪满 150 ms 后的段内间隔。按红蓝间距分远 `<240`、中 `[240,440)`、近 `≥440` px；低速按原日志补偿镜头后约 64 ms 净速度 ≤200 px/s，可能包含折返。反向指同段同轴相邻有效输出（绝对值 ≥5，间隔 ≤80 ms）反向，两轴合计。纵向大偏差为绝对值 >40 px 或模拟拒选。连续贴合为半径 20 px 内持续 ≥100 ms 的整段时间占比；另报半径为间距 10% 时的占比。追回单独统计起点 >40 px、可观察至少 200 ms 的段是否在 200 ms 内进入 20 px。反向并不等于画面抖动，贴合也不是命中率。
- 02:18 共 27.88 秒有效历史，近距 6.03 秒，低速 6.13 秒；收力版复现 4221/4261 个双轴发送，单换旧标定远距反向 4.81，近距纵向大偏差 61.18%。新版本中距连续贴合 17.61% → 16.80%。用 `--scene .5 .65 50 20` 测旧响应时，01:30 整体连续贴合 22.80% → 19.59% → 17.25%，说明对实际镜头响应仍敏感。没有证据表明已在所有场景超过标定前。
- 只回放每个已选点，分段重锚，用历史发送与模拟发送的可见位移差修正误差；按各版重算速度、提前量、关联与输出。跨标定对照用手动累计快照插值近似时序；原本未发的帧用决策时间。无法模拟人手反馈、完整候选及换人；以上多次用于方案比较，不是独立盲测。详见本机 `runs/range-*.json`。
- `scripts/test_all.ps1` 通过，包含短促运动过中心、近距同侧持续追赶和跨零/丢点撤销；桌面入口脚本 `scripts/run_cpp.ps1 --headless --frames 2` 通过，辅瞄、输入关闭，106 列，丢失/写入错误均为 0。见 `runs/range-suite.log` 和 `runs/range-entry.log`。

## 标定后的分轴收力（基线 8fb9ea9）

- 完整场次 `2027-01-01-01-52-59.834411_40848`，96,958 帧，日志丢失和写入错误均为 0。手动标定只替换 Y 和时序，程序双轴通过。`scripts/policy.py runs/trace/2027-01-01-01-52-59.834411_40848 --measured .267821 .360911 32 30` 用 `build/sync_replay.exe --policy` 重放 2625 个已授权且有选中目标的新观测，固定原始关联、速度、提前量、手动待生效量。用历史发送与模拟发送的镜头位移差修正下一帧观测，起段重新锚定；原本未发的点用决策时间。旧控制器复现 2623/2625 帧发送量。未重做检测和选人，不能据此判断实战留锁时间。
- 按标定响应模拟，原实战→全程旧额度→最终分轴收力：同段相邻两次同轴绝对发送量 ≥5 且间隔 ≤80 ms 的反向次数 197→142→144；双轴绝对输出总和 60473→45624→54821。持续 ≥150 ms 的 1319 点平均偏差 37.35→43.27→38.39 px，P95 99.08→109.20→100.30 px。全部点的 20 px 内占比 25.26%→22.90%→25.30%。改用旧默认镜头响应作为模拟环境，新版 148 次反向、持续段均值 39.20 px。
- 原场次帧 39427 至 39432 纵向发送 90/23/26/14，新版模拟 57/26/31/0。原始偏差 20～100 px 且为连续帧、同段 36～48 ms 内有后继点的 924 对，偏差向量夹角超过 90° 的次数 192→172。输出反向和偏差翻转均可能由目标移动导致，回放结果不是实机改善幅度。
- `scripts/test_all.ps1` 通过，新增低倍率下首帧与在途防叠加检查；`build/sync_replay.exe` 默认模型匀速 500 px/s 水平平均误差 0.63 px。桌面启动脚本 `scripts/run_cpp.ps1 --headless --frames 2` 通过，`auto=0.267821,0.360911,32,30`，`sync_limit=0.50,0.65,50,20`，101 列，真实输入和辅瞄均关闭，日志无丢失、无写入错误。见 `runs/closing-suite.log`、`runs/closing-entry.log`。

## 30 秒双路标定（基线 ae7041c）

- 旧手动 `calibration-30753471.csv` 实测 15.006 秒，1270 帧中 1177 帧背景质量 ≥0.5。按 `camera.fit` 的时间、质量、通道和位移条件筛选，X 81 个窗口（拟合集 52、复核集 29），Y 73 个（47、26）。窗口可重叠。复算倍率 0.408236/0.297760，延迟中心 30 ms，宽度 25 ms。程序计数无变化。
- `build/sync_replay.exe --probe` 每 8 ms 模拟一次，30 秒共 3751 个采样点，水平、垂直各 320 次动作，单步最大 24，相对起点最大 48，结束两轴归零。`scripts/check_probe.py` 三组模拟倍率最大绝对误差 <0.008，延迟中心误差 ≤1 ms，宽度误差 ≤5 ms，缺 Y 不写入。尚无新版实机标定数据。
- `scripts/test_all.ps1` 首次在覆盖层置顶检查第 36 行失败，未改测试，完整复跑通过（`runs/long-suite.log`、`runs/long-recheck.log`）。桌面启动脚本 `scripts/run_cpp.ps1 --headless --frames 2` 正常结束，辅瞄和真实输入关闭，保留旧手动实测值和程序默认值。

## 双键提示、视觉急停和独立程序标定（基线 c4b17a3）

- `scripts/test_all.ps1` 全套通过；一次中途旧覆盖层测试第 36 行置顶检查失败，未调整测试，整套重跑通过。`scripts/run_cpp.ps1 --headless --frames 60` 复核桌面启动脚本，99 列、两类 fresh 和 crop_repeat 均出现，授权、辅瞄、程序标定和发送序列均 0，丢失/写入错误 0。手动倍率仍为 0.408236/0.297760，程序仍为默认值。未进行真实输入测试。
- 无键急停：每 8 ms 横移 8 px 后突然静止，第一帧多余提前量远处 12.04→7.95 px、近处 10.32→1.45 px，第二帧均为 0。1000 新帧 + 1000 重复帧，221 帧有空格或 Caps Lock 按下，匀速时断锁和指令差异均为 0。`build/sync_replay.exe` 500 px/s 均值 0.63 px、160 ms 换向 28.17 px、错误标定带噪 42.56 px，和前版相同。
- 沿用下节 `scripts/observe.py` 同一 1114 对样本（无按键记录），对比前版回放均值/P95 32.953/81.539→32.708/79.846 px；大间距 618 组 36.102/84.283→35.677/83.591；触顶 138 组 52.353/94.112→51.113/89.867；中心 20 px 内 325 组 21.195/50.680→21.150/51.259，尾部略退化。只比较 50 ms 后的预测误差，旧数据没有采集区像素，不代表实战贴合率。
- `scripts/check_probe.py` 模拟 12 秒分轴标定，三组增益最大绝对误差 <0.006，中心延迟误差 ≤1 ms，响应宽度误差 ≤5 ms；单轴缺失拒绝写入。另用固定随机纹理按 0.42/0.31、42/20 ms 模拟背景平移，经真实 Session 估计得 0.4194/0.3195、42/20 ms。上次真实标定原始 CSV 程序两轴计数极差均为 0，不能反推程序倍率。以下为历史记录。

## 四键提示和重复采集（codex/steady）

- `scripts/test_all.ps1` 通过。`scripts/run_cpp.ps1 --headless --frames 2` 复核桌面脚本，真实输入关闭，读取手动 0.408236/0.297760、30/25 ms，程序仍为 0.50/0.65、50/20 ms。日志 95 列、lost_records=0、write_error=0。测试未启动游戏控制，也没有完成真实程序标定。
- `test_core`：1000 帧匀速 + 1000 帧重复，376 帧有新按下，连续性中断 0，与无按键基线的指令差异 0；另测长按、分轴减速、恢复和多人歧义。`build/sync_replay.exe` 闭环均值/P95：500 px/s 为 0.63/1.70 px，160 ms 换向 28.17/40.40 px，错误倍率、延迟和噪声 42.56/47.06 px。初版统一减弱在最后一项退化至 47.81 px 均值，改为按预测大小和偏离程度调节。
- 从根目录运行 `.venv\Scripts\python.exe scripts/observe.py runs/trace/2027-01-01-00-35-23.261878_25132/frames.csv --start "2027-01-01 00:53:06"`。固定旧轨迹及待生效位移，比较 `lead - pending` 和 50±9 ms 后实际坐标差；持续 ≥150 ms、首尾有桌面更新的 1114 对。旧日志按同点、无呈现、未跳采集近似判断重复。均值/P95 33.977/82.677→32.953/81.539 px；近中心 ≤20 px 的 325 对 21.789/57.932→21.195/50.680；旧提前量触顶 138 对 55.254/103.625→52.353/94.112。去重后旧关联外推上限导致 7 个评估点非连续，缩到 10 ms 后 0 个。
- 旧日志无按键。叠加每 5 帧换 AD、每 7 帧空格、每 11 帧 Caps 的模拟压力输入，242/1114 对触发分轴削减，均值/P95 32.959/81.539 px，非连续 0。结果是预测代理误差；同批轨迹用于调整，缺完整候选，不能推断实战误差、换人率或按键净收益。实战复核需重采四键日志。

## 双路速度同步（codex/steady）

- `scripts/test_all.ps1` 通过：7 个 Python 测试、原生控制/发送、配对边界、覆盖层、DXGI 恢复及无输入启动。`scripts/run_cpp.ps1 --headless --frames 2` 单独验证桌面启动脚本 `build_diag` 加载 `sync`、1280×1280/512×360、无输入，lost_records=0。调整离线回放参数后补跑 `scripts/check_pair.py build/pair_replay.exe` 通过。无目标桌面 120 帧 present→decision 均值/P95 5.44/10.44 ms，不能替代实战端到端时间。
- 12 月 31 日录像 `13.10.29.01`，`scripts/bench_pair.py build/pair_replay.exe <录像> runs/steady.csv --steady --segments --batch 32`：7×120 帧，C++ 检测均值/P95 4.587/8.516 ms，有配对的 139 帧 5.412/8.532 ms；Python 与原生点数及选中点成员关系一致。独立 Python 逐帧未绑定性能核的计时为 8.70/16.84 ms。均不包括解码、控制、游戏响应。
- `tests/test_camera.py` 在带噪合成计数上识别双通道延迟、拒绝混合样本。另取录像第 7560 帧，按已知水平/垂直位移合成 640 帧，真实设定手动 (.65,.75,40ms)、程序 (.45,.60,56ms)，拟合 (.653,.753,40ms)、(.445,.600,56ms)。非游戏实测。
- `build/sync_replay.exe`：8 ms 步进，去掉头 40 帧，每场 960 个样本。旧 rapid → sync 平均水平绝对误差：静止 0.5→0.5，匀速 500 px/s 71.34→0.63，手动同速 0.20→0.80（两者稳态均未额外发送），160 ms 一次反向 27.99→28.17（P95 48.3→40.4，绝对输出 3407→7235），±2 px 噪声两者零输出；真实模型比默认慢 6 ms、倍率高 20% 加测量噪声时 60.09→42.72。理想模型的匀速结果不能代表实战。
- `scripts/sync.py <mrzh-wide/runs/trace/2026-12-31-23-47-16.707521_40308>` 截至第 52482 帧，6911 个启用且授权的旧选中点中 5969 个在新范围。两组统一范围、每次缺点重新锚定，沿用原发送时刻、未发时用决策时刻。默认响应模型下，全部均值/P95 71.78/204.88→67.42/201.55 px，含停顿换向 310→312 次；连续≥150 ms 的 3518 点为 53.52/161.16→46.78/136.82，换向 214→224，10 px 内 624→669。换用较小倍率假设（.16/.13，54±6 ms）持续段均值/P95 53.49/161.31→50.77/148.50。仅限模型回放，旧日志没有手动通道或完整候选；快速反向、交叉换人和真实手动/程序输入分离仍需交互复核。

## 近点强追 — 2026-12-31

沿用下节两段 `scripts/budget.py --close` 回放，另加 `--out runs/rapid/2303` 或 `--out runs/rapid/2313`。`fine` 原始发送均逐帧复现，`close_range` 各统计与上版一致。固定原观测筛选半径 ≤20 px、Y 绝对偏差 5～10 px，共 153+36 次；`close_range` → `rapid` 的非零纵向输出 84 → 78 次，绝对输入量 129 → 152，单次平均 1.54 → 1.95。所有半径 ≤20 px 观测的两轴绝对输入量合计 811 → 978。

模拟两段连续跟踪 300 ms 后新画面（共 919 次），半径 20 px 内由 199 增至 219 次。全段输出反向 84 → 86 次，跨过任一轴零点 118 → 129 次。仅为模拟，未做实战验证。`scripts/test_all.ps1` 通过，含远端一致、近点力度和变号保护测试。

## 近点增强 — 2026-12-31

在 `mrzh-wide` 运行 `.\.venv\Scripts\python.exe scripts/budget.py ..\mrzh-fine\runs\trace\2026-12-31-22-35-00.939460_27120 --close 2303`，再用 `--close 2313`。输出在 `runs/close/<时段>/`。用 22:37 的独立区段拟合响应（中心 52 ms、宽 12 ms，X/Y 每输入单位约 0.220/0.227 px），解释力有限。原版按日志回放在两段中均逐帧复现实际发送。固定观测只比较输出；模拟响应时，按原检测有无重置轨迹，不模拟范围扩大或目标切换。

| 指标（fine → close_range） | 23:03，1762 次 | 23:13，1267 次 |
|---|---:|---:|
| 固定观测，Y 偏差 5～10 px 的非零 Y 输出 | 93 → 136 / 291 | 35 → 39 / 99 |
| 同上且距离 ≤20 px | 45 → 70 / 153 | 11 → 14 / 36 |
| 模拟中心 20 px 内 | 420 → 457 | 131 → 181 |
| 模拟持续 300 ms 后新画面中心 20 px 内 | 115 → 128 / 400 | 45 → 71 / 519 |
| 模拟输出反向（含停顿） | 58 → 63 | 19 → 21 |
| 模拟相邻观测跨过任一轴的零点 | 50 → 81 | 29 → 37 |

`scripts/test_all.ps1` 通过，覆盖远端同状态一致、近端追加限额、快速变号无脉冲。`scripts/run_cpp.ps1 --headless --frames 2` 确认 `focus=640x768`、`movement_path=close_range`、输入关闭。未实战验证；模拟过中心和反向次数增加，需实测抖动。

## 扩展躯干范围 — 2026-12-31

`scripts/test_all.ps1` 通过，包含 640×768 躯干边界、旧方框回归、模拟输出、采集恢复。实际启动脚本 `scripts/run_cpp.ps1 --headless --frames 2` 读取 1280×1280、640×768、fine；辅助与输入关闭。仅验证无界面运行。

录像 `lifeafter 2026.12.31 - 13.10.29.01.mp4`：运行 `scripts/bench_pair.py build/pair_replay.exe <录像> runs/wide.csv --segments --batch 16 --wide`，旧版去掉 `--wide` 并另存。七段共 840 帧；旧版 138 帧检出，新版 157 帧检出。换算到全屏后原 138 帧坐标全部一致。新增 19 帧中 16 帧的 Y 在 640×640 之外，未做人工真值复核。原版/新版检测平均 1.813/3.605 ms，P95 3.266/5.819 ms；新版检出帧平均 3.852 ms。均为离线检测，不含桌面采集、游戏响应和实际控制。

## 近点纠偏 — 2026-12-31

在 `mrzh-fine` 构建后运行 `.\.venv\Scripts\python.exe scripts\budget.py ..\mrzh-feedback\runs\trace\2026-12-31-22-13-09.382647_24864 --fine --out runs\fine\final`。报告 `runs/fine/final/budget.json`，逐帧在同目录。取 9142–45159 帧（至 22:18:34），5,056 帧控制观测，包含零输出。原控制器固定回放与日志逐帧相同，成功发送 4,380 次。旧版 Y 偏差 5–10 px 的 439 帧里，308 帧控制计算已为零，387 帧实际没有垂直输出。新方案在固定观测下为 349 帧无垂直输出。

闭环模拟沿用下文的重锚定方法，按时间顺序用前半段拟合，X/Y 响应中心均 54 ms，宽 12 ms，增益约 0.335/0.243。拟合解释的变化有限，且同一日志参与调参。仅用于比较，不能代替新游戏会话。距离和误差单位为像素。

| 方案 | 全段平均距离 / P95 | 全段 ≤20 | 持续段 Y 平均绝对误差 | 持续段 ≤20 | 全段含停顿换向 | 全段过中心 |
|---|---:|---:|---:|---:|---:|---:|
| budget 实测 | 71.28 / 165.53 | 395 | 43.59 | 60 | 259 | 269 |
| 只调 Y=1.00 模拟 | 70.62 / 164.82 | 395 | 42.03 | 63 | 277 | 297 |
| fine 模拟 | 69.73 / 165.53 | 465 | 40.65 | 87 | 254 | 338 |

持续段：连续观测至少 300 ms、`accumulated>0`，881 帧。距中心 ≤20 px 占比 6.81%→9.88%，持续段含停顿换向 51→57；全段相邻指令反向 15→1，但任一轴过中心增多，需实测小幅来回摆动。后半段 3,189 帧平均距离 71.40→69.25，Y 绝对误差 47.10→44.89。

单独的固定目标模拟（`runs/fine/final/step.json`）：`motion_replay --closed`，每 8 ms 观测，发送延迟 3 ms，响应中心 54 ms、宽 12 ms、假定 Y 增益 0.65，原输入全零。初始 Y=8/16 px，首次进入 ±2 px 时间分别为 392→192、520→248 ms。此增益与上表拟合不同，不能外推实战时间。

`scripts/test_all.ps1` 至核心、计时器及配对通过，`test_overlay.cpp:36` 既有置顶检查失败。剩余两项 120 帧检查、两项 2 帧检查单独通过。`scripts/run_cpp.ps1 --headless --frames 2` 正常加载 fine 并关闭真实输入。日志：`runs/fine/{suite,smoke,launch}.log`。

## 同向限额 — 2026-12-31

在实验工作树运行 `.\.venv\Scripts\python.exe scripts\budget.py ..\mrzh\runs\trace\2026-12-31-20-03-06.817154_7160`。本地结果 `runs/feedback/budget.json` 和各方案逐帧 CSV。70573–91174 帧，20:15:25.210–20:19:29.785，20,602 帧，3,805 个有效控制观测（含 199 次零输出），3,606 次发送，3,197 对连续发送。以 frame 和 sequence 关联；C++ 原版逐帧复现，发送偏差 0 帧。固定观测回放中第 91158–91160 帧水平输入：原版 −119/−99/−109，调参补偿 −108/−62/−47，限额 −108/−62/−26。

闭环模拟：前半段拟合输入到画面位移的线性渐变响应（X/Y 中心 40/42 ms，宽 24 ms，增益 0.840/0.738）。按记录时间把原版和模拟版发送差产生的位移反馈给下一次 C++ 决策；无发送时用决策时间代替。丢目标后重新锚定观测，保持原检测可见性和外部运动。后半段未用于拟合响应，但比较过多个参数，不能当独立盲测。距离为到中心的二维像素距离。反向按任一轴发生变化计帧，含停顿列跨过同一连续跟踪段内的零输出。过中心指任一轴连续观测符号翻转，可能含目标自身移动。

| 方案 | 均值 / P95 px | ≤10 px | 相邻反向 | 含停顿反向 | 过中心 | 两轴绝对输入总量 |
|---|---:|---:|---:|---:|---:|---:|
| 桌面原版 | 75.49 / 188.01 | 89 | 123 | 364 | 411 | 94622 |
| 上次反馈参数 | 71.08 / 184.68 | 168 | 129 | 444 | 519 | 84639 |
| 本次参数，仅反馈 | 73.61 / 186.51 | 116 | 76 | 375 | 459 | 67164 |
| 本次参数，反馈＋限额 | 73.57 / 186.62 | 124 | 41 | 355 | 470 | 63595 |

限额版 404 帧裁剪。按相同参数，限额主要减少重复输出，误差变化很小。后半段 1,870 帧原版→限额：均值 82.55→81.75，P95 190.03→190.88，含停顿反向 180→175。仅取原有 3,197 对连续发送的后一帧：均值 75.78→73.20，P95 178.41→177.76。没有交互验证，不能据此认定锁定已经改善。建议对比同参数的 `feedback` 与 `budget`，同步观察过中心和大误差尾部。

`scripts/test_all.ps1` 首轮通过，最终配置通过核心（含阻塞模拟发送、失败、丢目标、换向、重置）、配对和计时器，在 `app/tests/test_overlay.cpp:36` 复现既有 `WS_EX_TOPMOST` 间歇失败。后续两项 120 帧采集和两项 2 帧 headless 单独通过，`scripts/run_cpp.ps1 --headless --frames 2` 也确认使用 `budget`、输入关闭。日志在 `runs/feedback/{checks,suite,smoke,launch}.log`。

## Delay-compensated control — 2026-12-31

Correction: the historical Python search below used only the first 6,000 frames from frame 70573 of `runs/trace/2026-12-31-20-03-06.817154_7160` (981 consecutive sent-control steps, not 3,197). It used an approximate curve without the production Y scaling. Superseded by the native replay above. The old controller used `axis_exponential`, sensitivity 0.80, EMA 0.40 and edge boost 9.9. The candidate uses the `feedback` path, sensitivity 0.55, EMA 0.70, edge boost 2.4, and the measured 40 ms full-effect / 20 ms fade compensation. Offline control replay uses the observed trajectory and a plant impulse fit from the same trace; it is a counterfactual stability check, not a live accuracy claim.

| Counterfactual metric | Old control | Feedback candidate |
|---|---:|---:|
| Mean simulated absolute error, X / Y | 38.91 / 39.92 px | 36.51 / 36.17 px |
| P95 simulated absolute error, X / Y | 128.43 / 125.54 px | 127.77 / 120.24 px |
| Simulated frames over 20 px | 799 | 739 |
| Command direction reversals | 105 | 54 |

The candidate reduces repeated control and large-error occupancy in this fitted replay. State sign-crossings increased in the fitted model, so the result is evidence for a supervised live test, not proof of final lock quality. The replay and fitted plant search are in `runs/feedback/search.py` and `runs/feedback/search.json`.

Native checks after the change: `mrzh_core_tests.exe` passed, including pending-credit decay and no-estimated-reversal assertions; `scripts/check_pair.py build_feedback/pair_replay.exe` passed; the C++ build and a two-frame native headless launch completed in the first build before later rebuilds. An interactive game run is still required to validate real lock stability.

## Native red template search — 2026-12-31

Compare `cad9bb2`'s OpenCV search with the AVX-VNNI path on an i7-13650HX, Windows Release, OpenCV 4.14.0. Both processes used the same `build/pair_replay.exe --context` with separate matcher roots, eight blank warmups each and alternating order per 64-frame group. BGRA crop (780,220) 1000×1000 from 2560×1440, display height 1440, focus 392, thresholds .79/.64. Measure `PairDetector::infer` on fixed baseline positives, excluding capture, decode, cropping, IPC, lock selection and input.

| Recording and subset | Frames | Mean ms, old → new | P95 ms | P99 ms |
|---|---:|---:|---:|---:|
| Dec 31 `13.10.29.01`, positive | 3588 | 5.531 → 4.364 | 10.349 → 7.719 | 12.753 → 9.925 |
| Same, multi-pair only | 99 | 7.625 → 5.602 | 13.018 → 9.332 | 13.566 → 10.883 |
| Dec 30 `14.58.33.03`, positive | 453 | 5.147 → 4.192 | 8.828 → 6.992 | 10.680 → 9.027 |

Dec 31: replayed all positives from the prior 20,010-frame sweep plus neighboring frames (4,271 total, not a new full-video sweep). Positive frames above 10 ms fell from 212 to 33. Dec 30: frames 1800–3902 inclusive (2,103 total). Across 6,374 frames and 4,140 pairs, zero differences in native pair count, selected point or simulated deltas. This measures agreement with the reference, not labeled accuracy or game latency.

Separate Dec 31 search-only comparison on identical proposals (50,888 total): per-frame mean 2.435 → 0.730 ms (−70.0%), P95 5.424 → 1.841 ms. No changes to gate decisions or accepted peak positions/sizes. Final Python point fields matched the prior sweep. Raw correlation scores may differ slightly. Search-only and native timings are independent measurements.

`scripts/test_all.ps1`: six Python tests, Python smoke, build, timer, core, pixel routines, native red search (constant, five scales, edges and tie fallback) and simulated pair checks passed. Overlay test stopped the suite twice at `app/tests/test_overlay.cpp:36` (`WS_EX_TOPMOST`); reproduced separately with the previous `mrzh-five` build. Cause unresolved. Ran both remaining `mrzh_live.exe` headless checks separately (normal and `--test-capture-recovery`); both completed two frames with input and aim disabled.

Local evidence in the original workspace `runs/peaks/`: `compare.py`, `native.py`, `summary.py`, `search.csv`, `active.csv`, `clip.csv`, `summary.json`, `checks.log`, `retry.log`, `headless.log`, `recovery.log`. Frame selection and cache generator: `runs/local/index.txt`, `runs/local/cache.py`. For an OpenCV reference with the same native build, set `_native_peaks = None` in a separate checkout.

Desktop installation: the original `MRZH.lnk` launches `MRZH.exe` and `scripts/run_cpp.ps1`. Installed the matcher from `b67d760` in this workspace, retaining the live capture and trace code. The launcher script rebuilt `build_diag` and completed five headless frames with output off (trace `2026-12-31-19-00-01.894732_8512`, zero lost records or write errors). `scripts/check_pair.py build_diag/pair_replay.exe` passed including native red peaks. This smoke test does not measure interactive latency.

## Full recording — 2026-12-31 13.10.29.01

`lifeafter 2026.12.31 - 13.10.29.01.mp4`, 2560×1440, ~60 fps. Decoded 0–20009 inclusive, checked EOF and contiguous frame IDs. Same crop, thresholds, focus and `infer` timing scope as below. Both arms used `build_diag/pair_replay.exe --context` with simulated output, alternating first arm every 64 crops. The two Python matcher files matched Git blobs at `97a9ace` (reference) and `cad9bb2` (optimized). After an interruption at 17664, the preceding 136 frames had no pairs; rechecked the last 64 native outputs on restart, excluded overlap. No outliers removed.

| Frames | n | Ref mean ms | New mean ms | Ref P95 | New P95 | New P99 | New max |
|---|---:|---:|---:|---:|---:|---:|---:|
| Fixed reference positives | 3588 | 7.575 | 4.505 | 12.995 | 7.489 | 9.864 | 22.725 |
| Single pair | 3489 | 7.514 | 4.468 | 12.813 | 7.360 | 9.781 | 22.725 |
| Multiple pairs | 99 | 9.734 | 5.805 | 14.834 | 8.686 | 9.890 | 11.224 |
| No pairs | 16422 | 5.114 | 2.700 | 11.085 | 5.943 | 8.464 | 79.594 |
| All | 20010 | 5.556 | 3.024 | 11.523 | 6.338 | 8.802 | 79.594 |

Positive mean down 40.54% (reference-first groups 41.09%, optimized-first 40.00%). 2573/3588 below 5 ms; >10 ms dropped from 559 to 32, >20 ms from 18 to 1. Both arms returned 3687 pairs; no differences in native count, selected point or simulated displacement. No accuracy labels or live latency measurement.

Of complete 10 s bins with ≥60 positives, 03:40–03:50 and 03:50–04:00 were fastest/slowest (128/176 positives, 3.327/6.247 ms). Separate Python profiling: red 2.252/2.785 ms, blue 0.881/1.076 ms, 12.11/15.91 red patches per positive. All 304 positive frames matched on complete point tuples and stage counts. An optimized-only native repeat (13184–14399, batch 64) gave 2.914/3.685 ms on those bins. All six original >20 ms frames took 2.856–4.331 ms on repeat. Cause of transient spikes unknown; retain primary measurements.

Local evidence: `runs/dec31/` — `replay.py` (after sourcing `scripts/runtime_env.ps1`, reference cwd `runs/five/control`), `frames.csv`, `stats.py`, `summary.json`, `stages.py`, `stages.csv`, `repeat.csv`.

## Detector replay — 2026-12-31

Goal: mean `PairDetector::infer` below 5 ms on **fixed baseline-positive frames**. Windows i7-13650HX, Release, OpenCV 4.14.0, simulated output. 2560×1440 recordings from 2026-12-30, BGRA crop (780,220) 1000×1000, screen height 1440, focus 392, thresholds .79/.64. A = `14.58.33.03` frames 1800–3902 inclusive. B = `01.31.32.02`, 120 frames each from 1920,6420,6540,6660,7560,9450,9720. No duplicate intervals. Eight warmup calls before timing. No decoding, crop conversion, IPC, lock selection, capture or input time included. Python validation runs independently; its red/blue timing columns do not sum to `native_ms`.

| Predecoded in groups of 64, one infer per frame | n | mean ms | p50 | p95 | p99 | max |
|---|---:|---:|---:|---:|---:|---:|
| Reference, fixed positives | 745 | 6.788 | 6.403 | 10.581 | 12.650 | 20.826 |
| Optimized, fixed positives | 745 | 4.456 | 4.368 | 6.394 | 7.523 | 10.246 |
| Reference, all | 2943 | 5.306 | 5.054 | 9.636 | 12.155 | 20.826 |
| Optimized, all | 2943 | 3.366 | 3.291 | 5.879 | 7.277 | 10.246 |

Same native binary and performance-core policy in both grouped runs. Only Python matcher version changed, including use of the native pixel routines. A (453 positives): 6.343 → 4.337 ms; B (292): 7.479 → 4.641 ms. Combined mean reduced 34.4%; 532/745 optimized positives below 5 ms. All non-timing fields matched on 2943 frames, including 763 pairs on 745 frames (18 multi-pair): Python scores/centres/diameters, stage counts, native pair count, selected point and simulated deltas. Agreement with prior outputs is not a labeled accuracy measurement. Independent runs are sensitive to load and CPU scheduling.

Interleaved decode, native, Python per frame (`--batch 1`): original baseline with empty-blue-region fix vs final, positives mean 6.982 → 4.606 ms, p95 11.158 → 6.566 ms. Final positive means A/B 4.334/5.028 ms, all frames combined 3.477 ms. This mode can still exceed 5 ms on an individual clip. An intermediate vertical-stack variant measured 5.288 ms combined; no in-game latency claim.

Reproduce in PowerShell at the project root after `scripts/build_cpp.ps1 -BuildDirectory build_latency` and `. .\scripts\runtime_env.ps1`. Set `$env:PYTHONPATH=(Resolve-Path build_latency).Path` to include the accelerator in Python validation. Use `.venv\Scripts\python.exe scripts\bench_pair.py build_latency\pair_replay.exe <video> <new.csv> --batch 64` for A; add `--segments` for B. Use `--baseline <reference.csv>` for exact comparison and fixed-positive statistics. To restore the reference algorithm, use the two Python matcher files from `97a9ace` in a separate checkout with the same native build. That reference moves the empty-window check before colour conversion to avoid a crash in the unpatched version. Without `_pair_pixels.pyd`, the optimized matcher uses the OpenCV path.

Local evidence `runs/five/`: `ref_{main,other}.csv`, `stream_{main,other}.csv` (grouped); `before_{main,other}.csv`, `edge_{main,other}.csv` (interleaved); `summary.json`. `scripts/check_pair.py` passed against the rebuilt launcher target `build_diag/pair_replay.exe`, including 7 reductions, 115 odd diameters and synthetic pair/focus cases. No real input or desktop control.

## Trace and single-pass replay

- `lifeafter 2026.12.30 - 14.58.33.03.mp4`, frames 1800–3902 inclusive, BGR crop x=780 y=220 size=1000, screen height=1440, focus=392, thresholds .79/.64. All 2103 pair lists including coordinates, diameters and scores matched the prior two-pass results. Separate runs: detector median/p95 5.165/10.548 → 4.226/8.919 ms. Outcomes: 453 paired, 211 paired but outside focus, 647 blue search not accepted, 30 red candidates outside search bounds, 762 no red candidates. These are pipeline outcomes, not labeled misses. Local logs: `runs/near/before_trace.csv`, `after_trace.csv`.
- Same crop, independently rerunning `detect_pairs` at focus 392/480/640/800/1000 yielded 453/552/638/655/669 frames with pairs, including 0/2/7/9/11 multi-pair frames. No previously positive frame became empty. No ID or correctness labels. Evidence: `runs/near/trace_focus.csv`.
- `scripts/test_all.ps1` passed, including synthetic replay, overlay, DXGI recovery, and simulated out-of-order trace (frame 2 replaced, 1 sent, 3 failed with code 5). `Timeline.cmd` joined all three by ID. `scripts/run_cpp.ps1 --headless --frames 120` ran the launcher build with real output disabled. DXGI accumulated=8 at startup, 1 for the next 119 frames. Estimated presentation-to-decision median/p95 4.79/6.15 ms on this desktop, no in-game latency claim. Both traces: zero telemetry losses or write errors.

## Native paired detector

- Historical, superseded capture-margin trial: on the same 1440p recording, seven 120-frame intervals (840 frames) were replayed with a 1000×1000 effective focus plus outer margins. It reported 516 paired frames versus 209 for the 640 focus. That was not the requested final capture geometry; the implementation below now uses a total 1000×1000 capture.
- Current 1000×1000 capture check: `scripts/check_pair.py` replayed the same seven intervals (840 frames). The legacy centered 640 crop produced 229 paired frames and 209 locked frames; the centered 1000 crop with a 392×392 focus square produced 310 paired frames and 289 locked frames. Median/p95 matcher time was 7.30/16.85 ms for 640 and 4.84/17.09 ms for 1000 in this run. A synthetic near-edge pair 190 px from center was recovered by the 1000 crop while the 640 crop clipped its blue icon; all four synthetic focus-boundary cases were rejected. CSVs: `runs/near/capture1000_focus392_r3.csv` and `_wide.csv`. These are replay counts and timing samples, not labeled accuracy or in-game results.

- Latest recording `lifeafter 2026.12.30 - 14.58.33.03.mp4` (2560×1440, 10,137 frames): strict matching found 432 paired frames in the 2,103-frame 30.16–65.35 s interval; partial-red recovery with size-consistent blue confirmation found 453. This is +21 frames, or +1.0 percentage point of the interval, not recall: target-visible frames were not independently labeled. The saved frame crop at 36.2 s now pairs (red 352,233; blue 787,226) and projects torso (575,418). Exact-video replay in the same interval returned no frame with multiple pairs. Frames with badges clipped by the capture remain misses. The requested 80% is not established until visible targets are labeled and false pairs reviewed.

- Selection uses 2D screen distance: acquisition/reacquisition chooses the preferred-class point nearest the capture center; an active lock follows the same-class point nearest its previous position within the configured radius, then reacquires after three missed frames. Pair mode defaults to body-class torso points. Existing native core tests exercise center acquisition and lock continuity; selection code was not changed here.

- `scripts/test_all.ps1` passed: 6 Python tests, CUDA smoke, native core and timer, synthetic native pair replay, overlay order/exclusion/focus, two-frame headless DXGI and forced capture recovery. An earlier stale native core object crashed on nonempty results. CMake now explicitly tracks application headers across native translation units; rebuilt `build` and `build_diag` and checked the same synthetic nonempty sequence in both. The earlier overlay failure below did not reproduce after rebuild.
- `scripts/run_cpp.ps1 --frames 1 --headless --test-capture-recovery`: `skull_pair`, NVIDIA RTX 4060 Laptop GPU, display 2560×1440, capture origin (780,220), 1000×1000, focus 392×392, both input and aim disabled. Previous INI separately exercised `role-f5819fe2.onnx`, CUDA, 480×480. No interactive input/game test.
- From the project root after `. ./scripts/runtime_env.ps1`, run `.\.venv\Scripts\python.exe scripts/check_pair.py build/pair_replay.exe <video> <new.csv>` with the same 1440p recording as below. Synthetic checks: centered point, signs of movement, missing blue, reacquisition, out-of-bounds. The native test links no mouse output and reports simulated steps before Y scaling.
- Frames 1920–2039, 6420–6539 and 9450–9569: 360 crops, 189 frames with pairs, 206 pairs, 186 selected frames, 3 held out by lock continuity. All counts matched Python, every selected coordinate belonged to that frame's Python detections. No motion on all 174 unselected frames. Detector only: median 3.85 ms, p95 7.00 ms. Local `runs/paired/native.csv` records the replay; these counts are neither recognition accuracy nor end-to-end latency.

## Paired skull checks (offline)

- `Pair.cmd` on `lifeafter 2026.12.30 - 01.31.32.02.mp4`, 2560×1440, 14,012 frames, `--every 30 --max-examples 120`, scores 0.79/0.64: 468 samples, 87 paired frames, 89 pairs with in-frame estimates, 87 decodable full-size JPGs and 8 sheets. Frames 1980 and 12180 had two pairs. Absolute icon row difference: median 1 px, p95 2 px, max 3 px. This measures alignment only; unsampled frames and missed detections are not negatives.
- Frame 1950 checks: intact pair accepted; removing either icon, shifting one to another row or using an invalid gap rejected. Offscreen projection returned no torso point. Frame 2130 selected x=1198 and 1397 instead of combining adjacent bars.
- Local `runs/paired/visual_refs.csv` contains rough visual estimates only, not reviewed labels. Match by frame and nearest red x. After 16 calibration points, 16 other points from the same recording (including nearby frames) gave median Euclidean distances of 102.6 px from the bar midpoint and 17.6 px from the projected torso; 15/16 improved. Frame 6600 (calibration, close range) still missed by 232 px; frame 7590 (leaning) by 82 px. Not an independent accuracy benchmark.
- In the working project, `scripts/test_all.ps1` passed six Python tests, CUDA smoke, native core and timer checks, then stopped at the native overlay `WS_EX_TOPMOST` assertion (`app/tests/test_overlay.cpp:36`). The offline command does not use the overlay.

## Red skull checks

- Supplied 731×902 screenshot: one result at (203,165), box [156,118,251,213), upper evidence 0.8595. At 24 s both (1238,628) and (2456,284) detected; at 120 s the skull without a bar at (2216,280) was retained. Sample frames at 0, 96 and 152 s returned no hits. In a 400×400 crop at 32 s the small skull survived synthetic Gaussian blur at sigma 1, 2 and 3 but was missed at 4.
- Full 2560×1440 recording, threshold 0.79: 9,178 frames, 4,634 with detections, 1,123 with multiple detections. 6,043 boxes (1,447 without bar evidence). All visible points fall within their clipped boxes, including 5 cases where the estimated center was above the frame. Median detection time 19.225 ms (p95 35.466 ms) in the final offline run under concurrent load; 480×480 crops over 20 frames × 5 repetitions took 1.59 ms median. Calibration and checks used the same recording. Counts are not precision or recall.
- A 20-image review batch was generated. A mock DOM exercised confirm, add, delete and reset without desktop interaction. Nine synthetic inputs included one unreviewed sample excluded and one explicit empty negative. Training used 5 images and validation 3 images, one epoch on RTX 4060, batch 2, 320 pixels. ONNX Runtime returned finite output `[1,5,2100]` with class `skull`. This is pipeline verification, not a trained release. `scripts/test_all.ps1` passed in the working project including overlay and capture recovery.

## Q timer

`scripts/test_all.ps1 -TimerOnly` passed with simulated presses at 1.0, 6.0 and 6.2 seconds: the last press kept the digit visible at 18.0 and expired at 18.2. Holding Q did not extend the countdown. The default center was (1280,216) at 2560×1440. Offscreen transparency, opaque digits, click-through/no-activate styles, topmost recovery and hiding at zero passed. The deployed `QTimer.exe --check` rendered into a hidden window without reading Q. No physical input or in-game display was tested.

## Tap-to-toggle input

- `build` and `build_diag` core tests passed with simulated keys: startup held, 1,000 unrelated samples, 1,000 held samples, release stays on, second tap off, two taps between frames, worker-sampled F8, rebind, Esc and latched F12. Role replay checked mock moves after release, no new move after the second press and rejection in the background.
- `scripts/test_all.ps1` passed six Python tests, Python CUDA smoke, native build and core tests, then stopped at `app/tests/test_overlay.cpp:36` (missing topmost flag). The pre-rebuild `build_diag` overlay test failed at the same assertion. No overlay ordering logic or assertions were changed.
- Ran both remaining native headless checks separately (normal and forced recovery) and `scripts/run_cpp.ps1 --headless --frames 2`. Each completed two frames with CUDA, aim off and input disabled. Physical keys and game response were not tested.

## Independent-axis motion regression

`scripts/test_all.ps1` passed: 6 Python tests, native core and overlay tests, Python CUDA smoke and two native headless CUDA runs (normal and forced capture recovery). Both native logs showed `movement_path=axis_exponential` and disabled input. The interactive panel was not restarted.

For 60 simulated frames at each of 30 and 60 Hz, X error 160 px and alternating Y error ±2 px, sensitivity 0.8, EMA 0.5, boost 9.9, old floor 2, Y scale 0.74, speed cap 200 and no jitter: cumulative absolute Y counts were 840 before and 0 after. X matched frame by frame (totals 11671 and 6080 respectively). The 20-frame constant +2 px X check produced 4 and 2 counts respectively. Native tests switch back and forth; Python also checks swapped axes. Fixed inputs are not closed-loop performance measurements or gameplay validation.

## Desktop pointer latency and duplicate panel regression

- Three interactive starts appeared before the first of their three normal exits. In the following single session (11,289 frames), 55 reporting intervals with left-button presses and zero active frames included 88 clicks and zero sent moves. Three other intervals contained both left presses and active frames; per-second data cannot establish exact event timing.
- Synthetic scheduling probe: a private message-only window, `PeekMessage` drain followed by 2 ms requested sleep, 8 warmups then 160 consecutive synchronous `WM_NULL` round trips. Median 15.496 ms, p95 16.502 ms. This illustrates scheduling stalls, not measured mouse latency or a before/after gameplay comparison.
- `scripts/test_all.ps1` passed (5 Python tests, native replay, foreground guard, overlay order, GPU smoke and forced capture recovery). Simulated input covered 1,000 left-only samples with the side binding, release, binding click exclusion, second side button, Esc and a latched F12 pulse. Both `build` and `build_diag` import `GetAsyncKeyState` without hook installation, hook chaining or system mouse settings imports. `scripts/run_cpp.ps1 --headless --frames 2` loaded the Role model via CUDA with input disabled. A pre-held test mutex caused the interactive binary to log `duplicate panel launch skipped` and exit before initialization. No real input was generated. Physical pointer feel and in-game behavior require user confirmation.

## Overlay order and Role replay

- `scripts/test_all.ps1` passed: 5 Python tests, Python CUDA smoke, C++ Release build, simulated control tests, offscreen Win32 overlay regression, and two native CUDA runs of two frames each (normal and forced capture recovery). Native smoke runs use the freshly built `build` executable to avoid relinking an active `build_diag` session. No real mouse events were sent by the tests.
- `mrzh_overlay_tests` creates a synthetic game and a real overlay offscreen in the test process. Both windows had topmost style; three successive occlusions recovered. Hidden and demoted windows recovered; unrelated executable and manual disable did not trigger repair. Capture exclusion and foreground focus were preserved. This does not test exclusive fullscreen or rendering in the actual game.
- Historical hold-mode result: `mrzh_core_tests` replayed a Role box from frame `v02_f001892` through target selection, simulated hold and mock output. No target or released key produced no queue entry; a held target produced one move; a background attempt was rejected. No game response is inferred.
- Diagnostic comparison: `data/review1000.zip`, frames with at least one human box fully inside desktop crop (1040,480,480,480), 53 total. RGB float bilinear resize to 320, CPU ONNX, confidence 0.50, suppression 0.45, match if any box overlaps a human box with IoU >= 0.50. Role matched 20 frames and the prior candidate matched 48. This historical training collection is not independent validation. Role at 0.35 matched 28 frames but unmatched boxes increased from 12 to 20; unmatched does not necessarily mean false. Keep 0.50 pending live evaluation.

## Role model check

models/role-f5819fe2.onnx: checked ONNX graph and compared PyTorch and ONNX Runtime CPU on random (seed 101) and zero RGB inputs, with zero head scores. Maximum absolute errors: xywh 0.003006 px, Role 1.079e-7. Native headless test completed two frames with real output disabled. Gameplay accuracy not measured.

Run:

```powershell
powershell -ExecutionPolicy Bypass -File scripts/test_all.ps1
```

Checks include Python unit tests, real ONNX desktop inference, CMake compilation, native Aimmy pointer-motion tests, foreground-input gating, and a short native DXGI/inference run. Success proves tensor compatibility and pipeline execution, not scene-specific detection quality; that requires representative labeled footage.

The native core test checks Aimmy pointer-motion bounds and direction reversal, press-to-toggle hotkey state, foreground-input gating, and configuration persistence. Interactive key and mouse binding still requires a manual panel check because tests do not control the desktop UI. Escape is reserved for cancelling hotkey binding.

The localized panel is compiled as UTF-8. Normal-exit persistence writes only when panel values or the hotkey differ from the last saved state, avoiding unnecessary configuration rewrites.

## Validated on 2026-12-07

- Python core tests: 4/4 passed.
- Python provider: CUDA on RTX 4060 Laptop GPU.
- Python frame 30 inference: 7.72 ms.
- C++ build and native core tests: passed.
- Hotkey configuration persistence tests: passed.
- C++ provider: CUDA on RTX 4060 Laptop GPU.
- C++ frame 30 inference: 14.16 ms.
- DXGI capture: 30 consecutive frames completed.
- Updated control panel: visible startup completed inactive and with zero Aimmy output.
- Chinese control-panel build and 5-frame visible startup: passed; closing with unchanged values left `configs/default.ini` byte-for-byte unchanged.
- Root `MRZH.exe` launcher: successfully started the native runtime; the smoke-test process was then closed.
- Current desktop sample: zero detections, so positive-scene accuracy remains unverified.
- DPI-aware DXGI diagnosis: selected `NVIDIA GeForce RTX 4060 Laptop GPU` / `\\.\DISPLAY1`, reported the physical desktop as `2560x1440`, and captured the expected centered region `960,400 640x640`. Before the DPI fix the same path reported `2048x1152` and an offset region `704,256 640x640` under 125% Windows scaling.
- Exported `runs/dxgi_fixed.bmp`: decoded as `640x640`, mean pixel value `178.62`, standard deviation `44.43`; this confirms a non-black, varying image reached inference.
- Exported-frame inference: CUDA completed in 3.73 ms with zero detections on the current desktop image. A representative in-game target frame is still required to validate model suitability.
- This earlier build had no sound calls; the 2027-01-01 build adds activation feedback.
- Guarded mouse-output build: passed. The native test verifies scale, fractional accumulation, per-frame limiting, foreground gating, and send-failure accounting without sending real input.
- Automated runs keep the panel absent and real output unarmed. Interactive panel output defaults to armed; actual game response and `F12` emergency behavior require a short supervised manual test. Every real send is guarded by exact game-window foreground matching.
- Escape-close policy was removed: an Escape press never closes the application and remains available to cancel hotkey binding.
- DXGI capture resources expose a reconstruction path for fullscreen/display-mode changes; `--test-capture-recovery` rebuilds them before the smoke run without enabling mouse output.
- Background/fullscreen recovery change on 2026-12-07: recoverable DXGI loss clears stale motion state without switching aim OFF; output remains suppressed until a new frame and target arrive, then resumes automatically.
- Stability regression on 2026-12-07: the full suite passed, including foreground-only Escape policy and a forced DXGI rebuild followed by successful CUDA capture/inference.
- Output/preview regression on 2026-12-07: the release build and full suite passed, and a visible 30-frame control-panel run completed with the double-buffered BGRA preview. The window uses the selected output and capture bounds to stay beside the capture rectangle instead of feeding its own preview back into DXGI. Real input remained unarmed during automated checks.
- Overlay regression on 2026-12-07: a 30-frame visible CUDA run reported `overlay=available_capture_excluded` and completed normally with real mouse output unarmed. The transparent, click-through topmost window is aligned to the DXGI capture rectangle; it remains absent in headless tests and refuses to display if Windows cannot exclude it from capture. Exclusive-fullscreen visibility still requires a manual game-side check.
- Earlier response-controller simulation notes refer to a removed controller and are not evidence for the current Aimmy implementation.

The native control panel uses standard Win32 controls. Headless regression tests continue to exercise the same runtime configuration path without opening the window.

## Foreground real-input regression (2026-12-07)

## Aimmy pointer-motion migration (2026-12-07)

- Python unit tests: 4/4 passed, including bounded Aimmy motion with the default Cubic Bezier path.
- Native Release build: passed; `mrzh_core_tests.exe` passed Aimmy direction, bound, and reset checks.
- Python headless CUDA smoke: passed with `output_enabled=false`.
- Native headless CUDA/DXGI smoke: two frames passed, including the forced capture-recovery run; `input=disabled_headless` and `aim_enabled=false`.
- `build/mrzh_live.exe` imports `SendInput`; it does not import `PostMessageW`.
- No automated test sends real mouse input or controls the game window. Actual in-game response remains a manual check under the foreground-only guard.
- Exponential tuning regression: with sensitivity `0.80`, edge multiplier `8.0`, and near floor `2.0`, representative horizontal outputs at radial errors `40, 80, 120, 160` were `4, 22, 48, 80`. With multiplier `100`, they were `33, 252, 592, 600`, confirming the raised range is effective and the final cap holds. Python 5/5 tests, native build, and native core tests passed without sending real input.
- Y-rate multiplier is applied after Aimmy path output and before the fractional output accumulator. Its range is clamped to `0.10–2.00`; default `1.00` preserves previous behavior.
- Hold-input/capture update: native tests cover down, continued hold, release, and emergency suppression. The default DXGI region is `480×480`; both native and Python preprocessing resize it to the unchanged model tensor `[1,3,320,320]`. Automated inference remains headless with real input disabled.
- Current 480-region smoke: native CUDA/DXGI completed two frames with reported capture `1040,480 480x480`, `input=disabled_headless`, and `aim_enabled=false`; Python CUDA also completed two frames. Native core hold-state tests passed. Source inspection found no remaining `MessageBeep` call.
- Maximum-speed regression covers the full configurable range through `600`; the previous internal `200` hard clamp was replaced by the live `1–600` panel value, with default `200` preserving prior behavior.

- Read-only inspection of the game launcher's directory identified `lifeafter.exe` as the game process used for window matching.
- `MouseOutput` now uses a fake target resolver, foreground checker, and input sender in native tests. Tests verify successful relative movement, background-window suppression with `ERROR_NOT_READY`, missing-window handling with `ERROR_NOT_FOUND`, and denied-send accounting. No real mouse input is generated by these tests.
- The complete `scripts/test_all.ps1` run passed: 4 Python tests, CUDA Python inference, Release build, native core tests, two-frame CUDA/DXGI smoke, and forced DXGI recovery smoke.
- Both headless smoke runs reported `output_enabled=false` and `input=disabled_headless`, confirming automated tests did not arm real mouse input.
- The `build_diag/mrzh_live.exe` import table contains `SendInput` and does not contain `PostMessageW`.

## Offline crop and negative-point experiment (2026-12-08)

- First recording, first 180 seconds: 31 audio seeds at threshold 1.75; expanding each by ±0.9 seconds on a shared 0.3-second time grid yielded 134 unique source frames. All crops are 640×640. Metadata confirms `(1040,400,640,640)`, exactly 80 pixels right of the original center crop. Representative saved PNGs match source-frame pixels exactly; sampling times, seed distances, and frame uniqueness checks passed.
- Both prompts completed all 134 images, with and without SAM2 negative points `(24,416)`, `(24,512)`, `(24,608)`. The two variants use identical DINO boxes and unchanged detection/text/mask-quality thresholds `0.40/0.30/0.80`.
- Without negative points, `person` accepted 55 frames/62 boxes and `game character` accepted 102 frames/118 boxes. With negative points, the counts were 36 frames/41 boxes and 74 frames/86 boxes respectively. These are numeric filtering counts, not measured detection accuracy or verified enemy labels.
- All 268 negative-point results passed mask-size, binary-pixel, tight bounding-box, source-coordinate, and label-normalization checks: 206 masks and 127 candidate label rows. Python syntax checks passed for both offline scripts. This change did not require a native build or real input tests.
- Three early own-character examples dropped below mask quality 0.80, while the enemy at 22.65 seconds remained above it. At 165.45 seconds the player's own character still passed at approximately 0.897 despite excluding all three negative pixels. Negative points therefore help but do not reliably reject the whole player, and can also lower enemy-mask quality.
- Artifacts: `runs/dense_right/index.html` (ordinary), `runs/neg_points/index.html` (negative points), and `runs/neg_points/compare.jpg` (matched examples). No game input was sent and the supplied real-time model was preserved.

## Dense fusion and tracking experiment (2026-12-08)

- Dense extraction with the same 31 audio seeds, 0.9-second neighborhoods, 640x640 original-resolution crops and 80-pixel right shift produced 406 unique frames at a 0.1-second grid. This is a sampling-density increase from the earlier 134-frame, 0.3-second grid; it does not imply 406 independently verified targets.
- `scripts/refine_fire.py` now runs Grounding DINO `person.` and `game character.` plus the supplied `models/mrzh-fix.onnx` detector. The old model's tensor contract was checked directly: RGB `1x3x320x320` float32 input, `[1,6,2100]` output, class order `head/body`. All boxes are passed through one SAM2 image segmentation pass and then merged by IoU for the fused review view.
- The expanded left negative grid is a soft SAM2 prompt. It can lower false self masks but can also suppress an enemy crossing the left region; it is not treated as a geometric exclusion rule. The fused page defaults accepted candidates to checked, allows frame-by-frame and box-by-box rejection, and exports browser-local decisions as `review_decisions.json`.
- SAM2 video tracking was verified separately with `Sam2VideoModel`/`Sam2VideoProcessor`: a seeded box propagated masks through four consecutive 640x640 frames. `scripts/track_fire.py` keeps this as a separate experiment because propagated frames have no fresh detector/SAM image quality score and require human review before training use.

## Detector-only review validation (2026-12-08)

- Initial inventory: video01 1023/1023 detector results, video02 2749/3601, video03 309/309, video04 691/691 for each detector. Video02's old summary listed only 2740 completed frames; JSON files were checked directly. Its missing 852 frames are resumed without SAM2; completed detector files are preserved.
- An isolated PyTorch CUDA environment in `D:/mrzh_gpu` was verified on the RTX 4060 Laptop GPU. On video03 frame 115.85s the CPU vs GPU DINO scores were `0.813024/0.811998`, `0.410119/0.411305` (`person`) and `0.865123/0.864857` (`game character`). These small numerical differences do not validate detection accuracy and can affect scores very close to the threshold.
- Python compilation checks passed for `scripts/detect_only.py` and `scripts/review_four.py`. JavaScript syntax was checked with Node. An isolated headless browser fixture verified that untouched defaults export zero reviewed images, changing one box exports just that confirmed image, a rejected box remains rejected after reload, and there are no JavaScript page errors. The rendered fixture was visually checked for numbered colored borders and individual hover highlighting. No desktop interaction or game input was performed.
- Completion: all 5624 candidate frames now have all three detector JSON files (video counts 1023/3601/309/691). Video02's resumed 852 frames added 51 raw detector boxes above 0.87. The consolidated page contains 213 photos (25/144/6/38), 221 deduplicated review boxes (25/148/7/41), and 244 raw detector boxes above threshold. Only the original detector boxes are used.
- The final portable page passed a headless browser check of all 213 local images and their 640x640 dimensions, ascending recording/frame times, every exported candidate score strictly above 0.87, zero JavaScript errors, zero untouched default annotations exported, and exactly 30 confirmed images exported after finishing page 1. The final screenshot was checked after moving overlapping number tags apart. The ZIP contains the page, manifest, summary, and all 213 images and passed CRC verification. Output: `C:/Users/Administrator/Desktop/审核1-4/index.html` and `审核1-4.zip`.

## Local tracking expansion validation (2026-12-08)

- Source `C:/Users/Administrator/Desktop/review_all.json`: 186 explicitly reviewed images, including 122 retained positive images and 123 retained boxes, plus three retained empty-label negatives. Video 1 has no retained positive seed. Two-second windows around positive seeds in videos 2–4 cover about 217 seconds, giving an upper bound near 2170 distinct output times at 0.1-second spacing before track quality filtering.
- The first strict corner-flow pilot produced 15 candidates from three sampled windows and exposed stationary or empty-space drift. CSRT target tracking with corner-flow as a hint produced 39 candidates on the same three windows. A visual contact sheet showed the moving target followed across adjacent frames, with some remaining questionable boxes left for review.
- Full local CSRT run: 42 merged windows completed, 705 candidate images and 775 candidate boxes, including all 122 original confirmed positive images. Distribution: video02 467, video03 54, video04 184. Candidate image count is 5.78 times the original positive image count, below the 1220-image tenfold goal. These are review candidates, not measured valid training labels.
- Python compilation passed for `scripts/local_track.py` and `scripts/review_tracks.py`. All 705 images exist at 640x640, all boxes lie within crop bounds, frame IDs are unique, and video/frame order is ascending. In a headless browser, the final page showed 61 chronological segments with no JavaScript errors; an untouched export contained only the 122 original human-confirmed frames, while confirming one segment increased the export to 143. The desktop ZIP passed CRC verification. No game input or server connection was used.

- Confidence 0.75 re-filtering of the 705-frame tracking output removed 33 MRZH-supported candidate boxes and 27 now-empty, unreviewed frames. The derived review set has 678 frames, 742 boxes, and 63 chronological segments. All 123 original human boxes remain; tracker-only boxes without MRZH scores are still review candidates. Python compilation and data invariants passed; a headless browser exported 122 untouched human frames and 143 after confirming one segment, with no page errors. The 683-file ZIP passed CRC validation. The original run is preserved and the derived package is `C:/Users/Administrator/Desktop/连续追踪审核075/`.

- Strict correction: visual spot-check of 32 frames from the 0.75 package showed tracker-only boxes on empty terrain, buildings, and effects. Starting from the original 705-frame run, the strict filter removes 33 MRZH boxes below 0.75 and all 422 boxes without same-frame detector support; 389 now-empty frames are omitted. The result has 316 frames and 320 boxes, including all 122 human-positive frames and 123 human boxes. Of the 194 new frames, 28 were sampled visually; the previous empty-terrain tracker examples are absent, while tiny distant detections remain uncertain. Python compilation, frame/box bounds, source-hash provenance, chronological order, and a headless browser export passed; untouched export has 122 original frames, and confirming one segment yields 138. The 322-file `C:/Users/Administrator/Desktop/严格审核.zip` passed CRC validation. This is still a review candidate set, not verified training labels.

## Model-training server expansion validation (2026-12-09)

- `model-training` connected after the credential note in `G:/code base/ssh_key` was updated from the user's supplied login. Hostname matched `p-a5d797620236-ackcs-00gjibyd`; its RTX 4090 was idle before this job. The three source videos were transferred with source/remote SHA-256 checks. An isolated `.venv` has OpenCV CSRT and ONNX Runtime CUDA. A live model smoke inference on the GPU produced RGB `[1,3,320,320]` input and `[1,6,2100]` output. A video 2 pilot window took 24.3 seconds, gave 103 strict candidates, and 16 uniformly sampled frames visibly contained a person.
- Full server runs: videos 2–3 yielded 934 strict candidate frames including 98 human seed frames; video 4 yielded 324 including 24 human seeds. Together with the previous strict set, 1273 unique frames were available. Timeline selection kept exactly 1000 images and 1008 boxes: video 2 692, video 3 70, video 4 238. All 316 previous strict images match byte-for-byte and their box records are identical in the final desktop set; all 122 human seed frames remain. No new box lacks same-frame MRZH support or has confidence below 0.75. Frame IDs, chronological order, crop bounds and 640x640 image headers passed checks.
- The portable desktop ZIP matched the server SHA-256, passed ZIP CRC, and extracted 1006 files. In a separate headless browser, the review page had 74 chronological segments and no JavaScript errors; untouched export contained only the 122 human-confirmed frames, while confirming the first segment yielded 183. Of 684 newly selected frames beyond the previous strict set, 24 were spot-checked across videos 2–4; all showed a person inside the candidate box, with some distant or edge-clipped cases still requiring review. Deliverables: `C:/Users/Administrator/Desktop/千张审核/review.html` and `千张审核.zip`. The 1000 images are review candidates, not confirmed training labels.

## Candidate model training and cleanup (2026-12-09)

- The server was idle before training. The prepared split contained 816 training images, 24 held-out human positive images, and three human-confirmed empty-label negatives. The temporal split excludes training frames within four seconds of validation frames. There were 325 head pseudo-labels at the 0.80 threshold; 24 contact-sheet examples were visually checked. All head quality claims remain provisional because no human head labels exist.
- RTX 4090 training with Ultralytics 8.4.100 and `csgo_s.pt` completed 11 epochs with early stopping. The original AMP self-check stalled on an auxiliary GitHub download; the successful run used FP32. ONNX export preserved RGB `[1,3,320,320]`, `[1,6,2100]`, and class order `head, body`.
- On the same 24 held-out human body boxes, the baseline ONNX gave approximate non-interpolated AP50 0.8398, precision/recall at score 0.5 of 0.8077/0.8750. The fine-tuned candidate gave 0.6303 and 0.5312/0.7083. Both produced at least one body detection over score 0.5 in two of three human empty-label negatives. The candidate does not pass the baseline comparison and was not deployed. The 27-image Ultralytics mixed-class mAP50 of 0.619 includes head pseudo-labels and is not a human-validated head score.
- The local cleanup removed 56,203 prior generated images and four old review ZIPs, totalling 12,740,849,080 bytes. The current `千张审核` folder retained 1000 images, and three human negatives were copied to `runs/training_20261209/negatives`. `cleanup_manifest.json` records every removed path.

## Candidate model installation check (2026-12-09)

- Copied the candidate to `models/mrzh-candidate.onnx` with SHA-256 `4FA958C831E7E9041E4028E04854A83467884BAE8C1B197C437AD2C11E4B9ED0`, matching the training artifact. `models/mrzh-fix.onnx` remains available for rollback. Only `[model] path` changed in the current runtime configuration.
- `scripts/test_all.ps1` passed: five Python unit tests, Python CUDA screen inference, native core tests, C++ CUDA two-frame headless inference, and forced DXGI recovery. Native startup reported the candidate model path, `CUDAExecutionProvider`, `output_enabled=false`, `aim_enabled=false`, and `input=disabled_headless`. No real mouse input was sent. Interactive game accuracy remains to be tested by the user.

## Latency instrumentation and BGRA local conversion (2026-12-31)

- `PairDetector` now passes the DXGI BGRA buffer directly to the embedded Python matcher. A first attempt to pass non-contiguous BGR channel views directly into OpenCV preserved detections but was substantially slower on sample images; it was replaced with contiguous conversion of only the red candidate area and each local blue-search area.
- `frames.csv` now records DXGI `acquire_ms`, `copy_submit_ms`, `map_wait_ms`, and `row_copy_ms`, plus paired detector `red_ms` and `blue_ms`. Existing `present_age_ms`, frame IDs, request IDs, and output event timestamps remain available for endpoint correlation.
- On 24 files from `data/skull_pair_samples` (12 `hit_*.jpg` and 12 `frame_*.jpg`), three repeated calls per image (72 total), Python `detect_pairs` produced exactly identical pair positions and scores before and after the local conversion change. Full-frame conversion reference mean/p50/p95 were 12.836/12.127/23.528 ms; local conversion mean/p50/p95 were 11.982/10.998/23.974 ms. This supports a mean improvement on that sample, not an end-to-end or P95 improvement.
- Release build in the separate `build_latency` directory passed. Six Python unit tests passed; native core tests passed; `scripts/check_pair.py build_latency/pair_replay.exe` passed synthetic pairing, missing-blue, reacquire, out-of-frame, and 1000px margin cases. Overlay tests passed on rerun after one initial ordering assertion failure.
- A 600-frame native headless trace on the local desktop, with no game target, no preview/overlay, aim off and output disabled, had 600 records, `lost_records=0`, `write_error=0`. Present-to-decision mean/p50/p95/p99/max was 3.487/3.322/5.634/7.835/19.558 ms. Stage mean/p95 was: present age 0.452/2.462 ms, grab 2.543/5.809 ms, acquire 1.493/4.751 ms, map wait 0.503/0.654 ms, row copy 0.498/0.741 ms, detector 1.786/3.082 ms. No red candidate appeared in this trace, and it contains no mouse-send samples; it does not verify the interactive end-to-end target.
- Preview refresh now keeps a pointer to the main-loop frame instead of copying its 4 MB BGRA buffer. Release build passed after this change. Six Python unit tests, pair replay, native core checks and timer checks passed. Overlay check failed twice at its existing topmost-order assertion (`test_overlay.cpp:36`); because this is an interactive window-order check and predates the preview change, the overlay result remains unverified in this session.
- `scripts/timeline.py` now prints count, mean, P50/P95/P99, max and number above 20 ms for correlated `sent` events. Percentiles use linear interpolation on sorted samples; failed or dropped requests are counted by status but excluded from latency statistics.
- Interactive capture now runs on a producer thread with one replaceable latest-frame slot. A 60-frame desktop exercise intentionally delayed consumption by 30 ms per frame: runs before buffer ownership exchange replaced 132–216 captures. After the exchange, a 60-frame run replaced 258 captures and measured presentation-age mean/P95 6.28/10.80 ms under the intentional delay. All frames had the configured 1000×1000 shape. This verifies latest-only replacement and frame-age accounting on the current desktop, with no game target or mouse-send events.
- `--test-latest-capture` is included in `scripts/test_all.ps1`; ordinary headless inference remains synchronous. A new Release build, 60-frame latest-capture exercise, 120-frame synchronous headless smoke, pair replay, and native core checks passed after the capture-thread integration.
- After replacing the consumer's second full-frame copy with ownership exchange across the producer, latest slot and consumer buffers, a 600-frame latest pipeline run measured present-to-decision mean/P95 4.78/7.68 ms, detector mean/P95 2.24/3.87 ms, and 27 replaced frames. A same-desktop 600-frame synchronous trace measured present-to-decision 4.48/6.83 ms and detector 2.26/4.00 ms. Without game targets, the paths are close and synchronous was slightly faster; the asynchronous path remains unproven for the heavier target-detection case.
- A fresh 180-frame headless smoke passed with aim off, output disabled, preview/overlay disabled, and no real input. It is not evidence for the requested interactive mean/P95 target.

## 2027-01-02 延迟优化对照（模拟输入）

- Windows 本机，离屏测试窗口禁用激活和真实输入，前后共用同一检测器。取 `lifeafter 2027.01.02 - 00.37.23.02.mp4` 112、190、409 秒各连续 40 帧，中心 1280×1280 BGRA 预解码，按 8.333 ms 间隔循环提交。ABBA，每轮每种模式 380 次，去掉前 20 次，每版每模式 720 次（120 张不同画面）。计时包含消息泵、设置、识别、可选标定采样和预览提交，不含休眠、桌面采集、控制输出、游戏响应和收尾拟合。原始 CSV 在 `runs/response-0102/film-{a,b}{1,2}.csv`。
- 普通循环平均 4.113→2.658 ms，P95 7.872→4.267 ms；标定平均 6.760→4.335 ms，P95 10.999→6.546 ms。两版各模式 90/720 次检测非空，逐次检测数量相同。普通循环消息泵+设置均值 1.675→0.196 ms。另用 420 张合成移动样本四轮核对标定 CSV 数组，最大差值 0，未触发队列回压。
- 真实桌面 2560×1440，1280×1280 采集，16 段各 110 帧。普通优先级原复制、movsb、4 KiB 分块、流式读取均值 0.538、0.766、0.805、0.790 ms；逐行字节核对通过。原复制时处理线程普通/略高优先级的呈现到识别结束平均 3.116/3.203 ms。离屏预览原画布、DIB、后台整帧拷贝绘制的前台均值 0.223、0.210、0.546 ms，各 440 次。未采用后台整帧拷贝或改线程优先级。以上均不能直接换算游戏响应收益。
- `scripts/test_all.ps1` 通过；检查新帧日志头和记录均 128 列。`.venv\Scripts\python.exe scripts/response.py` 默认复算最近一次标定，支持指定多个 CSV 和 `--out` JSON。历史 42447603：640 次发送、80 次起步；首次画面变化代理总时延均值 25.240、P95 41.847 ms；同向 >1.5 px 且匹配质量 >0.5 并早于下一指令的起步 49 次，呈现拟合未通过。代理条件为 45 ms 内质量低于 0.85 或出现上述同向变化。游戏已退出，未测新版游戏响应或驱动两档。游戏重启后在同场景分别用两个驱动档位做程序标定，核对漏采、有效同向起步和时延分布，不能把两种口径互相相减。

## 2027-01-02 右侧场景标定验证

使用用户 2560×1440 建筑截图的数值模拟，不作实战结果。按种子 43 生成 160 组 XY 整数偏移（各轴 ±6 px）与原点交替，比较 319 次位移。原版 `db6c418` 与新版每轴绝对误差均值：全图随动 0.1288 → 0.0349 px；用矩形近似固定人物和界面后 0.9643 → 0.0349 px，P95 1.9994 → 0.1059 px，均有 319 次通过质量检查。模拟边界也可能影响测量，不能据此推定历史场次误差。

同一固定前景假设下，`build/sync_replay.exe --probe` 的 30 秒 3751 点、640 个模拟动作，按连续响应与亚像素采样驱动完整 Session。设定 X/Y=0.250/0.375，延迟中心 25 ms、展开 10 ms，旧版 0.15183/0.31111，新版 0.25003/0.37894；两版时间均为 26/10 ms。数值为合成真值，不能写入现场。复核脚本与结果留在本机 `runs/scene_eval.py`、`runs/scene_fit.py`、`runs/scene-result.txt` 和 `runs/scene-fit.txt`，依赖原临时截图。

`scripts/test_all.ps1` 通过，含 10 个 Python 测试、合成手动和程序标定、原生配对、悬浮窗、采集与恢复。新测试覆盖固定前景、复用缓冲区、分辨率变化及像素换算。无输入 120 帧画面呈现到决策均值 4.04 ms、P95 7.52 ms，不代表游戏内鼠标响应。原生回放 CSV 确认区域 704,256,512,256。实测需重启已加载旧模块的面板，在相同视角重新标定两路。
