# VISION.md: MultiMousergy

## Project Goal
MultiMousergy (formerly NetMux) is a collaborative spatial desktop environment that merges multi-cursor multiplexing with real-time video chat and seamless display-border transitions.
Unlike traditional KM sharing tools (Synergy, Mouse Without Borders) that hijack the remote cursor,
NetMux provides true cursor isolation by presenting remote inputs as independent virtual hardware devices.

## Core Pillars
1. **True Independence**: Remote users do not lose control of their cursor when a network mouse enters their screen.
2. **Hardware-Level Injection**: Bypassing high-level OS limitations by using virtual HID drivers (ViGEmBus/Interception).
3. **Seamless Experience**: Zero-latency feel for remote cursor movement and clicks.
4. **Multiplexing**: Intelligent warp-click-restore logic to maintain window focus and interaction without stealing local cursor context.
5. **Secure Isolation (Grouping)**: Intelligent cursor grouping to allow multiple independent teams or workspaces to coexist on the same network without cross-interaction.
6. **Hardware-Accelerated Rendering**: Direct3D 11 backend for ultra-low latency cursor overlays, ensuring visual feedback matches the 1000Hz+ polling rates of modern gaming mice.
7. **Unified Clock Synchronization**: Distributed clock coordination to resolve race conditions and interaction order across multiple networked machines.
8. **Multi-Platform Foundation**: A unified distributed input framework capable of bridging Windows, Linux, and macOS environments.
9. **High-Capacity Collaboration**: Unlimited data sharing (clipboard, files) via intelligent protocol chunking and reassembly.
10. **Spatial Workspace Viewport**: A 3D-composited desktop space that zooms and pans between peers, creating a unified physical-virtual workspace.
11. **Integrated Media Streams**: Real-time WebRTC-powered video and audio tracks synchronized with cursor focus and spatial position.

## Core Foundational Concepts

These are the load-bearing ideas the implementation is built on — they define *how* the pillars
are realized and are the invariants new code must preserve.

- **True cursor isolation via virtual HID, not pointer warping.** The remote cursor is an
  independent virtual input device (ViGEmBus / Interception), so it coexists with the local
  pointer instead of hijacking it. This is the single most important differentiator and the
  reason the driver layer exists at all.
- **Normalized shared coordinate space.** All peers map into one 0..65535 normalized space
  (SyncModule), so cursors, whiteboard ink, drag targets, and voice focus regions land
  consistently across any resolution/DPI mix. Position is fractionally mapped; velocity is
  tracked separately for motion prediction.
- **Pure, transport-agnostic cores.** Every substantive feature (clipboard, whiteboard,
  drag-drop, command palette, voice, auto-update) is a pure in-memory model with no OS/network/
  disk dependency, wrapped by a thin adapter. This makes ~60+ tests possible without hardware
  and keeps security-critical logic (delta apply, verify-before-commit, hostile-byte decode)
  testable in isolation.
- **Verify-before-commit, all-or-nothing.** The auto-update engine resolves every file, checks
  its SHA-256 against the plan, and rolls back the whole batch on any mismatch — an aborted
  update is never a half-written tree. Safety over speed for anything that mutates state.
- **Length-prefixed, bounds-checked wire formats.** Anything parsed from the network or a feed
  (`DeltaPatcher`, `WhiteboardSync`, `UpdateManifest`, `PacketSerializer`) uses deterministic
  length-prefixed encoding with strict bounds checks, because that data is hostile input.
- **Command/telemetry contract as the UI seam.** The Electron dashboard drives the C++ core over
  a one-command-per-line stdin pipe and reads JSON telemetry from stdout; the contract is
  documented so frontend and backend evolve independently.

## User-Satisfaction Design

What "good" means for the people using NetMux — the experience the pillars are in service of.

- **Zero-steal collaboration.** A remote collaborator's cursor and clicks never take over the
  host's machine. The host stays in control; the remote input is additive, not displacing.
- **Feels local.** Movement and clicks must feel instantaneous — the D3D11 overlay and delta-
  compressed state are in service of the 1000Hz-polling, zero-latency feel. Any jitter or lag is
  a defect, not a limitation.
- **Safe to run unattended.** Auto-start service mode, verify-before-commit updates with
  rollback, and graceful driver fallback (stub when a driver is absent) mean the tool can be left
  running without risk of a broken half-state.
- **Discoverable, not cryptic.** Every capability is reachable from a labeled UI control or a
  documented command (the command palette + IPC reference), with tooltips explaining what it
  does. No hidden state, no silent no-ops — unknown commands report themselves.
- **Non-destructive by default.** File transfers are integrity-checked (SHA-256), updates are
  atomic, and session recording is bounded-memory. The system never leaves the user worse off
  than before an action.
- **Degrades gracefully.** Missing drivers, dropped peers, corrupt feed data, and malformed
  packets all fail safe (fallback stub, clean rejection, rollback) rather than crash or corrupt.
- **Scales to teams, not just pairs.** Grouping/tenant isolation and high-capacity chunked
  sharing mean multiple independent teams can share a network without cross-interference.

## Current State & Trajectory

As of **v0.1.113-alpha**, the collaborative core is complete and wired live: multi-cursor
multiplexing, clipboard + history, file transfer + drag-drop, collaborative whiteboard with
network stroke sync, command palette, session recording, voice-overlay focus model, Windows
Service Mode, and a full auto-update engine (delta patching + verify-before-commit + feed
generation + wire format). The remaining roadmap items are platform/driver/infrastructure gates:
Interception driver deployment, cross-platform Linux/macOS drivers, WASAPI mic capture + overlay
rendering, and hosting the auto-update feed. See `ROADMAP.md` / `TODO.md` for the live plan and
`MEMORY.md` / `HANDOFF.md` for the architectural invariants successor work must preserve.
