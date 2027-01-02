# MRZH vision tracker

The native launcher defaults to paired red/blue skull detection from a centered 1000×1000 screen capture. At 1440p, a centered ~392×392 torso-point focus region leaves about 304 px per side for the largest measured badge pair and fitted torso projection. Both live detection and `Pair.cmd` use the same power fit. To return to the retained person model, set `[model] detector = onnx` in `configs/default.ini` and restart.

- `python_test/`: image, video, and desktop validation.
- `app/`: native Windows DXGI capture, embedded Python/OpenCV badge matching or ONNX Runtime inference, tracking, Aimmy-V2-style pointer motion, and guarded foreground mouse input.

Foreground real-input authorization is enabled by default in the interactive panel. Aim movement requires an enabled aim hotkey, a detected target, and `lifeafter.exe` to be the foreground window. Aim starts OFF on every launch. In the paired panel, a Space or XBUTTON2 press shorter than 150 ms remains a single input; holding it longer enters independent foreground-game repetition (default 100 ms, see [usage](docs/usage_zh.md)). `F12` disarms both movement and repeats.
The runtime locates the largest visible window owned by `lifeafter.exe` and sends bounded relative mouse movement through Windows `SendInput` only while that window is foreground. It never steals focus; switching to another application suppresses output. A recoverable fullscreen/display-mode transition pauses output only while capture is unavailable and automatically resumes with the previous aim state after capture recovers.

The current configuration uses `axis_exponential` (分轴减速) with sensitivity `0.80`, EMA enabled, and jitter `0`. Edge acceleration is independent for X and Y, without a near-target speed floor. Select `指数（原版）` to compare the previous shared radial multiplier and speed floor. See [docs/architecture.md](docs/architecture.md) for implementation boundaries and [docs/usage_zh.md](docs/usage_zh.md) for parameter descriptions.

Double-click `MRZH.exe` to open the native preview and control panel directly.
Aim starts inactive. Tap the bound key once to enable and again to disable (mouse side button 1 in the current config, `F8` if unconfigured), or use the Chinese `绑定按键` button to assign a keyboard or mouse button. A short chime confirms activation only, independent of detection or foreground status. Parameters and the binding are restored from the previous normal close; `立即保存` is also available.

```powershell
powershell -ExecutionPolicy Bypass -File scripts/bootstrap.ps1
powershell -ExecutionPolicy Bypass -File scripts/test_all.ps1
```

Python preview: `.\.venv\Scripts\python.exe -m python_test.main --source screen`

C++ preview: `powershell -ExecutionPolicy Bypass -File scripts/run_cpp.ps1`

Close the control-panel window to stop. Configuration is in `configs/default.ini`.

Chinese usage guide: `docs/usage_zh.md`.
