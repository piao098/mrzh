# MRZH vision tracker

Independent detection and tracking project built around `models/mrzh-fix.onnx`.

- `python_test/`: image, video, and desktop validation.
- `app/`: native Windows DXGI capture, ONNX Runtime inference, Kalman tracking, and PD simulation.

No mouse movement is emitted. Controller output is displayed and logged for measured tuning.

Double-click `MRZH.exe` to open the native preview and control panel directly.
Aim simulation starts OFF. Press `F8` to toggle it globally, or use `Bind hotkey` in the panel to assign a keyboard or mouse button. Click `Save` to persist the binding.

```powershell
powershell -ExecutionPolicy Bypass -File scripts/bootstrap.ps1
powershell -ExecutionPolicy Bypass -File scripts/test_all.ps1
```

Python preview: `.\.venv\Scripts\python.exe -m python_test.main --source screen`

C++ preview: `powershell -ExecutionPolicy Bypass -File scripts/run_cpp.ps1`

Press `Esc` in a preview window to stop. Configuration is in `configs/default.ini`.

Chinese usage guide: `docs/usage_zh.md`.
