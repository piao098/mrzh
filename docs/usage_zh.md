# 使用

## 直接打开

双击项目根目录的 `MRZH.exe`。程序会直接显示画面和右侧控制面板，不显示 PowerShell 窗口。

控制窗口会自动放在中央采集区域的侧边，并根据侧边空间缩放预览，避免把自己的预览再次捕捉进去。

控制面板中的参数拖动后立即生效：

- `识别置信度`：越高越严格。
- `重复框合并阈值`：控制重叠检测框的合并强度。
- `水平/垂直比例 Kp`：位置偏差对应的跟随力度。
- `水平/垂直微分 Kd`：根据偏差变化速度抑制过冲和抖动。
- `最大控制输出`：PD 仿真输出上限。
- `中心死区`：中心附近不响应的区域。
- `运动预测噪声/检测测量噪声`：卡尔曼跟踪对运动预测和检测结果的信任程度。
- `鼠标输出倍率`：PD 控制值转换成实际鼠标移动量的倍率，建议先从 `0.10`～`0.20` 开始。
- `单帧鼠标移动上限`：限制每帧最多移动的像素数，防止目标跳变时突然甩动。
- `目标优先级`：优先头部、身体或直接选择最近目标。
- `游戏画面悬浮识别框`：在中央采集区域直接显示检测框、当前目标、预测点和控制值，设置会保存。

悬浮识别框适用于窗口化和无边框全屏。若游戏使用独占全屏，普通 Windows 悬浮窗口可能被游戏画面盖住，此时需要把游戏显示模式切换为“无边框全屏”。悬浮层会穿透鼠标，不会抢走游戏焦点；只有系统成功将它排除在画面捕捉之外时才会启用，避免模型识别自己画出的框。

程序每次启动时辅瞄都是关闭状态，面板显示红色 `辅瞄：关`。默认按 `F8` 可在任何窗口中一键切换；从关闭切换为开启时会播放 Windows 星号提示音，并显示绿色 `辅瞄：开`。关闭时仍继续识别并显示检测框，但卡尔曼预测和 PD 控制值停止更新并归零。

点击 `绑定按键` 后，再按一个键盘键或鼠标键即可改绑；鼠标左、右、中键和侧键均支持。按 `Esc` 可取消绑定。正常关闭窗口或在非绑定状态下按 `Esc` 退出时，当前参数和按键会自动保存，下次启动直接恢复；`立即保存` 可在不退出时写入配置。辅瞄开关状态不会保存，每次启动仍为关闭。`重置跟踪` 清空当前跟踪状态。

## 实际鼠标输出

1. 先保持较低的 `鼠标输出倍率` 和 `单帧鼠标移动上限`。
2. 勾选 `允许实际鼠标输出（每次启动关闭）`。
3. 切回游戏。
4. 按已绑定的辅瞄开关键。只有识别到目标时才会发送相对鼠标移动。

实际输出开关不会保存，每次启动都必须重新手动勾选。倍率和移动上限会在正常关闭或点击 `立即保存` 时保存。程序不再限制前台进程；勾选实际输出并打开辅瞄后，当前前台程序均可接收鼠标移动。任何时候按 `F12` 都会立即关闭辅瞄和实际输出；`F12` 不能绑定为辅瞄开关键。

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

编辑 `configs/default.ini`：

- `confidence`：识别阈值，越高越严格。
- `width/height`：屏幕中央截取区域。
- `kp_x/kp_y`：位置误差对应的跟随力度。
- `kd_x/kd_y`：抑制过冲和抖动。
- `deadzone`：误差小于该值时输出零。
- `max_output`：PD 仿真输出上限。
- `output_scale`：实际鼠标输出倍率，默认 `0.15`。
- `output_max_step`：单帧实际移动上限，默认 `12`。
- `output_enabled=false`：安全占位值，保存配置时始终写回 `false`；实际授权只来自每次启动后手动勾选的面板开关。
- `[hotkey] key=119`：Windows 虚拟键编号，119 对应 `F8`；通常直接在面板里绑定，不必手改。
