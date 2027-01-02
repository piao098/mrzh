# 端到端延迟优化接手文档

## 2027-01-02 中远距小幅加力

「稳锁 MRZH」重开后看 `mid_far_gain=1.03`。只增强连续跟踪双环时的中远距纠偏，标距 320–360 px 逐步恢复原力度。保留 `near4-hold` 和 300 px 上沿。实战关注中距反向，见[回放结果](testing.md)。上一个 300 px 版本为 `6953595`。

## 2027-01-02 上沿从 204 提至 300

桌面「稳锁 MRZH」启动标记 `down24+top120`。1440p 极近胸口上沿为基础 180 加余量 120，落点和控制沿用 `f7f0865`。需要恢复 204 时使用该版本的 `python_test/skull_pair.py`、`app/src/main.cpp`、`scripts/check_pair.py` 并重建。

## 2027-01-02 极近双环上沿

桌面「稳锁 MRZH」启动后看 `down24+top24`。在 `671eb8c` 基础上，1440p 极近落点最多再下移 2 px，胸口有效区最多向上增加 24 px。`focus_height=360` 仍表示基础高度。保留 `near4-hold` 和长按连发。回退时恢复 `671eb8c` 的 `python_test/skull_pair.py`、`app/src/main.cpp`、`scripts/check_pair.py` 并重建。见[离线复核](testing.md)。

## 2027-01-02 空格和前侧键连发

桌面「稳锁 MRZH」重开生效。保留 `near4-hold`、`down22` 和开关键 5。两键在游戏前台独立于辅瞄工作；150 ms 内松开不合成输入，超过后才进入连发。首次验证先看 `runs/mrzh.log` 的 `hold_ms=150` 和 `runs/mouse_diag.log` 的 `repeat total short/long`。操作及关闭方法见[使用说明](usage_zh.md)。

## 2027-01-02 14:47：极近落点微调

用户认可 14:31 这局的跟踪手感，反馈极近落点偏高。重开「稳锁 MRZH」后核对 `near4-hold` 和 `down22`。对照版本是 `7443712`（同一控制、`down18`），回退本次改动只需恢复该版本的 `python_test/skull_pair.py`、`app/src/main.cpp`、`scripts/check_pair.py` 并重建。切换 `balanced` 只切换控制，不还原落点。见[样本和局限](testing.md)。

## 2027-01-02 下午：近距试用档 `near4-hold`

桌面「稳锁 MRZH」仍从 `mrzh-steady` 启动，日志确认 `sync_policy=near4-hold`。只做了离线回放和无界面验证。下一次实战对照下方中午基准，重点看稳定段 40 px 内时间、连续保持 100 ms、快速反向和 `hold_px_x/y`，同时记录手感。若出现摆动，关闭面板，将 `configs/default.ini` 的 `near_policy` 改成 `balanced` 后重启即可恢复旧控制。精确归档仍用 `steady-20270102`。见 [回放结果](testing.md)。

## 2027-01-02 中午：近距手感基准 `steady-20270102`

用户认可的是 **12:13 启动、12:16–12:37 实战** 的版本，特别是 12:34:52–12:37:07 这段。评价：“不抖了，然后跟得还挺稳”，不足是“靠得不够近”，射击命中感仍不够。作为首选手感回退点，不代表历史贴合率最高。当天凌晨几版和离线回放不属于这份基准。

后续只研究近距离，保持远、中距离不变。先保住不抖、持续跟踪和少大幅偏离，再缩小持续跟住时的偏差。统一对照近距 40 px 内时间、40–80 px 偏差、快速反向和连续跟踪时长，进场与稳定段分开。实测分母和局限见 [测试记录](testing.md)。任何试验另开分支，固定标签不移动。

恢复时从仓库根目录执行 `git worktree add --detach ../mrzh-20270102 steady-20270102`，在新目录按 README 准备环境，使用标签内的 `configs/default.ini`，不要带入后续配置。原目录与快捷方式不会随之切换。`fc47138` 单独恢复会缺少现场配色、落点与提示音等文件。

## 2027-01-02 右上场景标定后（实战前记录）

桌面「稳锁 MRZH」→ `build_diag`。核对 `sync_policy=near3-balanced`、`sync_units=px1` 和本机 `ring_chest82+curve394+arc24+down18`。手动 1.591511/1.119175、20/40 ms；程序 1.686329/1.146398、22/30 ms。`sync_limit` 的 50/20 ms 是保守保护，非画面测量。已通过无界面启动与模拟对照，未做新实战。参见 [控制换算](architecture.md) 和 [回放限制](testing.md)。旧 `quality.py` 默认标定及 5 步换向口径不同，勿直接对照。

## 2027-01-02 稳锁回退后（历史）

桌面「稳锁 MRZH」启动 `build_diag`。现场为 `near3-balanced`、`ring_chest82+curve394+arc24+down18`，自动标定中心 25 ms、展开 10 ms。已撤销单候选备用关联，回到严格续跟。19:58 的 `near1` 是历史对照。见 [复盘](复盘.md) 的启动时间、逻辑、实测分母、回放和测试限制。最新 02:50 是回退前的中间版，不能代替回退后验收。

## 2027-01-01 近距快追 near1（历史）

开启时异步播放 160 ms 水滴声，核对 `runs/mouse_diag.log` 的 `aim=on chime=started` 和 `submit_ms`。仅开关反馈，非目标状态。保留 near1 参数。中断对比见 `docs/testing.md`、`scripts/gaps.py`。

已接入双向局部补检，重启稳锁面板后在 `runs/mrzh.log` 检查 `model=ring_chest82+curve394+arc24`。15:53 录像同一批短缺口 325 → 92 帧；脚本 `scripts/ring_gaps.py`。下一局先统计新画面的 `arc_side`、`arc_ms`、重获和多人切换，分开记录“检测为空”和“检测到了但未选择”，勿将录像找回率当作命中率。

桌面「稳锁 MRZH」→ MRZH.exe → scripts/run_cpp.ps1 → build_diag/mrzh_live.exe，启动日志 `sync_policy=near1 motion_keys=caps`。现场配置、标定沿用。下次用 `scripts/quality.py <轨迹目录> --bench`，对照 `near_chase_y`、`turn_cut_x/y`、`stall_y` 和 moves.csv；优先核对近距 20/40 px 时间、200 ms 进圈、换向后的往返和受控恢复。第二段进圈及延迟较大时的往返仍有风险。实战命中需同步射击、命中记录。回退可在独立工作树用 `50eaad8` 对应 sync.hpp、sync.cpp、trace.cpp、main.cpp 和 test_core.cpp 并全量重编，保留现场 INI。

## 2027-01-01 无响应保护 guard1（历史）

桌面「稳锁 MRZH」对应 `build_diag/mrzh_live.exe`，识别 `sync_policy=guard1 motion_keys=caps`。复用现场 INI、90% 环标和胸口曲线。检查 `stall_x/y`、`catchup_gain_x/y`、`turn_cut_x/y` 与 moves.csv 实际输出。优先按已知受控起止时间核对解控后 50 ms 输出、首次回到 20 px 内的时间、正常追踪误触发、反复穿越中心和分距离连续贴合。回放结果和局限见 testing.md；回退到 `fa4be88` 的 sync.hpp、sync.cpp、main.cpp、trace.cpp 和 test_core.cpp 后重新编译，保留现场配置。

## 2027-01-01 近距追赶记忆（历史）

桌面「稳锁 MRZH」入口仍为 `scripts/run_cpp.ps1` → `build_diag/mrzh_live.exe`，确认 `sync_policy=lag1 motion_keys=caps`。环标大小、间距均保留 90%。下次实战用 `scripts/quality.py <轨迹目录> --bench` 看近距 `lag_seconds_x/y`、`held100` 与 `reversals_s`；仅对无类型记录的旧环标场次补 `--ring`。对照 `docs/testing.md` 的同段模拟，注意反向次数。回退用 `a28f38b` 对应控制、桥接及回放版本，保留现场 INI。

## 2027-01-01 同心环与胸口落点（历史）

桌面「稳锁 MRZH」重启后应显示 `model=ring_chest82+curve394`，沿用 `sync_policy=far2 motion_keys=caps` 和现场标定。`scripts/chest.py` 从 `data/chest.csv` 重算曲线，附录像路径可输出 `runs/chest/replay.csv` 和验证图 `chest.jpg`。近处间距封顶、跳跃时重点看偏高或偏低，勿以配对数量代替贴合率。旧骷髅保留严格匹配和原 curve394，低分补救已关闭。回退时同时还原 `skull.py`、`skull_pair.py` 与测试及启动标识，保留现场 INI。

## 2027-01-01 仅保留位移键

桌面「稳锁 MRZH」沿用原入口，启动日志核对 `sync_policy=far2 motion_keys=caps`。空格不再影响预测或标定。只有 Caps Lock 按下会提示双轴短暂调整预测，不清空锁定或速度历史。无需重新标定。保留空格提示的前版为 `ff09b5c`。

## 2027-01-01 远距横向调整（far2）

桌面「稳锁 MRZH」启动日志核对 `sync_policy=far2`。远程小目标连续跟踪时横向最低 75%，纵向最低 92.5%；首次锁定和重新锁定沿用原力度，无需重新标定。`5dd1245` 为前版。近距没有切换算法，下一步建议见 `docs/architecture.md`。

评估近距时分开记录首次 200 ms 追回、进圈后 32 ms 内离开、连续留圈 100 ms 和出圈后 100 ms 内再次进圈。时间从观测算起；32 ms 是程序标定的响应中心，不能当作动作开始生效的硬门槛。

## 2027-01-01 远距减力（far1）

桌面「稳锁 MRZH」重启后检查 `sync_policy=far1`，沿用原标定。连续跟踪远处小目标时，横向最多减 15%、纵向最多减 7.5%。`066573c` 是调整前的 `hold1`。本次最新可用实战为 14:16–14:37 的 `range1`，对比 `hold1` 与 `far1` 用的是同轨迹回放。

下次优先核对远距较大反向、画面过中心、纵向大偏差和 200 ms 追回；回放显示反向下降但画面过中心次数变化很小。日志未记录游戏内部辅瞄输出，不据此断定抖动成因。

## 2027-01-01 近距贴合（hold1）

桌面「稳锁 MRZH」使用 `mrzh-steady`，重开后在 `runs/mrzh.log` 核对 `sync_policy=hold1`。沿用原标定。`frames.csv` 保留 `range1` 的计时字段，末尾再增加 `hold_delta_x,hold_delta_y`。正负表示预测沿对应轴的改变量；判断加力或收力时还要看偏差方向。

下次实战优先检查近距连续 100 ms 留在 20 px 内的时长占比、出圈后 64 ms 是否仍在外、慢速反向及纵向大偏差。对照新字段区分未介入、预测不足和过度纠正。离线提升较小且反向略增，不能当作实战验收。详见 `docs/testing.md`。要单独撤回本次控制改动，使用 `5c15917` 重建，保留现场配置；关闭画面年龄补偿不会关闭本次预测修正。

## 2027-01-01 稳锁版（上一版 range1）

桌面「稳锁 MRZH」指向 `mrzh-steady`。旧标定可直接用；启动日志确认 `auto_age_ms=6.000000 age_weight=0.250000 sync_policy=range1`。查看 `frames.csv` 末三列：跳过的纯光标事件数、采集完成到主循环取帧时间、当帧程序鼠标响应中心。标定 CSV 新增 `present_ms`，缺失为 -1。关闭逐帧修正用 `[camera] age_compensation=false` 后重启，采集与日志仍保留；整套修改前的提交为 `798b85c`。

下一步：同场景重新测程序标定，比较相同起终点的发送→就绪时间，再对照实战近距连续贴合、纵向大偏差和慢速反向。27 ms 是按桌面更新时间重新拟合的结果，不代表原来 32 ms 已缩短 5 ms。见 `docs/testing.md`。

## 自身横移测量（单独启动）

桌面「AD 横移测试」或根目录 `AD.cmd`。关闭辅瞄，找无人、平坦、左右畅通的位置，正对有纹理的静止墙面，别贴着墙，保持鼠标不动。启动后 90 秒内切回游戏，静止 2 秒，30 秒内开始。首次 A/D 后计时 60 秒，先分开按住 A、D 各 0.4～0.8 秒，中间松开停半秒；再连续 A→D→A，每个方向约 0.3～0.5 秒，尽量少重叠；穿插短点并重复这两组。F12 或失焦提前结束。测试不产生输入，不影响主面板的按键读取策略或标定。

看 `runs/strafe/<场次>/summary.json`，复核 `keys.csv`、`events.csv`、`scene.csv`、`response.csv`。重算：`.venv\Scripts\python.exe scripts/strafe.py runs/strafe/<场次>`。只测本机按键到可见背景的关系，包括相机跟随，不直接证明服务器运动规则或其他玩家的显示时序。

## 双路速度同步（独立分支 codex/steady）

IMM 已实现为离线实验，桌面仍是 `range1`。`scripts/forecast.py` 可同时对照原始预测和模拟控制，`--turn` 增加显式换向模式；逐帧 `--csv` 记录提前量、各模式权重和双轴计时。直接替换后近距反向增加；后续先用未参与调试的新场次验证，详见 `docs/testing.md`。

当前分距离版：从桌面“稳锁 MRZH”启动，核对 `runs/mrzh.log` 的 `sync_policy=range1`，保留现有标定。`frames.csv` 新增 `far_factor`、`restraint_x/y`（预测与额度收紧程度）、`pursuit_x/y`（持续落后时的追赶权重）；结合 `near_factor`、`closing_x/y` 和实际发送看。用 `scripts/quality.py runs/trace/<场次>` 复核分距离、低速反向、连续贴合和起段追赶；默认参数对应这次标定，换标定后按启动日志传 `--hand X Y 延迟 宽度 --auto X Y 延迟 宽度`。老 `policy.py` 冻结预测，不能评价分距离版。回退控制代码用 `0683492`，标定前控制对照 `c4b17a3`；代码和个人配置分别保留。详见 `docs/testing.md`。

标定后收力版：无需重标。启动日志 `auto` 为镜头实测值，`sync_limit` 为输出收力上限。对照 `frames.csv` 的 `closing_x/y`（接近中心时分轴收力程度）、`lock_state`、`lead_x/y` 和 `moves.csv` 的实际发送量，重点复核新锁、短时反向和持续 ≥150 ms 的偏差。前版 `8fb9ea9` 仅用标定值约束输出。离线回放口径见 `docs/testing.md`。

桌面“稳锁 MRZH”从 `mrzh-steady/MRZH.exe` 启动。关闭旧面板后打开，启动辅瞄为关，前台授权为开。日志 `path=10`，1280×1280 采集，中心躯干有效区 512×360。旧“大范围 MRZH”仍为 d067fc0 的 640×768 强追版；只切移动路径不会恢复范围。

1. 手动标定：保持辅瞄关闭，点“手动标定”，切回游戏，保持人物站定，对着纹理清晰的静止建筑，左右、上下各来回几次，间歇停顿，前后半段均覆盖两轴，30 秒后回面板看结果。移动别太快、别贴视角极限。切出游戏提前结束，F12 停止。只更新通过复核的轴，未通过的保留配置值。
2. 程序标定：先关闭辅瞄，保留前台输入授权，点击“程序标定”。切回游戏，站定对准有纹理的静止建筑，松开鼠标，按一次辅瞄开关键确认。此时辅瞄保持关闭，镜头自动小幅水平、垂直往返 30 秒，无需目标。期间再按开关键、按 F12 或切出游戏即取消。结束后看面板“已保存：程序XY”，双轴未通过则保留原值。不会覆盖手动通道。
3. 核对 `runs/mrzh.log` 的 `camera raw=1`、`calibration ended`（`samples` 和面板显示的是采样总帧数，有效位移片段需按 `calibration-*.csv` 分轴统计），以及 `runs/trace/<场次>/frames.csv` 的 hand/auto 计数、pending、velocity、lead、lock_state。原始输入没有接入时只估算程序通道，不能标定。先核对仅手动、仅程序时计数是否串路，再统计持续跟踪偏差、短时间反向、多人时留锁和失锁时长。历史日志没有手动计数、人物身份或完整候选，不能还原真实换人率。

4. 路径 10 更新：按键只在画面确认减速时短暂收回部分预测，四键旧版 `c4b17a3` 可回退。复盘先排除 `fresh=0` 和 `probe=1`，再按连续段统计，将 `held/pressed` 与 `key_cut_x/y` 区分；不采集 A/D 或 W/S，先对照画面急停（`brake_x/y`）、跳跃、位移技能和无提示时的跟踪，再判断能否进一步加强。`scripts/observe.py` 使用固定 50 ms 预测窗口，程序延迟重标后需调整该口径。

## 2026-12-31：近点强追

桌面“大范围 MRZH”默认 `rapid`（近点强追＋远距限额，日志 `path=9`）。仅近点力度 1.4 → 2.1；有效区 640×768，20～56 px 过渡、48 ms 换向恢复、近点 75% 同向限额不变。面板切回“近点增强＋远距限额”即可对照上一档。评估时同时看每次非零输出的幅度和总位移；动作变大可能提前触及限额。

## 2026-12-31：近点增强

桌面“大范围 MRZH”仍是 `mrzh-wide\MRZH.exe`，默认路径改为 `close_range`（近点增强＋远距限额，日志 `path=8`），有效区仍为 640×768。对照时在面板选“近点纠偏＋同向限额”（`fine`，`path=7`），保持范围一致。优先比较连续跟踪 300 ms 以后的新画面中，中心半径 20 px 内占比、5～10 px 纵向偏差的纠偏比例和方向反转次数。下面是历史版本记录。

## 2026-12-31：扩展躯干范围

桌面“大范围 MRZH”→ `mrzh-wide\MRZH.exe`。启动日志 `pair capture=1280x1280 focus=640x768`，沿用 fine 控制、Y=1.00，开机辅瞄关闭。旧的桌面 MRZH 快捷方式仍指向原工作树。只开一个实例；回退用 `mrzh-fine\MRZH.exe`。重点观察边缘目标误选率、持续跟踪和实战耗时，区分有效区高度和 Y 力度。

## 2026-12-31：近点纠偏实验

`mrzh-fine\MRZH.exe` 默认“近点纠偏＋同向限额”（`fine`，日志 path=7，Y=1.00）。回退用 `mrzh-feedback\MRZH.exe`，或切回“延迟补偿＋同向限额”并恢复 Y=0.74。分开运行，勿同时开启。用新 `runs/trace` 复查持续跟踪 300 ms 以上且 accumulated>0 的样本：Y 绝对误差、中心半径 20 px 内占比、过中心和含停顿换向。此前只有日志回放及无输入测试，见 `docs/testing.md`。

## 2026-12-31：同向限额实验版

独立工作树 `mrzh-feedback` 的 `MRZH.exe` 默认使用 `budget`（延迟补偿＋同向限额）。桌面入口仍是主工作树版本。实验版可切换到“分轴延迟补偿”做同参数对照。先正常关闭旧实例，单独运行实验版；复测看 `runs/trace` 中相同 frame 和 sequence 的 requested、sent、limited，结合含停顿反向次数、中心误差和过中心次数判断。旧回放样本量已更正，见 `docs/testing.md`。

## 2026-12-31 19:00: MRZH desktop test

Desktop `MRZH.lnk` now uses the `b67d760` red matcher in this working tree, with the existing latest-frame capture and `runs/trace` logging. Source and module backup: `runs/peaks/pre-live/`. For OpenCV rollback set `_native_peaks = None` in `python_test/skull.py` and restart. See `docs/testing.md` for the replay versus live test distinction.

## 2026-12-31：本轮检测目标

上一版控制器配置为 `movement_path = feedback`。它只记录成功发送的鼠标事件，按 40 ms 全效和 20 ms 衰减扣除尚未体现在画面上的估计位移；如果估计足以覆盖当前误差则停住，不会主动反向。该版本仍需实战验证，主工作树尚未切换。

有配对帧的完整检测均值低于 5 ms，计时为 `PairDetector::infer`。两段录像 745 个固定命中帧：连续回放 6.788 → 4.456 ms，P95 10.581 → 6.394 ms；逐帧交替解码和校验时 4.606 ms，第二段单独 5.028 ms。2,943 帧非计时输出相同。实战运行的端到端指标仍需另测。详见 `docs/testing.md` 与 `runs/five/summary.json`。启动入口仍为 `MRZH.exe`，会在 `build_diag` 构建 `_pair_pixels.pyd`；旧算法基准为 `codex/pair-five` 的 `97a9ace` 中两个 Python 检测文件。

## 原端到端目标（历史口径）

目标是让当前识别与跟踪程序更快地对新画面作出响应。验收指标按同一画面帧定义：

`该帧在桌面呈现的时间 → 程序为该帧发出鼠标输入调用的时间 ≤ 10 ms`

必须使用 DXGI 呈现时间和鼠标输出事件的帧号、请求号进行关联。模型推理耗时、采集返回后的耗时、或只有中位数的单项成绩，都不能单独代表端到端结果。分别报告 p50、p95、p99、最大值以及样本量；同时说明完整运行区间、游戏是否在前台、面板预览和悬浮层的开关状态。

## 当前项目和运行方式

- 项目根目录：`G:\code base\mod creater\mrzh`
- 当前分支：`codex/review-four`
- 主要入口：根目录 `MRZH.exe`。它通过 `scripts/run_cpp.ps1` 设置运行目录和依赖环境，并调用 `build_diag\mrzh_live.exe`。
- 当前默认识别路径：`[model] detector=pair`，在 1000×1000 居中采集图上运行红蓝骷髅匹配；目标输出是估算躯干点。
- 当前工作树有大量已有改动和未跟踪文件，属于现有项目工作内容。新对话应先运行 `git status --short`，只检查和修改延迟任务涉及的文件，不重置、清理或整体覆盖工作树。
- 项目约定在根目录 `AGENTS.md`。构建脚本为 `scripts/build_cpp.ps1`；完整检查脚本为 `scripts/test_all.ps1`。本任务应只运行与实际改动相关的必要检查。

## 已有实测基线

来源：`runs/trace/2026-12-31-02-35-15.757293_33000/frames.csv` 与 `moves.csv`。使用同一帧号关联采集记录和发送记录后得到：

| 阶段 | p50 | p95 | p99 | 最大值 |
| --- | ---: | ---: | ---: | ---: |
| DXGI 呈现帧年龄（取帧完成时） | 7.226 ms | 18.603 ms | 31.125 ms | 171.646 ms |
| 取帧完成到决策时间 | 2.410 ms | 9.323 ms | 13.323 ms | 26.727 ms |
| 决策到鼠标发送调用 | 0.047 ms | 0.144 ms | 0.211 ms | 5.482 ms |
| 取帧完成到鼠标发送调用 | 7.491 ms | 14.405 ms | 16.553 ms | 19.642 ms |
| DXGI 呈现到鼠标发送调用 | 15.561 ms | 24.907 ms | 30.627 ms | 41.452 ms |

该基线有 45,438 条帧记录、45,870 条决策记录和 1,626 条含发送时间的鼠标记录。现有 trace 总结为 `lost_records=0`、`write_error=0`。基线说明程序拿到帧后的处理和画面本身的年龄都占了延迟；但它没有拆开 DXGI 等待、GPU 读回和像素复制各自耗时。

基线配置记录的有效配对焦点为 392 px。`configs/default.ini` 中 `capture.timeout_ms=100`；这表示等候新桌面帧的上限，不是稳定帧率或 10 ms 保证。运行日志和 CSV 要用于判断游戏、桌面合成和采集器的实际节奏。

## 代码和证据位置

- `app/src/main.cpp`：主循环、参数刷新、识别调用、决策、trace 记录、预览和悬浮层更新。
- `app/src/dxgi_capture.cpp`、`app/include/dxgi_capture.hpp`：DXGI 帧采集、CPU staging 读回、呈现时间年龄、采集尺寸。
- `app/src/pair_detector.cpp`、`app/include/pair_detector.hpp`、`python_test/skull_pair.py`：native 到 Python 的配对识别路径和图像匹配。
- `app/src/mouse_output.cpp`、`app/include/mouse_output.hpp`：独立鼠标发送线程及事件时间戳。
- `app/src/trace.cpp`、`app/include/trace.hpp`：`frames.csv` / `moves.csv` 记录与队列关联。
- `app/src/preview.cpp`、`app/include/preview.hpp`：控制面板预览绘制和可调参数读取。
- `app/src/overlay.cpp`、`app/include/overlay.hpp`：游戏画面悬浮识别层。
- `docs/architecture.md`：识别与运行架构；`docs/testing.md`：此前识别和采集验证证据。

## 中断前正在进行的改动

以下更改已出现在工作树中，但在本次中断前没有完成构建或验证：

1. `app/src/main.cpp` 将 `Frame` 移到循环外，意图复用 BGRA 像素缓冲，减少每轮重新分配。
2. 同文件把面板参数读取和控制器配置频率限制到约 20 ms 一次，并意图把预览、悬浮层和输入状态文字更新限制到约 33 ms 一次。
3. 当前视觉更新逻辑需要先整理。它以 `visual_refresh_previous` 是否刚被预览刷新分支更新来决定是否刷新；刷新分支本身带有 `preview` 条件。因此当没有 `preview`、只有 overlay 时，overlay 更新条件不会成立。即使当前默认入口同时开启预览，也应改成清楚的每轮 `refresh_visuals` 布尔值，并让 preview 和 overlay 各自按该标志更新，然后再编译。
4. `app/include/dxgi_capture.hpp` / `app/src/dxgi_capture.cpp` 现有差异包含此前已做的 capture margin 与帧呈现年龄记录。保留这些差异；它们不是本次新增的优化结果。
5. `app/src/preview.cpp` / `app/include/preview.hpp` 已有其他未提交功能改动。中断前没有成功修改预览类实现来提供缓冲区引用或共享帧存储；主循环节流预览只避免部分复制，实际每次 `preview->update` 仍会复制 `Frame`。

中断前最后一次查看的状态是：上述源码 diff 存在；没有证据显示新的 C++ 编译、自动化测试、同视频 replay 或实时游戏 trace 已运行。不要把这组性能改动写成通过验证。

## 推荐接手顺序

1. 重新查看项目和上级适用的 `AGENTS.md`，并记录 `git status --short`。确认当前 `build_diag` 是否可安全重编译；若目标进程占用可执行文件，另用项目内独立构建目录。
2. 阅读 `app/src/main.cpp` 中从 `panel_refresh_previous` 到循环尾部的当前差异。先把视觉更新节流改成独立的明确条件，确保仅预览、仅 overlay、两者同时启用和 headless 路径行为都清楚。让实时控制继续逐帧读取最新输入状态；只节流绘制和低优先级状态文字，不节流目标控制或实际输出。
3. 决定是否继续“20 ms 读面板一次”。滑块参数更新会有最多约 20 ms 的采纳间隔。若保留，验证热键切换、紧急停止、重置、保存和参数调整没有被延迟或丢失；如果 UI 命令目前只在该分支消费，需要把离散命令和高优先级输入状态留在每轮处理。
4. 构建并运行最小相关检查。至少包括项目 C++ 构建、pair replay 的合成样本与已录制视频等价性；需要时再运行对应 native core、overlay 检查。不要只依靠编译来说明延迟已经下降。
5. 对同一视频、同一采集裁剪、阈值、focus 和帧区间运行前后 replay，逐帧比较配对数量、坐标和分数，同时报告匹配耗时分位数。这只检验离线匹配，不代表桌面到鼠标的端到端延迟。
6. 通过实际交互会话生成新的 trace。让用户按自己的测试场景运行程序，再读取新会话 `frames.csv`、`moves.csv` 和 `summary.txt`。用同一帧号和 sequence 关联鼠标事件，计算呈现到 send、ready 到 decision、decision 到 send 的 p50/p95/p99/max；同时检查积压、替换、失败、超时和 trace 丢记录。
7. 若呈现年龄本身仍是主导项，下一阶段分别为 `AcquireNextFrame`、`CopySubresourceRegion`、`Map` 阻塞和 CPU 行复制加入微秒级时间戳。每次只改变一个热点，并用日志证实收益。可评估 D3D11 staging ring、直接裁 ROI 读回或更快的帧路径，但每一种都要复核帧新鲜度、像素内容和配对结果。
8. 将已经测过的结论追加到 `docs/testing.md`，把稳定的采集和节流设计记录到 `docs/architecture.md`。保留旧基线，写清测试环境、配置、trace 路径、样本量和分位数。

## 端到端验收记录格式

每次对比都记录：

- commit / 工作树摘要，以及本次具体代码差异；
- 显示器分辨率、刷新率、游戏显示模式、采集窗口尺寸和 DXGI adapter；
- detector、模型/配对阈值、focus、预览和 overlay 状态；
- 运行开始和结束时间、帧数、关联到发送调用的样本数；
- 呈现→采集完成、呈现→决策、呈现→发送、采集完成→决策、决策→发送的 p50/p95/p99/max；
- `AccumulatedFrames`、采集 timeout、无目标帧、发送状态和 trace 丢记录数；
- 对应 trace 目录及可复现命令。

结果说明只对所测配置和会话负责。达成条件按呈现到发送的样本分布判断；若用户要求每帧都在 10 ms 内，则还需明确报告任何超限样本，而不能只报平均值或中位数。

## 2026-12-31 延迟优化进展

- 重新核对原基线目录后，`frames.csv` 实际有 45,870 条数据行和 45,870 个不同帧号；`moves.csv` 有 1,626 条数据行，均为 `sent`。此前“45,438 条帧记录、45,870 条决策记录”的描述与文件不符。复算百分位时也要注明采用的分位数算法。
- `PairDetector` 不再先把整张 BGRA 帧转换成 BGR；现在只把红候选扫描区和每个蓝标局部搜索区转换成连续 BGR。72 次样本图片回放的坐标、分数完全一致；平均 detector 时间从 12.836 ms 降至 11.982 ms，P95 为 23.528 ms 到 23.974 ms，说明目前证据支持均值改善，未显示尾部改善。
- 新 trace 增加 `acquire_ms`、`copy_submit_ms`、`map_wait_ms`、`row_copy_ms`、`red_ms` 和 `blue_ms`，用来决定下一步应优化等待、读回、行复制还是识别。
- 预览刷新现在引用主循环的 BGRA 帧缓冲，不再复制整帧。主线程在下一次覆盖该缓冲前会先 pump 窗口消息，因此绘制期间帧数据有效；独立 UI 线程若将来引入，必须改回拥有缓冲或同步复制。
- `scripts/timeline.py` 在合并 trace 后会打印已关联 `sent` 样本的 mean、P50/P95/P99、最大值和超过 20 ms 的数量，采用线性插值百分位；被拒绝或丢弃的请求仍按状态统计，不混入发送延迟。
- 交互模式已改为 DXGI 后台采集和单槽 latest-only 帧传递；headless 继续走同步路径。`capture_skipped` 记录采集线程已完成、但在送入检测前被新帧覆盖的帧数。消费端包含等待期间的时间修正到 `present_age_ms`。缓冲所有权交换后，本机故意每帧延迟消费 30 ms 的 60 帧检查替换 258 帧，呈现年龄 mean/P95 为 6.28/10.80 ms，尺寸 1000×1000。它验证了替换机制，不代表游戏延迟结果。
- 新 Release 构建、latest-only 采集检查、同步 headless smoke、配对 replay 与 native core 检查均通过。下一步仍需在游戏前台测量呈现到实际发送的分布。
- 消费端已从复制整帧改为在三块帧缓冲之间交换所有权。本机 600 帧 latest pipeline 测得呈现到决策 mean/P95=4.78/7.68 ms、推理 mean/P95=2.24/3.87 ms、替换 27 帧；同桌面 600 帧同步路径为 4.48/6.83 ms、推理 2.26/4.00 ms。无目标负载下同步略快，后台采集对目标帧高负载场景的收益还未验证；这两组都没有真实鼠标发送事件。
- 本机 600 帧 headless 会话的呈现到决策 mean/P95 为 3.487/5.634 ms，trace 无丢记录；但该会话没有游戏目标和鼠标发送事件，不能证明交互式端到端目标。
- 编译、配对 replay、Python 单元、native core、timer 和 180 帧 headless 检查通过。Overlay 检查两次在既有 topmost-order assertion 失败，尚未验证。当前下一步是取得相同游戏场景下、辅瞄启用并产生真实发送事件的 trace，再按帧与 sequence 计算呈现到发送 mean/P95/P99/max。不能用 headless 结果替代这项验收。
