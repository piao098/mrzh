# Architecture

## Product boundary

The project detects and tracks targets from user-visible image sources. It excludes process injection, protected-memory access, activation bypass, concealment, and anti-cheat evasion. The optional actuator uses the documented Windows `SendInput` API and is guarded by explicit per-launch authorization, foreground-process matching, rate limits, and an emergency stop.

## Pipeline

```text
Image/video or DXGI desktop region
  -> resize and RGB normalization
  -> ONNX Runtime inference
  -> YOLOv8 decode and non-maximum suppression
  -> preferred/nearest target selection
  -> constant-velocity Kalman filter
  -> time-based X/Y PD controller
  -> preview and console metrics
  -> optional guarded relative mouse movement
```

Non-maximum suppression removes overlapping duplicate boxes. The Kalman filter combines measured positions with velocity. The PD controller uses position error and its rate of change; integral gain remains zero because the inspected reference configuration is effectively PD.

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

The preview and control panel share one native window. Confidence, NMS overlap threshold, target preference, Kalman noise, PD values, mouse scale, per-frame mouse limit, and the allowed foreground process are read every frame and take effect immediately. Changed panel values and the hotkey are saved after a normal close and restored on the next launch; an explicit save button remains available. Aim state and real-output authorization are deliberately excluded. Model path, CUDA provider, display selection, and capture dimensions remain startup settings because changing those requires rebuilding capture or inference resources.

A global hotkey controls a rising-edge toggle latch, so holding the key cannot repeatedly switch state. The runtime starts with aim control OFF on every launch. Detection and target selection continue while OFF, but Kalman and PD updates are skipped and their outputs remain zero. Keyboard keys and standard mouse buttons can be rebound from the panel; only the selected virtual-key code is saved.

Switching from OFF to ON requests one Windows system beep. The process enables per-monitor DPI awareness before DXGI initialization so display scaling cannot shift the requested center region. Startup diagnostics report the selected DXGI adapter, display, desktop bounds, and capture region. The optional `--dump-frame` argument writes the first captured BGRA frame as a BMP for input-path diagnosis.

Escape closes the application only while the control panel itself is the foreground window; game-side Escape presses are ignored. Recoverable Desktop Duplication failures caused by fullscreen, resolution, session, or display-mode changes disarm all output, rebuild the DXGI device and duplication resources, and continue. Startup, recovery, normal exit, and fatal errors are appended to `runs/mrzh.log`; fatal visible-mode errors also display a message box.

`MouseOutput` is a separate native interface. It accepts bounded PD values, applies a live scale and a second per-frame movement cap, preserves fractional movement with an accumulator, verifies the foreground executable name, and then emits one relative `SendInput` event. Empty or mismatched process names block output. The panel checkbox is always unchecked at startup and is never persisted. `F12` immediately disables both aim and real output and is reserved from hotkey binding. Headless runs never arm real output.
