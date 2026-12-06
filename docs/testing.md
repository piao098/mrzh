# Testing

Run:

```powershell
powershell -ExecutionPolicy Bypass -File scripts/test_all.ps1
```

Checks include Python unit tests, real ONNX desktop inference, CMake compilation, native core tests, and a short native DXGI/inference run. Success proves tensor compatibility and pipeline execution, not scene-specific detection quality; that requires representative labeled footage.

The native core test also checks that the hotkey toggle changes only on a press edge and that the configured key is preserved through configuration save/load. Interactive key and mouse binding still requires a brief manual panel check because tests do not control the desktop UI.

The localized panel is compiled as UTF-8. Normal-exit persistence writes only when panel values or the hotkey differ from the last saved state, avoiding unnecessary configuration rewrites.

## Validated on 2026-12-07

- Python core tests: 4/4 passed.
- Python provider: CUDA on RTX 4060 Laptop GPU.
- Python frame 30 inference: 7.72 ms.
- C++ build and native core tests: passed.
- Hotkey rising-edge toggle and configuration persistence tests: passed.
- C++ provider: CUDA on RTX 4060 Laptop GPU.
- C++ frame 30 inference: 14.16 ms.
- DXGI capture: 30 consecutive frames completed.
- Updated control panel: 5-frame visible startup completed with `辅瞄：关` and zero PD output.
- Chinese control-panel build and 5-frame visible startup: passed; closing with unchanged values left `configs/default.ini` byte-for-byte unchanged.
- Root `MRZH.exe` launcher: successfully started the native runtime; the smoke-test process was then closed.
- Current desktop sample: zero detections, so positive-scene accuracy remains unverified.

The native control panel uses standard Win32 controls. Headless regression tests continue to exercise the same runtime configuration path without opening the window.
