# Project rules

- Keep mouse or external-device output disabled by default. Tests use simulated control values only.
- Keep Python and C++ post-processing aligned: RGB input, `1x3x320x320`, YOLOv8 output `[1,6,2100]`, classes `head` and `body`.
- Build C++ with `scripts/build_cpp.ps1`; run all checks with `scripts/test_all.ps1`.
- Store architecture decisions in `docs/architecture.md` and test evidence in `docs/testing.md`.
- Do not add process injection, anti-cheat bypass, concealment, or activation-bypass code.
- Preserve the supplied model and document any replacement model's tensor layout and class order.
- Keep the native control panel as the primary user entrypoint; live algorithm parameters must be safe to update per frame and persist after a normal close, with an additional manual save button.
- Keep aim control OFF on every launch. A rebound global hotkey may be persisted on manual save or normal close, but the ON/OFF state must never be persisted.
- Keep all user-visible control-panel text in Chinese; retain short technical symbols such as Kp and Kd only where they help identify the control term.
- Offline annotation review uses detector boxes only, without SAM2; apply confidence >0.87, order videos by recording time and frames by timestamp, and export only explicitly reviewed frames. A retained reviewed image with all boxes rejected has an empty negative label.
- For expanding confirmed video labels, keep original human decisions intact, use nearby-frame tracking only as review candidates, and never turn tracking misses into negative samples. Record the seed review hash, crop coordinates, frame indices, and track evidence for each run.
- Publish new tracking review boxes only when MRZH detects the same frame with confidence at least 0.75; preserve previously reviewed candidates when expanding a review set. Keep new candidates unreviewed until explicitly confirmed.
