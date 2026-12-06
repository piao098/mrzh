# 使用

## 直接打开

双击项目根目录的 `MRZH.exe`。程序会直接显示画面和右侧控制面板，不显示 PowerShell 窗口。

控制面板中的参数拖动后立即生效：

- `Confidence`：识别置信度，越高越严格。
- `NMS IoU`：重复框合并强度。
- `Kp/Kd X/Y`：水平和垂直方向的 PD 参数。
- `Max output`：PD 仿真输出上限。
- `Deadzone`：中心附近不响应的区域。
- `Process/Measure noise`：卡尔曼跟踪对运动预测和检测结果的信任程度。
- `Preferred target`：优先头部、身体或直接选择最近目标。

`Save` 把当前值保存到配置，`Reset tracker` 清空当前跟踪状态。关闭窗口或按 `Esc` 退出。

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

按 `Esc` 关闭预览。程序只显示检测框、预测位置和 PD 计算值，不会移动鼠标。

## 配置

编辑 `configs/default.ini`：

- `confidence`：识别阈值，越高越严格。
- `width/height`：屏幕中央截取区域。
- `kp_x/kp_y`：位置误差对应的跟随力度。
- `kd_x/kd_y`：抑制过冲和抖动。
- `deadzone`：误差小于该值时输出零。
- `max_output`：PD 仿真输出上限。
- `output_enabled=false`：保留为关闭；当前版本没有实际输入输出模块。
