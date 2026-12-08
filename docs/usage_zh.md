# 使用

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
