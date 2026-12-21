# NetMux Session Handoff - v0.1.114-alpha (loop 2026-12-22 ~01:00 UTC, live-verified)

## Session 2026-12-22 ~01:00 UTC — whiteboard UI proven live, ready to commit
- VERIFIED live: cmake build clean + ctest 3/3 (CoreTests All tests passed + 2 self-checks) + node --check clean (main.js/preload.js) + --help v0.1.114-alpha.
- VERIFIED live via curl: /api/status 200 JSON (clipboardHistory 0/50, whiteboard.strokes 0), / 200 (3755B), /metrics 200 (1281B), unknown 404 (9B). IWR was unusable here (timeout then NullReference on 200s) — curl is the reliable probe.
- VERIFIED live roundtrip: WBPOINT/WBPOINT/WBEND over stdin moved strokes 0 -> 1 ([Whiteboard] stroke 1 broadcast); QUIT teardown fully logged, no orphan. Note: python wait(15s) timed out on reap but the log shows complete shutdown.
- Edge CDP :9222 fetch 200 OK, Muse tab present, untouched (no consensus post per standing rule). Secrets sweep clean (policy text only).
- Pending: commit + push the 6 modified files (CHANGELOG/HANDOFF/MEMORY/ROADMAP/TODO/ui/index.html); no other tree changes (git status clean otherwise, build artifacts ignored).

# NetMux Session Handoff - v0.1.114-alpha (loop 2026-12-22 ~00:30 UTC, file-tools only)

## Session 2026-12-22 ~00:30 UTC — shell-down loop (no build, no push)
- VERIFIED via file tools (reported, not runtime-proven): ui whiteboard draw path intact (WBEND/whiteboardDrawMode/valWhiteboard/setupWhiteboardDraw), QUIT-over-stdin graceful stop intact (ui/main.js stopNetMuxGracefully), telemetry JSON comma fix intact (clipboardHistory count/capacity + whiteboard.strokes in NetMuxFramework.cpp). No new P0/P1 logic gaps; no code changed.
- Secrets sweep: high-risk patterns (ghp_/gho_/AKIA/sk-live/private_key/BEGIN PRIVATE) 0 matches across searched files (bounded search, reported).
- Edge CDP :9222 reachable read-only via fetch (200 OK, ~58KB list; Emperor + about:blank tabs seen in truncated view, no tabs touched, nothing posted — consensus debate skipped per standing rule: Robert decides). Telemetry backend not running (127.0.0.1:8377/api/status actively refused, cannot start without shell).
- BLOCKED/unknown (powershell sandbox unavailable setup_required, no retry): git sync, cmake build, ctest, live Edge route crawl, Muse.ai sweep. No commits/pushes (checks could not run + standing git rule).

# NetMux Session Handoff - v0.1.114-alpha (parity UI 2026-12-22 ~00:20 UTC, file-tools only)

## Session 2026-12-22 ~00:20 UTC — parity-first whiteboard UI fix (no build, no push)
- Gap found + fixed in files (reported, not runtime-proven): WBPOINT/WBEND had no dashboard trigger and clipboard/whiteboard telemetry was unsurface — ui/index.html now has Draw-mode minimap drag to WBPOINT/WBEND, End Stroke button, clipboard + whiteboard counts from GetTelemetryJSON. Single surface preserved.
- VERIFIED via file reads/search: whiteboardDrawMode/WBEND/valClipboard/valWhiteboard/setupWhiteboardDraw all present in ui/index.html; NetMuxFramework stdin WBPOINT/WBEND/WBCLEAR + GetTelemetryJSON clipboardHistory/whiteboard.strokes intact.
- Re-verified read-only: Edge CDP :9222 fetch 200 OK (same tab set, no tabs touched, no consensus post per standing rule); 127.0.0.1:8377/api/status actively refused (backend not running, cannot start without shell).
- Docs synced locally (uncommitted): CHANGELOG Unreleased parity entry, TODO whiteboard-UI closure, ROADMAP audit delta. No commits/pushes (checks could not run).
- BLOCKED/unknown (no powershell retry): git sync, cmake build, ctest, live Edge route crawl, Muse.ai sweep, Electron smoke.

# NetMux Session Handoff - v0.1.114-alpha (loop 2026-12-21 ~23:50 UTC, shell-down, file-tools only)

## Session 2026-12-21 ~23:50 UTC — shell-down loop (no build, no push)
- VERIFIED via file tools only (reported, not runtime-proven): VISION 11 pillars + invariants present (SyncModule normalized space, DeltaPatcher length-prefixed, UpdateInstaller verify-before-commit, QUIT-over-stdin in ui/main.js + NetMuxFramework telemetry wiring, NETMUX_VERSION single-source in src/main.cpp). ui/index.html single-page present. No new P0/P1 logic gaps; no code changed.
- Secrets sweep: high-risk patterns (private keys, ghp_/gho_, sk-live/test, AKIA, xox) 0 matches across repo; only policy text remains. Reported.
- Edge CDP :9222 reachable read-only via fetch (200 OK, ~59KB list): Muse tab present (title Muse, https://muse.ai/), plus Emperor Musk Bot Command Center 127.0.0.1:5002 tabs and about:blank pages. No tabs opened/closed, nothing posted — consensus debate skipped per standing rule (Robert decides; outranks prompt).
- Telemetry backend not running this pass: fetch to 127.0.0.1:8377/api/status actively refused (no listener; cannot start one without shell). Reported, not a defect.
- BLOCKED/unknown (shell sandbox unavailable, powershell setup_required, no retry): git fetch/pull/submodules, cmake build, ctest, live Edge route crawl, Muse.ai sweep. No .gitmodules in tree (no submodules to sync). No commits/pushes (checks could not run). No code changed this loop.

# NetMux Session Handoff - v0.1.114-alpha (loop 2026-12-22 ~00:10 UTC, shell-down, file-tools only)

## Session 2026-12-22 ~00:10 UTC — shell-down loop (no build, no push)
- VERIFIED via file tools only (reported, not runtime-proven): VISION 11 pillars + invariants present (SyncModule 0..65535, DeltaPatcher length-prefixed, UpdateInstaller verify-before-commit, QUIT-over-stdin, WhiteboardSync, group isolation, ui single-page + tooltips on all controls, electronAPI bridge, telemetry JSON + /metrics). VERSION single-source wiring intact (CMake READ + CONFIGURE_DEPENDS + NETMUX_VERSION def); ctest wiring intact (CoreTests + E2ESyncSelfCheck + PerfSelfCheck); QUIT graceful-stop path intact in main.js + NetMuxFramework. No new P0/P1 logic gaps; no code changed.
- Secrets sweep: no values in repo (only policy text + --key placeholder + password input type). Reported.
- Edge CDP :9222 reachable read-only via fetch (200 OK): Muse tab present (https://muse.ai/), plus about:blank pages, extensions, local frontends. No tabs opened/closed, nothing posted — consensus debate skipped per standing rule (Robert decides; outranks prompt).
- Telemetry backend not running this pass: fetch to 127.0.0.1:8377/api/status actively refused (no listener; cannot start one without shell). Reported, not a defect.
- BLOCKED/unknown (shell sandbox unavailable, powershell setup_required, no retry): git fetch/pull/submodules, cmake build, ctest, live Edge route crawl, Muse.ai sweep. No commits/pushes (checks could not run). No code changed this loop.

# NetMux Session Handoff - v0.1.114-alpha (loop 2026-12-21 ~23:30 UTC, shell-down, file-tools only)

## Session 2026-12-21 ~23:30 UTC — shell-down loop (no build, no push)
- VERIFIED via file tools only (reported, not runtime-proven): VISION 11 pillars + invariants present (SyncModule 0..65535, DeltaPatcher length-prefixed, UpdateInstaller verify-before-commit, QUIT-over-stdin, WhiteboardSync, group isolation, ui single-page + tooltips on all controls, electronAPI bridge, telemetry JSON + /metrics). No new P0/P1 logic gaps.
- Secrets sweep: no values in repo (only policy text + --key placeholder + password input type). Reported.
- Edge CDP :9222 reachable read-only via fetch (200 OK): Muse tab present (https://muse.ai/), plus about:blank pages and local frontends. No tabs opened/closed, nothing posted — consensus debate skipped per standing rule (Robert decides; outranks prompt).
- BLOCKED/unknown (shell sandbox unavailable, powershell setup_required, no retry): git fetch/pull/submodules, cmake build, ctest, live Edge route crawl, Muse.ai sweep. No commits/pushes (checks could not run). No code changed this loop.
- Fresh check same pass: powershell still setup_required (no git/build/ctest possible); web_fetch to 127.0.0.1:8377 / /api/status /metrics refused (telemetry backend not running, cannot start it without shell). Edge :9222 list stays read-only; Muse.ai sweep not posted per standing rule.
- File-only closures: no .gitmodules in tree (no submodules to sync); VERSION.md single-source wiring verified in CMakeLists (file READ + CMAKE_CONFIGURE_DEPENDS + NETMUX_VERSION def); ctest wiring verified (CoreTests + E2ESyncSelfCheck + PerfSelfCheck). Live git pull / cmake build / ctest run / route crawl / push remain blocked until host shell allows.

# NetMux Session Handoff - v0.1.114-alpha (loop 2026-12-21 ~22:05 UTC, shell-down)

## Session 2026-12-21 ~22:05 UTC — shell-down loop (no build, no push)
- VERIFIED via file tools only (reported, not runtime-proven): VISION 11 pillars + invariants present (SyncModule 0..65535, DeltaPatcher length-prefixed, UpdateInstaller verify-before-commit, QUIT-over-stdin, WhiteboardSync, group isolation, ui tooltips on all controls, electronAPI bridge, telemetry JSON + /metrics). No new P0/P1 logic gaps.
- Secrets sweep: no values in repo (only policy text + --key placeholder + password input type). Reported.
- Edge CDP :9222 reachable read-only via fetch: Muse.ai tab present (Chat — Bobbi, https://muse.ai/). No tabs closed, none opened, nothing posted — consensus debate skipped per standing rule (Robert decides; outranks prompt).
- BLOCKED/unknown (shell sandbox unavailable, powershell setup_required): git fetch/pull/submodules, cmake build, ctest, live Edge route crawl, Muse.ai sweep. No commits/pushes (checks could not run). No code changed this loop.

# NetMux Session Handoff - v0.1.114-alpha (audit 2026-12-21)

## Session 2026-12-21 — shell-down file audit (no build, no push)
- VERIFIED via file tools: VISION 11 pillars + invariants present in src/include/ui (SyncModule 0..65535, DeltaPatcher length-prefixed, UpdateInstaller verify-before-commit, PerformWarpClickRestore, group isolation, QUIT-over-stdin + telemetry contract). No new logic gaps; ROADMAP.md + TODO.md updated with audit deltas.
- Secrets sweep: no values in repo (only policy text + --key placeholder + password input type). Reported.
- Consensus skipped per standing rule (Robert decides; outranks prompt). No Muse.ai tab opened.
- BLOCKED/unknown: git sync, cmake build, ctest, Edge CDP crawl, Muse.ai sweep — shell sandbox unavailable (windows_elevated setup_required), no retry. No commits/pushes (checks could not run).

# NetMux Session Handoff - v0.1.114-alpha

## Session Summary (2026-12-20, loop-29m autonomous portfolio pass)

### What landed (fixes verified, NOT yet committed at time of writing)
- **P0 telemetry JSON fix**: `src/NetMuxFramework.cpp` `GetTelemetryJSON()` was missing a comma between `clipboardHistory.count` and `capacity`, producing invalid JSON on `/api/status` + headless stdout. Fixed (one comma); rebuilt with MSVC env (vcvars64 + w64devkit ninja); verified: `ctest` 3/3 green, `curl /api/status` parses via `python -m json.tool`, `/metrics` 200.
- **Electron lifecycle fixes**: `ui/main.js` window-closed + backend-restart paths used `kill('SIGINT')` (Windows force-kill, skips `Shutdown()`). Both now go through QUIT-over-stdin graceful stop; restart delays respawn 600ms for port release. `node --check` clean.
- **Repo sync**: `git fetch` showed `origin/main` ahead by 6 docs-only commits (canonical builder prompt v3, BUILDER-PROMPT.md/prompts.txt); stashed, fast-forward pulled, popped — no conflicts. Stale `jules-*`/dependabot branches left unmerged per prior analysis (0 unique or regressing).

### Standing-rule constraint applied (no multi-model run)
- The directive's Step 2 (Muse.ai side-chat + Gemini/ChatGPT debate) was **skipped**: HANDOFF records Robert's standing rule "NO multi-model consensus runs — direction comes from Robert alone," and standing rules outrank the prompt. No Muse.ai tab was open in Edge CDP `:9222` (tabs seen: Borg, HyperNexus, :3200/:7779 dashboards, extensions) and none was opened. Consensus step is reported, not executed.

### Exhaustive Edge CDP E2E leg (same loop, after the push above)
- Attached agent-browser to live Edge `:9222`, worked only in two self-created audit tabs (`netmux-audit`, `netmux-ui`), closed both afterwards. All 9 pre-existing user tabs (incl. the Muse.ai chat) untouched; no multi-model run per standing rule. An unrelated `127.0.0.1:5174` tab and later a `:3000` tab appeared from other on-machine activity; left alone.
- Found + fixed 3 server defects in `src/TelemetryServer.cpp` (header-drain RST, accept-loop wedge, fake-200 routing — see CHANGELOG). Rebuilt (MSVC env), `ctest` 3/3 green on the fixed binary.
- Verified live: HAR 13 requests / 0 failed on `/`; `/api/status` 200 + valid JSON; `/metrics` 200 in curl and Edge; unknown route 404 in both; dashboard status text "Updated" (was "Disconnected" before); console + page errors empty on every route; QUIT → full teardown → exit 0; Electron static UI renders full control surface, `toggleEngine`/`sendCmd` degrade gracefully without backend, malformed port input safe via existing NaN fallback. `netmux.cfg` hash-identical before/after (fills never saved).
- Scratch removed (both HARs, cfg backup, build script). No orphaned processes: QA servers stopped by exact PID (7588, 22368, 88928).

### Cycle 29m-continuation (2026-12-20 ~22:00, prior-cycle backlog commit)
- Clock check: 21:59 local at continuation; previous push 21:57. Advanced the oldest unprocessed Tier 1/2 item: the pre-existing dirty tree (Dec 13–16 prior-cycle work, verified but never committed).
- Reviewed every diff before staging: CTest self-check wiring (`CMakeLists.txt` + both scripts' `--self-check` + `WIRE_FIX_SPEC.md` record), `DeltaMovement` deserialize mirror + round-trip test, version-string bumps (MEMORY/README/ROADMAP 0.1.114), `build.bat` comment encoding, TODO's caution-then-done record. Preserved as-found the `WebcamCapture.cpp` build exclusion — verified the class has zero symbol references outside its own .cpp and the link is clean without it.
- Fresh verification this turn: `ctest` 3/3 green on the exact tree being committed. Staged explicitly (10 modified + spec + ~60 cycle logs, no binaries, no `netmux.cfg` churn). No code changes of my own this cycle.

### Pre-existing dirty tree (not mine, left for review)
- Modified before this loop: CMakeLists.txt, MEMORY.md, README.md, ROADMAP.md, TODO.md, build.bat, src/PacketSerializer.cpp, tests/e2e_sync_test.py, tests/perf_test.py, tests/test_main.cpp, plus ~60 untracked fleet-cycle-entry files and tests/WIRE_FIX_SPEC.md. This loop's commit stages only its own fixes + docs; the rest is named here, not swept in.

## Session Summary (2026-12-09, v0.1.113-alpha -> v0.1.114-alpha)

### What landed (all committed + pushed, build green, 69 tests)
- **Version governance single source of truth** (Section 4): version string was hardcoded in 5 places and had drifted (v0.1.90-alpha, v0.1.108-alpha) while VERSION.md said 0.1.113. CMake now reads VERSION.md -> `NETMUX_VERSION` compile definition -> `main.cpp`/`SystemTray.cpp` use the macro. `Version.hpp` #ifndef fallback keeps it declared in non-CMake contexts. Verified via `NetMux.exe --help`.
- **Graceful NetMux stop/quit over stdin** (Section 3.B): fixed a real Windows defect - the Electron tray/IPC used `child.kill('SIGINT')`, which on Windows force-terminates (TerminateProcess) and SKIPS `framework.Shutdown()`, leaking the tray icon, telemetry server, WebRTC connection, and driver state. The framework now accepts a `QUIT|EXIT|STOP` command over stdin (sets `m_running=false` -> run loop exits -> `Shutdown()` runs full teardown); `ui/main.js` `stopNetMuxGracefully()` writes it and waits for clean close (3s force-kill fallback). All four stop/quit sites use it. Verified: piped QUIT -> full teardown (tray/telemetry/WebRTC), clean exit 0.
- **Build throttling** (Section 3): `cmake --build` at below-normal priority via `start /belownormal /wait /b`.
- **UI zero-ambiguity audit** (Section 3.A): all 10 onclick handlers resolve to real `electronAPI` bridge -> `spawn(NetMux.exe)` calls (no dead links / silent no-ops); every control has a tooltip; `sendCmd` degrades gracefully when the backend is absent.
- **NetMux web-surface QA** (Section 4): telemetry dashboard `/` (HTTP 200, valid HTML) + `/metrics` (HTTP 200, Prometheus) serve correctly.
- **netmux.log untracked** (runtime output; the existing `*.log` rule now governs it).

### Key lessons this session (non-obvious)
- **CMake configure-time cache trap (version bumps)**: CMake evaluates `file(READ VERSION.md)` at CONFIGURE time and CACHES it. Editing VERSION.md alone does NOT trigger a reconfigure - a bump silently keeps the old value in the binary. Caught only by running `NetMux.exe --help` after a bump (it still showed the old version). Fix: `set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS <path>/VERSION.md)` so an edit forces a reconfigure. Without this, "single source of truth" is a lie. ALWAYS smoke-test the built binary after a version bump.
- **Windows `child.kill('SIGINT')` is a force-kill**: Node's `child.kill('SIGINT')` on Windows calls TerminateProcess (no POSIX signals), so it does NOT deliver a graceful interrupt. Any graceful stop of a spawned Windows child must go through an explicit stdin command (or a real console-ctrl path), never `kill('SIGINT')`.
- **Recurring LSP phantom (`NETMUX_VERSION` undeclared)**: clangd reported "use of undeclared identifier NETMUX_VERSION" while the MSVC build + `compile_commands.json` (`-DNETMUX_VERSION=...`) + `NetMux.exe --help` all proved it defined. Stale-cache phantom; `Version.hpp` fallback retired it. Ground truth = build + binary output (consistent with the linter-phantom pattern above).

## Session Summary (2026-12-08, v0.1.108-alpha -> v0.1.113-alpha)

### What landed (all committed + pushed, build green, 63 tests)
- **Auto-update arc completed end-to-end**: `UpdateFeedBuilder` (generates the manifest + delta/full
  artifacts from old+new build contents) and `UpdateManifest::Serialize`/`Deserialize` (robust
  length-prefixed wire form so the feed can be hosted + downloaded + parsed over HTTP). Full loop:
  `DeltaPatcher` -> `UpdateManifest` -> `UpdatePlanner` -> `UpdateInstaller` -> `UpdateFeedBuilder` ->
  serialize -> host -> client `Deserialize` -> plan -> install. **Only external hosting of the
  artifacts remains.** Tests: `test_update_feed_builder` (15) + `test_update_manifest_wire` (17).
- **Whiteboard network sync** (`WhiteboardSync` codec + `WhiteboardStroke` packet + framework wiring
  via `WBPOINT/WBEND/WBCLEAR`): the last orphaned model; strokes sync across peers via
  `ApplyRemoteStroke` (author = authenticated peer, never the payload). Test: `test_whiteboard_sync` (14).
- **Windows Service Mode** (`WindowsService` SCM integration + CLI dispatch `install|uninstall|start|
  stop|status|run|console` in `main.cpp`): hosts the framework loop as an auto-start Session-0
  service. Pure argv->action core tested (`test_windows_service_args`, 13). Live install needs admin.
- **VoiceOverlay core** (`VoiceOverlay` focus-region voice binding + `AudioRingBuffer` bounded
  capture buffer): distinct from the continuous spatial-audio pan; `test_voice_overlay` (22).
  WASAPI capture + overlay rendering remain (need live mic + UI).
- **All 6 previously-orphaned models wired live** (ClipboardHistory, SessionRecorder, CommandPalette,
  CursorTheme, DragDropSession/Transfer, Whiteboard) - the tested-but-dead-code gap is closed.
- **UI + docs**: `Session Commands` card in the Electron dashboard (generic `send-command` IPC
  dispatcher + Help/Record/ClearHistory/ClearWhiteboard/CancelDrag buttons); README rewritten to
  reality + full **IPC command reference**; DEPLOY.md (drivers/service-mode/tests); MEMORY.md +
  IDEAS.md refreshed. Version governance v0.1.108 -> v0.1.113.

### Key lessons this session (non-obvious)
- **Stale-blocker pattern (NEW, recurring this session)**: the push-only LSP session cache
  **re-reports already-fixed symbols** (e.g. the `m_rollackVersion` typo kept being flagged at
  L187/L224 *after* it was fixed to `m_rollbackVersion`). Verification order that works:
  (1) `grep` the exact symbol, (2) **compile** - an undeclared-identifier/no-member is a hard
  compile error, so `BUILD_OK` is definitive proof it's fixed, (3) run tests. Don't re-edit correct
  code because a stale cache says otherwise.
- **Build is ground truth** (see prior entry): phantom "No such file" LSP errors, `typos:unknown`
  on `AIMD` (Additive Increase Multiplicative Decrease - real term), `*-silent (diagnostics
  incomplete)` artifacts are all known false-positives. Only act on a diagnostic you can confirm
  against the file + a compile.
- **Real bugs caught this session** (verified, not noise): the `m_rollackVersion` typo (broke the
  build), a miscounted test `total` (caught by the fail-hard `okCount`/`total` counter), an unused
  `<map>` include needed by the .cpp not the .header, and unused `event` params + a ternary-as-
  statement in `ui/main.js`.

### Branch reconciliation (Section 2 / Executive Protocol, 2026-12-08)
Reviewed all 5 remote branches (no local feature branches). **No merges were warranted; nothing
lost** — all are either fully behind `main` (their work already integrated) or superseded:
- `jules-14854883889989067132-dbf3fc2d`, `jules-14870789006794460373-80743749`,
  `refactor-ui-network-stack-38122925983030876`, `dependabot/npm_and_yarn-...`: **0 unique commits**
  vs `main` (0 ahead) — work already in `main`. Dependabot's `ui/package.json` bump is already applied.
- `jules-implement-x11-frame-capture-7326937164353706536`: 1 unique commit (`282a7be`, 2026-07-24,
  5 months stale) that claims "streaming SHA-256 validation" — but `main` already has that
  (`AuthModule::UpdateHash/FinalizeHash/SHA256Context`, a more complete API) and the branch has
  211 fewer code lines + deletes 100 lines of `test_file_transfer`. Merging it would **regress**
  `main` (strips WebRTC/SpatialViewport that `main` deliberately matured). **Left unmerged by
  design** ("prefer the most mature implementation"). If a future model finds real X11-capture
  value here, cherry-pick surgically; do NOT merge the whole branch.

### External gates (do NOT try to fake these - need real targets)
1. Interception driver: `install-interception.exe` (admin + reboot) on a Windows target.
2. Cross-platform uinput/CGEvent + DesktopCapture: Linux/macOS hosts.
3. WASAPI mic capture + overlay rendering: live mic + running Electron session.
4. Auto-update feed hosting: a real URL/endpoint to serve the generated artifacts + downloader wiring.

---

# Prior Handoff - v0.1.99-alpha

## Session Summary (2026-12-08, v0.1.96-alpha -> v0.1.99-alpha)

### v0.1.99-alpha: Session Recording & Replay

- **`SessionRecorder`** (`include/SessionRecorder.hpp`, `src/SessionRecorder.cpp`): record/replay cursor + interaction event streams at the Packet level (transport-agnostic, unit-testable without network/OS hooks).
  - Relative timestamps (t=0 at `Start`) preserve inter-event timing; `Replay()` is deterministic (caller controls timing — no sleeping in the class).
  - Bounded-memory option (oldest-evicted cap, default uncapped).
  - Binary `Save()`/`Load()`: magic `0x4E585245` ("NXRE") + version header + packed 64-byte events. Corrupt magic / wrong version / truncated payload all rejected (state left cleared, never a partial misread).
  - `test_session_recorder`: 15 assertions (lifecycle, eviction, replay order/fields, save/load round-trip, corruption + truncation rejection).

### v0.1.98-alpha: Shared Clipboard History

- **`ClipboardHistory`** (`include/ClipboardHistory.hpp`, `src/ClipboardHistory.cpp`): bounded ring buffer (capacity-clamped, oldest evicted), case-insensitive substring search, monotonic entry ids, dedup bump-to-recent (re-copying moves entry to top, no duplicate), `GetById`/`Remove`/`Clear`, mutex-guarded (OS-hook + UI/network threads). Transport-agnostic with a `ClearPeerEntries` seam for future per-peer tagging.
  - `test_clipboard_history`: 15 assertions (ordering, dedup, capacity eviction, case-insensitive search, id stability, remove/clear, empty-input guard).

### v0.1.97-alpha: Bandwidth-Adaptive Bitrate (AIMD)

- **`VideoEncoder::SetBitrate()`**: runtime H.264 MFT rate retune via `CODECAPI_AVEncCommonMeanBitRate` (no encoder restart / dropped frames); mirrors `MF_MT_AVG_BITRATE`; clamps to [0.25 Mbps, 20 Mbps].
- **`VideoEncoder::RecommendBitrate()`**: pure AIMD congestion control (multiplicative decrease on loss > 2% or RTT > 150 ms, severity-scaled; additive increase on clean conditions). NaN/negative-input hardened. Cross-platform CI stub.
  - `test_adaptive_bitrate_recommendation`: 6 assertions (grow/shrink bounds, monotonic severity, clamping, garbage-input hardening).

### v0.1.96-alpha: Prometheus /metrics telemetry export

- See prior handoff entry below.

### Key lessons this session (non-obvious)

- **Linter phantom pattern (recurring)**: `clangd` repeatedly reports `"X.hpp: No such file or directory"` (NetMuxFramework.hpp, Timer.hpp, AuthModule.hpp, SessionRecorder.hpp) as late-runner diagnostics on stale revisions lacking the include path. **Conclusively disproven every time**: MSVC compiles those exact `.cpp`/`test` files clean (BUILD_OK) and all tests pass — a compiler cannot build a file whose header is genuinely missing. Marked false-positive via `lens_diagnostic_mark` (needs `pi_lens_activate_tools ["lens_diagnostic_mark"]` first — it's situational and not loaded by default). The push-only LSP keeps re-anchoring them; do NOT edit correct code chasing these. Ground truth = MSVC build + tests.
- **Real lints worth fixing** (vs phantom): genuinely unused includes (e.g. `<algorithm>` in main.cpp with no std::sort/find/min/max), markdownlint MD032 (missing blank line before a list). These were fixed. MD024 (repeated `### Added` headings in CHANGELOG) and MD041 (CHANGELOG starts with `##` not `#`) are the file's correct established convention — leave them.
- **`AIMD` is correct** (Additive Increase Multiplicative Decrease, the networking congestion-control term). The typos checker flags it; that's a false positive — do NOT "fix" to "AIMED".
- **Build hangs root cause** (from prior session, still applies): (1) stuck-process pile-up — `Get-Process ninja,cl,link,cmake | Stop-Process -Force` before rebuilding (do NOT kill `typescript-language-server.cmd`); (2) MSVC env not loaded — always load `vcvars64.bat` + add `C:\w64devkit\bin` to PATH before `cmake --build`; (3) cygwin fork errors break `cmd //c` from bash — prefer PowerShell `cmd /c "call ..."` for builds.

---

## Prior Session Summary (2026-12-08, v0.1.95-alpha -> v0.1.96-alpha)

### v0.1.96-alpha: Prometheus /metrics telemetry export
- **`GET /metrics`** on TelemetryServer serves Prometheus text exposition format (v0.0.4), scrapable by Prometheus / OpenTelemetry collectors.
- `NetMuxFramework::GetPrometheusMetrics()` renders gauges/counters from the SAME SyncModule/FileTransferEngine state as `GetTelemetryJSON()` (single source of truth, no JSON re-parsing). Wired via `TelemetryServer::SetMetricsProvider()`.
- Metrics: `netmux_peers_connected`, `netmux_peer_cursor_x/y`, `netmux_peer_latency_ms`, `netmux_peer_drift`, `netmux_peer_corrections_total` (counter), `netmux_peer_selecting`, `netmux_peer_conflict_blocked`, `netmux_transfers_active`, `netmux_transfer_progress_ratio`, `netmux_transfer_complete`. Peer/transfer id as labels; bools as 0/1 gauges.
- Verified: build green (4 targets), 48 tests pass, all 3 routes (/, /api/status, /metrics) serve correctly.
- NOTE: `PeerState` has NO `peerId` member — the peer id is the map key (`p.first`) in `GetAllPeers()`. Iterate the map to keep it for metric labels.

### v0.1.95-alpha: Phantom-blocker resolutions
- **Timer.cpp linter phantom CLEARED**: root cause was clangd lacking `include/` on its search path (`'Timer.hpp' file not found` + 4 cascading 'undeclared identifier'). Fixed via `.clangd` absolute include paths. Code was always valid (MSVC 40/40 clean, tests pass). Lesson: the error text reported `unknown type name 'double'`/`'long long'` — built-in C++ keywords — which is conclusive proof the linter was misconfigured, NOT a code defect. Do not edit correct code to chase such a linter.
- **libwebrtc blocker was a PHANTOM**: `webrtc_mock.hpp` (empty PeerConnection/DataChannel/Track stubs) was 100% unused (0 refs in WebRTCManager). Archived to `archive/dead-scaffolding/`. NetMux uses a self-contained pipeline (H.264 MFT + SDP/ICE + spatial audio + UDP/TCP) — deliberately NOT Google's ~200MB libwebrtc binary.
- **Version governance fixed**: CMakeLists said `0.1.129` (stray collision), binary reported stale `v0.1.94-alpha`. All reconciled to VERSION.md single source of truth. CHANGELOG had duplicate `0.1.95-alpha`/`0.1.94-alpha` tags (2026-11-04 fork lineage) renumbered to `0.1.90.1`/`0.1.89.1`.

### CRITICAL: Build hangs / silent failures — root cause found
Builds appeared to "hang" (timeout, empty output, binary not regenerated). Two distinct root causes:
1. **Stuck process pile-up**: timed-out `cmd`/`ninja`/`cl`/`link`/`cmake` processes accumulate and cause resource contention that makes subsequent builds hang. Fix: `Get-Process cmd,ninja,cl,link,cmake | Stop-Process -Force` BEFORE rebuilding. Do NOT kill `typescript-language-server.cmd` (the LSP harness).
2. **MSVC environment not loaded**: running `ninja` directly WITHOUT `vcvars64.bat` produces `fatal error C1083: Cannot open include file: 'map'/'string'/'winsock2.h'` — these are STANDARD library/SDK headers, and the missing-include error means the compiler lacks its INCLUDE/LIB paths, NOT that code is broken. ALWAYS load vcvars64.bat first (VS 18 Insiders path: `C:\Program Files\Microsoft Visual Studio\18\Insiders\VC\Auxiliary\Build\vcvars64.bat`) and add `C:\w64devkit\bin` to PATH for ninja.
3. Also seen: cygwin fork errors (`child_copy: dll data read copy failed`) intermittently break `cmd //c` from bash. Prefer PowerShell `cmd /c "call ..."` for builds when bash `cmd //c` hangs.

---

## Prior Session Summary (2026-12-07)

### Version: v0.1.90-alpha -> v0.1.92-alpha

**v0.1.91-alpha:**
- Cherry-picked ComputeFileSHA256 streaming file hash from jules-implement-x11-frame-capture branch
- Fixed linker errors: added wmcodecdspuuid.lib + mf.lib for CLSID_CMSH264EncoderMFT/CLSID_CMSH264DecoderMFT
- H.264 encoder/decoder MFTs now initialize at runtime (1920x1080 @60fps, 4Mbps)

**v0.1.92-alpha:**
- Consolidated FileTransferEngine::CalculateHash to delegate to AuthModule::ComputeFileSHA256 (single hashing path)
- Merged dependabot npm updates (ui/package.json, ui/package-lock.json)
- Verified H.264 encoder/decoder is FULLY implemented (not skeleton as previously documented)
- Verified webcam capture enumerators are FULLY implemented (MFEnumDeviceSources)
- Verified PacketSerializer is a formal binary serialization layer
- Updated ROADMAP.md + TODO.md with accurate implementation status

### Remaining Gaps (require external SDKs)
1. DriverInterface: ViGEmBus/Interception SDK linking (needs vendor .lib/.h)
2. Real libwebrtc integration (replace mock stubs)

### Key Finding
- Muse.ai relayed Robert's standing rule (Dec 6): NO multi-model consensus runs. Direction comes from Robert alone.


### v0.1.93-alpha Additions (this session)
- Full UI tooltip coverage: all 27 controls have contextual help (label ? icons + title attributes)
- build.bat fixed to use Ninja+MSVC incremental build (was MSBuild which fails non-interactively)
- IDEAS.md expanded with aggressive architecture/feature/ops ideas
- Verified: server mode, client mode, GDI fallback, help � all pass clean
- System tray initializes cleanly in all modes

### Build: MSVC 19.51 + Ninja, 39/39 targets, all tests pass
### Binary: Server mode verified with D3D11 + DXGI + H.264 MFT + WebRTC + System Tray

## Repository Synchronization Summary (2026-11-04)

### Binary Packet Integrity Validation (v0.1.129-alpha)
- **Protocol Serialization Hardening**:
  - Implemented `ValidatePacket(const uint8_t* buffer, size_t size)` in `PacketSerializer`.
  - Enforces enum bounds checking against `NetMuxPacketType` and verifies sufficient buffer size for fixed headers and declared payloads.
  - Added unit test `test_packet_serializer_validation()` in `tests/test_main.cpp`.

### Group-Scoped Peer Membership Queries (v0.1.128-alpha)
- **Multi-Team Discovery & Group Isolation**:
  - Implemented `GetGroupPeers(uint32_t groupId)` and `GetGroupPeerCount(uint32_t groupId)` in `SyncModule`.
  - Enables querying active peers and counts partitioned by team group bounds.
  - Added unit test `test_group_peer_membership_queries()` to `tests/test_main.cpp`.

### Dynamic Minimap Drag Selection Styling & Dimensional Markers (v0.1.127-alpha)
- **Canvas Visualizer Enhancement**:
  - Styled selection rectangle dynamically using configured selection color.
  - Rendered width x height pixel dimensions directly on canvas during active drags.

### Collaborative Multi-Selection Intersection Engine (v0.1.126-alpha)
- **Selection Conflict Resolution**:
  - Implemented `CheckSelectionConflict` and `SelectionBox::Intersects()` in `SyncModule`.
  - Added unit test `test_collaborative_selection_overlap()` in `tests/test_main.cpp`.

### Token-Bucket Network Rate Limiter (v0.1.117-alpha)
- **Congestion & Anti-Flood Protection**:
  - Implemented `TokenBucketLimiter`, `ConfigureRateLimiter`, and `CheckRateLimit` in `NetworkManager` to enforce continuous rate policing and burst control on network packets.
  - Added unit test `test_network_rate_limiter()` in `tests/test_main.cpp`.

### HMAC-SHA256 Message Integrity Verification (v0.1.116-alpha)
- **Cryptographic Message Authentication Engine**:
  - Implemented `ComputeHMAC_SHA256` and `VerifyHMAC_SHA256` in `AuthModule` following RFC 2104 / RFC 4231 specifications with constant-time equality validation.
  - Added unit test `test_auth_module_hmac()` in `tests/test_main.cpp`.

### Configurable Screen-Switching Hotkeys (v0.1.115-alpha)
- **Instantaneous Keyboard Shortcut Capture Control**:
  - Implemented `SetSwitchHotkey`, `CheckHotkeyTrigger`, and `ToggleScreenCapture` in `InputEngine` to instantaneously jump focus between local and remote screens via keyboard shortcuts.
  - Added unit test `test_hotkey_manager()` in `tests/test_main.cpp`.

### 3D Spatial Raycasting & Plane Intersection (v0.1.114-alpha)
- **VR/AR Spatial 3D Cursor Engine**:
  - Implemented `Ray3D`, `ScreenToRay`, and `IntersectRayWithAnchorPlane` in `SpatialViewport` to project screen inputs into 3D world rays and compute exact normalized UV cursor coordinates across spatial peer planes.
  - Added unit test `test_spatial_raycasting_and_intersection()` in `tests/test_main.cpp`.

### Wayland Integration & Portal-Based Input Capture (v0.1.113-alpha)
- **Wayland Display Server & Portal Session Manager**:
  - Implemented `WaylandPortalManager` (`DetectDisplayServer`, `IsWaylandSession`, `IsPortalAvailable`, `RequestInputCaptureSession`, `ReleaseInputCaptureSession`, `InjectVirtualPointerEvent`) supporting modern secure Linux Wayland desktop environments.
  - Added unit test `test_wayland_portal_manager()` in `tests/test_main.cpp`.

### Linux Virtual Hardware Mouse Emulation via uinput (v0.1.112-alpha)
- **Virtual HID Hardware Emulation**:
  - Implemented `InitUInputDevice` in `DriverInterface`, constructing a clean virtual USB mouse node on `/dev/uinput` with fallback device node scanning.
  - Added unit test `test_driver_interface_virtual_device()` in `tests/test_main.cpp`.

### Multi-Monitor Virtual Display Layout Mapping (v0.1.111-alpha)
- **Virtual Canvas to Physical Display Mapper**:
  - Implemented `MonitorDescriptor`, `AddLocalMonitor`, `ClearLocalMonitors`, and `MapVirtualToPhysicalMonitor` in `SyncModule` to accurately resolve spanning multi-monitor virtual coordinates to physical monitor IDs and local pixel coordinates.
  - Added unit test `test_multimonitor_layout_mapping()` in `tests/test_main.cpp`.

### Group-Scoped Interaction Ownership (v0.1.110-alpha)
- **Multi-Team Isolated Ownership Model**:
  - Implemented `ResolveGroupInteraction` and `GetGroupActivePeer` in `SyncModule`, maintaining per-group active interaction ownership states and timestamps so independent teams sharing the same network retain full local focus and uninterrupted simultaneous control.
  - Added unit test `test_group_scoped_interaction_ownership()` in `tests/test_main.cpp`.

### SpatialAnchor 3D Node Tracking (v0.1.109-alpha)
- **Spatial Node Anchoring**:
  - Defined `SpatialAnchor` struct and implemented dynamic anchor mapping (`SetSpatialAnchor`, `GetSpatialAnchor`, `SetActiveAnchorFocus`, `RemoveSpatialAnchor`) in `SpatialViewport`.
  - Added unit test `test_spatial_viewport_anchors()` in `tests/test_main.cpp`.

### Directional Spatial Audio Panning (v0.1.108-alpha)
- **Spatial Voice Audio Panning**:
  - Implemented `CalculateSpatialAudioGain` and `ApplySpatialAudioPan` in `WebRTCManager` delivering constant-power stereo panning based on peer cursor horizontal coordinates (0 = left, 32767 = center, 65535 = right).
  - Added unit test `test_spatial_audio_panning()` in `tests/test_main.cpp`.

### Multi-File Batch Transfer Queueing & Enhanced Staging (v0.1.107-alpha)
- **Batch File Transfer Engine**:
  - Added `StartBatchTransfer` to `FileTransferEngine` and `QueueBatchFileTransfer` to `NetMuxFramework`.
  - Updated Command Dashboard UI (`ui/index.html`) to stage multi-file drops with aggregate size calculations, individual file queueing, and visual batch status progress.
  - Added unit test `test_file_transfer_batch_queue()` in `tests/test_main.cpp`.

### Dynamic Resolution & DPI-Aware Coordinate Scaling (v0.1.106-alpha)
- **Coordinate Projection Engine**:
  - Implemented `ScalePeerCoordinates` in `SyncModule` to dynamically project normalized 0-65535 cursor positions between heterogeneous client displays (e.g. 4K 3840x2160 at 1.5x DPI to 1080p 1920x1080 at 1.0x DPI).
  - Added unit test `test_dynamic_resolution_dpi_scaling()` in `tests/test_main.cpp`.

### Integrated Video Chat Stream Synchronization (v0.1.105-alpha)
- **Synchronized Media Stream Architecture**:
  - Implemented `PeerMediaStream` struct in `WebRTCManager.hpp` tracking incoming H.264 video frame packets, PCM audio chunks, presentation timestamps (PTS), and frame index sequences.
  - Added synchronizer APIs (`SyncPeerMediaStreams`, `GetPeerMediaStream`, `ClearPeerMediaStream`) to maintain lip-sync and lock audio/video presentation clocks across participating peers.
  - Added live `Video Chat: Standby / Active` status badge directly onto the live minimap stats bar in `ui/index.html`.
  - Added unit test `test_integrated_video_chat_sync()` in `tests/test_main.cpp`.

### Spatial Audio Pipeline & UI Webcam Toggles (v0.1.104-alpha)
- **WebRTC Spatial Audio**:
  - Implemented `EnableAudioTrack()`, `PushAudioFrame()`, and `SetAudioFrameCallback()` in `WebRTCManager`.
  - Added explicit UI switches for "Enable Spatial Audio Channel" and "Enable Peer Webcam Stream" in `ui/index.html` with bidirectional persistence to `netmux.cfg`.
  - Added unit test `test_webrtc_audio_pipeline()`.

### File Transfer Queueing & Telemetry Staging (v0.1.103-alpha)
- **Engine Queue & Headless Telemetry**:
  - Added `QueueFileTransfer()` API on `NetMuxFramework`.
  - Serialized active file transfers (`transfers` array) to stdout JSON telemetry in headless mode.
  - Real-time progress bar rendering in the Command Dashboard (`ui/index.html`).
  - Added unit test `test_file_transfer_engine_queue_and_telemetry()`.

### Continuous Drag-and-Drop Selection Synchronization (v0.1.102-alpha)
- Attached drag selection metadata (`isSelecting`, `selectionStartX`, `selectionStartY`) directly to `AbsoluteMovement` and `DeltaMovement` packets.
- Rendered live dashed cyan bounding boxes on the minimap canvas during continuous multi-cursor selections.

### Multi-Team Group Isolation & Authoritative Drift Arbitration (v0.1.99-alpha – v0.1.101-alpha)
- Added `SendPacketToGroup()` in `NetworkManager` for server-side packet isolation across collaborative teams.
- Authoritative Euclidean coordinate drift arbitration (>1500 units) snapping client cursors with `MasterStateSync`.

### Hardware Media Codecs & Native WebRTC Video (v0.1.94-alpha – v0.1.98-alpha)
- Windows Media Foundation webcam capture enumeration in `WebcamCapture.cpp`.
- Hardware H.264 MFT encoder/decoder pipeline in `VideoEncoder.cpp` / `VideoDecoder.cpp`.
- Native DataChannel video streaming in `WebRTCManager.cpp`.

### Unified Command Dashboard & CLI Modernization (v0.1.91-alpha – v0.1.93-alpha)
- Single-page responsive Command Dashboard (`ui/index.html`, `ui/main.js`, `ui/preload.js`).
- System Tray with background process lifecycle controls.
- Interactive screen edge boundary visualizer in `SpatialViewport.cpp`.
- Glowing dual-layer focus halo rings in `D3D11Overlay.cpp`.
- Adaptive delta compression (1:25 anchor ratio) in `InputEngine.cpp`.

### Configurable Destination Directory in FileTransferEngine (v0.1.122-alpha)
- Added `SetDestinationDirectory()` and `GetDestinationDirectory()` in `FileTransferEngine` and `NetMuxFramework`.
- Automatically ensures destination directories are created and stores incoming files in the custom folder path.
- Added unit test `test_file_transfer_custom_directory()` in `tests/test_main.cpp`.

### Exponential Moving Average (EMA) Drift Filter (v0.1.121-alpha)
- Added `smoothedDrift` to `PeerState` with $\alpha = 0.25$ filter in `SyncModule::UpdateDrift()` to reject single-packet outlier jitter.
- Exposed `GetSmoothedDrift(peerId)` accessor in `SyncModule`.
- Updated `NetMuxFramework::ProcessIncomingPackets()` during `SyncCheck` handling to verify both immediate and smoothed drift against `DRIFT_CORRECTION_THRESHOLD`.
- Added unit test `test_ema_drift_filter()` in `tests/test_main.cpp`.

### Stdin Command Protocol & Drag-and-Drop Pipe (v0.1.120-alpha)
- Implemented `ProcessStdinCommands()` in `NetMuxFramework` to parse IPC commands (such as `TRANSFER <filePath> <targetPeerId>`) directly from stdin.
- Connected drag-and-drop file staging in `ui/index.html` via `ui/main.js` and `ui/preload.js` to pipe transfer requests into the backend process stdin.
- Added unit test `test_file_transfer_command_handling()` in `tests/test_main.cpp`.

### Collision Blocking Telemetry & Minimap Visual Feedback (v0.1.125-alpha)
- Streamed `isConflictBlocked` state in headless JSON telemetry in `NetMuxFramework.cpp`.
- Added visual amber `[LOCKED]` badges to peer indicators on the minimap in `ui/index.html` during concurrent focus collisions.
- Added unit test `test_conflict_blocking_state()` in `tests/test_main.cpp`.

### TCP Stream Multi-Team Group Routing (v0.1.124-alpha)
- Added `groupId` to `ClientConnection` struct in `NetworkManager.hpp`.
- Updated `NetworkManager::SendPacketToGroup()` to filter and dispatch non-header TCP packets exclusively to clients belonging to the designated collaborative group.
- Automatically records client connection `groupId` upon receiving incoming group packets.
- Added unit test `test_tcp_group_isolation()` in `tests/test_main.cpp`.

### Collaborative Multi-Selection Intersection Engine (v0.1.126-alpha)
- Added `Intersects()` to `SelectionBox` struct and implemented `CheckSelectionConflict()` in `SyncModule`.
- Dynamically computes bounding overlap intersections for simultaneous peer drag selections.
- Added unit test `test_collaborative_selection_overlap()` in `tests/test_main.cpp`.

### Collaborative Drag Selection Bounding Box Engine (v0.1.123-alpha)
- Added `SelectionBox` struct and `GetPeerSelectionBox(peerId, outBox)` in `SyncModule`.
- Dynamically resolves inverted drag vectors and boundary dimensions across display coordinates.
- Added unit test `test_collaborative_drag_selection_box()` in `tests/test_main.cpp`.

### Dynamic Minimap Drag Selection Styling & Dimensional Markers (v0.1.127-alpha)
- Wired minimap drag selection fill and stroke in `ui/index.html` to user selection color (`selColors`).
- Added real-time width x height bounding box dimension labels on the canvas during active drag operations.

### Targeted Peer File Transfer Dispatching (v0.1.119-alpha)
- Added `GetTransferPeerId(unsigned long long transferId)` in `FileTransferEngine`.
- Implemented `SendPacketToPeer(const Packet& packet, unsigned long long targetPeerId)` in `NetworkManager` for direct UDP/TCP routing to target peers.
- Bound incoming TCP connection descriptors to `peerId` upon receiving identified packets from peers in `NetworkManager::ReceivePacket`.
- Updated `NetMuxFramework::PerformFileTransfer()` to route file chunks directly to destination peers via `SendPacketToPeer`.
- Added unit test `test_file_transfer_peer_targeting()` in `tests/test_main.cpp`.

### Streaming File Transfer Engine (v0.1.118-alpha)
- Streaming disk writes: `FileTransferEngine` streams incoming `FileData` chunks directly to disk into `.part` temporary files instead of loading the entire file into a RAM vector.
- Peer ID Transfer Ownership: Added `peerId` tracking to `FileTransfer` and updated `CleanupPeerTransfers(peerId)` to clean up uncompleted incoming transfers and disk artifacts for specific disconnected peers.
- Final streaming SHA-256 validation directly against disk artifacts before atomically promoting to target filename.
- Added unit test `test_file_transfer_streaming()` in `tests/test_main.cpp`.

## Project State
- **Version**: `v0.1.127-alpha`
- **Build**: CMake + GCC/Clang/MSVC, 100% CTest pass rate (43/43 unit tests passing).
- Working tree clean.

## Notes for Successor
- All Milestone 6 items (H.264 codecs, WebRTC native integration, spatial audio, and integrated video chat stream synchronizer), drag-and-drop file transfer pipeline, configurable destination directory, multi-team TCP stream group routing, collaborative multi-selection intersection detection, and dynamic minimap selection dimensional styling are fully implemented and verified.
- The Electron frontend runs headless C++ netmux instances and consumes JSON telemetry via stdout.

---

# Session Handoff — 2026-12-08 (autonomous integration pass)

## Authoritative State (correcting the stale block above)
- **Version**: `v0.1.107-alpha` (source of truth: `VERSION.md`; the earlier `v0.1.127` note was stale).
- **Build**: CMake + Ninja + MSVC (VS 18 Insiders via `vcvars64.bat`). Clean 40-target build.
- **Tests**: `NetMuxTests.exe` — 57 tests, ~110 explicit `++okCount` checks + 329 `assert()` calls, **all enforced**. All green.

## Non-Obvious Learnings (things a successor must know)

1. **TEST ASSERTIONS WERE DEAD UNDER NDEBUG (critical).** The suite builds with
   `CMAKE_BUILD_TYPE=Release` → `/DNDEBUG` → every `assert()` compiled to `((void)0)`.
   "All tests passed!" had been verifying almost nothing. Fixed by `#undef NDEBUG` before
   `#include <cassert>` at the top of `tests/test_main.cpp`. This immediately exposed 3
   real bugs the dead asserts hid (nonexistent `CommandPalette::Empty`; two tests asserting
   impossible nullptr-encode behavior). The pure-model tests use an explicit
   `if (okCount != total) std::exit(1)` fail-hard pattern precisely because `assert` is
   NDEBUG-vulnerable. **When adding tests, use the fail-hard counter, not bare assert, for
   the count check.**

2. **Whiteboard source files were untracked.** `include/Whiteboard.hpp` + `src/Whiteboard.cpp`
   were built, in CMakeLists, and tested but never `git add`-ed — a silent progress-loss
   risk. Recovered in commit `d2f8cf4`. **Always verify new source files are tracked, not
   just built.**

3. **Phantom LSP "No such file" errors are a known false-positive class.** `lens_diagnostics`
   persistently reports `X.hpp: No such file or directory` for every newly-authored
   header/source pair (SessionRecorder, CommandPalette, CursorTheme, Whiteboard, DeltaPatcher,
   UpdateManifest, UpdatePlanner, DragDropSession, DragDropTransfer, SyncModule). MSVC
   compiles those exact files clean **every build** — conclusively disproven. These are
   stale-revision late-runner artifacts from `compile_commands.json` lag. Ignore them; the
   build is the ground truth.

4. **`ConfigManager.hpp` transitive-include trap.** An unused-include check flagged
   `ConfigManager.hpp` in `NetMuxFramework.hpp` (header doesn't use it). Removing it broke
   `main.cpp` (C2065) because `main.cpp` used `ConfigManager` **transitively**. Proper fix
   (include-what-you-use): removed from the header, added `#include "ConfigManager.hpp"`
   directly to `main.cpp`. **A "not used directly in this header" verdict does not mean the
   include is globally unused — check downstream consumers before removing.**

5. **Recurring advisory noise (ignore).** `typos:unknown` flags `AIMD` (correct acronym —
   Additive Increase Multiplicative Decrease); `*-silent (diagnostics incomplete)` variants
   are tooling wait-budget artifacts (ast-grep/opengrep/marksman/cmake/cpp). Markdownlint
   MD024 (`### Added` repeated per version) and MD013 (long lines) reflect deliberate
   CHANGELOG conventions. None are defects.

## This Session's Work
- **Repo sanitization**: reconciled all feature branches (all fully merged or redundant —
  `jules-implement-x11-frame-capture` had a `ComputeFileSHA256` already superseded by
  main's cleaner streaming version; nothing needed merging). No submodules. Memory/db/doc
  files all tracked.
- **Docs reconciled**: ROADMAP "Current Status" refreshed v0.1.92 → v0.1.107; TODO gained
  Recently-Completed + Next-Steps sections.
- **Models wired into the live event loop** (previously tested-but-orphaned pure models):
  - `ClipboardHistory` → populated on incoming ClipboardSync reassembly-complete; size/capacity in telemetry.
  - `SessionRecorder` → records outgoing packets in ProcessOutgoingPackets; `RECORD start|stop` stdin command; `sessionRecording.active` in telemetry.

## Remaining Real Gaps (all need OS integration / live target)
- Auto-update installer/apply step (real file I/O + atomic swap + rollback). Pure core done.
- Windows Service Mode (SCM integration). Voice Overlay (WASAPI). Interception kernel driver
  activation (external: `install-interception.exe`, admin + reboot).
- Wire remaining models (Whiteboard, CommandPalette, DragDropSession/Transfer) into the UI/event loop.
- Cross-platform drivers: uinput (Linux) / CGEvent (macOS) are stubbed.
