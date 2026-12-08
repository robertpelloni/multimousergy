# IDEAS.md

## Future Enhancements
- **Multi-Platform Support (Priority)**: Refactor core modules into a platform-agnostic library. Implement `uinput` for Linux and `CGEvent` for macOS to provide native hardware injection.
- **Wayland Integration**: Research Portal-based input capture for high-security Linux environments.
- **File Transfer Engine**: Leverage the established chunking protocol to implement transparent drag-and-drop file transfers between machines. — **DELIVERED**: `FileTransferEngine` implements chunked multi-part transfer with SHA-256 integrity validation (`AuthModule::ComputeFileSHA256`), batch queueing, peer targeting, and custom destination dirs. Unit-tested (6 test functions).
- **File Drag-and-Drop**: Transparently move files between PCs via the network cursor. — **DELIVERED (2026-12-08, v0.1.107-alpha)**: `DragDropSession` (drag-a-file-onto-a-peer's-cursor state machine: Idle → Dragging → Hovering → Dropped/Cancelled, multi-file, peer-targeted hover, drop-on-peer-only) + `DragDropTransfer` (glue that turns a resolved drop into a `FileTransferEngine::StartBatchTransfer`, pure routing + execute). Transport-agnostic; `FileTransferEngine` owns byte movement + integrity. Unit-tested (16 + 9 assertions).
- **Custom Cursor Themes**: Allow users to skin the secondary cursors. — **DELIVERED (2026-12-08, v0.1.101-alpha)**: `CursorTheme` value object — validated color/scale/bitmap-path knobs, scale clamping with non-finite fallback, `EffectiveSize` for scaled rendering, `LoadCursorTheme` bitmap loader in `OverlayEngine` (already wired via `AppSettings::cursorThemePath`). Unit-tested (12 assertions).
- **Multi-Monitor Awareness**: Intelligent handling of multi-monitor setups on either side of the network. — **DELIVERED**: `MonitorDescriptor` + `SyncModule::AddLocalMonitor`/`ClearLocalMonitors`/`GetLocalMonitors`; SyncModule maps the full Windows virtual-screen span (`SM_XVIRTUALSCREEN`/`SM_CXVIRTUALSCREEN` family) so cursors cross monitor boundaries correctly, and peer resolution/DPI is tracked via `UpdatePeerResolution`. Unit-tested (`test_multimonitor_layout_mapping`, 13 assertions).
- **Port to Rust**: Rewriting core logic in Rust for memory safety and modern concurrency.
- **Dynamic Resolution Scaling**: Automatic scaling of normalized coordinates based on monitor DPI and peer resolution changes. — **DELIVERED**: normalized 0..65535 coordinates are inherently DPI/resolution-independent (Windows reports logical/DPI-virtualized pixels), so `ScalePeerCoordinates`/`UpdatePeerPositions` map them fractionally into any target bounds — correct across any resolution/DPI mix. Peer resolution + DPI tracked via `UpdatePeerResolution`; velocity handled separately via `peer.vx`/`vy` for motion prediction. Unit-tested (`test_dynamic_resolution_dpi_scaling`).
- **Voice Overlay**: Integrated voice chat bound to cursor focus areas for remote collaboration.
- **VR/AR Extension**: Projecting network cursors into 3D space for spatial computing environments.

## Aggressive Expansion Ideas (2026-12-07)

### Architecture Pivots
- **WebGPU Overlay Backend**: Replace D3D11 with WebGPU for cross-platform GPU-accelerated overlay (Windows/Linux/macOS from single codebase).
- **QUIC Transport**: Replace custom UDP/TCP hybrid with QUIC (msquic) for built-in multiplexing, encryption, and connection migration.
- **eBPF Input Capture (Linux)**: Kernel-level input interception without root, replacing evdev/X11 grab.

### Feature Expansions
- **Shared Clipboard History**: Persistent clipboard ring with search, synced across all peers. — **DELIVERED (2026-12-08, v0.1.98-alpha)**: `ClipboardHistory` class — bounded ring, case-insensitive search, dedup bump-to-recent, monotonic ids, thread-safe. Transport-agnostic with per-peer seam. Unit-tested (15 assertions).
- **Remote Command Palette**: Ctrl+Shift+P style command interface to trigger actions on any connected peer. — **DELIVERED (2026-12-08, v0.1.100-alpha)**: `CommandPalette` class — fuzzy subsequence search, scored deterministic ranking, dispatch registry, thread-safe. Transport-agnostic with remote-dispatch seam. Unit-tested (20 assertions).
- **Session Recording & Replay**: Record cursor movements + interactions for debugging and demo videos. — **DELIVERED (2026-12-08, v0.1.99-alpha)**: `SessionRecorder` class — Packet-level record/replay with faithful timing, binary save/load (corrupt/truncation rejection), bounded-memory option. Unit-tested (15 assertions).
- **Bandwidth Adaptive Codec**: Dynamic H.264 bitrate/scale switching based on network conditions (already have CodecAPI hooks). — **DELIVERED (2026-12-08, v0.1.97-alpha)**: `VideoEncoder::SetBitrate()` (runtime ICodecAPI retune, no restart) + `VideoEncoder::RecommendBitrate()` (pure AIMD congestion control, severity-scaled, NaN-hardened). Unit-tested.
- **Peer-to-Peer Filesystem Mount**: Mount remote peer's directory as local drive via the network cursor tunnel.
- **Multi-User Whiteboard**: Collaborative drawing layer on top of the existing selection/interaction sync. — **DELIVERED (2026-12-08, v0.1.102-alpha)**: `Whiteboard` class — stroke-based collaborative drawing data model (colored polylines, per-peer concurrent BeginStroke/AddPoint/EndStroke, operation-stack undo/redo, squared-distance HitTest, deterministic ExportStrokes for joining-peer replay, ApplyRemoteStroke with non-finite-point rejection). Transport-agnostic, unit-tested (18 assertions).

### Operational

- **Windows Service Mode**: Run as a background Windows service with tray management, auto-start on boot.
- **Web Dashboard**: Browser-based monitoring dashboard (the ui/index.html already has telemetry — expose via local HTTP server). — **DELIVERED (2026-12-08, v0.1.94-alpha)**: `TelemetryServer` class serves an HTML dashboard + `/api/status` JSON + `/metrics` Prometheus at `http://localhost:8377/`, zero external dependencies.
- **Auto-Update**: Delta patching via the existing file transfer chunking protocol. — **DELIVERED (2026-12-08, v0.1.108-alpha)**: full arc — `DeltaPatcher` (block-based binary delta encode/apply, `Serialize`/`Deserialize`) + `UpdateManifest` (SemVer versioned descriptor, file entries with SHA-256, rollback marker) + `UpdatePlanner` (install decisions: delta-vs-full, skip-when-current) + `UpdateInstaller` (execute with verify-before-commit + snapshot rollback). Pairs with `FileTransferEngine` (moves bytes) + `AuthModule` SHA-256. Unit-tested (14 + 19 + 11 + 12 assertions) + an end-to-end integration test. Remaining: a versioned update feed (server-side manifest hosting) + wiring to a real download source.
- **Telemetry Export**: Prometheus/OpenTelemetry metrics endpoint for the perf logs already being generated. — **DELIVERED (2026-12-08, v0.1.96-alpha)**: `GET /metrics` on the TelemetryServer serves Prometheus text exposition (v0.0.4) via `GetPrometheusMetrics()`, wired through `SetMetricsProvider`. Includes peer/transfer gauges + counters with id labels.
