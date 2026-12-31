# Architecture

## Red skull detection

`Skull.cmd` and the native pair detector share `python_test.skull.detect`. For even BGRA crops, `_pair_pixels.pyd` beside the executable uses SSSE3 to combine 2×2 area reduction, channel extraction, red contrast and mask generation. Odd diameters can use a second routine for half-pixel BGR sampling. Missing module, unsupported CPU/layout and BGR inputs use OpenCV. There is no need to install a global extension.

Each frame is independent. The red matcher takes up to 16 normalized 42×42 proposals per batch. On CPUs with AVX-VNNI and OS support for AVX state, `_pair_pixels.red_peaks` evaluates each proposal separately. It tests every valid origin of the same 22/24/26/28/30 px templates. For each proposal a summed-area table supplies the sum and squared sum of any window. The integer dot product uses four adjacent origins per iteration and a zero-padded 32-byte template row; subtracting 128 from each template pixel cancels when subtracting the mean. Only the best and second-best normalized correlations are retained. This replaces a full response map over concatenated proposals, including unused cross-seam locations.

If the best score is within 0.00005 of the 0.52 gate, or an accepted winner has a runner-up within 0.00005, rerun the original OpenCV batch. This guard addresses floating-point rounding, not a new acceptance threshold. Missing or older modules and unsupported CPUs also retain `_opencv_peaks`: for each template of size N, read only the 43−N valid columns at each patch origin. To roll back just the search, set `_native_peaks = None` in `python_test/skull.py`. This change does not enable temporal search. The peak score gates verification; final badge scores still come from the existing verifier.

Check the face and ring before further scoring. Downsample an in-bounds icon first and only sample its two-width strip if it passes. Keep joint sampling for upscaling or horizontally clipped icons. A clipped strip alone does not force joint sampling. A strip adds evidence but is never required. Suppress overlapping hits in descending score order.

`PairDetector::infer` temporarily intersects the calling thread's allowed processors with the highest efficiency class on a single-group hybrid CPU. Restore the previous mask on return or exception, including cleanup in `infer_ms`. No change on uniform CPUs, multiple groups, empty intersections or query failure. The capture worker and other processes are unaffected.

`python_test.learn` prepares deduplicated, hash-bound review batches, checks image and manifest hashes and exports only explicitly reviewed decisions. It fine-tunes the local nano checkpoint in an independent directory. Single class `0=skull` includes all red skull icons; negatives require an explicit empty review. The export uses static normalized RGB `[1,3,S,S]`, ONNX opset 17, output `[1,5,N]` (cx,cy,w,h,skull). The existing two-class ONNX adapter and native runtime are separate. See `usage_zh.md` for launch and training commands.

## Paired skulls (native default and offline)

`Pair.cmd` runs `python_test.skull_pair.detect_pairs` on full BGR frames. Each red hit (default 0.79) anchors a blue search to its right. The shared skull shape is matched at five sizes (90–110%) on blue-minus-green and dark-blue masked contrast maps. No separate blue assets or weights are needed. The normal path keeps horizontal span at 2.53–3.14 red diameters and row difference at most max(2 px, rounded 8% of that diameter). If no strict red candidate exists, use weaker hits from the same scan (default floor 0.50); these require a blue match scoring at least 0.54 and red/blue diameter ratio 0.78–1.22. This recovery path widens the gap search to 2.35–3.81 diameters. Blue color and shape are checked; overlapping blue centers are deduplicated. No region is excluded. Numbers identify pairs within a frame, not tracks.

`MRZH.exe` selects `[model] detector=pair` in the deployed config. `[pair] size=1000` is the total centered square DXGI capture, in source pixels; it is not an effective-region size and DXGI does not add an outer margin. At 1440p, automatic focus accepts estimated torso points in a centered ~392×392 square, leaving about 304 px from that square to each capture edge. This horizontal support margin covers half the measured maximum badge gap plus icon radius; the vertical margin is larger than the fitted torso drop plus icon radius. Values scale with display height. `PairDetector` embeds the project's Python interpreter once on the detection thread and lends the BGRA buffer read-only until `live_trace` returns. The matcher downsamples BGRA directly and converts only verification patches and nonempty blue windows to BGR. The blue search caches resized templates, sorts peaks by decreasing quality (stable for ties) and tests face colour until the first valid peak. Fine localization still runs on the original pixels. `live_trace` includes red and blue timings; `live_points` retains the seven-field interface. `Pair.cmd` uses the same matcher. No inference worker queue, full-screen scan, ONNX inference or synthetic replacement for a missing badge is used in pair mode.

For horizontal center gap D and scale S = **display** height / 1440, add `45.56 * S * (D / (200 * S)) ^ 1.657` to the rounded bar y. Keep midpoint x; discard torso points outside the centered focus square in live mode. Never use the crop height for S. The fit used 32 approximate reference points from one video (D=200–446 at 1440p). Near the HUD size cap and during leaning, the same gap can correspond to different chest positions. Earlier offline reports used a piecewise ratio D × k with anchors (210,.22), (300,.32), (453,.37); those reports were not regenerated.

Each 16 px marker is a point centered on the estimated torso, not a body extent. It supplies body class 1 and the lower of the two match scores. The existing target lock, motion controller, smoothing, foreground gate and tap toggle consume these points. The purple prediction is diagnostic; motion uses the selected point. A missing match produces no stale movement. `[model] detector=onnx` restores the existing model with `[capture]` dimensions and its own confidence, IoU and preferred class. The standalone Python reference `python_test.main` continues to test ONNX.

## Keyboard-only Q timer

`QTimer.exe` is independent of the tracker, its panel and its input-output worker. It polls only the high bit of `GetAsyncKeyState('Q')`, without a hook, game/window lookup, screen capture or synthesized input. Each new press replaces the deadline with the press time plus the configured duration (12 seconds by default), even during cooldown. Holding Q through expiry cannot retrigger. No key events are logged.

Only a topmost, nonactivating, click-through number is drawn. A memory bitmap supplies the alpha channel; the background is transparent, the digit interior opaque. While active the window reasserts its own position every 250 ms without examining other windows. A session-local event lets a second launch stop the first. Settings are read beside the executable, not from the working directory.

## Independent-axis motion

The active profile selects `axis_exponential` (panel index 4). For each axis independently the base command is the signed error times `(1 - sensitivity + 0.2)^3`, with no minimum-speed floor. Existing direction reset, half-pixel tolerance, smoothing, frame-time correction and fractional accumulation remain. Each axis then receives the edge gain `1 + (boost - 1) * t² * (3 - 2t)` with `t = min(abs(axis error) / 160, 1)`. The hard limit, Y scaling and final configured speed cap still apply. Switching paths clears both controller and output state. `exponential` (index 1) retains its speed floor and shared radial gain for comparison. This change neither predicts target identity nor compensates missed detections.

## Role detector profile

Fallback model: models/role-f5819fe2.onnx from models/MRZH.pt (SHA256 f5819fe242648c78dab4ab6214be5b0d903a3b71a8ee268dd5e5a0c840c408ca). Static ONNX opset 17, RGB float32 [1,3,320,320]. The source [1,5,2100] has cx, cy, w, h, Role. Export adapts this to [1,6,2100] for both decoders: channel 4 (head) is always zero and channel 5 (body) carries Role. No separate head detection. Prior dual-class profile: path = models/mrzh-candidate.onnx.

## Product boundary

The project detects and tracks targets from user-visible image sources. It excludes process injection, protected-memory access, activation bypass, concealment, and anti-cheat evasion. The optional actuator uses documented Windows foreground input, guarded by explicit per-launch authorization, rate limits, target-process and foreground-window matching, and an emergency stop.

## Pipeline

```text
Centered DXGI crop
  -> pair: native resolution, red/blue matching and estimated torso
     OR onnx: resize, RGB normalization, YOLOv8 decode and non-maximum suppression
  -> target lock and preferred/nearest selection
  -> measured point to pointer controller; Kalman prediction for display only
  -> preview and console metrics
  -> optional guarded relative `SendInput` while the game is foreground
```

Non-maximum suppression removes overlapping duplicate boxes. `TargetLock` keeps the same-class detection nearest the previous target within a configurable radius and tolerates three missing frames before reacquisition. The Kalman filter remains available for display prediction, while control closes the loop on the current measured target position to avoid prediction lag during a fast turn.

Historical response-time controller (superseded by the motion paths described above): for frame interval `dt` and arrival time `T`, the previous design used `f = 1 - exp(-5.3 * dt / T)` and requested `error * f` pixels. The active paired profile uses `axis_exponential`.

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

The preview and control panel share one native window. Confidence, NMS overlap threshold, target preference, lock radius, Kalman noise, Aimmy path, sensitivity, jitter, and EMA values are read every frame and take effect immediately. Changed panel values and the hotkey are saved after a normal close and restored on the next launch; an explicit save button remains available. Aim state and real-output authorization are deliberately excluded. Model path, CUDA provider, display selection, and capture dimensions remain startup settings because changing those requires rebuilding capture or inference resources.

An optional topmost overlay aligns with the centered capture rectangle and draws detection boxes, the selected target, the filtered point, inference time, and controller values over the game. It is a separate transparent, click-through Win32 window and does not inject into or modify the game. The overlay is enabled only when Windows accepts `WDA_EXCLUDEFROMCAPTURE`, preventing the annotations from feeding back into the detector. Borderless fullscreen and windowed modes are supported; exclusive fullscreen may cover ordinary desktop overlays.

While enabled, the interactive loop checks the actual order of the overlapping overlay and foreground game before capture, at most once per 250 ms. Both may have the topmost style at the same time. Only if the overlay is behind the configured game, hidden or demoted does it request topmost placement without activation. This does not depend on detections, the toggle key or mouse authorization. `runs/mrzh.log` records recovery outcomes. `runs/mouse_diag.log` logs toggle counts and separates enabled frames with a target, no detections, or detections without a selected target. A selected target does not imply a successful input event.

Each observed up-to-down transition of the bound key toggles aim once. Release only rearms the next press. Startup, rebinding and F12 force aim off and require a release before the next toggle. Aim state is never saved. Detection and target selection continue while inactive, but tracker/controller updates are skipped and their outputs remain zero. Rebinding persists only the selected virtual-key code.

Interactive input mode `key_state_no_hooks` replaces the former low-level keyboard/mouse callbacks and their sleeping message pump. Windows no longer needs to deliver every pointer event to this process. The main loop and the existing polling worker (requested 4 ms sleep, not a timing guarantee) share a synchronized press counter for the binding and a priority F12 latch. Before capture and after inference the loop applies the parity of pending presses, resetting motion even for a double tap. F12 discards pending presses and disarms output. Full key-state scans occur only during explicit binding, after release of the initiating click. Ordinary key codes are no longer written to the diagnostic log. Headless runs neither sample keys nor start the input worker. A session-local `MRZH.InteractivePanel` mutex excludes overlapping interactive runtimes before capture initialization; duplicates exit without raising or activating a window.

No sound is generated by toggling or emergency stop. The process enables per-monitor DPI awareness before DXGI initialization so display scaling cannot shift the requested center region. The default centered capture region is `480x480`; preprocessing resizes it to the supplied model's fixed RGB tensor `[1,3,320,320]`, and decoded boxes are mapped back to capture coordinates. Startup diagnostics report the selected DXGI adapter, display, desktop bounds, and capture region. The optional `--dump-frame` argument writes the first captured BGRA frame as a BMP for input-path diagnosis. The control window is placed beside the centered capture rectangle and the preview is scaled to the available side space, preventing recursive capture.

Escape never closes the application; it only cancels hotkey binding. Recoverable Desktop Duplication failures caused by fullscreen, resolution, session, or display-mode changes temporarily stop mouse output, clear stale tracking/control state, rebuild the DXGI device and duplication resources, and continue. Startup, recovery, normal exit, and fatal errors are appended to `runs/mrzh.log`; fatal visible-mode errors also display a message box.

`AimmyPointerMotion` replaces the previous response estimator and PD controller. Its default Cubic Bezier path maps target error through Aimmy's sensitivity progress, keeps per-axis direction/EMA/fractional state, uses a 60 FPS reference with a four-frame delta cap, and limits the base path output to 150 counts per reference frame. Linear and Perlin Noise follow Aimmy's path structure. The exponential path deliberately extends Aimmy with a configurable near-target speed floor and a post-path edge multiplier. The multiplier uses a continuous smoothstep curve: zero edge contribution at the center, half contribution at an 80-pixel radial error, and full contribution at 160 pixels. Its configurable range is `1–100`, followed by a final 600-count safety cap. EMA is off by default and random jitter defaults to four, bounded to half the current smoothed speed. MRZH passes the same current target error as Aimmy's `observed` and `measured` values: prediction and sticky-lock correction are not fed into motion.

`MouseOutput` is a separate native interface for foreground relative mouse input. It accepts Aimmy controller counts, preserves fractional movement with an accumulator, and applies a final output safety cap. The configured executable name defaults to `lifeafter.exe`; the resolver enumerates visible top-level windows owned by that executable and selects the largest client area. Immediately before each send, the worker verifies that this exact top-level window is foreground. It then calls Windows `SendInput` with relative X/Y movement only; it never sends mouse buttons, activates the window, or steals focus. Pending movement is dropped with `ERROR_NOT_READY` whenever the game is not foreground.

Horizontal and vertical Aimmy axis state is independent. A configurable `0.10–2.00` vertical-rate multiplier is applied only to the final Y output after path generation and before `MouseOutput`; it does not change target selection, radial edge-boost distance, or X motion. Fractional Y movement is retained by the existing output accumulator.

A live `1–600` single-frame maximum-speed setting clamps each final X/Y request independently inside `MouseOutput`. The default is `200`, matching the previous effective hard limit. This final cap applies after the exponential edge multiplier and Y-rate multiplier, so it can bound overshoot without changing the path curve.

Interactive panel startup authorizes foreground real input by default, while aim starts OFF and headless runs never arm output. A missing target window, background game window, or failed input call is shown in the panel and recorded in diagnostics. Recoverable capture errors pause sending but preserve both aim state and output readiness; `F12` immediately disables both aim and real input and is reserved from hotkey binding.

## Offline recording dataset (2026-12-07)

`scripts/extract_fire_crops.py` aligns decoded audio by its recorded timestamps, filling gaps with zero. High-frequency sound peaks identify candidate times; these scores are not gunshot probabilities. The dense recipe uses 0.3-second seed windows at score 1.75, samples a shared 0.3-second time grid within 0.9 seconds of each seed, and removes overlapping times and repeated source frame indices. Neighboring samples need not individually exceed the sound threshold. The tested 180-second recording yields 134 crops. This is a measured candidate count, not a guarantee of 100 valid targets for arbitrary recordings.

Training crops preserve 640×640 source pixels and shift 80 pixels right from the original center crop. The 2560×1440 recording therefore uses `(1040,400,640,640)`. Crop coordinates, requested/actual time, source frame index, sound score, and seed provenance are stored separately from detection results. Existing extraction output is protected against accidental overwrite.

`scripts/refine_fire.py` runs local Grounding DINO Tiny with `person.` and `game character.`, followed by SAM2 Tiny with box prompts. Optional repeatable `--negative-point X,Y` arguments add SAM2 points labeled 0, meaning the point should be excluded from the target. The current left-bottom experiment uses `(24,416)`, `(24,512)`, `(24,608)` in crop pixels. These are soft model prompts: they neither exclude a fixed image strip nor prevent the detector from finding the player's own character. They can also suppress enemies that cross those positions.

Nonzero mask pixels define half-open bounding boxes, restored both to crop and source-image coordinates. Detector score 0.40, text threshold 0.30, predicted mask quality 0.80, and basic mask area checks produce candidate `body` labels only; no `head` labels are fabricated. Empty candidate labels are not verified negative images. Nearby frames must be grouped by temporal segment when splitting training and validation data.

The dense teacher pipeline can run the supplied `models/mrzh-fix.onnx` in parallel with Grounding DINO (`person.` and `game character.`). The supplied model uses RGB `1x3x320x320` float input, output `[1,6,2100]`, and class order `head`, `body`; its boxes are merged with DINO boxes before one SAM2 image pass. Overlapping boxes are deduplicated, and the fused review view ranks masks that pass the quality/area checks before detector confidence. The detector-specific views remain available so source disagreement is inspectable.

The current dense negative-point experiment uses a left-side grid rather than a fixed strip. These are still SAM2 soft prompts, not a hard exclusion mask. `scripts/track_fire.py` separately tests SAM2 video propagation on contiguous dense-candidate groups; propagated masks are never silently promoted to labels because they do not have a fresh detector confidence or image-prompt quality score. `review.html` stores per-box keep/reject choices in the browser and exports `review_decisions.json` for supervised label selection.

`--dataset` reuses original crops in another result directory. `--reuse-detections` reuses detection boxes only when candidate CSV hashes and detection thresholds match; SAM2 is rerun for changed prompts. Results with different numeric settings remain separate. None of these offline scripts invokes game input or replaces the real-time model.

## Detector-only chronological review (2026-12-08)

The current review workflow supersedes earlier SAM2 experiments. `scripts/detect_only.py --dataset runs/auto_fire/video02` resumes missing `person`, `game`, and `legacy` detector JSON files without loading SAM2 or overwriting completed detector files. Optional `--gpu-runtime D:/mrzh_gpu --device cuda` uses isolated GPU packages; the supplied model weights and the existing Python installation stay intact. GPU and CPU floating point results can differ slightly near a threshold.

`scripts/review_four.py` builds a portable `index.html` and copied original-resolution crops for videos 1–4. Only detector `dino_box` and `dino_score` are used. Scores must be strictly greater than 0.87. Overlapping detections with intersection-over-union at least 0.5 share one review checkbox, retain the highest-score detector's original box, and list all matching detector sources and scores. This overlap ratio is intersection area divided by union area; it deduplicates repeated detections of the same target. Different targets have numbered colored borders with black/white outlines and individual hover highlighting. Files sort by video recording start and then frame timestamp, never by score. Missing detector JSON files block publication rather than masquerading as empty detections.

The page stores progress under a dataset-specific browser key. `完成本页并下一页` explicitly confirms all images on the page; changing an image or box checkbox also confirms that image. Export `review_all.json` version 2 includes only explicitly confirmed images, with stable video-prefixed IDs and crop-pixel `xyxy` coordinates. A retained, confirmed image with no retained boxes is a negative sample. Old video03 page 1 and video04 pages 1–2 choices are restored only for exactly matching source-space boxes; detector boxes changed from old mask boxes require confirmation. Unvisited default checkboxes never count as human annotation. Existing earlier review pages and exports remain historical artifacts.

## Local reference tracking expansion (2026-12-08)

`scripts/local_track.py` reads the exported `review_all.json` and maps its original crop-pixel boxes to source video frame indices using `candidates.csv`. Each retained human box seeds forward and backward search over two seconds. Windows from nearby seeds are merged so a source frame is decoded once. 640x640 crops keep the established source crop origin; a 30 fps intermediate stream links motion and a 10 fps output stream bounds review volume. Existing MRZH detector JSON files are reused for sampled frames; missing sampled frames use `models/mrzh-fix.onnx` with the unchanged RGB 320x320 input and `head/body` class order. SAM2 is not used.

The local target tracker is OpenCV CSRT, installed separately at `D:/mrzh_cv` for the local run (`PYTHONPATH=D:/mrzh_cv`). Forward/backward corner flow is recorded as a movement hint. The target can move relative to scenery, so disagreement with flow does not terminate a track. The current patch is compared with both the previous patch and the original human seed patch. MRZH detections of the same class can correct target position when they overlap the prediction and are not ambiguous. A rejected human frame is a stop boundary; retained human frames preserve their exact reviewed boxes. Missing detections can be bridged briefly by local tracking, but the candidate remains unverified until reviewed. Checkpoints, seed review hash, image coordinates, detector support, and stop reasons are stored under a fresh run directory.

`scripts/review_tracks.py --tracks <run>/tracks.json` creates a chronological segment review page. Existing human seeds are marked confirmed. New tracking frames require explicit segment or individual confirmation before export. Retained images with all boxes unchecked can become negative samples only after human confirmation. The review output is separate from the original annotations and model weights. The target of tenfold growth is aspirational; the two-second, 0.1-second first pass yielded fewer candidates and does not imply tenfold valid labels.

For subsequent tracking runs, `scripts/local_track.py` requires MRZH confidence at least 0.75 for detector correction and removes lower-scored candidate boxes from final output. `scripts/filter_track_confidence.py` applies the final-output rule to an existing run without overwriting its original `tracks.json`; it does not recompute past tracking paths. Human-confirmed boxes and tracker-only boxes have distinct evidence and remain available for review. Frames emptied by this filter are omitted, not relabeled as negatives.

Strict review now requires each new candidate box to have an MRZH detection on that exact frame with confidence at least 0.75. The tracker may guide matching to that detection, but its own prediction is never sufficient to publish a box. `local_track.py` uses this rule by default; `--allow-tracker-only` enables the older exploratory behavior explicitly. Human-confirmed boxes are preserved even when their detector score is lower. The historical runs remain unchanged; strict review is a derived result with a source hash in `filter.json`.

## Server expansion to 1000 review candidates (2026-12-09)

`scripts/pack_server.py` packages the model, human review, scripts and cached detections; the original video files transfer separately without resolution changes. `scripts/local_track.py` accepts `--video-dir` for Linux paths, selects CUDA when available, samples every source frame (about 1/60 second) within four seconds of each human seed, and publishes only boxes with same-frame MRZH support at confidence 0.75 or above. `--target-photos` bounds a single run while retaining human frames and spreading other selections across time. Existing human rejection boundaries remain stops. Video 1 has no positive human seed, so this anchored expansion covers videos 2–4.

On `model-training`, videos 2–3 and video 4 were processed in disjoint runs under `/root/shared-nvme/mrzh_expand_1000_20261209`. `scripts/merge_tracks.py` combines them with the earlier strict review set: all 316 earlier candidate images and their original boxes are mandatory, then new detector-supported frames are distributed across the timeline up to 1000 total. The output keeps seed hashes and source run paths, is sorted by recording and frame index, and requires explicit review before new frames can be exported as training annotations. The server Python packages are in a dedicated `.venv`; existing training environments were not altered.

## Candidate fine-tune (2026-12-09)

The 1000-frame review package was used as a candidate body-label source, while only 122 original body-positive frames and three original empty-label frames are human-confirmed. `scripts/train_mrzh_data.py` assigns whole 12-second video segments to validation, keeps only human-confirmed frames there, and excludes training frames within four seconds of validation images. The original MRZH ONNX detector proposes head boxes with confidence at least 0.80 inside the upper portion of accepted body boxes. These are pseudo-labels, not human head annotations. Training starts from `models/teacher/csgo_s.pt` and preserves the two-class `head, body` output contract. The exported candidate remains separate from `models/mrzh-fix.onnx` because held-out human body performance fell below the baseline. For the user's supervised field trial, `configs/default.ini` selects `models/mrzh-candidate.onnx`; switching that one path back to `models/mrzh-fix.onnx` restores the original detector. The game installation is unaffected.

`scripts/cleanup_old_images.py` removes generated pictures in prior `runs` directories and four superseded desktop review packages. It preserves the current thousand-frame review package, its ZIP, source videos, model weights, review JSON, a manifest of removed paths, and a copy of the three human-confirmed negatives. The script requires an explicit `--apply` argument.
