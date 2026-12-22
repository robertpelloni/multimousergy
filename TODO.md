- [x] Tier-3 baseline health check (2026-12-09) — **CoreTests 1/1 PASSED** (4.6s,
  CTest against the existing build). Build tree healthy (NetMux.exe present,
  v0.1.114-alpha). No regressions from the recent ChunkedReassembler
  consolidation. Next baseline slice candidates: wire the Python e2e/perf
  scripts (tests/e2e_sync_test.py, perf_test.py) into CTest so the health
  check covers them automatically. CAUTION (verified 2026-12-13 by reading
  both scripts): they are fire-and-forget UDP senders with no asserts and
  no socket reads — exit 0 even with no server listening. Do NOT add them
  to CTest as-is (vacuous green); give them a listen-and-assert or offline
  self-check mode first, then wire that mode into CTest.
  DONE (2026-12-13, uncommitted): both scripts gained an offline
  `--self-check` mode (packet-layout pack/unpack round-trip asserts, no
  sockets, non-zero exit on failure; default live-send behavior unchanged)
  wired into CTest as E2ESyncSelfCheck + PerfSelfCheck behind a
  `find_package(Python3 ... QUIET)` guard. VERIFIED 2026-12-14: ctest 3/3
  green (CoreTests + E2ESyncSelfCheck + PerfSelfCheck) after cmake reconfigure.
  Wire-format fix applied same cycle: both scripts now use the canonical
  48-byte header (`< Q I I d i i i i i i`, type@24) + payloadSize + cap-4096
  contract with SyncCheck=17 / SelectionUpdate=18 (see tests/WIRE_FIX_SPEC.md).
  Follow-up 2026-12-15 (cycle41, per report): Wheel self-check vector made
  canonical (`pack_full` + empty payload; Wheel is non-header-only) and
  `src/PacketSerializer.cpp:198` `Deserialize` chunked case gains
  `DeltaMovement` (mirrors `Serialize`; live traffic unaffected); re-validated
  same cycle (both `--self-check` OK, `ctest` 3/3, `NetMuxTests` all passed).

# TODO.md

- [x] Create basic project structure (CMake, src, include).
- [x] Implement `DriverInterface` with actual ViGEmBus/Interception SDK linking (Done v0.1.95-alpha: SDK vendored at third_party/interception; DriverInterface dynamically loads interception_* and vigem_* via LoadLibrary/GetProcAddress with stub fallback. Runtime activation still needs the kernel driver installed on the target machine via install-interception.exe.)
- [x] Implement `InputEngine` with `WM_INPUT` and `WH_MOUSE_LL` hooks.
- [x] Implement `NetworkManager` with automated peer discovery.
- [x] Implement `OverlayEngine` with Direct3D 11 hardware acceleration.
- [x] Implement SHA-256 Challenge-Response Authentication.
- [x] Implement Real-Time Sync Guard (Drift Detection & Correction).
- [x] Implement Collaborative Selection Synchronization.
- [x] Integrated Persistent Monitoring UI (ConfigGUI -> now Electron-based webview in ui/).
- [x] Implement "Custom Cursor Themes" (BMP Loading).
- [x] Implement Multi-Monitor DPI Awareness (SetProcessDPIAware).
- [x] Implement Linux input capture via `evdev`.
- [x] Implement constant-time comparison for authentication hashes.
- [x] Enhance Clipboard with Unicode support and conflict resolution.
- [x] Wire RGB color and Cursor Theme browsing to ConfigGUI.
- [x] Implement multi-part chunking for clipboard synchronization.
- [x] Enable D3D11 texture synchronization for custom cursor themes.
- [x] Implement native X11 clipboard integration for Linux.
- [x] Implement authoritative MasterStateSync handling for cursor alignment.
 - [x] Implement robust File Transfer protocol handlers.
 - [x] Implement SHA-256 integrity verification for file transfers.
 - [x] Implement Auto-Reconnect and Peer Color customization.
 - [x] Implement Keyboard Synchronization and Machine Info UI.
 - [x] Implement Friendly Name broadcasting and Global Preferences.
 - [x] Implement Tabbed GUI and Automatic Driver Detection.
 - [x] Implement UI Tooltips and interactive Minimap selection.
 - [x] Implement System Tray and Diagnostics Logger.
 - [x] Implement Delta Compression and Dynamic Driver Loading.
 - [x] Implement ComputeFileSHA256 streaming file hash (v0.1.91-alpha).
 - [x] Fix H.264 MFT linker errors (wmcodecdspuuid.lib).
 - [x] H.264 encoder/decoder MFT fully implemented (verified v0.1.92-alpha — MFT init, DXGI surface buffers, CodecAPI low-latency, ProcessInput/Output).
 - [x] Consolidated CalculateHash to use ComputeFileSHA256 (v0.1.92-alpha).
 - [x] IMFMediaSource webcam capture enumerators fully implemented (MFEnumDeviceSources, friendly name + symbolic link extraction).
 - [x] ~~Integrate real libwebrtc (replace mock stubs)~~ — RESOLVED v0.1.95-alpha as a phantom: webrtc_mock.hpp was 100% unused (0 refs); archived to archive/dead-scaffolding/. NetMux uses a self-contained pipeline (H.264 MFT + SDP/ICE + spatial audio + UDP/TCP transport) instead of Google's ~200MB libwebrtc binary.
- [x] Refactor UI and Network stacks for robust connection handling.
- [x] Implement Resolution-Aware Scaling and DPI metadata broadcasting.
- [x] Establish architectural skeletons for Media Pipeline (MF/WebRTC).
- [x] Formal binary serialization implemented (PacketSerializer: typed Read/WriteBuffer, 3-slot data multiplexing for UDP, header validation). Protobuf/Flatbuffers optional future upgrade.
- [x] Implement DXGI Desktop Duplication and X11 Frame Capture for Spatial Viewport.
- [x] Implement D3D11-based spatial viewport prototype.
- [x] Implement smooth pan/zoom boundary animations for the Spatial Viewport.
- [x] WebRTC Integration: Setup Native C++ Data & Media pipeline scaffolding and signaling integration.
- [x] Implement WebRTC Media Pipeline scaffolding for synchronized webcam/audio streams.
- [x] Replace Win32 ConfigGUI with Electron-based webview architecture (headless C++ mode with JSON telemetry).
- [x] Consolidate Electron frontend into a single-page unified command dashboard with comprehensive tooltips, persistent config sync, and tray controls.
- [x] Full CLI synchronization in `src/main.cpp` for driver types, peer colors, group info, display names, and 3D spatial mode.
- [x] Clean and modernize cross-platform build and run scripts in `scripts/`.
- [x] Implement interactive screen edge boundary visualizer in SpatialViewport linked to netmux.cfg settings.
- [x] Implement macOS CoreGraphics driver stubs for cross-platform expansion.
- [x] Complete libwebrtc native library integration (using libdatachannel).
- [x] Implement IMFMediaSource enumerators for webcam capture.
- [x] Complete H.264 encoder/decoder implementation.
- [x] Implement peer media stream synchronization for integrated video chat.
- [x] Implement dynamic resolution and DPI-aware coordinate scaling.
- [x] Implement multi-file batch transfer queueing and enhanced drag-and-drop staging.
- [x] Implement directional spatial audio panning linked to peer cursor positions.
- [x] Implement SpatialAnchor 3D node tracking in SpatialViewport.
- [x] Implement group-scoped interaction ownership for isolated collaborative teams.
- [x] Implement multi-monitor virtual display layout mapping in SyncModule.
- [x] Implement Linux uinput virtual hardware mouse emulation in DriverInterface.
- [x] Implement Wayland portal-based input capture session management in WaylandPortalManager.
- [x] Implement 3D spatial raycasting and anchor plane intersection in SpatialViewport.
- [x] Implement configurable screen-switching hotkeys in InputEngine.
- [x] Implement RFC 2104 / RFC 4231 HMAC-SHA256 message integrity verification in AuthModule.
- [x] Implement token-bucket network rate limiter in NetworkManager.

## Recently Completed (v0.1.96 → v0.1.107-alpha)

- [x] Prometheus /metrics telemetry export (TelemetryServer::SetMetricsProvider + /metrics route, 11 metrics with id-labels, shared state with GetTelemetryJSON).
- [x] Bandwidth-adaptive bitrate / AIMD (VideoEncoder::SetBitrate runtime ICodecAPI retune + RecommendBitrate pure congestion control).
- [x] Shared clipboard history (ClipboardHistory: bounded ring, case-insensitive search, dedup bump-to-recent, thread-safe).
- [x] Session recording & replay (SessionRecorder: packet-level record/replay with faithful timing, binary save/load with corruption rejection).
- [x] Remote command palette (CommandPalette: fuzzy subsequence search, scored ranking, dispatch registry).
- [x] Custom cursor skinning (CursorTheme value object: validated color/scale/bitmap-path, scale clamping with non-finite fallback).
- [x] Multi-user whiteboard (Whiteboard: stroke-based collaborative drawing, per-peer concurrency, operation-stack undo/redo, hit-test, sync-ready export/ingest).
- [x] File drag-and-drop complete (DragDropSession gesture state machine + DragDropTransfer glue -> FileTransferEngine::StartBatchTransfer).
- [x] Auto-update pure core (DeltaPatcher + UpdateManifest + UpdatePlanner) with end-to-end integration test.
- [x] TEST INTEGRITY FIX: neutralized NDEBUG so all assertions are enforced in Release builds; this exposed and let me fix 3 real bugs the dead asserts hid (nonexistent CommandPalette::Empty; two tests asserting impossible nullptr-encode behavior).
- [x] SyncModule dead-code cleanup (removed computed-but-discarded DPI/scale factors in ScalePeerCoordinates + UpdatePeerPositions).
- [x] Repository sanitization: recovered untracked Whiteboard source files into version control; reconciled all feature branches (all fully merged or redundant — nothing to merge).

## Next Steps (remaining real gaps)

- [x] Auto-update feed generation: UpdateFeedBuilder produces the versioned manifest + downloadable delta/full artifacts from old+new build contents (pure, testable, 15/15 round-trip build-feed -> plan -> install). Full arc DeltaPatcher -> UpdateManifest -> UpdatePlanner -> UpdateInstaller -> UpdateFeedBuilder is now complete. REMAINING (external): host the generated artifacts at a real URL + wire the downloader to fetch them.
- [x] Windows Service Mode: run as a background service (SCM integration) with tray management + auto-start. (DONE: WindowsService module — Install/Uninstall/Start/Stop/Status + RunAsService hosting the framework loop as an auto-start own-process service; main.cpp dispatches install|uninstall|start|stop|status|run|console CLI verbs. Actual install/start needs admin on a target machine.)
- [x] Voice Overlay core: AudioRingBuffer (bounded capture buffer, overwrite-oldest + drop telemetry) + VoiceOverlay (cursor->focus-region voice binding, speaking set, stream state) — pure/testable, 22/22. Distinct from the existing continuous spatial audio pan. REMAINING (needs live mic + UI): WASAPI capture adapter feeding the ring buffer + overlay rendering.
- [ ] Interception kernel driver activation: install-interception.exe on target machines (external dependency, needs admin + reboot).
- [x] Wire DragDropSession/DragDropTransfer + Whiteboard + CommandPalette into the live UI/event loop (DONE: all 6 previously-orphaned models now have a live path — CommandPalette as the command registry/dispatcher, DragDropSession/Transfer via DRAGSTART/MOVE/DROP stdin commands to real transfers, Whiteboard via WBPOINT/WBEND/WBCLEAR + WhiteboardStroke network sync).
- [x] Whiteboard draw path in the dashboard (verified live 2026-12-22): minimap Draw-mode drag sends WBPOINT/WBEND, End Stroke button added, clipboard/whiteboard telemetry counts surfaced. Live: strokes 0 -> 1 via stdin roundtrip, /api/status 200 JSON, / 200, /metrics 200, unknown 404, ctest 3/3. Electron smoke still open (optional).
- [ ] Cross-platform: uinput (Linux) and CGEvent (macOS) hardware injection are stubbed; real per-platform drivers remain.

## File audit 2026-12-21 (shell-down) — VERIFIED via source reads
- [x] VISION-to-code gap audit: all pillars + invariants map to files (see ROADMAP audit). No new P0/P1 logic gaps. Reported, not runtime-verified (shell down).
- [ ] BLOCKED (unknown): git/submodule sync, cmake build, ctest, Edge CDP :9222 crawl, Muse.ai sweep — shell sandbox unavailable, no retry attempted.
- [x] Re-verified 2026-12-21 ~23:30 UTC (file tools only): ui single-page + tooltips + bridge + QUIT path intact; Edge CDP fetch 200 OK with Muse tab present (untouched); secrets sweep clean. No code changed; no commits/pushes (checks could not run).

## Live verification 2026-12-22 — VERIFIED via build + backend runs
- [x] Build + ctest 3/3 green, node --check clean, --help version holds (0.1.114-alpha).
- [x] Telemetry routes live via curl: /api/status 200 JSON, / 200, /metrics 200, unknown 404. Stroke roundtrip PASS (strokes 0 -> 1); QUIT teardown logged, no orphan.
- [ ] Open (optional): Electron smoke, Muse.ai multi-model sweep (untouched per standing rule — Robert decides).

## File audit 2026-12-21 loop (shell-down, file-tools only) — REPORTED, not runtime-proven
- [x] VISION gap extraction: 11 pillars + 6 invariants map to present files (SyncModule normalized space, InputEngine PerformWarpClickRestore, groupId isolation, DriverInterface HID, D3D11/SpatialViewport, WebRTCManager H264/SDP/ICE, ClipboardHistory/chunking, Whiteboard/WhiteboardSync, TelemetryServer, DeltaPatcher length-prefix, UpdateInstaller verify-before-commit, QUIT-over-stdin contract). No new P0/P1 logic gaps; no code changed.
- [x] Parity recheck: WBPOINT/WBEND draw path + End Stroke + clipboard/whiteboard counts intact in ui/index.html; GetTelemetryJSON count/capacity comma intact; QUIT path intact; VERSION single-source intact. Secrets sweep clean (0 matches, ~842 files).
- [ ] BLOCKED (unknown, windows_elevated sandbox): git sync, cmake build, ctest, Edge CDP live crawl, Muse.ai sweep, web_fetch probes (approval-gated). No commits/pushes (checks could not run).

## Single-surface UI check 2026-12-21 (file-tools only) — REPORTED
- [x] All 15 buttons map onclick to defined functions (saveActiveConfig/quitApplication/setMode/toggleEngine/sendCmd/clearMinimap/clearLogs) with title tooltips. All inputs carry titles + handlers (updateBoundaryVisual/updatePeerColorFromPicker/updateSelColorFromPicker/setupWhiteboardDraw). No dead controls.
- [x] All sendCmd strings map to framework handlers (RECORD/TRANSFER/DRAGSTART/DRAGMOVE/DRAGCANCEL/WBPOINT/WBEND/WBCLEAR direct; HELP/CLEARHISTORY via palette fallback; unknown prints diagnostic). No silent no-ops. No source edits needed.

## File audit 2026-12-22 (shell-down + Edge read-only) — REPORTED, not runtime-proven
- [x] VISION gap extraction: 11 pillars + 6 invariants map to present files (DriverInterface HID, ViGEm/Interception, D3D11/DXGI, PerformWarpClickRestore, groupId isolation, SyncModule 0..65535, evdev/uinput/X11/CGEvent stubs, ClipboardHistory/FileTransfer/DragDrop, SpatialViewport, WebRTCManager H264/SDP/ICE + VoiceOverlay, TelemetryServer, DeltaPatcher length-prefix, UpdateInstaller verify-before-commit, QUIT-over-stdin contract). No new P0/P1 gaps; no code changed.
- [x] Edge CDP :9222 read-only VERIFIED (200 OK, Muse tab present untouched, nothing posted per standing rule). Telemetry 127.0.0.1:8377 refused (backend not running, cannot start without shell — REPORTED not a defect). Secrets sweep 0 matches (~1431 files, bounded).
- [ ] UNKNOWN/BLOCKED (shell setup_required, no retry): git/submodule sync, cmake build, ctest, live Edge route crawl, telemetry probes, Muse.ai sweep, Electron smoke. No commits/pushes (checks could not run + standing git rule).

## Loop 2026-12-22 /loop 29m (file-tools only) — REPORTED, not runtime-proven
- [x] VISION gap extraction: 11 pillars + 6 invariants re-mapped (DriverInterface HID, ViGEm/Interception, D3D11/DXGI, PerformWarpClickRestore, groupId isolation, SyncModule 0..65535, evdev/uinput/X11/CGEvent stubs, ClipboardHistory/FileTransfer/DragDrop, SpatialViewport, WebRTCManager H264/SDP/ICE + VoiceOverlay, TelemetryServer, DeltaPatcher length-prefix, UpdateInstaller verify-before-commit, QUIT-over-stdin contract). VERSION.md holds 0.1.114-alpha. Single-surface intact (whiteboardDrawMode:678, WBPOINT:1062/1066, valClipboard/valWhiteboard). No new P0/P1 gaps; no code changed.
- [x] Edge CDP :9222 read-only VERIFIED (200 OK via web_fetch, Muse tab Chat — Bobbi id C77D49B4 present untouched, nothing posted per standing rule, no tabs opened/closed). Telemetry 127.0.0.1:8377 refused os 10061 (backend not running, cannot start without shell — REPORTED not a defect). Secrets sweep 0 matches across 2579 files (bounded max_elapsed, partial coverage). No values copied.
- [ ] UNKNOWN/BLOCKED (shell sandbox unavailable windows_elevated setup_required, no retry): git/submodule sync, cmake build, ctest, live Edge route crawl, telemetry probes, Muse.ai sweep, Electron smoke. No commits/pushes (checks could not run + standing git rule).

## Loop 2026-12-22 /loop 29m (workflow-fallback, file-tools only) — REPORTED, no code changed
- [x] Workflow portfolio-loop-29m launched; all 6 children failed generated_child_runtime_error (windows_elevated setup_required). Parent fell back to file tools; HANDOFF already carries the fallback entry.
- [x] VISION gap extraction: 11 pillars + 6 invariants still map to present files; VERSION.md 0.1.114-alpha single-source; ui/index.html single-surface intact (whiteboardDrawMode:678 + WBPOINT:1062/1066 + valClipboard:739 + valWhiteboard:743). No new P0/P1 gaps; no code changed.
- [x] Edge CDP :9222 read-only VERIFIED (200 OK via web_fetch; Chat — Bobbi id C77D49B4 present untouched, nothing posted per standing rule). Telemetry 127.0.0.1:8377 refused os 10061 (backend not running — REPORTED, not a defect). Secrets sweep 0 matches across 2799 files (bounded max_elapsed). No values copied.
- [ ] BLOCKED (shell sandbox unavailable, no retry): git sync, cmake build, ctest, live Edge crawl, Muse.ai sweep, Electron smoke. No commits/pushes (checks could not run + standing git rule).

## Loop 2026-12-22 continued gap/parity sync (file-tools only) — REPORTED, no code changed
- [x] Parity: ui/index.html single-surface intact (End Stroke:676 + whiteboardDrawMode:678 + valClipboard:739 + valWhiteboard:743 + WBPOINT:1062/1066 + WBEND-send:1071 + sendCmd:1130 + telemetry handlers:1255-1261). Seam: GetTelemetryJSON:469 + comma:508-509 + strokes:515 + QUIT:1087-1092 + stopNetMuxGracefully:85/94. No dead controls by reads.
- [x] Edge CDP :9222 VERIFIED read-only (200 OK, Chat — Bobbi untouched, nothing posted). Secrets REPORTED clean (0 matches / 1410 files, bounded). No commits/pushes/deploys/sends.
- [x] Loop 2026-12-22 /loop 29m continued gap/parity sync (file-tools only, REPORTED): GetTelemetryJSON:469 + comma:508-509 + strokes:515 + QUIT:1087-1092 + stopNetMuxGracefully:85/94 re-verified by reads; single-surface Draw:678 + End Stroke:676 + counts:739/743 + WBPOINT:1062/1066 + WBEND:1071 intact. Edge :9222 VERIFIED read-only (Chat — Bobbi untouched). No new P0/P1 gaps; no code changed.
- [x] Loop 2026-12-22 /loop 29m tooltip/parity pass (file-tools only, REPORTED): all buttons/inputs carry title tooltips (473/474/490-491/532-533/671-677/691/709 + config 497-642); setupWhiteboardDraw:1043 + WBPOINT/WBEND intact; Edge :9222 VERIFIED read-only untouched. No dead controls; no code changed.
- [ ] UNKNOWN/BLOCKED: git sync, build, ctest, live crawl, telemetry probe, Muse.ai sweep, Electron smoke (shell setup_required).
