#pragma once
#include <string>
#include <vector>
#include <cstdint>

/**
 * DragDropSession - State machine for dragging a file onto a remote peer's cursor.
 *
 * Why: With cursors shared across peers and FileTransferEngine able to move bytes, the
 * natural interaction is "drag a file from my machine and drop it on a peer's cursor."
 * That interaction needs a small state machine: a drag starts with one or more file
 * paths, moves through a hover phase (possibly over a peer), and resolves as either a
 * drop (trigger a transfer to that peer) or a cancel. This models that lifecycle as
 * pure state — no rendering, no network, no filesystem — so it is unit-testable in
 * isolation (same shape as ClipboardHistory, CommandPalette, SessionRecorder, Whiteboard,
 * DeltaPatcher). FileTransferEngine owns the actual byte movement once a drop resolves.
 *
 * Design decisions:
 *  - Explicit enum states (Idle -> Dragging -> Hovering -> Dropped/Cancelled) rather than
 *    scattered booleans, so impossible combinations are unrepresentable and transitions
 *    are auditable. This is the same reason SyncModule models selection as structured state.
 *  - A drag carries a list of source paths (multi-file drag). Paths are opaque strings here;
 *    existence/permission checks belong to the filesystem layer that executes the transfer.
 *  - Hover tracks a *target peer id* (0 = none / over empty space). Drop only succeeds when
 *    hovering a real peer AND the drag has at least one file — otherwise the drop is rejected
 *    and the session stays in its prior state (a drop on empty space is not a transfer).
 *  - Coordinates are the cursor's normalized 0..65535 position (SyncModule's shared space),
 *    so hover targeting works across resolution/DPI mixes without extra scaling here.
 *  - Pure and transport-agnostic: the caller supplies peer ids/coordinates; this only decides
 *    valid transitions and exposes what the transport layer should do next (which peer to
 *    send which files to).
 */
class DragDropSession {
public:
    enum class State {
        Idle,       // no drag in progress
        Dragging,   // drag started, cursor moving, not over a valid target
        Hovering,   // dragging and over a specific peer's drop target
        Dropped,    // resolved: transfer to TargetPeerId() should begin
        Cancelled,  // resolved: drag aborted, no transfer
    };

    struct FileItem {
        std::string sourcePath;
        uint64_t sizeBytes = 0;   // informational (for progress/UI); 0 = unknown
    };

    DragDropSession() = default;

    // --- Transitions ---
    // Begins a drag with one or more files. Returns false (state unchanged) if no
    // files, an empty path, or a drag is already active.
    bool BeginDrag(const std::vector<FileItem>& files);
    // Moves the cursor during a drag. targetPeerId 0 = over empty space (Dragging);
    // non-zero = over that peer (Hovering). No-op outside an active drag.
    void Move(int normX, int normY, unsigned long long targetPeerId);
    // Resolves the drag as a drop. Succeeds only while Hovering a real peer with at
    // least one file; sets Dropped and records the target. Otherwise returns false.
    bool Drop();
    // Aborts the drag (from any active state). Returns false if already Idle/Resolved.
    bool Cancel();
    // Clears a resolved (Dropped/Cancelled) session back to Idle for reuse.
    void Reset();

    // --- Queries ---
    State CurrentState() const { return m_state; }
    bool IsActive() const { return m_state == State::Dragging || m_state == State::Hovering; }
    unsigned long long TargetPeerId() const { return m_targetPeerId; }
    const std::vector<FileItem>& Files() const { return m_files; }
    size_t FileCount() const { return m_files.size(); }
    int CursorX() const { return m_x; }
    int CursorY() const { return m_y; }

private:
    State m_state = State::Idle;
    std::vector<FileItem> m_files;
    unsigned long long m_targetPeerId = 0;
    int m_x = 0;
    int m_y = 0;
};
