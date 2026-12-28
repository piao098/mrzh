# Architecture

## Keyboard-only Q timer

`QTimer.exe` is independent of the tracker, its panel and its input-output worker. It polls only the high bit of `GetAsyncKeyState('Q')`, without a hook, screen capture or synthesized input. In shortcut mode it looks up `lifeafter.exe` and waits for that process to exit. Each new press replaces the deadline with the press time plus the configured duration (12 seconds by default), even during cooldown. Holding Q through expiry cannot retrigger. No key events are logged.

Only a topmost, nonactivating, click-through number is drawn. A memory bitmap supplies the alpha channel; the background is transparent, the digit interior opaque. While active the window reasserts its own position every 250 ms without examining other windows. A session-local event lets a second launch stop the first. Settings are read beside the executable, not from the working directory.

The timer requests administrator privileges in its executable manifest so its topmost countdown can remain visible over an elevated game. Windows displays its standard UAC prompt when the timer starts.

The `--start-game` shortcut mode ensures the game and timer are running. It checks for `lifeafter.exe` before launching the sibling `mingrizhihou.exe`, and holds a named single-instance mutex for the timer lifetime. Repeated shortcut launches reuse both existing processes. The timer waits on the actual `lifeafter.exe` process handle and exits when that process ends; the launcher ending first does not stop the timer. A normal standalone second launch signals the separate stop event.

## Product boundary

The project detects and tracks targets from user-visible image sources. It excludes process injection, protected-memory access, activation bypass, concealment, and anti-cheat evasion. The optional actuator uses the documented Windows `SendInput` API and is guarded by explicit per-launch authorization, rate limits, and an emergency stop; there is no foreground-process allowlist.

## Pipeline

```text
Image/video or DXGI desktop region
  -> resize and RGB normalization
  -> ONNX Runtime inference
  -> YOLOv8 decode and non-maximum suppression
  -> preferred/nearest target selection
  -> constant-velocity Kalman filter
  -> target lock and response-time X/Y controller
  -> preview and console metrics
  -> optional guarded relative mouse movement
```

Non-maximum suppression removes overlapping duplicate boxes. `TargetLock` keeps the same-class detection nearest the previous target within a configurable radius and tolerates three missing frames before reacquisition. The Kalman filter remains available for display prediction, while control closes the loop on the current measured target position to avoid prediction lag during a fast turn.

The response controller does not use a fixed Kp/Kd pair. For a frame interval `dt` and requested arrival time `T`, it computes `f = 1 - exp(-5.3 * dt / T)`, then requests `error * f` pixels of camera movement. It converts pixels to relative mouse counts using the configured pixels-per-count estimate. Recently sent counts are tracked as in-flight movement; they are subtracted from the next command until the corresponding screen shift is observed. The observed ratio `(previous_error - current_error) / sent_counts` updates the estimate with an exponential average, which prevents the first frame's unknown game sensitivity from causing a repeated overshoot.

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

The preview and control panel share one native window. Confidence, NMS overlap threshold, target preference, lock radius, Kalman noise, response time, response estimate, adaptation, output scale, and per-frame mouse limit are read every frame and take effect immediately. Changed panel values and the hotkey are saved after a normal close and restored on the next launch; an explicit save button remains available. Aim state and real-output authorization are deliberately excluded. Model path, CUDA provider, display selection, and capture dimensions remain startup settings because changing those requires rebuilding capture or inference resources.

An optional topmost overlay aligns with the centered capture rectangle and draws detection boxes, the selected target, the filtered point, inference time, and controller values over the game. It is a separate transparent, click-through Win32 window and does not inject into or modify the game. The overlay is enabled only when Windows accepts `WDA_EXCLUDEFROMCAPTURE`, preventing the annotations from feeding back into the detector. Borderless fullscreen and windowed modes are supported; exclusive fullscreen may cover ordinary desktop overlays.

A global hotkey controls a rising-edge toggle latch, so holding the key cannot repeatedly switch state. The runtime starts with aim control OFF on every launch. Detection and target selection continue while OFF, but Kalman and PD updates are skipped and their outputs remain zero. Keyboard keys and standard mouse buttons can be rebound from the panel; only the selected virtual-key code is saved.

Switching from OFF to ON requests the Windows asterisk notification sound. The process enables per-monitor DPI awareness before DXGI initialization so display scaling cannot shift the requested center region. Startup diagnostics report the selected DXGI adapter, display, desktop bounds, and capture region. The optional `--dump-frame` argument writes the first captured BGRA frame as a BMP for input-path diagnosis. The control window is placed beside the centered capture rectangle and the preview is scaled to the available side space, preventing the preview from recursively capturing itself. Preview frames are rendered through a persistent back buffer with explicit BGRA channel masks, so one complete frame reaches the window at a time without direct-draw flicker or channel ambiguity; inference still receives the same RGB tensor as before.

Escape closes the application only while the control panel itself is the foreground window; game-side Escape presses are ignored. Recoverable Desktop Duplication failures caused by fullscreen, resolution, session, or display-mode changes temporarily stop mouse output, clear stale tracking/control state, rebuild the DXGI device and duplication resources, and continue without changing the user's aim toggle. Startup, recovery, normal exit, and fatal errors are appended to `runs/mrzh.log`; fatal visible-mode errors also display a message box.

`MouseOutput` is a separate native interface. It accepts bounded response-controller counts, applies a per-frame movement cap, preserves fractional movement with an accumulator, and emits one global relative `SendInput` event with mouse-move coalescing disabled. There is no foreground-process allowlist and the control panel does not need focus. The panel checkbox is always unchecked at startup and is never persisted. Recoverable capture errors pause sending but preserve both aim state and output readiness; `F12` immediately disables both aim and real output and is reserved from hotkey binding. Headless runs never arm real output.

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

The 1000-frame review package was used as a candidate body-label source, while only 122 original body-positive frames and three original empty-label frames are human-confirmed. `scripts/train_mrzh_data.py` assigns whole 12-second video segments to validation, keeps only human-confirmed frames there, and excludes training frames within four seconds of validation images. The original MRZH ONNX detector proposes head boxes with confidence at least 0.80 inside the upper portion of accepted body boxes. These are pseudo-labels, not human head annotations. Training starts from `models/teacher/csgo_s.pt` and preserves the two-class `head, body` output contract. The exported candidate remains separate from `models/mrzh-fix.onnx` because held-out human body performance fell below the baseline. For the user's supervised field trial, `configs/default.ini` selects `models/mrzh-candidate.onnx`; switching that path back to `models/mrzh-fix.onnx` restores the original detector. The game installation is unaffected.

`scripts/cleanup_old_images.py` removes generated pictures in prior `runs` directories and four superseded desktop review packages. It preserves the current thousand-frame review package, its ZIP, source videos, model weights, review JSON, a manifest of removed paths, and a copy of the three human-confirmed negatives. The script requires an explicit `--apply` argument.
