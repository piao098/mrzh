# MRZH vision tracker

Independent detection and tracking project built around `models/mrzh-fix.onnx`.

- `python_test/`: image, video, and desktop validation.
- `app/`: native Windows DXGI capture, ONNX Runtime inference, Kalman tracking, PD control, and guarded relative mouse output.

Real mouse output is OFF on every launch. It requires a manually checked panel switch, an enabled aim hotkey, and a detected target. `F12` is reserved as the emergency stop.
The runtime does not need foreground focus. A recoverable fullscreen/display-mode transition pauses output only while capture is unavailable and automatically resumes with the previous aim state after capture recovers.

Double-click `MRZH.exe` to open the native preview and control panel directly.
Aim simulation starts OFF. Press `F8` to toggle it globally, or use the Chinese `绑定按键` button to assign a keyboard or mouse button. Parameters and the binding are restored from the previous normal close; `立即保存` is also available.

```powershell
powershell -ExecutionPolicy Bypass -File scripts/bootstrap.ps1
powershell -ExecutionPolicy Bypass -File scripts/test_all.ps1
```

Python preview: `.\.venv\Scripts\python.exe -m python_test.main --source screen`

C++ preview: `powershell -ExecutionPolicy Bypass -File scripts/run_cpp.ps1`

Press `Esc` in a preview window to stop. Configuration is in `configs/default.ini`.

Chinese usage guide: `docs/usage_zh.md`.
