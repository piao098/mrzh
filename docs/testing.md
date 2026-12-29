# Testing

## Paired skull checks (offline)

- `Pair.cmd` on `lifeafter 2026.12.30 - 01.31.32.02.mp4`, 2560×1440, 14,012 frames, `--every 30 --max-examples 120`, scores 0.79/0.64: 468 samples, 87 paired frames, 89 pairs with in-frame estimates, 87 decodable full-size JPGs and 8 sheets. Frames 1980 and 12180 had two pairs. Absolute icon row difference: median 1 px, p95 2 px, max 3 px. This measures alignment only; unsampled frames and missed detections are not negatives.
- Frame 1950 checks: intact pair accepted; removing either icon, shifting one to another row or using an invalid gap rejected. Offscreen projection returned no torso point. Frame 2130 selected x=1198 and 1397 instead of combining adjacent bars.
- Local `runs/paired/visual_refs.csv` contains rough visual estimates only, not reviewed labels. Match by frame and nearest red x. After 16 calibration points, 16 other points from the same recording (including nearby frames) gave median Euclidean distances of 102.6 px from the bar midpoint and 17.6 px from the projected torso; 15/16 improved. Frame 6600 (calibration, close range) still missed by 232 px; frame 7590 (leaning) by 82 px. Not an independent accuracy benchmark.
- In the working project, `scripts/test_all.ps1` passed six Python tests, CUDA smoke, native core and timer checks, then stopped at the native overlay `WS_EX_TOPMOST` assertion (`app/tests/test_overlay.cpp:36`). The offline command does not use the overlay.

## Red skull checks

- Supplied 731×902 screenshot: one result at (203,165), box [156,118,251,213), upper evidence 0.8595. At 24 s both (1238,628) and (2456,284) detected; at 120 s the skull without a bar at (2216,280) was retained. Sample frames at 0, 96 and 152 s returned no hits. In a 400×400 crop at 32 s the small skull survived synthetic Gaussian blur at sigma 1, 2 and 3 but was missed at 4.
- Full 2560×1440 recording, threshold 0.79: 9,178 frames, 4,634 with detections, 1,123 with multiple detections. 6,043 boxes (1,447 without bar evidence). All visible points fall within their clipped boxes, including 5 cases where the estimated center was above the frame. Median detection time 19.225 ms (p95 35.466 ms) in the final offline run under concurrent load; 480×480 crops over 20 frames × 5 repetitions took 1.59 ms median. Calibration and checks used the same recording. Counts are not precision or recall.
- A 20-image review batch was generated. A mock DOM exercised confirm, add, delete and reset without desktop interaction. Nine synthetic inputs included one unreviewed sample excluded and one explicit empty negative. Training used 5 images and validation 3 images, one epoch on RTX 4060, batch 2, 320 pixels. ONNX Runtime returned finite output `[1,5,2100]` with class `skull`. This is pipeline verification, not a trained release. `scripts/test_all.ps1` passed in the working project including overlay and capture recovery.

Run:

```powershell
powershell -ExecutionPolicy Bypass -File scripts/test_all.ps1
```

Checks include Python unit tests, real ONNX desktop inference, CMake compilation, native core tests, relative-motion limit tests, and a short native DXGI/inference run. Success proves tensor compatibility and pipeline execution, not scene-specific detection quality; that requires representative labeled footage.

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
- DPI-aware DXGI diagnosis: selected `NVIDIA GeForce RTX 4060 Laptop GPU` / `\\.\DISPLAY1`, reported the physical desktop as `2560x1440`, and captured the expected centered region `960,400 640x640`. Before the DPI fix the same path reported `2048x1152` and an offset region `704,256 640x640` under 125% Windows scaling.
- Exported `runs/dxgi_fixed.bmp`: decoded as `640x640`, mean pixel value `178.62`, standard deviation `44.43`; this confirms a non-black, varying image reached inference.
- Exported-frame inference: CUDA completed in 3.73 ms with zero detections on the current desktop image. A representative in-game target frame is still required to validate model suitability.
- Enable notification: the OFF-to-ON hotkey path calls `MessageBeep(MB_ICONASTERISK)` once. Compilation covers the call path; audible output remains a manual check because automated tests do not synthesize user input or control the desktop UI.
- Guarded mouse-output build: passed. The native test verifies scale, fractional accumulation, and per-frame limiting without calling `SendInput`.
- Automated runs keep the panel absent and real output unarmed. Manual checkbox authorization, actual cursor response, and `F12` emergency behavior require a short supervised manual test. Foreground-process filtering was intentionally removed.
- Escape-close policy is unit-tested: an Escape press closes only when the panel is foreground, not while the game or another application is foreground.
- DXGI capture resources expose a reconstruction path for fullscreen/display-mode changes; `--test-capture-recovery` rebuilds them before the smoke run without enabling mouse output.
- Background/fullscreen recovery change on 2026-12-07: recoverable DXGI loss now clears stale motion state without switching aim OFF; output remains suppressed until a new frame and target arrive, then resumes automatically. Relative `SendInput` events use `MOUSEEVENTF_MOVE_NOCOALESCE` to preserve per-frame movement delivery. The full automated suite and Release build passed; a real fullscreen transition with live mouse output remains a supervised manual check.
- Stability regression on 2026-12-07: the full suite passed, including foreground-only Escape policy and a forced DXGI rebuild followed by successful CUDA capture/inference.
- Output/preview regression on 2026-12-07: the foreground-process filter was removed, the release build and full suite passed, and a visible 30-frame control-panel run completed with the double-buffered BGRA preview. The window uses the selected output and capture bounds to stay beside the capture rectangle instead of feeding its own preview back into DXGI. Real mouse output remained unarmed during automated checks.
- Overlay regression on 2026-12-07: a 30-frame visible CUDA run reported `overlay=available_capture_excluded` and completed normally with real mouse output unarmed. The transparent, click-through topmost window is aligned to the DXGI capture rectangle; it remains absent in headless tests and refuses to display if Windows cannot exclude it from capture. Exclusive-fullscreen visibility still requires a manual game-side check.
- Response-controller simulation on 2026-12-07: Release-build native tests ran 12 cases covering plant response `0.5`, `1.0`, and `1.5` pixels/count plus `0` to `3` frame delays at a measured `6 ms/frame`. A `320`-pixel initial error reached the `1.5`-pixel deadzone in `2` to `13` frames; worst case was `13` frames, approximately `78 ms`. The test also exercises in-flight-count compensation and online response estimation. This is a control-loop simulation, not proof of behavior in a specific game.
- The complete `scripts/test_all.ps1` run on 2026-12-07 reached the Python tests, CUDA smoke, build, and native core test successfully, but the live DXGI smoke then failed at startup with `DuplicateOutput failed`; the desktop duplication resource was unavailable at that moment. This environment-specific capture failure is separate from the response-controller test.

The native control panel uses standard Win32 controls. Headless regression tests continue to exercise the same runtime configuration path without opening the window.

## Detector-only review validation (2026-12-08)

- Initial inventory: video01 1023/1023 detector results, video02 2749/3601, video03 309/309, video04 691/691 for each detector. Video02's old summary listed only 2740 completed frames; JSON files were checked directly. Its missing 852 frames are resumed without SAM2; completed detector files are preserved.
- An isolated PyTorch CUDA environment in `D:/mrzh_gpu` was verified on the RTX 4060 Laptop GPU. On video03 frame 115.85s the CPU vs GPU DINO scores were `0.813024/0.811998`, `0.410119/0.411305` (`person`) and `0.865123/0.864857` (`game character`). These small numerical differences do not validate detection accuracy and can affect scores very close to the threshold.
- Python compilation checks passed for `scripts/detect_only.py` and `scripts/review_four.py`. JavaScript syntax was checked with Node. An isolated headless browser fixture verified that untouched defaults export zero reviewed images, changing one box exports just that confirmed image, a rejected box remains rejected after reload, and there are no JavaScript page errors. The rendered fixture was visually checked for numbered colored borders and individual hover highlighting. No desktop interaction or game input was performed.
- Completion: all 5624 candidate frames now have all three detector JSON files (video counts 1023/3601/309/691). Video02's resumed 852 frames added 51 raw detector boxes above 0.87. The consolidated page contains 213 photos (25/144/6/38), 221 deduplicated review boxes (25/148/7/41), and 244 raw detector boxes above threshold. Only the original detector boxes are used.
- The final portable page passed a headless browser check of all 213 local images and their 640x640 dimensions, ascending recording/frame times, every exported candidate score strictly above 0.87, zero JavaScript errors, zero untouched default annotations exported, and exactly 30 confirmed images exported after finishing page 1. The final screenshot was checked after moving overlapping number tags apart. The ZIP contains the page, manifest, summary, and all 213 images and passed CRC verification. Output: `C:/Users/Administrator/Desktop/审核1-4/index.html` and `审核1-4.zip`.

## Local tracking expansion validation (2026-12-08)

- Source `C:/Users/Administrator/Desktop/review_all.json`: 186 explicitly reviewed images, including 122 retained positive images and 123 retained boxes, plus three retained empty-label negatives. Video 1 has no retained positive seed. Two-second windows around positive seeds in videos 2–4 cover about 217 seconds, giving an upper bound near 2170 distinct output times at 0.1-second spacing before track quality filtering.
- The first strict corner-flow pilot produced 15 candidates from three sampled windows and exposed stationary or empty-space drift. CSRT target tracking with corner-flow as a hint produced 39 candidates on the same three windows. A visual contact sheet showed the moving target followed across adjacent frames, with some remaining questionable boxes left for review.
- Full local CSRT run: 42 merged windows completed, 705 candidate images and 775 candidate boxes, including all 122 original confirmed positive images. Distribution: video02 467, video03 54, video04 184. Candidate image count is 5.78 times the original positive image count, below the 1220-image tenfold goal. These are review candidates, not measured valid training labels.
- Python compilation passed for `scripts/local_track.py` and `scripts/review_tracks.py`. All 705 images exist at 640x640, all boxes lie within crop bounds, frame IDs are unique, and video/frame order is ascending. In a headless browser, the final page showed 61 chronological segments with no JavaScript errors; an untouched export contained only the 122 original human-confirmed frames, while confirming one segment increased the export to 143. The desktop ZIP passed CRC verification. No game input or server connection was used.

- Confidence 0.75 re-filtering of the 705-frame tracking output removed 33 MRZH-supported candidate boxes and 27 now-empty, unreviewed frames. The derived review set has 678 frames, 742 boxes, and 63 chronological segments. All 123 original human boxes remain; tracker-only boxes without MRZH scores are still review candidates. Python compilation and data invariants passed; a headless browser exported 122 untouched human frames and 143 after confirming one segment, with no page errors. The 683-file ZIP passed CRC validation. The original run is preserved and the derived package is `C:/Users/Administrator/Desktop/连续追踪审核075/`.

- Strict correction: visual spot-check of 32 frames from the 0.75 package showed tracker-only boxes on empty terrain, buildings, and effects. Starting from the original 705-frame run, the strict filter removes 33 MRZH boxes below 0.75 and all 422 boxes without same-frame detector support; 389 now-empty frames are omitted. The result has 316 frames and 320 boxes, including all 122 human-positive frames and 123 human boxes. Of the 194 new frames, 28 were sampled visually; the previous empty-terrain tracker examples are absent, while tiny distant detections remain uncertain. Python compilation, frame/box bounds, source-hash provenance, chronological order, and a headless browser export passed; untouched export has 122 original frames, and confirming one segment yields 138. The 322-file `C:/Users/Administrator/Desktop/严格审核.zip` passed CRC validation. This is still a review candidate set, not verified training labels.

## Model-training server expansion validation (2026-12-09)

- `model-training` connected after the credential note in `G:/code base/ssh_key` was updated from the user's supplied login. Hostname matched `p-a5d797620236-ackcs-00gjibyd`; its RTX 4090 was idle before this job. The three source videos were transferred with source/remote SHA-256 checks. An isolated `.venv` has OpenCV CSRT and ONNX Runtime CUDA. A live model smoke inference on the GPU produced RGB `[1,3,320,320]` input and `[1,6,2100]` output. A video 2 pilot window took 24.3 seconds, gave 103 strict candidates, and 16 uniformly sampled frames visibly contained a person.
- Full server runs: videos 2–3 yielded 934 strict candidate frames including 98 human seed frames; video 4 yielded 324 including 24 human seeds. Together with the previous strict set, 1273 unique frames were available. Timeline selection kept exactly 1000 images and 1008 boxes: video 2 692, video 3 70, video 4 238. All 316 previous strict images match byte-for-byte and their box records are identical in the final desktop set; all 122 human seed frames remain. No new box lacks same-frame MRZH support or has confidence below 0.75. Frame IDs, chronological order, crop bounds and 640x640 image headers passed checks.
- The portable desktop ZIP matched the server SHA-256, passed ZIP CRC, and extracted 1006 files. In a separate headless browser, the review page had 74 chronological segments and no JavaScript errors; untouched export contained only the 122 human-confirmed frames, while confirming the first segment yielded 183. Of 684 newly selected frames beyond the previous strict set, 24 were spot-checked across videos 2–4; all showed a person inside the candidate box, with some distant or edge-clipped cases still requiring review. Deliverables: `C:/Users/Administrator/Desktop/千张审核/review.html` and `千张审核.zip`. The 1000 images are review candidates, not confirmed training labels.

## Candidate model training and cleanup (2026-12-09)

- The server was idle before training. The prepared split contained 816 training images, 24 held-out human positive images, and three human-confirmed empty-label negatives. The temporal split excludes training frames within four seconds of validation frames. There were 325 head pseudo-labels at the 0.80 threshold; 24 contact-sheet examples were visually checked. All head quality claims remain provisional because no human head labels exist.
- RTX 4090 training with Ultralytics 8.4.100 and `csgo_s.pt` completed 11 epochs with early stopping. The original AMP self-check stalled on an auxiliary GitHub download; the successful run used FP32. ONNX export preserved RGB `[1,3,320,320]`, `[1,6,2100]`, and class order `head, body`.
- On the same 24 held-out human body boxes, the baseline ONNX gave approximate non-interpolated AP50 0.8398, precision/recall at score 0.5 of 0.8077/0.8750. The fine-tuned candidate gave 0.6303 and 0.5312/0.7083. Both produced at least one body detection over score 0.5 in two of three human empty-label negatives. The candidate does not pass the baseline comparison and was not deployed. The 27-image Ultralytics mixed-class mAP50 of 0.619 includes head pseudo-labels and is not a human-validated head score.
- The local cleanup removed 56,203 prior generated images and four old review ZIPs, totalling 12,740,849,080 bytes. The current `千张审核` folder retained 1000 images, and three human negatives were copied to `runs/training_20261209/negatives`. `cleanup_manifest.json` records every removed path.

## Candidate model installation check (2026-12-09)

- Copied the candidate to `models/mrzh-candidate.onnx` with SHA-256 `4FA958C831E7E9041E4028E04854A83467884BAE8C1B197C437AD2C11E4B9ED0`, matching the training artifact. `models/mrzh-fix.onnx` remains available for rollback. Only `[model] path` changed in the current runtime configuration.
- `scripts/test_all.ps1` passed: five Python unit tests, Python CUDA screen inference, native core tests, C++ CUDA two-frame headless inference, and forced DXGI recovery. Native startup reported the candidate model path, `CUDAExecutionProvider`, `output_enabled=false`, `aim_enabled=false`, and `input=disabled_headless`. No real mouse input was sent. Interactive game accuracy remains to be tested by the user.
