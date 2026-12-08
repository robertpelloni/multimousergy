#include "ClipboardHistory.hpp"

// Note: the header keeps the deque ordered oldest->newest (front=oldest,
// back=newest). All "most-recent first" outputs are produced by walking the
// deque in reverse at the edge, so the invariant stays simple and eviction at
// the front stays O(1).

ClipboardHistory::ClipboardHistory(size_t capacity)
    : m_capacity(capacity == 0 ? 1 : capacity), m_nextId(1) {
    // Guard against a zero capacity: a 0-size ring would silently drop every
    // entry and make Push look like it failed. Clamp to 1 so behavior is defined.
}

unsigned long long ClipboardHistory::Push(const std::string& text) {
    // An empty copy is not a useful history entry; ignore it and return 0 so
    // callers can distinguish "nothing stored" from a real id (ids start at 1).
    if (text.empty()) return 0;

    std::lock_guard<std::mutex> lock(m_mutex);

    // Dedup: if this exact text is already present, move it to most-recent and
    // bump its id to the newest, rather than inserting a duplicate. This keeps
    // the ring useful and matches standard clipboard-manager behavior.
    for (auto it = m_ring.begin(); it != m_ring.end(); ++it) {
        if (it->text == text) {
            Entry moved = *it;
            m_ring.erase(it);
            moved.id = m_nextId++;
            m_ring.push_back(moved);
            return moved.id;
        }
    }

    // Evict oldest if at capacity before inserting.
    if (m_ring.size() >= m_capacity) {
        m_ring.pop_front();
    }

    Entry e;
    e.id = m_nextId++;
    e.text = text;
    m_ring.push_back(e);
    return e.id;
}

std::vector<ClipboardHistory::Entry> ClipboardHistory::GetRecent(size_t limit) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<Entry> out;
    // Walk newest->oldest.
    for (auto it = m_ring.rbegin(); it != m_ring.rend(); ++it) {
        out.push_back(*it);
        if (limit > 0 && out.size() >= limit) break;
    }
    return out;
}

std::vector<ClipboardHistory::Entry> ClipboardHistory::Search(const std::string& query, size_t limit) const {
    std::string q = ToLower(query);
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<Entry> out;
    // Walk newest->oldest so results are most-recent first.
    for (auto it = m_ring.rbegin(); it != m_ring.rend(); ++it) {
        if (q.empty() || ToLower(it->text).find(q) != std::string::npos) {
            out.push_back(*it);
            if (limit > 0 && out.size() >= limit) break;
        }
    }
    return out;
}

std::string ClipboardHistory::GetById(unsigned long long id) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (const auto& e : m_ring) {
        if (e.id == id) return e.text;
    }
    return "";
}

bool ClipboardHistory::Remove(unsigned long long id) {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto it = m_ring.begin(); it != m_ring.end(); ++it) {
        if (it->id == id) {
            m_ring.erase(it);
            return true;
        }
    }
    return false;
}

void ClipboardHistory::Clear() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_ring.clear();
}

void ClipboardHistory::ClearPeerEntries(unsigned long long peerId) {
    // Currently entries are not tagged with an origin peer in the ring (the
    // transport layer owns peer attribution). This is a deliberate seam: when
    // entries gain a peerId field during network-sync work, filter here by
    // peerId instead of clearing everything. Until then, a peer disconnect that
    // wants its snippets gone is best served by a full clear, so we do exactly
    // that rather than silently no-op'ing (which would leak another peer's data).
    (void)peerId;
    Clear();
}

size_t ClipboardHistory::Size() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_ring.size();
}

std::string ClipboardHistory::ToLower(const std::string& s) {
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}
