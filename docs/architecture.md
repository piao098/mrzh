# Architecture

## Product boundary

The project detects and tracks targets from user-visible image sources. It excludes process injection, protected-memory access, activation bypass, concealment, and anti-cheat evasion. Control output remains a simulation until accuracy and stability have been measured in an authorized test environment.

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

The preview and control panel share one native window. Confidence, NMS overlap threshold, target preference, Kalman noise, and PD values are read every frame and take effect immediately. Changed panel values and the hotkey are saved after a normal close and restored on the next launch; an explicit save button remains available. The runtime ON/OFF state is deliberately excluded. Model path, CUDA provider, output selection, and capture dimensions remain startup settings because changing those requires rebuilding capture or inference resources.

A global hotkey controls a rising-edge toggle latch, so holding the key cannot repeatedly switch state. The runtime starts with aim control OFF on every launch. Detection and target selection continue while OFF, but Kalman and PD updates are skipped and their outputs remain zero. Keyboard keys and standard mouse buttons can be rebound from the panel; only the selected virtual-key code is saved.

Switching from OFF to ON requests one Windows system beep. The process enables per-monitor DPI awareness before DXGI initialization so display scaling cannot shift the requested center region. Startup diagnostics report the selected DXGI adapter, display, desktop bounds, and capture region. The optional `--dump-frame` argument writes the first captured BGRA frame as a BMP for input-path diagnosis.

Any real actuator or standard Windows input must be a separate interface with explicit enablement, rate limits, emergency stop, and authorization checks. It is not part of this version.
