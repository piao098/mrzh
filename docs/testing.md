# Testing

Run:

```powershell
powershell -ExecutionPolicy Bypass -File scripts/test_all.ps1
```

Checks include Python unit tests, real ONNX desktop inference, CMake compilation, native core tests, and a short native DXGI/inference run. Success proves tensor compatibility and pipeline execution, not scene-specific detection quality; that requires representative labeled footage.

## Validated on 2026-12-07

- Python core tests: 4/4 passed.
- Python provider: CUDA on RTX 4060 Laptop GPU.
- Python frame 30 inference: 7.72 ms.
- C++ build and native core tests: passed.
- C++ provider: CUDA on RTX 4060 Laptop GPU.
- C++ frame 30 inference: 14.16 ms.
- DXGI capture: 30 consecutive frames completed.
- Current desktop sample: zero detections, so positive-scene accuracy remains unverified.

The native control panel uses standard Win32 controls. Headless regression tests continue to exercise the same runtime configuration path without opening the window.
