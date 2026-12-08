#include "Whiteboard.hpp"
#include <cmath>

bool Whiteboard::StyleValid(const StrokeStyle& s) {
    // A stroke width of zero or less is invisible and would divide-by-zero in a
    // renderer; treat it as invalid rather than storing unusable ink. NaN/inf
    // widths are also rejected (they poison hit-testing distance math).
    if (!(s.width > 0.0f) || !std::isfinite(s.width)) {
        return false;
    }
    return true;
}

int Whiteboard::FindOpenIndex(uint64_t peerId) const {
    for (size_t i = 0; i < m_open.size(); ++i) {
        if (m_open[i].peerId == peerId) {
            return (int)i;
        }
    }
    return -1;
}

int Whiteboard::FindStrokeIndex(uint64_t id) const {
    for (size_t i = 0; i < m_strokes.size(); ++i) {
        if (m_strokes[i].id == id) {
            return (int)i;
        }
    }
    return -1;
}

uint64_t Whiteboard::BeginStroke(uint64_t peerId, const StrokeStyle& style) {
    if (!StyleValid(style)) {
        return 0;
    }
    // If this peer somehow still has an open stroke, close it first so we never
    // leak an in-progress stroke that can never be ended.
    int existing = FindOpenIndex(peerId);
    if (existing >= 0) {
        EndStroke(peerId);
    }

    OpenStroke os;
    os.id = m_nextId++;
    os.peerId = peerId;
    os.style = style;
    m_open.push_back(os);
    return os.id;
}

bool Whiteboard::AddPoint(uint64_t peerId, float x, float y) {
    // Reject non-finite coordinates: a NaN point poisons hit-testing and would
    // render a stroke flying off-canvas.
    if (!std::isfinite(x) || !std::isfinite(y)) {
        return false;
    }
    int idx = FindOpenIndex(peerId);
    if (idx < 0) {
        return false;
    }
    Point p;
    p.x = x;
    p.y = y;
    m_open[(size_t)idx].points.push_back(p);
    return true;
}

uint64_t Whiteboard::EndStroke(uint64_t peerId) {
    int idx = FindOpenIndex(peerId);
    if (idx < 0) {
        return 0;
    }
    OpenStroke os = m_open[(size_t)idx];
    m_open.erase(m_open.begin() + idx);

    // A stroke with no points is not ink; don't commit it to the visible list.
    if (os.points.empty()) {
        return os.id;
    }

    Stroke s;
    s.id = os.id;
    s.authorPeerId = os.peerId;
    s.style = os.style;
    s.points = os.points;
    m_strokes.push_back(s);
    return os.id;
}

bool Whiteboard::RemoveStroke(uint64_t id) {
    int idx = FindStrokeIndex(id);
    if (idx < 0) {
        return false;
    }
    m_removedStrokes.push_back(m_strokes[(size_t)idx]);
    m_removedIds.push_back(id);
    m_strokes.erase(m_strokes.begin() + idx);
    return true;
}

bool Whiteboard::RedoStroke() {
    if (m_removedStrokes.empty()) {
        return false;
    }
    Stroke s = m_removedStrokes.back();
    m_removedStrokes.pop_back();
    m_removedIds.pop_back();
    m_strokes.push_back(s);
    return true;
}

bool Whiteboard::HasOpenStroke(uint64_t peerId) const {
    return FindOpenIndex(peerId) >= 0;
}

const Whiteboard::Stroke* Whiteboard::GetStroke(uint64_t id) const {
    int idx = FindStrokeIndex(id);
    return idx >= 0 ? &m_strokes[(size_t)idx] : nullptr;
}

void Whiteboard::Clear() {
    m_strokes.clear();
    m_open.clear();
    m_removedIds.clear();
    m_removedStrokes.clear();
}

bool Whiteboard::HitTest(float x, float y, float tolerance) const {
    if (!std::isfinite(x) || !std::isfinite(y) || tolerance < 0.0f) {
        return false;
    }
    // Squared-distance compare to avoid a sqrt per point.
    const float tol2 = tolerance * tolerance;
    for (const Stroke& s : m_strokes) {
        for (const Point& p : s.points) {
            float dx = p.x - x;
            float dy = p.y - y;
            if (dx * dx + dy * dy <= tol2) {
                return true;
            }
        }
    }
    return false;
}

std::vector<Whiteboard::Stroke> Whiteboard::ExportStrokes() const {
    // m_strokes is already in insertion order, which is the deterministic replay
    // order a joining peer needs. Copy it verbatim.
    return m_strokes;
}

uint64_t Whiteboard::ApplyRemoteStroke(const Stroke& stroke) {
    // Ingest a peer's stroke verbatim. We keep its id if it's fresh, but to avoid
    // collisions with locally-minted ids we always re-mint under our own counter and
    // return the local id so the caller can correlate. Points are validated lightly
    // (drop non-finite) so one bad packet can't corrupt the canvas.
    Stroke copy = stroke;
    std::vector<Point> clean;
    clean.reserve(copy.points.size());
    for (const Point& p : copy.points) {
        if (std::isfinite(p.x) && std::isfinite(p.y)) {
            clean.push_back(p);
        }
    }
    copy.points = clean;
    if (copy.points.empty()) {
        return 0;
    }
    if (!StyleValid(copy.style)) {
        copy.style.width = 2.0f;
    }
    copy.id = m_nextId++;
    m_strokes.push_back(copy);
    return copy.id;
}
