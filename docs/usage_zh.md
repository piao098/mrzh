# 使用

## 红色骷髅定位和训练

双击根目录 `Skull.cmd`，选择一张图片或一段录像，也可以把文件拖到它上面。每次结果保存在新的 `runs/skull/时间戳/`。此入口独立于 `MRZH.exe`，可在本地离线运行。

- `positions.csv`：每个图标一行。同一帧有几个就记录几个。`frame` 从 0 开始，`time_s` 为按帧率换算的秒数。未检出帧不写行，不视为无目标标注。
- `cx,cy` 是图标中心像素坐标，左上角为原点，向右、向下为正。中心出界时取最近的边界像素，原始估计保留在 `raw_cx,raw_cy`。`x1,y1,x2,y2` 为可见框，右、下边界不含在框内。
- `score` 是形状匹配分，不是概率。`bar` 表示是否发现相邻色条，`region` 表示整图、上半或下半哪种证据得分更高。所有位置的同款骷髅都保留，包括小地图上及无血条的图标。
- 单图看 `preview.png`，录像有检出时看 `samples.jpg`。`summary.json` 统计帧数、检出数和仅检测耗时。程序接口：`from python_test.skull import detect`，传入 OpenCV 的 BGR 原图后返回全部 `Badge` 对象。

## 红蓝骷髅配对与躯干估计

双击 `Pair.cmd` 选择图片或录像，或把文件拖到它上面。默认输出至 `runs/skull_pair/时间戳/`，独立于 `MRZH.exe`。程序在每个红骷髅右侧寻找同一高度、大小和间距相符的蓝骷髅，不排除小地图。只有一侧时不生成配对。

```powershell
.\Pair.cmd "D:\录像\样例.mp4" --every 30 --max-examples 120
```

默认每 30 帧扫描一次（60 帧/秒时约半秒），最多保存 36 张整图。`--every 1` 逐帧扫描；`--max-examples 0` 只出表和统计。`--out` 须指定尚不存在的目录。`--red-threshold` 和 `--blue-threshold` 默认分别为 0.79、0.64，表示匹配分，不是概率。

- `sheet*.jpg` 按时间拼图，六位帧号 JPG 是标注整图。红圈 R、蓝圈 B 标图标中心，同一帧同号为一对；黄点是血条中点，绿色十字 T 是按图标间距向下修正后的躯干估计。贴近、侧倾或被遮挡时可能偏离人物。
- `positions.csv` 每对一行，使用原图左上角为原点的像素坐标。`bar` 和 `torso` 分别记录血条及推算点，推算点出画则留空。`row_error` 仅为两图标的高度差。`summary.json` 记录扫描设置和检出数。导出图片的数量限制不影响表中记录。

## 红骷髅单类训练

**后续训练**：把图片放在同一文件夹，最好按不同录像或独立时段分到 `train/` 和 `val/` 两个子目录。同一段连续画面不要跨组。平铺时按文件名顺序留最后约 20% 验证。优先提供远近变化、文字遮挡、模糊、多人同屏和只有相似红点的图片。

在项目根目录运行以下 PowerShell 命令，路径可替换，每次使用新的输出目录：

```powershell
.\scripts\skull.ps1 prepare 'G:\图片' runs\skull\batch1
```

打开 `runs/skull/batch1/review.html`。黄色框是候选，仅预填得分大于 0.87 的框。所有位置都要看，尤其注意没框的图片。左键拖动补框（含完整外圈），右键删除。确认空图会作为负样本；无法判断就跳过。点“导出已确认标注”得到 `confirmed.json`，关闭前先导出，下次可载入。训练和验证都至少要有一张明确含目标的图片。

```powershell
.\scripts\skull.ps1 train runs\skull\batch1 runs\skull\model1 -Confirmed 'G:\标注\confirmed.json'
```

本机使用独立的 GPU 环境，启动脚本只在运行时加载。默认输入 960，批量 4，40 轮，可用 `-Size`、`-Batch` 和 `-Epochs` 修改。输出在 `runs/skull/model1/fit/weights/best.pt` 和 `best.onnx`。新模型仅一个类别 `skull`，需要单独评估，不可直接替换面板的双类模型。

## 直接打开

双击项目根目录的 `MRZH.exe`。程序会直接显示画面和右侧控制面板，不显示 PowerShell 窗口。

控制窗口会自动放在中央采集区域的侧边，并根据侧边空间缩放预览，避免把自己的预览再次捕捉进去。

控制面板中的参数拖动后立即生效：

- `识别置信度`：越高越严格。
- `重复框合并阈值`：控制重叠检测框的合并强度。
- `目标到达时间（毫秒）`：控制器希望把当前画面误差消除的大致时间。数值越小，初始移动越快；建议从 `15` 开始。
- `水平/垂直响应估计（像素/单位）`：游戏实际响应的估计值。程序会根据已发送鼠标量和下一帧误差变化自动修正；第一次使用可从 `0.50` 开始。
- `游戏响应自适应强度`：在线修正响应估计的速度。数值过高会受检测抖动影响，建议 `0.30`～`0.60`。
- `控制计算上限`：响应控制器单帧计算输出的上限。
- `中心死区`：中心附近不响应的区域。
- `运动预测噪声/检测测量噪声`：用于悬浮层显示的卡尔曼预测；实际控制使用当前目标位置，避免快速移动时预测滞后。
- `整体速度倍率`：在目标到达时间基础上调整每帧响应比例。一般保持 `1.00`。
- `单帧鼠标移动上限`：限制每帧最多发送的相对移动单位。当前默认 `160`，用于避免系统或游戏输入接口截断大位移。
- `目标优先级`：优先头部、身体或直接选择最近目标。
- `游戏画面悬浮识别框`：在中央采集区域直接显示检测框、当前目标、预测点、控制值、游戏响应估计和实际发送量，设置会保存。

悬浮识别框适用于窗口化和无边框全屏。若游戏使用独占全屏，普通 Windows 悬浮窗口可能被游戏画面盖住，此时需要把游戏显示模式切换为“无边框全屏”。悬浮层会穿透鼠标，不会抢走游戏焦点；只有系统成功将它排除在画面捕捉之外时才会启用，避免模型识别自己画出的框。

程序每次启动时辅瞄都是关闭状态，面板显示红色 `辅瞄：关`。默认按 `F8` 可在任何窗口中一键切换；从关闭切换为开启时会播放 Windows 星号提示音，并显示绿色 `辅瞄：开`。关闭时仍继续识别并显示检测框，但控制器和卡尔曼状态会清空。

点击 `绑定按键` 后，再按一个键盘键或鼠标键即可改绑；鼠标左、右、中键和侧键均支持。按 `Esc` 可取消绑定。正常关闭窗口或在非绑定状态下按 `Esc` 退出时，当前参数和按键会自动保存，下次启动直接恢复；`立即保存` 可在不退出时写入配置。辅瞄开关状态不会保存，每次启动仍为关闭。`重置跟踪` 清空当前跟踪状态。

## 实际鼠标输出

1. 先保持 `整体速度倍率=1.00`，确认 `目标到达时间=15`、`单帧鼠标移动上限=160`。
2. 勾选 `允许实际鼠标输出（每次启动关闭）`。
3. 切回游戏。
4. 按已绑定的辅瞄开关键。只有识别到目标时才会发送相对鼠标移动。

实际输出开关不会保存，每次启动都必须重新手动勾选。倍率和移动上限会在正常关闭或点击 `立即保存` 时保存。MRZH 控制面板不需要保持前台，其他程序占据全屏时仍使用全局相对鼠标输出。若全屏或显示模式切换使画面采集短暂中断，程序会在中断期间停止发送鼠标，恢复采集后保留原来的辅瞄开关状态并自动继续。任何时候按 `F12` 都会立即关闭辅瞄和实际输出；`F12` 不能绑定为辅瞄开关键。

## 一键测试

```powershell
cd "G:\code base\mod creater\mrzh"
powershell -ExecutionPolicy Bypass -File scripts\test_all.ps1
```

## Python

屏幕预览：

```powershell
.\.venv\Scripts\python.exe -m python_test.main --source screen
```

图片检测：

```powershell
.\.venv\Scripts\python.exe -m python_test.main --source "D:\test.jpg" --output "runs\result.jpg"
```

视频检测：

```powershell
.\.venv\Scripts\python.exe -m python_test.main --source "D:\test.mp4" --output "runs\result.mp4"
```

## C++

```powershell
powershell -ExecutionPolicy Bypass -File scripts\run_cpp.ps1
```

无窗口运行 300 帧：

```powershell
powershell -ExecutionPolicy Bypass -File scripts\run_cpp.ps1 --frames 300 --headless
```

检查程序实际截取到的画面：

```powershell
powershell -ExecutionPolicy Bypass -File scripts\run_cpp.ps1 --frames 1 --headless --dump-frame runs\capture.bmp
```

启动日志会显示实际使用的显卡、屏幕名称、桌面尺寸和中央截取区域。导出的 `runs\capture.bmp` 可用于确认是否错误截取了虚拟屏或其他显示器。

只有控制面板自身位于前台时，按 `Esc` 才会关闭程序并停止所有输出；在游戏或其他窗口中按 `Esc` 不会关闭它。无窗口运行和自动测试始终不会启用实际鼠标输出。

程序运行记录保存在 `runs\mrzh.log`。如果窗口再次自行消失，可查看该文件最后几行；不可恢复的错误也会弹窗提示，不再无提示退出。

## 配置

目前为实机测试选择的是 `models/mrzh-candidate.onnx`。原模型仍在 `models/mrzh-fix.onnx`；若需回退，只需把 `configs/default.ini` 的 `[model] path` 改回 `models/mrzh-fix.onnx`，重新启动 MRZH 控制程序。游戏的 `mingrizhihou.exe` 快捷方式只启动游戏，不启动 MRZH 控制程序。

编辑 `configs/default.ini`：

- `confidence`：识别阈值，越高越严格。
- `width/height`：屏幕中央截取区域。
- `response_ms`：目标到达时间，默认 `15`。
- `pixels_per_count_x/y`：水平/垂直像素响应估计，默认 `0.50`。
- `adaptation`：响应估计自适应强度，默认 `0.50`。
- `deadzone`：误差小于该值时输出零。
- `max_output`：控制计算上限，默认 `400`。
- `output_scale`：整体响应倍率，默认 `1.00`。
- `output_max_step`：单帧实际移动上限，默认 `160`。
- `output_enabled=false`：安全占位值，保存配置时始终写回 `false`；实际授权只来自每次启动后手动勾选的面板开关。
- `[hotkey] key=119`：Windows 虚拟键编号，119 对应 `F8`；通常直接在面板里绑定，不必手改。
