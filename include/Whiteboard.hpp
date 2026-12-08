#pragma once
#include <vector>
#include <cstdint>

/**
 * Whiteboard - Collaborative stroke-based drawing layer over the network cursor.
 *
 * Why: With multiple cursors already shared across peers, the natural next step is
 * letting those cursors *draw* together — annotation, sketching, marking up a shared
 * view. This is the data model only: it stores strokes (each a colored polyline) and
 * exposes a small, sync-ready event stream so a transport can broadcast edits to peers
 * and merge remote edits locally. It deliberately has no rendering and no network code
 * (same transport-agnostic / unit-testable shape as ClipboardHistory, CommandPalette,
 * SessionRecorder, CursorTheme).
 *
 * Design decisions:
 *  - A stroke is a polyline of points + a color + a stroke width. Modeling a stroke as
 *    a whole (rather than free-floating points) makes undo, delete, and hit-test clean,
 *    and matches how every drawing tool stores ink.
 *  - Coordinates are stored as float logical pixels in the shared virtual-screen space
 *    that SyncModule already normalizes against, so a stroke drawn on one peer lands in
 *    the same relative place on another regardless of resolution/DPI.
 *  - Undo/redo is a bounded stack of *operations* (stroke ids), not whole-canvas
 *    snapshots, so memory stays flat regardless of canvas complexity.
 *  - `ExportEvents()` returns a flat, deterministic list of the edits applied so far,
 *    suitable for replay on a joining peer (order = insertion order). `ApplyRemote*`
 *    methods ingest a peer's edits without needing to know about this class's internals.
 *  - Thread safety is left to the caller (one owner thread), consistent with the other
 *    pure data models here; the network layer serializes access.
 */
class Whiteboard {
public:
    struct Point {
        float x = 0.0f;
        float y = 0.0f;
    };

    struct StrokeStyle {
        unsigned char r = 0;
        unsigned char g = 0;
        unsigned char b = 0;
        float width = 2.0f;
    };

    struct Stroke {
        uint64_t id = 0;
        uint64_t authorPeerId = 0;
        StrokeStyle style;
        std::vector<Point> points;
    };

    // --- Drawing API ---
    // Begins a new stroke authored by `peerId`; returns its id (0 on invalid style).
    uint64_t BeginStroke(uint64_t peerId, const StrokeStyle& style);
    // Appends a point to the stroke the given peer is currently drawing. No-op if that
    // peer has no open stroke. Returns false when nothing was appended.
    bool AddPoint(uint64_t peerId, float x, float y);
    // Ends the peer's open stroke. Returns its id, or 0 if none was open.
    uint64_t EndStroke(uint64_t peerId);

    // --- Editing API ---
    // Removes a stroke by id (marks it undone). Returns false if not present/visible.
    bool RemoveStroke(uint64_t id);
    // Re-inserts the most recently removed stroke. Returns false when redo is empty.
    bool RedoStroke();

    // --- Queries ---
    size_t StrokeCount() const { return m_strokes.size(); }
    bool HasOpenStroke(uint64_t peerId) const;
    const Stroke* GetStroke(uint64_t id) const;
    const std::vector<Stroke>& Strokes() const { return m_strokes; }
    void Clear();

    // True if any point of any visible stroke lies within `tolerance` of (x, y).
    bool HitTest(float x, float y, float tolerance) const;

    // --- Sync API ---
    // Deterministic ordered snapshot of live strokes for replay to a joining peer.
    std::vector<Stroke> ExportStrokes() const;
    // Ingests a stroke from a remote peer (adds it verbatim). Returns its id.
    uint64_t ApplyRemoteStroke(const Stroke& stroke);

private:
    struct OpenStroke {
        uint64_t id;
        uint64_t peerId;
        StrokeStyle style;
        std::vector<Point> points;
    };

    uint64_t m_nextId = 1;
    std::vector<Stroke> m_strokes;              // visible strokes, insertion order
    std::vector<OpenStroke> m_open;             // in-progress strokes, keyed by peer
    std::vector<uint64_t> m_removedIds;         // redo stack (most recent last)
    std::vector<Stroke> m_removedStrokes;       // parallel payload for redo

    int FindOpenIndex(uint64_t peerId) const;
    int FindStrokeIndex(uint64_t id) const;
    static bool StyleValid(const StrokeStyle& s);
};
