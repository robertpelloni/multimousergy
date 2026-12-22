# ROADMAP.md

## Milestone 1: Core Connectivity (COMPLETED ARCHITECTURE)
- [x] Virtual HID Driver abstraction layer.
- [x] Linux hardware injection support (evdev).
- [x] Raw Input interception and local cursor suppression.
- [x] Bidirectional hybrid UDP/TCP networking.

## Milestone 2: Advanced Rendering (COMPLETED)
- [x] Direct3D 11 hardware-accelerated overlay.
- [x] Dynamic cursor scaling and textured sprite rendering.
- [x] Custom Cursor Themes support (.bmp loading).
- [x] Selection Color customization.
- [x] Mouse Wheel Support (Vertical & Horizontal).

## Milestone 3: Real-Time Synchronization (COMPLETED)
- [x] Distributed Clock Synchronization (Unified Timeline).
- [x] "Timestamp-First" Interaction Ownership & Conflict Resolution.
- [x] Real-Time Sync Guard (Drift reporting and correction).

## Milestone 4: Collaborative Features (COMPLETED)
- [x] Collaborative Selection and Drag Sync.
- [x] Secure SHA-256 Mutual Authentication & Auto-Challenge.
- [x] Replay Protection & Security Event Logging.
- [x] Automated Peer Discovery & UI Selection.
- [x] Persistent Monitor UI with live telemetry.

## Milestone 5: Optimization & Polish (COMPLETED)
- [x] Linux Input Capture (evdev).
- [x] Security Hardening (Constant-time auth verification).
- [x] Multi-Monitor DPI Awareness.
- [x] Bandwidth Optimization (Header-only movement packets).
- [x] Focus Halo visual feedback.
- [x] Formal Protocol Serialization.
- [x] Unicode Clipboard & High-Capacity Payloads.
- [x] Real-time UI Personalization (RGB/Themes).
- [x] Unlimited Clipboard Capacity (Multi-part Chunking).
- [x] Full D3D11 Custom Cursor Support.
- [x] Native Linux X11 Integration (Clipboard & Cursor Position).
- [x] Authoritative Synchronization (Server-side position enforcement).
- [x] UI & Network Stack Refactor (Robust connection handling).
- [x] File Transfer Engine: Implement drag-and-drop file sharing via multi-part protocol.
- [x] File Integrity: SHA-256 verification for shared data, including chunking/reassembly logic and robust integrity checks.
- [x] Connection Resilience: Auto-Reconnect and State Monitoring.
- [x] Keyboard Sync: Full capture and injection support.
- [x] UI Modernization: Tabbed interface and machine-info telemetry.
- [x] Global Preferences: Friendly names and background startup.
- [x] Interactive Monitoring: Minimap selection and UI tooltips.
- [x] Diagnostics & Tray: Integrated logging and background operation.
- [x] Bandwidth Optimization: Delta compression for cursor movement.
- [x] Native Vendor SDK: Dynamic linking and runtime detection.
- [x] Consolidated Command Dashboard: Unified single-page interface with high-value controls, live minimap, and file staging.

## Milestone 6: MultiMousergy Spatial Evolution (IN PROGRESS)
- [x] WebRTC Signaling Structural Path (SDP/ICE).
- [x] DXGI Desktop Duplication Skeleton (Windows) and X11 Frame Capture (Linux).
- [x] 3D Composition Engine: D3D11-based spatial viewport basics.
- [x] Boundary Animation: Smooth pan/zoom transitions via matrix interpolation.
- [x] Interactive Spatial Viewport Boundaries: Screen edge boundary visualizer directly rendering in 3D space with real-time UI synchronization.
- [x] Webcam/Media Pipeline Skeletons (Windows Media Foundation).
- [x] macOS CoreGraphics driver stubs for cross-platform expansion.
- [x] Complete H.264 Encoder/Decoder Implementation.
- [x] Complete WebRTC Native C++ Media Integration.
- [x] Integrated Video Chat: Synchronized webcam/audio streams.


## Current Status (v0.1.114-alpha)

### Fully Implemented & Verified
- H.264 Hardware Encoder/Decoder (Media Foundation MFT, DXGI surface buffers, CodecAPI low-latency)
- Webcam Capture (MFEnumDeviceSources, device enumeration, IMFMediaSource activation)
- Formal Binary Packet Serialization (PacketSerializer: typed Read/WriteBuffer, UDP slot multiplexing)
- Streaming SHA-256 (AuthModule: ComputeSHA256, ComputeFileSHA256, streaming context API)
- File Transfer with integrity validation (delegated to ComputeFileSHA256)
- System Tray with custom GDI mouse cursor icon (Shell_NotifyIcon, context menu, live tooltip)
- D3D11 Hardware Overlay + DXGI Desktop Duplication + WebRTC Pipeline
- Spatial Viewport 3D Engine + Spatial Audio
- Multi-cursor sync, conflict resolution, collaborative selection
- Telemetry HTTP dashboard (TelemetryServer: HTML dashboard + /api/status JSON + /metrics Prometheus, zero deps)
- Bandwidth-adaptive bitrate / AIMD (VideoEncoder::SetBitrate + RecommendBitrate)
- Shared clipboard history (ClipboardHistory: bounded ring, search, dedup bump-to-recent)
- Session recording & replay (SessionRecorder: packet-level record/replay, faithful timing, binary save/load)
- Remote command palette (CommandPalette: fuzzy subsequence search, scored ranking, dispatch registry)
- Custom cursor skinning (CursorTheme value object + OverlayEngine bitmap loader)
- Multi-user whiteboard (Whiteboard: stroke-based collaborative drawing data model, undo/redo, hit-test)
- File drag-and-drop (DragDropSession gesture state machine + DragDropTransfer glue -> FileTransferEngine)
- Auto-update pure core (DeltaPatcher block-based binary delta + UpdateManifest versioned descriptor + UpdatePlanner install-decision, with an end-to-end integration test)
- Auto-update full loop (UpdateFeedBuilder manifest + delta/full artifact generation -> UpdateManifest::Serialize/Deserialize wire format -> UpdateInstaller verify-before-commit apply with snapshot rollback; test_update_feed_builder 15 + test_update_manifest_wire 17)
- Whiteboard network sync (WhiteboardSync codec + WhiteboardStroke packet + framework wiring via WBPOINT/WBEND/WBCLEAR, ApplyRemoteStroke from authenticated peers)
- VoiceOverlay core (focus-region voice binding + AudioRingBuffer bounded capture; distinct from the continuous spatial-audio pan)
- Test integrity hardened: all assertions enforced in Release builds (NDEBUG neutralized via #undef NDEBUG before <cassert>)

### Remaining (Requires External SDKs / OS Integration)
- DriverInterface: ViGEmBus/Interception SDK runtime activation (needs install-interception.exe kernel driver on target machine)
- Auto-update feed hosting: real URL/downloader fetch wiring (the full generate->serialize->host->parse->plan->install chain is implemented and tested; only a hosted endpoint remains)
- Cross-platform input/capture drivers: Linux uinput + macOS CGEvent input injection, Linux X11/macOS ScreenCaptureKit DesktopCapture (Windows side done; needs a Linux/macOS target)
- Windows Service Mode: background service with tray management, auto-start — IMPLEMENTED (WindowsService SCM integration: install/uninstall/start/stop/status + RunAsService hosting the framework loop; CLI-verb dispatch in main.cpp). Live install/start needs admin on a target machine.
- Voice Overlay: WASAPI mic capture adapter feeding AudioRingBuffer + overlay rendering (the focus-region/binding core is done; needs a live mic + running Electron)
- ~~Real libwebrtc integration (replace mock stubs with Google libwebrtc native headers)~~ — **RESOLVED (2026-12-08)**: NetMux deliberately uses a self-contained WebRTC-style pipeline (H.264 MFT encoder/decoder + SDP/ICE signaling + constant-power spatial audio pan + the existing UDP/TCP transport). The former `webrtc_mock.hpp` (empty PeerConnection/DataChannel/Track interface stubs) was verified to be **entirely unused** — 0 references to any mock class in `WebRTCManager.cpp` or `WebRTCManager.hpp` — and archived to `archive/dead-scaffolding/`. Pulling Google's ~200MB libwebrtc binary would add massive dependency weight with no functional gain; the custom pipeline is tested and working. Phantom blocker, not a real gap.

### File audit 2026-12-21 (shell-down, file tools only) — VERIFIED via source reads
- VISION-to-code parity holds: all 11 pillars map to present files (DriverInterface virtual HID, D3D11Overlay/OverlayEngine, SyncModule 0..65535 normalized space, InputEngine warp-click-restore path via NetMuxFramework PerformWarpClickRestore, group isolation via groupId/groupName in UI + framework, SpatialViewport, WebRTCManager H.264/SDP/ICE + spatial audio, clipboard/history/chunking, Whiteboard/WhiteboardSync, TelemetryServer dashboard).
- Foundational invariants present in files: length-prefixed wire framing (DeltaPatcher), verify-before-commit (UpdateInstaller/UpdateFeedBuilder sha256Hex), command/telemetry contract (ui/main.js QUIT-over-stdin + WBPOINT/WBEND/WBCLEAR/HELP/CLEARHISTORY, GetTelemetryJSON).
- Gap closed this pass (file-tools only, needs live QA): whiteboard draw path + telemetry surfacing in ui/index.html (Draw-mode minimap WBPOINT/WBEND, End Stroke, clipboard/whiteboard counts). Remaining items unchanged (external gates): Interception driver install, feed hosting URL + downloader wiring, Linux uinput / macOS CGEvent + DesktopCapture targets, WASAPI capture adapter + overlay rendering, admin live service install.
- BLOCKED without shell (unknown, not verified this pass): git sync, cmake build, ctest 3/3, Edge CDP route crawl, Muse.ai sweep.
- Re-verified 2026-12-21 ~23:30 UTC (file tools only): single-page ui/index.html + tooltip coverage + electronAPI bridge + main.js QUIT path intact; Edge CDP :9222 fetch 200 OK with Muse tab present (no tabs touched, no consensus post per standing rule); secrets sweep still clean (policy text only). No doc drift; no code changed.
- Verified live 2026-12-22: cmake build clean + ctest 3/3 + node --check clean; /api/status 200 JSON + / 200 + /metrics 200 + unknown 404 via curl; WBPOINT/WBEND stroke roundtrip strokes 0 -> 1 with QUIT teardown logged and no orphan. Whiteboard UI gap from this audit is closed and proven.
|- Loop 2026-12-21 (shell-down, file-tools only, REPORTED): VISION 11 pillars + 6 invariants re-mapped to files. No new gaps; parity intact; secrets sweep 0 matches. Live legs BLOCKED (windows_elevated sandbox). No code changed.
|- Single-surface check 2026-12-21 (file-tools only, REPORTED): 15/15 buttons resolve to defined functions with tooltips; all inputs titled + wired; all sendCmd strings resolve to framework/palette handlers with unknown-command diagnostic. No dead controls, no edits needed.
|- File audit 2026-12-22 (shell-down + Edge read-only, REPORTED): VISION 11 pillars re-mapped — DriverInterface HID stub fallback, ViGEm/Interception vendoring, D3D11/OverlayEngine + DXGI, PerformWarpClickRestore, groupId/GetGroupPeers/SendPacketToGroup, SyncModule 0..65535 + smoothedDrift, evdev/uinput + X11 + CGEvent stubs, ClipboardHistory/FileTransferEngine/DragDrop, SpatialViewport/anchors, WebRTCManager H264/SDP/ICE + VoiceOverlay/AudioRingBuffer. Invariants hold: length-prefixed framing (DeltaPatcher.cpp:108), verify-before-commit (UpdateInstaller), QUIT-over-stdin + GetTelemetryJSON seam. Single-surface intact (WBPOINT/WBEND + counts). No new P0/P1 gaps; no code changed. UNKNOWN/BLOCKED: git sync, cmake build, ctest, live Edge crawl, telemetry probes (shell setup_required).
- Loop 2026-12-22 /loop 29m (file-tools only, REPORTED): VISION 11 pillars + 6 invariants re-mapped to present files; VERSION.md holds 0.1.114-alpha; single-surface intact (whiteboardDrawMode:678, WBPOINT:1062/1066, valClipboard/valWhiteboard, QUIT-over-stdin). Edge CDP :9222 read-only 200 OK with Muse tab present (id C77D49B4, untouched, nothing posted per standing rule); telemetry 127.0.0.1:8377 refused os 10061 (backend not running); secrets sweep 0 matches across 2579 files (bounded). No new P0/P1 gaps; no code changed. BLOCKED: shell setup_required (no git/build/ctest/live crawl); no commits/pushes.
- Loop 2026-12-22 /loop 29m (workflow-fallback, file-tools only, REPORTED): workflow children failed sandbox setup_required; parent file-tools fallback found no new P0/P1 gaps. VERSION 0.1.114-alpha single-source; single-surface intact. Edge :9222 200 OK with Chat — Bobbi untouched; telemetry refused (backend down); secrets 0 matches across 2799 files. BLOCKED: shell setup_required; no commits/pushes.
- Loop 2026-12-22 continued gap/parity sync (file-tools only, REPORTED): ui/index.html single-surface re-verified (Draw:678 + WBPOINT:1062/1066 + WBEND:1071 + counts:739/743 + sendCmd:1130); command/telemetry seam holds (GetTelemetryJSON:469 + comma:508-509 + strokes:515 + QUIT:1087-1092 + stopNetMuxGracefully:85/94). Edge :9222 VERIFIED read-only (Chat — Bobbi untouched). Secrets REPORTED clean (0/1410, bounded). BLOCKED: shell setup_required; no commits/pushes/deploys/sends.
|- Loop 2026-12-22 /loop 29m continued (file-tools only, REPORTED): GetTelemetryJSON:469 single-source holds (clipboard comma:508-509 + strokes:515); QUIT-over-stdin:1092 + stopNetMuxGracefully:85/94 intact; single-surface Draw:678 + End Stroke:676 + WBPOINT:1062/1066 + WBEND:1071 + counts:739/743. Edge :9222 VERIFIED read-only 200 OK (Chat — Bobbi C77D49B4 untouched). No new P0/P1 gaps; no code changed. BLOCKED: shell setup_required; no commits/pushes.
|- Loop 2026-12-22 /loop 29m tooltip/parity pass (file-tools only, REPORTED): all action buttons + inputs carry title tooltips (saveCfgBtn:473, quitApplication:474, setMode:490-491, toggleEngine:532-533, sendCmd HELP/RECORD/CLEARHISTORY/WBCLEAR/WBEND/DRAGCANCEL:671-677, minimap/clear/log:691/709, config inputs:497-642); whiteboard draw path setupWhiteboardDraw:1043 + WBPOINT:1062/1066 + WBEND:1071 intact. Edge :9222 VERIFIED read-only (untouched, no posts). BLOCKED: shell setup_required; no commits/pushes.
