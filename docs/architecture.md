# Architecture

## 2027-01-02 中远双环连续跟踪 +3%

在原有分轴减力后，`SyncFrame::drive` 仅为连续跟踪的双环目标将两轴请求乘以 `range_gain`。原始标距 ≤320 px 时 1.03，320–360 px 线性退至 1，避免和近距分支叠加。首帧、重新捕获、反向保护、在途预算和全局灵敏度沿用原值。保留 `far_factor` 的计算，因为改它也会改变预测和在途保护。最终发送经过取整与限额，不一定增加 3%。

## 2027-01-02 极近上沿 300 像素

1440p 稳锁版只把双环上沿的额外余量从 24 改为 120 px。双环间距 ≤396、398、≥400 px 时，按原渐变分别允许胸口到准星上方 180、240、300 px。下沿、横向、胸口下移曲线和采集框保持不变。常规识别和遮挡补检共用此范围。

## 2027-01-02 极近双环：下移 2 像素，上沿放宽 24 像素

筛选对象是推算的胸口，红蓝标可以在焦点框上方。以 1440p 为基准，双环间距从 396 到 400 像素时，附加下移从 0 逐渐增至 24（原为 22），胸口可选区上沿从准星上方 180 逐渐放至 204。两项增量都按完整屏幕高度缩放，间距封顶后保持平坦。常规配对和遮挡补检共用 `ring_focus_top`。保留 1280 方形采集和基础 512×360，避免全局增高把中远目标和下沿外的目标也纳入。实际图标超出采集画面时无法靠放宽筛选找回。

## 2027-01-02 面板按住连发

配对面板在原有鼠标原始输入上增加键盘设备，只跟踪空格和鼠标第 5 键（XBUTTON2）。`RepeatKeys` 按设备记录物理按下和释放，过滤无设备、程序签名和键盘自重复，拔出设备清除持有状态。轮询系统键态会混入自身发送的松开，所以仅用原始消息判断持有，不拦截实体首按和最终松手。

主循环在等待新画面前处理独立的两路计时，不等待识别目标或辅瞄开启。按下后默认先等待 150 ms：在门限前松开只记为短按，不发送任何合成事件；超过门限后才发送一次合成松开，30 ms 后重新按下，随后按 100 ms 周期重复。每次循环延迟时不补发积压的次数。沿用已验证的游戏窗口和真实输入授权，发送前再核对前台与 F12。失焦、标定、改绑、撤销授权、发送失败或与开关键冲突时取消该次连发，等待下一次实体按下。无界面模式不注册设备也不运行连发。关闭两路可在 `[repeat]` 下设置 `space=false` 和 `side=false`。

## 2027-01-02 极近环标落点 down22

沿用下方 down18 的距离分段，将附加下移上限从 18 改为 22 px（1440p）。相对上一版，间距 ≤396 不变，398 多下移 2 px，≥400 多下移 4 px。按完整屏幕高度缩放。保留 `near4-hold`、横向位置、标定和焦点大小，焦点上下边缘的入选结果可能改变。选小幅修正是因为两批人工胸口样本偏差方向不同。

## 2027-01-02 近距持续偏差修正 near4-hold

`[control] near_policy = hold` 在 `balanced` 上只调整近距的预测位移。原档 `balanced` 仍可选。原始环距 ≥396 px、连续跟踪超过 150 ms 时逐轴判断。最近约 40 ms 始终偏在同一侧，并且最近约 64 ms 扣除镜头运动后的位移也朝这一侧，才补偿。趋势 12–50 px、同侧最小偏差 0–18 px 和段龄 150–180 ms 逐渐增加权重。接近、反向收力、镜头疑似停滞时减弱；跨中心、重获、位移键提示期间不补。该判断基于屏幕轨迹，无法确定游戏内真实受控状态。

每轴最多补同侧最小偏差的一半，且不超过 16 px；与原预测合成一次请求，手动和程序在途抵扣、位置预算、前台检查照旧。只复用已有历史，不累计欠款。`frames.csv` 末尾 `hold_px_x/y` 为实际加入预测的有符号像素量，并非已发送的鼠标步数。目标关联、落点、标定及中远距分支不改。

## 2027-01-02 标定后的同步控制 px1

`sync_units=px1` 叠加在 `near3-balanced` 上。手动输入独立估算已生效与在途像素，禁止拿手动倍率除程序输出。程序基础纠偏按轴乘 `min(1, 1.2/程序倍率)`，只影响基础曲线；持续跟随上限同时受 2 步/ms 和 2 px/ms 限制。反向保护按实际发送差达到 5 步或预计 5 px 判断，当前横向 3 步、纵向 5 步。新标定自动更新这些换算。

追赶、纵向快追和近距替换已经按各轴倍率换算一次。只对已确认的均衡档近距替换，在轴倍率不低于旧保护下限时，按程序响应中心从 32 到 22 ms 将速率从 1 调到 2 倍，区间外保持端点，单帧仍最多请求剩余偏差的 80%。初选不走此分支。实测时序用于估计画面；最保守预留仍为 40–60 ms，非每次强制等待。维持原识别、关联、焦点与上限。回退控制可恢复 `5ee607c` 的 sync.cpp、feedback.hpp、calibration.hpp 和 test_core.cpp，保留现场 INI 重新构建。

## 2027-01-02 极近环标落点 down18

只在环标 `chest_drop` 的原始曲线后增加向下偏移。按屏幕高度归一至 1440p 后，间距 ≤396 px 不变，396–400 px 线性增加到 18 px，≥400 px 固定增加 18 px；偏移量按完整屏幕高度同比缩放。常见的 400–402 px 波动不改变附加量。常规识别、局部补检和离线投影共享函数。原焦点边界仍按修正后的胸口筛选，靠近上下边界的候选可能改变。水平位置、骷髅投影和控制器未改。当前启动日志标记 `ring_chest82+curve394+arc24+down18`；还原原曲线只需去掉 `chest_drop` 的额外偏移并同步标记和测试。

## 2027-01-02 近距 40 px 跟随 near3

`configs/default.ini` 的 `[control]` 可选 `near_policy = balanced`（缺省）、`tight`（贴合优先实验档）或 `near2`（完整旧控制），重启生效。日志 `sync_policy` 分别是 `near3-balanced`、`near3-tight`、`near2`。不改变识别、目标关联和焦点范围。40 px 是评价半径，未改瞄点和统计分母。

只在确认的环标上启用，原始间距 384–396 px 逐渐接入，沿用原追踪状态和 16 点历史。对连续观测，分别计算去掉程序镜头位移的相对运动、手动运动及尚未显示的手动输入。均衡档取 12/28/56 ms 三段，预测限幅 35 px，贴合档取 8/31/42 ms，限幅 63 px。窗口系数是屏幕数据的经验拟合，不代表人物物理速度或网络时延。有效历史 10–20 ms 渐入；位移键、检测中断、镜头停滞时撤下额外追赶。`frames.csv` 记录 `approach_x/y` 权重。

新的两轴输出按剩余误差替换旧请求，保留手动和自动在途抵扣。均衡档每轴位置预算最高 80%，进场后保留反向收力；贴合档最高 88%，明显减弱接近限速和反向收力，实测前不作为默认。两档仍经过发送端同向预算、限幅和前台检查。滚动窗口跨远近分界时，后续误差会受已发送动作影响。

## 2027-01-01 近距环标纵向参数 near2

沿用下方 near1，限近距环标快追。Y 向每秒系数 80 → 95，单帧上限仍为剩余量的 65%。最近约 40 ms 同侧偏差不足 4 px 时的支持度从 35% 提到 65%，到 24 px 仍为 100%。这样在确认后更早响应，而非等待连续落后。为减轻上下反拉，Y 反向收力的解除范围由 50–80 改为 70–100 px；X 仍为 50–80 px，同时扩大两轴范围会加重横向落后。最大减力 95%、进场时序、在途预算、无响应保护和远距参数沿用 near1。日志标识 `sync_policy=near2`。回退时只需恢复这三项和日志标识，不影响 arc24 补检。

## 2027-01-01 双环遮挡补检 arc24

数字、特效或小盾牌会粘连轮廓或遮住圆心，降低整图阈值仍无法找回没有轮廓的环。保留 `live_trace` 严格算法和旧骷髅路径，原生每个检测器持有一个 `RingTrace`。仅上一对唯一、严格通过的圆环能提供位置与尺度，300 ms 内有效；补出结果不能延长有效期。参数变化、多人、旧图标、开关、前台切换和采集异常等会清除历史。用户调高红/蓝阈值超过 0.79/0.64 时只走严格检测。

严格检测无结果且没有越界配对时，在上次两侧各约 100 px（1440p）的邻域找本帧完整环。另一侧按同高、间距为有色直径的 3.00–3.32 倍检查 9 个圆心，每处沿 24 个方向检查圆点、空隙、两处环带和外部。圆心可被遮住，但至少三个象限仍需内外边界；若伤害字填满部分空隙，则要求圆心和四象限外沿都清楚。双向找到同一对时去重，多对候选放弃。越界帧跳过、不续期。沿用原胸口投影、有效范围和控制器。

`frames.csv` 末尾追加 `arc_side`（1 红完整、2 蓝完整、0 没有补出）、`arc_rays`（完整内外边界方向数）和 `arc_ms`（含尝试失败的耗时，计入总检测时间）；红蓝候选统计仍只记录严格检测。残环分数是几何评分，不是概率。回退可恢复 `ea2a524` 的检测桥和日志代码并重建，或直接离线调用原 `live_trace`。

## 2027-01-01 开启反馈

`Hotkey::refresh` 处理急停、标定和按键次数后，只有最终由关切到开才返回 `activated`。交互面板通过 `PlaySoundW` 异步播放内嵌的 `app/assets/on.wav`，失败不回退到系统提示音。`runs/mouse_diag.log` 的 `chime` 和 `submit_ms` 记录提交结果及耗时，不表示设备已发声。声音不依赖每帧识别或目标重获。沿用 near1、双标确认和前台授权。

## 2027-01-01 近距环标快追（near1）

目标是提高进圈机会和圈内时间，同时减少来回拉动。沿用 guard1 的控制、预测、预算和授权。只对有历史且允许记忆的同心环生效，原始间距 360 到 396 px 线性增加权重。双轴同时提速会显著增加往返，故只在 Y 轴竞争替换较弱的请求。先扣手动及程序在途位移，再取剩余指令的 min(80 × 帧间隔秒数, 0.65)，按标定换算到鼠标计数并应用 Y 倍率。权重随当前偏差 0–20 px、最近约 40 ms 同侧最小偏差 4–24 px（支持度 35%–100%）增加，正在靠近时收力，stall_y 达 0.5 时退出快追。near_chase_y 记录混合权重，并非最终发出量。

若当前偏差与最近一次同轴较大输出相反，两轴各自最多减力 95%，50–80 px、距发送 80–150 ms 分别线性解除。与原 turn_cut 取较大值，不重复相乘。首次接近时延后新增收力：从连续段起点 90 到 120 ms 渐入，与已有 20 px 接触记忆取较大值。段起点按时间保存，不依赖 16 点缓存是否已填满。重新建段时清零计时。原有重复反向保护仍独立生效。

## 2027-01-01 分轴重复反向和无响应保护（guard1）

在 lag1 上复用原有轨迹与程序已发计数，不采样背景、不读取游戏状态。每轴相邻有效观测的已发计数差绝对值 ≥5 视为较大输出，间隔 ≤80 ms 且变号记为反向。首次反向照常响应。反向后 200 ms 内若当前偏差与最近 80 ms 的较大输出再度相反，该轴 ≤50 px 最多收力 70%，50–80 px 线性恢复，时间权重也在 200–260 ms 线性恢复。保留原有在途预算，换目标、断续重建、授权失效或 Caps 提示清除历史。`turn_cut_x/y` 是减力比例，不是已发送量。

近距同轴连续偏差 >20 px 时，复用最近约 64 ms 的真实观测（至少 48 ms）。按纠偏方向取程序预计可见位移和包含手动输入的净位移的较小者 E。E 从 10 到 20 px 逐渐采信；偏差峰谷范围从 0.4E 缩至 0.15E 时逐渐提高无响应分数（过渡宽度至少 3 px）。`stall_x/y` 为分数，满分约 80 ms 消退，≥0.5 时清空该轴额外追赶记忆，较低时减缓积累。基础纠偏、速度提前量及在途限额仍保留。该指标只说明已发动作未伴随明显相对位移，无法确认受控；目标同速、反向手动输入、镜头约束都可能改变结果。运动目标仍可能掩盖受控。暂不采用背景光流；如需独立验证优先离线检查同步录像。

## 近距持续追赶（lag1）

同心环只在计算近距权重和时间修正权重时把标间距除以 0.9，396 px 达到旧版 440 px 的近距权重。骷髅仍用原间距。配对、目标关联、胸口投影、误差和 `far2` 远距减力保持原始像素。原生入口请求 `live_trace` 的第 12 项环标标志，旧入口仍返回 11 项。

`SyncTrack` 用两个浮点数记住各轴持续落后的毫秒数。复用原来约 40 ms 的同侧最小偏差；该轴持续超过 20 px 且近距权重大于零时，按新画面间隔（单次最多 16 ms）乘 `1 - 4 × closing` 更新，限制在 0～160 ms。接近时原有 `pursuit` 立即收力，记忆最多按三倍速度消退。过中心、进入该轴 ±20 px、离开近距、丢点或歧义、重建历史、辅助关闭、失去前台授权、标定和 Caps 位移提示清除记忆。重复画面不累加。

`SyncFrame::drive` 把追赶候选的系数从 16/s 逐渐提到最多 32/s，仍按实际剩余偏差算，单帧最多取 40%。只在原输出较弱时按追赶权重替换，仍受在途额度约束。避免了存储或累加待发指令，无额外历史扫描、分配和图像计算。`frames.csv` 追加 `ring,catchup_gain_x,catchup_gain_y`；后两列是额外候选系数，非实际发送量。回退基线 `a28f38b`。

## 远距横向调整（far2）

沿用 `far1` 的范围和生效条件。连续跟踪的横向系数改为 `1 - 0.25 × far_factor`，纵向仍为 `1 - 0.075 × far_factor`。标间距 220、270、320 px 时，横向分别为 75%、87.5%、100%。回退到 `5dd1245` 恢复原先的 85% 下限。

### 近距下一步建议（未接入）

近期实战中，很多近距目标刚进入 20 px 圈就离开，停留时间短于程序输出响应中心。当前 `SyncFrame::drive` 已有速度跟随、接近时收力和未显示位移抵扣，`hold1` 的附加修正还要求近期进过圈。下一步应在进圈前同时评估位置偏差和相对速度。

1. 先在离线回放中复用手动和程序发送记录，估计若不再发送，未来 16、32、48 ms 各会显示多少位移。用扣除已显示镜头运动的轨迹外推目标，减去上述未显示位移，得到未来屏幕偏差。只计每个动作尚未生效的部分。
2. 比较不发、减小、原力度等少量候选动作，优先让未来几个时点都贴近中心，同时降低穿越速度、突然反向和大动作。每次只执行本帧的选择，下一帧重算。计划替换近距原始请求，不叠加第二路控制，沿用原发送限制。
3. 先旁路记录预测和候选结果，真实输入仍走旧控制。用未参与选型的新场次验证。若连未来偏差方向都估不准，优先排查标记到躯干的投影、换人和镜头响应；当前回放每帧只有一个已选点，不能检验多人关联或真实躯干位置。

## 远距连续跟踪减力（far1）

`SyncFrame::drive` 在合并位置纠偏与运动跟随之后、鼠标小数累积和发送限额之前，仅对连续跟踪帧按轴减力。复用 `far_factor`：红蓝标水平间距 ≤220 px 时横向乘 0.85、纵向乘 0.925，220～320 px 线性恢复，≥320 px 或无标记时原力度。首次锁定与断点恢复保留原力度。纵向少减，避免放大已有的纵向跟踪不足。

这按画面大小调整，不识别枪种，也无法单独测量游戏自带辅瞄。用 `lock_state=2` 和 `far_factor` 可还原每帧系数；`control_x/y` 已含调整，实际发送仍以 `moves.csv` 为准。回退至 `066573c` 重建可恢复 `hold1`。

## 刚贴住后的预测（hold1）

`range1` 用约 24 ms 内前后两段的速度判断方向。中间短暂停顿就可能让速度归零，目标继续向外走时，原来的提前量会突然消失。另一种情况是目标已经折返，镜头还在响应之前的输入。仅凭偏差变号无法区分这两种情况。

`SyncTrack::update` 在原有预测之后按轴修正一次。复用最多 16 个连续真实观测，只有此前 96 ms 内进过中心半径 20 px 才介入，48 ms 内时间权重为 1，随后线性降至零。丢点后重新起算。按红蓝标间距从 220 到 320 px 逐渐启用，间距只表示画面上的大小。

- 沿用扣除镜头运动后约 64 ms 的轨迹。至少观察 24 ms、单轴净位移超过 24 px，且排除最后一步后仍支持向外运动，才允许补足过小的预测。按路径直线程度、急停、按键提示和实际追近程度减弱，候选最多外推 32 ms、每轴 30 px。
- 若轨迹明显折返，且手动和程序输入合计还有反向位移未显示，才在中心附近收回向外的预测。仅过中心不触发收力。

只替换当帧预测，不增加一次发送，不改选人、标定、在途预算或初次追赶。`frames.csv` 的 `hold_delta_x/y` 是修正后减修正前的预测像素差，不是鼠标发送量。回退至 `5c15917` 重建可恢复 `range1`。

## 画面年龄补偿（range1）

桌面更新、采集结束、主循环取帧分开计时。后台采集仅在呈现时间和累计更新数均为零时跳过光标事件，避免读回相同像素、覆盖尚未处理的新画面。连续内存整块复制，有行填充时逐行复制。静止时主循环最多等 16 ms 就重新处理面板及停止键；新帧立即唤醒，不复用旧图发指令。

标定仍拟合发送到取帧就绪的响应。新程序标定成功且至少一半样本有时间戳时保存画面年龄中位数 `auto_age_ms`，否则保存 0 停用。旧 32/30 ms 配置按历史样本取 6 ms，其他无基准配置不启用。延迟不是网络往返，也不包含该帧随后进行的检测。

用上一确认目标的间距（240→440 px）与速度大小（0.2→0.65 px/ms）分别线性映射到 0→1，乘积为权重。修正量 = (当前画面年龄 − 基准) × 权重 × 0.25，最大 ±6 ms；时间戳缺失、无上一目标、丢点或标定中不修正。程序输入响应中心加上修正量（限制在 12～96 ms）；轨迹时间减去实际修正量，防止倒退。发送线程以原就绪时间配合修正后的响应重算在途量，原防叠加上限、手动输入模型和预测时长基准不变。`[camera] age_compensation=false` 恢复固定时序。

## A/D 响应实验

独立 `strafe` 进程沿用配置的前台游戏识别和 DXGI 采集。显式启动后才在游戏前台轮询 A/D、F12；采样线程与图像线程共用单调时钟。以采集就绪时间减去 DXGI 报告的画面年龄近似桌面更新时间。没有有效呈现时间的抓取不参与。仅通过本地管道传递中心灰度图，Python 用四块背景的纹理平移估计水平速度，记录数值而不保存图像。不接入实时控制。

`scripts/strafe.py` 对按键速度指令比较纯延迟与延迟加渐变两种模型；速度渐变时间常数指完成约 63% 变化所需时间。以实际按键边沿分段积分，在同一时间窗上与背景位移对比。按边沿顺序前 65% 拟合、间隔 200 ms 后验证。双按和不可靠采样段不用于拟合。只有基本模型优于零运动参考至少 30%、渐变模型在验证段误差再下降至少 10% 且 10%～90% 变化跨度大于一帧，才提示可见缓动。这是经验筛查，不是统计显著性或角色物理惯性的证明。另按稳定边沿分别记录起步达到常速 20%、松键低于 20%、换向过零的时间，需连续两次满足；以观测窗中点计时，有帧间隔和时间窗误差。

## IMM 离线实验（不改变面板和现场控制）

`app/tests/imm.hpp` 按轴维护停滞、匀速和突变三种位置/速度估计。每次用真实帧间隔更新转移权重，混合各状态及其不确定性，按新观测与各模式预测的位置差和方差更新概率。停滞模型快速衰减速度，突变模型允许更大速度变化但缩短外推；可选第四模型仅在进入换向状态时翻转速度及其与位置的协方差。间隔超过 48 ms、新锁或丢点恢复均重新初始化。模型不接受对手动作标签，纵向突变不能直接判作起跳。

只在离线 `tracking.exe` 比较三种接法：`--imm` 用加权预测替代提前量，保留分轴收力和按键抑制；`--blend` 方向相反时取消提前量，已有非零预测时按近距权重与非停滞概率混合；`--assist` 只在纵轴已有持续追赶需求且方向一致时介入。控制试验由新提前量和标定延迟推导跟速，目标关联仍沿用 `range1`。`--forecast` 单独比较原始 IMM 和现行提前量，使用日志镜头增量，不模拟控制。三模型直接替换改善近距贴合但反向增加，换向段预测退化，暂不切换实机。

## 按目标大小与持续偏差分轴控制（sync_policy=range1，上一版 0683492）

红蓝标水平间距代表画面里的目标大小，不是游戏距离。策略按轴连续混合，切换不重置锁定、速度或在途输出；标定值继续描述镜头运动。仍由 `SyncTrack` 选择目标，`SyncFrame` 提交请求，`SentMotion` 按实际发送历史复核。

- 远距权重在间距 220～320 px 从 1 降到 0。每轴误差 6～26 px 时也逐渐退出小偏差保护。用最近约 64 ms 的净位移、累计路程和短期速度方向衡量运动持续性。方向反复时削减提前量，并提高在途输出的预留；20～56 px 随实际误差增大逐渐放开。明确的匀速运动保留跟速。目标关联仍用原速度，保护不改变候选排序。
- 近距权重在间距 300～440 px 从 0 升到 1。检查近约 40 ms 内同侧最小偏差，12～36 px 逐渐增强，纵轴权重最高 1，横轴 0.75。趋近中心时按 `closing` 先收力；换侧、失锁恢复或观测断开后必须重新积累证据。只用扣除在途量后的剩余需求，向更强的纠偏请求插值，不叠加两笔输出。单步追赶比例为每秒 16 倍、最多 40%；大偏差位置额度最多从 50% 提至 65%，原有更高的小偏差额度不变。
- 旧版一律提高在途预留会拖慢近身追踪；试验版将近身额度提高到 85% 则在镜头响应偏强时出现更多反向。最终版保留初选和恢复时的保守限制，新增 5 列用于区分远距权重、分轴收力和分轴追赶。下节为上一版基线。

## 标定后的输出限制（sync，前版 8fb9ea9）

- `auto` 继续表示实测的镜头响应，供镜头补偿、速度和提前量估计使用。`sync_limit` 单独记录收力最强时采用的倍率、延迟中心和宽度。倍率取实测与旧基准 0.50/0.65 的较大值，响应衰减起止分别不早于 40/60 ms。小幅反向的等待使用这套保守时序。
- 初选、暂失恢复时使用保守额度，大偏差最多预支 35%，连续帧为 50%；20 px 内仍为 75%，中间平滑过渡。连续帧按轴看准心误差是否正在缩小。扣去 1 px 波动后，以观测间隔（至少 6 ms）和标定延迟（至多 50 ms）估算继续靠近的距离，除以该轴剩余偏差（至少 6 px），限制在 0～1，写入 `closing_x/y`。不跨丢点计算。0 用实测额度，1 用保守额度，中间逐渐增加每个计数的成本和已发未生效的预留量。发送线程按成功发送历史复核。
- 跟速附加量每轴最多每毫秒 2 个计数，单帧最多计 12 ms。位置纠偏仍使用实测待生效量，额外限制只在最终发送前扣一次。两路标定流程不经过追踪限幅。直接全程使用旧限幅在回放中显著拉大跟随偏差，故只在初选、恢复及接近中心的过程中收紧。

## 自身移动和画面更新（sync，前版 c4b17a3）

- 相对速度 = 目标在画面上的位移加上已体现的镜头旋转补偿，再除以观测间隔。双方平移已在其中，按键不再折算像素。按键直接清速度会在连按时反复打断，固定补偿又依赖距离、技能是否成功。采用分轴、有限、非累加的提示。
- 仅游戏前台，在采集循环读取 Caps Lock 的物理按下状态，不读取大小写灯。`held` / `pressed` 只保留 Caps Lock=8。空格不再影响预测，回放旧日志时忽略空格位 4，用原 X 提示还原双轴位移提示。按住不续期，提示前 32 ms 保持、到 96 ms 衰减完。只有实测步长比早期速度推算少超过 4 px 且仍有预测时才缩短对应轴提前量，按键最多削减 30%。不影响身份、速度历史和位置控制增益。很短的点按可能跨过采样间隔。
- 生产端累加桌面更新序号 `desktop_seq`，异步覆盖不丢更新标记。路径 10 同序号记 `fresh=0, reason=repeat, lock_state=6`，不推理、不更新运动、不追加输出、不清跟踪，前台和急停照常生效。统计耗时和持续段时先排除此类行。桌面序号更新后，交换上一帧缓冲，先抽查差异，抽查相同再比对完整采集区；完全相同也记为重复（`crop_repeat=1`）。区域内 HUD 变化仍可能视为一帧。发送线程独立复核额度，控制决策只消费新观测，不按固定频率重放旧指令。
- 去重后速度历史允许间隔从 28 放宽到 48 ms，关联搜索中心外推最多 10 ms。`near_factor` 由标间距 300～440 px 线性变化，近处只对不可靠的大提前量或突然偏离加重收缩。`hint_x/y` 是键盘提示，`key_cut_x/y` 是按键实际削减比例，`confidence_x/y` 是运动一致性和按键因素合成的诊断量，不是检测置信度。近距离大提前量（16 px 以上）按约 48 ms 的轨迹与短期速度的一致程度最多再收回 35%。急停需此前连续三段有同向速度支持，`brake_x/y` 记录各轴视觉减速因子，与原有视觉抑制取强者。只缩短预测，不改位置增益。横向速度包含双方平移，不能单独分辨谁在横移。
- 手动和程序标定共用 `calibration_seconds`，每路独立采集 30 秒，面板提示、倒计时和程序动作共用时长（旧版 `ae7041c` 为 15/12 秒），只写所选通道。需要物理鼠标接入，排除另一通道活动、Caps Lock 活动及其后 400 ms 的标定窗口；空格不再排除样本。此排除不参与实战跟踪。程序标定替换前版依靠跟踪移动目标的被动采集。需先关辅瞄、在面板选择程序标定并在游戏前台按开关键确认，热键被标定独占。`Probe` 每 36 ms 参考已确认累计输出，交替分轴，单步最多 24、相对起点最多 48 个鼠标计数，错过不补发。标定采静止背景，需要保留桌面更新但采集区不变的样本，记录 `probe=1` 和真实成功发送时间 `sent_ms`。再按开关键、F12、切出、取消授权或采集中断停止。两轴同时通过独立拟合与共享延迟复核才替换程序通道。

## 双路控制（sync，配对模式默认路径 10）

- `PreviewWindow` 在交互模式读取游戏位于前台时的相对鼠标原始输入，拒绝绝对坐标、空设备与本程序标记。`MouseOutput` 只在前台发送成功后记录另一份历史。二者按各自倍率、延迟中心和响应宽度，把累计输入分为画面已体现和待体现两部分。正常循环不做背景跟踪。焦点改变、热键、切换路径和采集中断时清跟踪状态。
- `SyncTrack` 选人使用上一点、短时运动、镜头位移和红蓝间距；候选难以区分或不匹配时保留原记录最多 96 ms，不输出旧点。不是外观识别，同尺寸交叉仍可能换人。锁定半径 112 是关联距离上限，不是相对准心的范围。新路径从 640×768 改为 512×360，保持 1280 采集。
- 对比约 24 ms 内前后两段补偿后的速度。方向突变清掉对应轴的提前量；方向越稳定、轨迹越直，预测越充分，单轴最多 40 px。先预留维持速度所需的位移，再用近点控制器修正剩余偏差。发送线程复核同向额度，计入手动待生效量，小幅换向等前一次运动生效。旧路径保留原算法。`lock_state`: 0 空，1 初选，2 连续，3 暂失，4 恢复，5 歧义。速度单位 px/ms。
- 面板主动标定期间，`python_test/camera.py` 对相邻缩略图做平移估计，保存数字到本场 `calibration-*.csv`。仅用另一通道静止的窗口，前 65% 估计，后 35% 复核；各来源独立倍率、同一来源两轴共用延迟中心和宽度。通过后自动写 `[camera]`。默认值 X=0.50、Y=0.65、中心 50 ms、宽 20 ms 为初值。运动视差、后坐力、移动人物和不同视角会影响标定。

## Frame and output trace

Interactive mode runs DXGI capture on a producer thread and keeps a single replaceable latest-frame slot. Detection never waits behind a FIFO of old images; `capture_skipped` counts completed captures replaced before consumption, while DXGI `accumulated` counts desktop updates reported by the driver. The capture buffer, latest slot, and consumer frame exchange ownership under a short lock, so the consumer does not copy the full BGRA image a second time. Headless mode retains synchronous capture for straightforward automated runs. Current no-target desktop measurements show similar capture-to-decision averages for both paths; the producer thread's expected advantage is under heavier detection load, which still needs game trace validation. The mouse worker permits one in-flight and one replaceable pending move. Frame and request IDs join the decision to its terminal event, independent of completion order. Timestamps use a steady clock anchored once to local wall time. A dedicated writer swaps two preallocated 2048-record buffers, flushing every 250 ms or at 128 records. Overflow loses telemetry only; the session summary reports losses and I/O errors. The trace outlives the sender and drains after its last callback. No images enter the log.

`[pair] focus=0` keeps the automatic margin below. Positive values set the accepted torso square in source pixels, bounded by capture dimensions. Red scoring now runs once at the recovery floor; descending score suppression means weak candidates cannot remove strict hits. Use the strict set if nonempty, otherwise the recovery set. Native `live_trace` returns stage counts and separate scores/diameters; `live_points` preserves the seven-field offline interface.

## Red skull detection

`Skull.cmd` and the native pair detector share `python_test.skull.detect`. For even BGRA crops, `_pair_pixels.pyd` beside the executable uses SSSE3 to combine 2×2 area reduction, channel extraction, red contrast and mask generation. Odd diameters can use a second routine for half-pixel BGR sampling. Missing module, unsupported CPU/layout and BGR inputs use OpenCV. There is no need to install a global extension.

Each frame is independent. The red matcher takes up to 16 normalized 42×42 proposals per batch. On CPUs with AVX-VNNI and OS support for AVX state, `_pair_pixels.red_peaks` evaluates each proposal separately. It tests every valid origin of the same 22/24/26/28/30 px templates. For each proposal a summed-area table supplies the sum and squared sum of any window. The integer dot product uses four adjacent origins per iteration and a zero-padded 32-byte template row; subtracting 128 from each template pixel cancels when subtracting the mean. Only the best and second-best normalized correlations are retained. This replaces a full response map over concatenated proposals, including unused cross-seam locations.

If the best score is within 0.00005 of the 0.52 gate, or an accepted winner has a runner-up within 0.00005, rerun the original OpenCV batch. This guard addresses floating-point rounding, not a new acceptance threshold. Missing or older modules and unsupported CPUs also retain `_opencv_peaks`: for each template of size N, read only the 43−N valid columns at each patch origin. To roll back just the search, set `_native_peaks = None` in `python_test/skull.py`. This change does not enable temporal search. The peak score gates verification; final badge scores still come from the existing verifier.

Check the face and ring before further scoring. Downsample an in-bounds icon first and only sample its two-width strip if it passes. Keep joint sampling for upscaling or horizontally clipped icons. A clipped strip alone does not force joint sampling. A strip adds evidence but is never required. Suppress overlapping hits in descending score order.

`PairDetector::infer` temporarily intersects the calling thread's allowed processors with the highest efficiency class on a single-group hybrid CPU. Restore the previous mask on return or exception, including cleanup in `infer_ms`. No change on uniform CPUs, multiple groups, empty intersections or query failure. The capture worker and other processes are unaffected.

## Control feedback

`rapid` (panel index 9, 近点强追＋远距限额) is the default in `mrzh-wide`. It changes only the near gain from 1.4 to 2.1 relative to `close_range` (panel index 8, 近点增强＋远距限额). Both modes use the same distance, timing and send limits. The distance is measured from the observed torso to screen center **before** subtracting pending motion. Apply full near response within 20 px and smoothly blend back to `fine` at 56 px. For an identical state and distance ≥56 px both the controller and sender use the old rules. Earlier changes in motion history and fractional carry can still affect later frames.

Within 20 px the per-axis normal gain is the selected near gain × (1 + axis extra), for axis errors above 2 px. Ease out between 60% and 75% pending credit instead of attenuating twice near 50%. A sustained change of direction recovers over 48 ms, with additional attenuation proportional to pending opposing motion. The sender uses the same observed distance to blend its 50% cap up to 75%, retaining the one-count minimum, 4 px reversal guard, and success-only history. `fine` is selectable without changing capture settings.

`fine` (panel index 7, 近点纠偏＋同向限额) is the default in the `mrzh-fine` checkout. It keeps the same success-only history, residual, 4 px counterstep guard and per-axis send budget. `AimmyPointerMotion::output` is shared by live control and closed-loop replay. Older modes retain the original integer curve followed by Y scaling. In `fine`, apply the edge curve, independent near correction and Y scale before truncation; carry fractions only on the same axis and direction. Y defaults to 1.00 rather than 0.74. No constant pixel offset is assumed.

The near gain adds at most 1.3 on X and 2.2 on Y, tapering to zero at 120 residual pixels. As outstanding same-direction travel approaches the budget, ease out smoothly. While an opposite command remains outstanding, suppress the extra gain and taper the edge response below 90 px. On an observed sign change, ramp authority back over 80 ms, with full response immediately available at 100 px. Smooth the frame interval (25% new, capped at 25 ms), not the measured target point. Large first acquisitions retain the original nominal first step. Zero elapsed time produces no move. Reset both turns and cadence when resetting the controller. No target prediction or changes to the foreground checks.

`budget` (panel index 6, 延迟补偿＋同向限额) adds a final per-axis bound to `feedback`. It keeps the frame rate and never sleeps or queues a burst for later. At dequeue, after the preceding send has finished, the worker uses the observation's ready time and original error. Per axis, available counts are floor((max(one count's effect, 0.5 × absolute error) − weighted same-direction travel in pixels) / effect), bounded below by zero. The share is a conservative tuning choice, not a physical calibration. The worker clips the already scaled and quantized request to that room; it does not subtract history twice. Opposite sends cannot refund same-direction travel. Only within 4 px, a still-arriving opposite move suppresses an immediate reversal. A newer zero request cancels a queued budget move.

Only actual successful counts consume budget. Compare `moves.csv` requested and sent values for partial clipping; `limited` means no input was sent, counted as dropped rather than failed. `frames.csv` residuals describe the controller before the final cap. On missing detections, discard queued motion and reset the curve but age out earlier successes normally. Disarming, changing paths, emergency stop and capture recovery clear the history. Initial panel and preview timestamps are offset from startup to avoid subtracting the minimum possible time point.

Previous experiment / rollback: `budget`, sensitivity 0.68, smoothing 1.00 (no extra lag), boost 4.0, Y 0.74, cap 200, jitter 0. Switch to `feedback` to isolate the final limiter at identical settings; restore 0.55/0.70/2.4 to reproduce the previous feedback preset. Original desktop trace: `axis_exponential` 0.80/0.40/9.9.

The `feedback` movement path keeps the high-rate detector but accounts for mouse moves that have been sent and are still inside the measured game response window. `MouseOutput` records only successful `SendInput` calls with their steady-clock send time. Before the next decision, `SentMotion` gives recent moves a bounded amount of credit: 40 ms at full effect, then a 20 ms linear fade, with 0.50 crop pixels per horizontal input unit and 0.65 per vertical unit. The current error is reduced by that credit, clamped so the estimate can stop a move but can never create a reversal. Pending, replaced, rejected and reset moves receive no credit.

This is a delay compensator, not a prediction of an unseen target. The Kalman estimate remains available to the preview, but is not fed into the control command until it has been validated against a held-out live trace. The default curve is also gentler (`aimmy_sensitivity=0.55`, `ema_smoothing=0.70`, `exponential_edge_boost=2.4`) to reduce large-error bursts while preserving small-error correction. The constants are deliberately local and easy to roll back to `axis_exponential`.

`python_test.learn` prepares deduplicated, hash-bound review batches, checks image and manifest hashes and exports only explicitly reviewed decisions. It fine-tunes the local nano checkpoint in an independent directory. Single class `0=skull` includes all red skull icons; negatives require an explicit empty review. The export uses static normalized RGB `[1,3,S,S]`, ONNX opset 17, output `[1,5,N]` (cx,cy,w,h,skull). The existing two-class ONNX adapter and native runtime are separate. See `usage_zh.md` for launch and training commands.

## 红蓝双标（2027-01-01，面板和录像共用）

`python_test/skull_pair.py` 先在半分辨率红色对比图找同心环，再在原图右侧小范围找蓝环。用干净图标确定实心圆、外圈和中间留白的采样半径，不要求背景是黑色。小盾牌会把外环切开，因此允许非闭合外圈，仍检查三个区域。实测中心距约为彩色直径的 3.16 倍（含描边直径的 2.82 倍），按两侧平均彩色直径限制在 2.96–3.36 倍，同排偏差至多 max(2 px, 直径的 6%)。录像已包含实际缩放，不再另乘 0.9。沿用红蓝对比通道可复用现有原生降采样，省掉整帧 HSV 转换。

红蓝中点为横坐标。设 D 为水平中心距、S 为完整显示器高度 / 1440，环标胸口向下偏移 `43.83754 × S × (D / (200 × S)) ^ 1.63759`。训练只用 `data/chest.csv` 中的 fit 行。该值是胸口估计，近距离图标在约 400 px 间距封顶，跳跃、侧身及俯仰会让同一间距对应多个高度。实时不加载人体模型。稳锁现场配置截取 1280×1280，筛选胸口范围 512×360。

整帧未配到环标才走严格骷髅匹配，保留 `torso_drop` 的 curve394 局部修正。停用下述旧版低分补救，避免据点字母或飘字误触发；代价是旧骷髅严重遮挡时可能漏检。不在一帧内混合两套落点。启动日志 `ring_chest82+curve394` 表示可用路线，离线 CSV 的 `icon` 才是逐对类型。

### 历史：旧骷髅路线与早期配置（含已停用的低分补救）

`Pair.cmd` runs `python_test.skull_pair.detect_pairs` on full BGR frames. Each red hit (default 0.79) anchors a blue search to its right. The shared skull shape is matched at five sizes (90–110%) on blue-minus-green and dark-blue masked contrast maps. No separate blue assets or weights are needed. The normal path keeps horizontal span at 2.53–3.14 red diameters and row difference at most max(2 px, rounded 8% of that diameter). If no strict red candidate exists, use weaker hits from the same scan (default floor 0.50); these require a blue match scoring at least 0.54 and red/blue diameter ratio 0.78–1.22. This recovery path widens the gap search to 2.35–3.81 diameters. Blue color and shape are checked; overlapping blue centers are deduplicated. No region is excluded. Numbers identify pairs within a frame, not tracks.

`MRZH.exe` selects `[model] detector=pair` in the deployed config. `[pair] size=1280` is the side of the centered DXGI capture, in source pixels. `focus=640` is the accepted torso width and `focus_height=768` the height. At 2560×1440 the point must satisfy −320 ≤ X < 320 and −384 ≤ Y < 384 relative to screen center. The badges may lie outside the focus rectangle. The crop leaves 320 px horizontally and 256 px vertically per side for the measured 304/254 px badge support. Explicit dimensions are in pixels, clipped to the actual capture. Missing/zero `focus_height` reuses the width; `size=1000`, `focus=0`, `focus_height=0` restores automatic square focus (392 at 1440p). Frame logs retain `focus` for width and append `focus_height`. The 200 px lock radius is relative to the previous target, not to the screen center.

`PairDetector` embeds the project's Python interpreter once on the detection thread and lends the BGRA buffer read-only until `live_trace` returns. The matcher downsamples BGRA directly and converts only verification patches and nonempty blue windows to BGR. The blue search caches resized templates, sorts peaks by decreasing quality (stable for ties) and tests face colour until the first valid peak. Fine localization still runs on the original pixels. `live_trace` includes red and blue timings; `live_points` retains the seven-field interface. `Pair.cmd` uses the same matcher. No inference worker queue, full-screen scan, ONNX inference or synthetic replacement for a missing badge is used in pair mode.

For horizontal center gap D and scale S = **display** height / 1440, add `45.56 * S * (D / (200 * S)) ^ 1.657` to the rounded bar y. Keep midpoint x; discard torso points outside the centered focus rectangle in live mode. Never use the crop height for S. The fit used 32 approximate reference points from one video (D=200–446 at 1440p). Near the HUD size cap and during leaning, the same gap can correspond to different chest positions. Earlier offline reports used a piecewise ratio D × k with anchors (210,.22), (300,.32), (453,.37); those reports were not regenerated.

Each 16 px marker is a point centered on the estimated torso, not a body extent. It supplies body class 1 and the lower of the two match scores. The existing target lock, motion controller, smoothing, foreground gate and tap toggle consume these points. The purple prediction is diagnostic; motion uses the selected point. A missing match produces no stale movement. `[model] detector=onnx` restores the existing model with `[capture]` dimensions and its own confidence, IoU and preferred class. The standalone Python reference `python_test.main` continues to test ONNX.

## Keyboard-only Q timer

`QTimer.exe` is independent of the tracker, its panel and its input-output worker. It polls only the high bit of `GetAsyncKeyState('Q')`, without a hook, game/window lookup, screen capture or synthesized input. Each new press replaces the deadline with the press time plus the configured duration (12 seconds by default), even during cooldown. Holding Q through expiry cannot retrigger. No key events are logged.

Only a topmost, nonactivating, click-through number is drawn. A memory bitmap supplies the alpha channel; the background is transparent, the digit interior opaque. While active the window reasserts its own position every 250 ms without examining other windows. A session-local event lets a second launch stop the first. Settings are read beside the executable, not from the working directory.

## Independent-axis motion

The original profile uses `axis_exponential` (panel index 4). For each axis independently the base command is the signed error times `(1 - sensitivity + 0.2)^3`, with no minimum-speed floor. Existing direction reset, half-pixel tolerance, smoothing, frame-time correction and fractional accumulation remain. Each axis then receives the edge gain `1 + (boost - 1) * t² * (3 - 2t)` with `t = min(abs(axis error) / 160, 1)`. The hard limit, Y scaling and final configured speed cap still apply. Switching paths clears both controller and output state. `exponential` (index 1) retains its speed floor and shared radial gain for comparison. This change neither predicts target identity nor compensates missed detections.

## Role detector profile

Fallback model: models/role-f5819fe2.onnx from models/MRZH.pt (SHA256 f5819fe242648c78dab4ab6214be5b0d903a3b71a8ee268dd5e5a0c840c408ca). Static ONNX opset 17, RGB float32 [1,3,320,320]. The source [1,5,2100] has cx, cy, w, h, Role. Export adapts this to [1,6,2100] for both decoders: channel 4 (head) is always zero and channel 5 (body) carries Role. No separate head detection. Prior dual-class profile: path = models/mrzh-candidate.onnx.

## Product boundary

The project detects and tracks targets from user-visible image sources. It excludes process injection, protected-memory access, activation bypass, concealment, and anti-cheat evasion. The optional actuator uses documented Windows foreground input, guarded by explicit per-launch authorization, rate limits, target-process and foreground-window matching, and an emergency stop.

## Pipeline

```text
Centered DXGI crop
  -> pair: native resolution, red/blue matching and estimated torso
     OR onnx: resize, RGB normalization, YOLOv8 decode and non-maximum suppression
  -> target lock and preferred/nearest selection
  -> measured point to pointer controller; Kalman prediction for display only
  -> preview and console metrics
  -> optional guarded relative `SendInput` while the game is foreground
```

Non-maximum suppression removes overlapping duplicate boxes. On acquisition or reacquisition, `TargetLock` chooses the preferred-class point nearest the capture-window center in 2D screen distance; pair mode defaults to body-class estimated torso points. While locked, it follows the same-class point nearest the previous position within the configured radius and tolerates three missing frames before reacquisition. This is screen-space proximity, not estimated 3D distance to the player. The Kalman filter remains available for display prediction, while control closes the loop on the current measured target position to avoid prediction lag during a fast turn.

Historical response-time controller (superseded by the motion paths described above): for frame interval `dt` and arrival time `T`, the previous design used `f = 1 - exp(-5.3 * dt / T)` and requested `error * f` pixels. The active paired profile uses `axis_exponential`.

## Model contract

- File: `models/mrzh-fix.onnx`
- Input: `images`, float32 `[1,3,320,320]`, RGB divided by 255
- Output: `output0`, float32 `[1,6,2100]`
- Channels: center X, center Y, width, height, head score, body score
- Classes: `0=head`, `1=body`

The embedded metadata identifies an Ultralytics PUBG model. Suitability for another scene requires representative images and videos. The metadata declares AGPL-3.0; redistribution or commercial use requires license review.

## Layers

Python is the reference implementation for image, video, and desktop experiments. It prefers CUDA and falls back to CPU.

The native application uses DXGI Desktop Duplication, preprocesses without OpenCV, runs ONNX Runtime CUDA when available, falls back to CPU, and provides a Win32 preview. It is independent of Python and OBS.

The preview and control panel share one native window. Preview refresh stores a read-only reference to the main-loop frame instead of copying its full BGRA buffer. This is safe because painting is dispatched by the same thread, and the loop pumps window messages before the next capture overwrites that buffer. Confidence, NMS overlap threshold, target preference, lock radius, Kalman noise, Aimmy path, sensitivity, jitter, and EMA values are read every frame and take effect immediately. Changed panel values and the hotkey are saved after a normal close and restored on the next launch; an explicit save button remains available. Aim state and real-output authorization are deliberately excluded. Model path, CUDA provider, display selection, and capture dimensions remain startup settings because changing those requires rebuilding capture or inference resources.

An optional topmost overlay aligns with the centered capture rectangle and draws detection boxes, the selected target, the filtered point, inference time, and controller values over the game. It is a separate transparent, click-through Win32 window and does not inject into or modify the game. The overlay is enabled only when Windows accepts `WDA_EXCLUDEFROMCAPTURE`, preventing the annotations from feeding back into the detector. Borderless fullscreen and windowed modes are supported; exclusive fullscreen may cover ordinary desktop overlays.

While enabled, the interactive loop checks the actual order of the overlapping overlay and foreground game before capture, at most once per 250 ms. Both may have the topmost style at the same time. Only if the overlay is behind the configured game, hidden or demoted does it request topmost placement without activation. This does not depend on detections, the toggle key or mouse authorization. `runs/mrzh.log` records recovery outcomes. `runs/mouse_diag.log` logs toggle counts and separates enabled frames with a target, no detections, or detections without a selected target. A selected target does not imply a successful input event.

Each observed up-to-down transition of the bound key toggles aim once. Release only rearms the next press. Startup, rebinding and F12 force aim off and require a release before the next toggle. Aim state is never saved. Detection and target selection continue while inactive, but tracker/controller updates are skipped and their outputs remain zero. Rebinding persists only the selected virtual-key code.

Interactive input mode `key_state_no_hooks` replaces the former low-level keyboard/mouse callbacks and their sleeping message pump. Windows no longer needs to deliver every pointer event to this process. The main loop and the existing polling worker (requested 4 ms sleep, not a timing guarantee) share a synchronized press counter for the binding and a priority F12 latch. Before capture and after inference the loop applies the parity of pending presses, resetting motion even for a double tap. F12 discards pending presses and disarms output. Full key-state scans occur only during explicit binding, after release of the initiating click. Ordinary key codes are no longer written to the diagnostic log. Headless runs neither sample keys nor start the input worker. A session-local `MRZH.InteractivePanel` mutex excludes overlapping interactive runtimes before capture initialization; duplicates exit without raising or activating a window.

Deactivation and emergency stop are silent. The process enables per-monitor DPI awareness before DXGI initialization so display scaling cannot shift the requested center region. The default centered capture region is `480x480`; preprocessing resizes it to the supplied model's fixed RGB tensor `[1,3,320,320]`, and decoded boxes are mapped back to capture coordinates. Startup diagnostics report the selected DXGI adapter, display, desktop bounds, and capture region. The optional `--dump-frame` argument writes the first captured BGRA frame as a BMP for input-path diagnosis. The control window is placed beside the centered capture rectangle and the preview is scaled to the available side space, preventing recursive capture.

Escape never closes the application; it only cancels hotkey binding. Recoverable Desktop Duplication failures caused by fullscreen, resolution, session, or display-mode changes temporarily stop mouse output, clear stale tracking/control state, rebuild the DXGI device and duplication resources, and continue. Startup, recovery, normal exit, and fatal errors are appended to `runs/mrzh.log`; fatal visible-mode errors also display a message box.

`AimmyPointerMotion` replaces the previous response estimator and PD controller. Its default Cubic Bezier path maps target error through Aimmy's sensitivity progress, keeps per-axis direction/EMA/fractional state, uses a 60 FPS reference with a four-frame delta cap, and limits the base path output to 150 counts per reference frame. Linear and Perlin Noise follow Aimmy's path structure. The exponential path deliberately extends Aimmy with a configurable near-target speed floor and a post-path edge multiplier. The multiplier uses a continuous smoothstep curve: zero edge contribution at the center, half contribution at an 80-pixel radial error, and full contribution at 160 pixels. Its configurable range is `1–100`, followed by a final 600-count safety cap. EMA is off by default and random jitter defaults to four, bounded to half the current smoothed speed. MRZH passes the same current target error as Aimmy's `observed` and `measured` values: prediction and sticky-lock correction are not fed into motion.

`MouseOutput` is a separate native interface for foreground relative mouse input. It accepts Aimmy controller counts, preserves fractional movement with an accumulator, and applies a final output safety cap. The configured executable name defaults to `lifeafter.exe`; the resolver enumerates visible top-level windows owned by that executable and selects the largest client area. Immediately before each send, the worker verifies that this exact top-level window is foreground. It then calls Windows `SendInput` with relative X/Y movement only; it never sends mouse buttons, activates the window, or steals focus. Pending movement is dropped with `ERROR_NOT_READY` whenever the game is not foreground.

Horizontal and vertical Aimmy axis state is independent. A configurable `0.10–2.00` vertical-rate multiplier is applied only to the final Y output after path generation and before `MouseOutput`; it does not change target selection, radial edge-boost distance, or X motion. Fractional Y movement is retained by the existing output accumulator.

A live `1–600` single-frame maximum-speed setting clamps each final X/Y request independently inside `MouseOutput`. The default is `200`, matching the previous effective hard limit. This final cap applies after the exponential edge multiplier and Y-rate multiplier, so it can bound overshoot without changing the path curve.

Interactive panel startup authorizes foreground real input by default, while aim starts OFF and headless runs never arm output. A missing target window, background game window, or failed input call is shown in the panel and recorded in diagnostics. Recoverable capture errors pause sending but preserve both aim state and output readiness; `F12` immediately disables both aim and real input and is reserved from hotkey binding.

## Offline recording dataset (2026-12-07)

`scripts/extract_fire_crops.py` aligns decoded audio by its recorded timestamps, filling gaps with zero. High-frequency sound peaks identify candidate times; these scores are not gunshot probabilities. The dense recipe uses 0.3-second seed windows at score 1.75, samples a shared 0.3-second time grid within 0.9 seconds of each seed, and removes overlapping times and repeated source frame indices. Neighboring samples need not individually exceed the sound threshold. The tested 180-second recording yields 134 crops. This is a measured candidate count, not a guarantee of 100 valid targets for arbitrary recordings.

Training crops preserve 640×640 source pixels and shift 80 pixels right from the original center crop. The 2560×1440 recording therefore uses `(1040,400,640,640)`. Crop coordinates, requested/actual time, source frame index, sound score, and seed provenance are stored separately from detection results. Existing extraction output is protected against accidental overwrite.

`scripts/refine_fire.py` runs local Grounding DINO Tiny with `person.` and `game character.`, followed by SAM2 Tiny with box prompts. Optional repeatable `--negative-point X,Y` arguments add SAM2 points labeled 0, meaning the point should be excluded from the target. The current left-bottom experiment uses `(24,416)`, `(24,512)`, `(24,608)` in crop pixels. These are soft model prompts: they neither exclude a fixed image strip nor prevent the detector from finding the player's own character. They can also suppress enemies that cross those positions.

Nonzero mask pixels define half-open bounding boxes, restored both to crop and source-image coordinates. Detector score 0.40, text threshold 0.30, predicted mask quality 0.80, and basic mask area checks produce candidate `body` labels only; no `head` labels are fabricated. Empty candidate labels are not verified negative images. Nearby frames must be grouped by temporal segment when splitting training and validation data.

The dense teacher pipeline can run the supplied `models/mrzh-fix.onnx` in parallel with Grounding DINO (`person.` and `game character.`). The supplied model uses RGB `1x3x320x320` float input, output `[1,6,2100]`, and class order `head`, `body`; its boxes are merged with DINO boxes before one SAM2 image pass. Overlapping boxes are deduplicated, and the fused review view ranks masks that pass the quality/area checks before detector confidence. The detector-specific views remain available so source disagreement is inspectable.

The current dense negative-point experiment uses a left-side grid rather than a fixed strip. These are still SAM2 soft prompts, not a hard exclusion mask. `scripts/track_fire.py` separately tests SAM2 video propagation on contiguous dense-candidate groups; propagated masks are never silently promoted to labels because they do not have a fresh detector confidence or image-prompt quality score. `review.html` stores per-box keep/reject choices in the browser and exports `review_decisions.json` for supervised label selection.

`--dataset` reuses original crops in another result directory. `--reuse-detections` reuses detection boxes only when candidate CSV hashes and detection thresholds match; SAM2 is rerun for changed prompts. Results with different numeric settings remain separate. None of these offline scripts invokes game input or replaces the real-time model.

## Detector-only chronological review (2026-12-08)

The current review workflow supersedes earlier SAM2 experiments. `scripts/detect_only.py --dataset runs/auto_fire/video02` resumes missing `person`, `game`, and `legacy` detector JSON files without loading SAM2 or overwriting completed detector files. Optional `--gpu-runtime D:/mrzh_gpu --device cuda` uses isolated GPU packages; the supplied model weights and the existing Python installation stay intact. GPU and CPU floating point results can differ slightly near a threshold.

`scripts/review_four.py` builds a portable `index.html` and copied original-resolution crops for videos 1–4. Only detector `dino_box` and `dino_score` are used. Scores must be strictly greater than 0.87. Overlapping detections with intersection-over-union at least 0.5 share one review checkbox, retain the highest-score detector's original box, and list all matching detector sources and scores. This overlap ratio is intersection area divided by union area; it deduplicates repeated detections of the same target. Different targets have numbered colored borders with black/white outlines and individual hover highlighting. Files sort by video recording start and then frame timestamp, never by score. Missing detector JSON files block publication rather than masquerading as empty detections.

The page stores progress under a dataset-specific browser key. `完成本页并下一页` explicitly confirms all images on the page; changing an image or box checkbox also confirms that image. Export `review_all.json` version 2 includes only explicitly confirmed images, with stable video-prefixed IDs and crop-pixel `xyxy` coordinates. A retained, confirmed image with no retained boxes is a negative sample. Old video03 page 1 and video04 pages 1–2 choices are restored only for exactly matching source-space boxes; detector boxes changed from old mask boxes require confirmation. Unvisited default checkboxes never count as human annotation. Existing earlier review pages and exports remain historical artifacts.

## Local reference tracking expansion (2026-12-08)

`scripts/local_track.py` reads the exported `review_all.json` and maps its original crop-pixel boxes to source video frame indices using `candidates.csv`. Each retained human box seeds forward and backward search over two seconds. Windows from nearby seeds are merged so a source frame is decoded once. 640x640 crops keep the established source crop origin; a 30 fps intermediate stream links motion and a 10 fps output stream bounds review volume. Existing MRZH detector JSON files are reused for sampled frames; missing sampled frames use `models/mrzh-fix.onnx` with the unchanged RGB 320x320 input and `head/body` class order. SAM2 is not used.

The local target tracker is OpenCV CSRT, installed separately at `D:/mrzh_cv` for the local run (`PYTHONPATH=D:/mrzh_cv`). Forward/backward corner flow is recorded as a movement hint. The target can move relative to scenery, so disagreement with flow does not terminate a track. The current patch is compared with both the previous patch and the original human seed patch. MRZH detections of the same class can correct target position when they overlap the prediction and are not ambiguous. A rejected human frame is a stop boundary; retained human frames preserve their exact reviewed boxes. Missing detections can be bridged briefly by local tracking, but the candidate remains unverified until reviewed. Checkpoints, seed review hash, image coordinates, detector support, and stop reasons are stored under a fresh run directory.

`scripts/review_tracks.py --tracks <run>/tracks.json` creates a chronological segment review page. Existing human seeds are marked confirmed. New tracking frames require explicit segment or individual confirmation before export. Retained images with all boxes unchecked can become negative samples only after human confirmation. The review output is separate from the original annotations and model weights. The target of tenfold growth is aspirational; the two-second, 0.1-second first pass yielded fewer candidates and does not imply tenfold valid labels.

For subsequent tracking runs, `scripts/local_track.py` requires MRZH confidence at least 0.75 for detector correction and removes lower-scored candidate boxes from final output. `scripts/filter_track_confidence.py` applies the final-output rule to an existing run without overwriting its original `tracks.json`; it does not recompute past tracking paths. Human-confirmed boxes and tracker-only boxes have distinct evidence and remain available for review. Frames emptied by this filter are omitted, not relabeled as negatives.

Strict review now requires each new candidate box to have an MRZH detection on that exact frame with confidence at least 0.75. The tracker may guide matching to that detection, but its own prediction is never sufficient to publish a box. `local_track.py` uses this rule by default; `--allow-tracker-only` enables the older exploratory behavior explicitly. Human-confirmed boxes are preserved even when their detector score is lower. The historical runs remain unchanged; strict review is a derived result with a source hash in `filter.json`.

## Server expansion to 1000 review candidates (2026-12-09)

`scripts/pack_server.py` packages the model, human review, scripts and cached detections; the original video files transfer separately without resolution changes. `scripts/local_track.py` accepts `--video-dir` for Linux paths, selects CUDA when available, samples every source frame (about 1/60 second) within four seconds of each human seed, and publishes only boxes with same-frame MRZH support at confidence 0.75 or above. `--target-photos` bounds a single run while retaining human frames and spreading other selections across time. Existing human rejection boundaries remain stops. Video 1 has no positive human seed, so this anchored expansion covers videos 2–4.

On `model-training`, videos 2–3 and video 4 were processed in disjoint runs under `/root/shared-nvme/mrzh_expand_1000_20261209`. `scripts/merge_tracks.py` combines them with the earlier strict review set: all 316 earlier candidate images and their original boxes are mandatory, then new detector-supported frames are distributed across the timeline up to 1000 total. The output keeps seed hashes and source run paths, is sorted by recording and frame index, and requires explicit review before new frames can be exported as training annotations. The server Python packages are in a dedicated `.venv`; existing training environments were not altered.

## Candidate fine-tune (2026-12-09)

The 1000-frame review package was used as a candidate body-label source, while only 122 original body-positive frames and three original empty-label frames are human-confirmed. `scripts/train_mrzh_data.py` assigns whole 12-second video segments to validation, keeps only human-confirmed frames there, and excludes training frames within four seconds of validation images. The original MRZH ONNX detector proposes head boxes with confidence at least 0.80 inside the upper portion of accepted body boxes. These are pseudo-labels, not human head annotations. Training starts from `models/teacher/csgo_s.pt` and preserves the two-class `head, body` output contract. The exported candidate remains separate from `models/mrzh-fix.onnx` because held-out human body performance fell below the baseline. For the user's supervised field trial, `configs/default.ini` selects `models/mrzh-candidate.onnx`; switching that one path back to `models/mrzh-fix.onnx` restores the original detector. The game installation is unaffected.

`scripts/cleanup_old_images.py` removes generated pictures in prior `runs` directories and four superseded desktop review packages. It preserves the current thousand-frame review package, its ZIP, source videos, model weights, review JSON, a manifest of removed paths, and a copy of the three human-confirmed negatives. The script requires an explicit `--apply` argument.

## 2027-01-02 标定与面板延迟

- `python_test/camera.py` 在调用期间从借用的 BGRA 帧生成 320×320 独立灰度图。单后台线程只做相邻图像相关计算，按原顺序累计位置。最多挂起 8 项，队列满时等待最早结果，结束时排空后沿用原 CSV 和拟合；不把原始全帧引用交给后台线程。
- 面板仍由窗口所属线程绘制。小尺寸 32 位 DIB 内存位图失败时使用旧的兼容位图；只刷新预览区域，最小化时不请求重绘，热键状态和输出文字（含警告颜色）有变化才更新。采集复制、优先级、识别和控制逻辑保持原路径。
- `frames.csv` 末尾追加 `pump_ms`（窗口消息、输入和绑定）、`settings_ms`（配置刷新和取图前处理）、`prior_calibration_ms` 和 `prior_visual_ms`（前一帧标定和诊断/预览提交）。真正的窗口绘制在消息泵内。前两项在等待空转时跨循环累计；不能再与 `consumer_wait_ms` 直接相加。
- `scripts/response.py` 仅读取程序标定及同目录的帧、发送记录，校验发送序列与两个时钟，按画面呈现时间报告。跳帧分层用于解释观测偏差。呈现是桌面更新时刻，不代表引擎内部产帧或屏幕发光。回退时恢复本阶段相关文件，追加列之前的帧表仍可复算（需要带 present_ms 的标定）。

## 2027-01-02 右侧场景标定

手动、程序共用 `python_test/camera.py::scene_region`。只在标定时，从中心采集框中取方形，边长为短边的 40%，左上角在中心右 5%、上 30%（均按短边）。1280 方框中为 (704,256) 起 512×512，2560×1440 全屏对应 [1344,1856) × [336,848)。窗框、墙边等背景比固定角色、按钮或纯色天空适合测平移。固定区域无需跟踪选块，遮挡时需要使用者重新对景。

先裁切再缩至 256 方形，仍用相邻帧相位相关（寻找最吻合的平移），位移按实际取样边长 / 256 换回屏幕像素。区域改变时断开相邻帧比较；原质量条件、拟合、异步队列与开关不变。`calibration-*.csv` 保留前 12 列，追加 `roi_x,roi_y,roi_side,sample_side`，相对采集框。若退回整框 320 方形测量，参考 `db6c418` 的 camera.py、标定提示和测试。旧记录没有原始图像，无法离线换取样区重新标定。
