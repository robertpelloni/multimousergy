#pragma once
#include <string>
#include <vector>
#include <deque>
#include <mutex>
#include <algorithm>
#include <cctype>

/**
 * ClipboardHistory - Persistent clipboard ring buffer with search.
 *
 * Why: A shared clipboard that only holds the *current* value loses everything
 * the moment a new copy happens. In a multi-peer session users copy many snippets
 * (coordinates, IDs, code, chat text) and need to retrieve an earlier one without
 * re-copying. This keeps a bounded ring of recent entries, searchable by
 * substring, and syncable across peers.
 *
 * Design decisions:
 *  - Bounded ring (oldest evicted at capacity) so memory stays predictable even
 *    in long-running sessions. Capacity is configurable; default 50 entries.
 *  - Case-insensitive substring search: users rarely remember exact casing of a
 *    snippet, and case-sensitive search is the most common source of "it's not
 *    there" frustration.
 *  - Entries are stored with a monotonically increasing sequence id so callers
 *    (UI lists, network sync) have a stable handle that survives eviction of
 *    other entries. Newest entry has the highest id.
 *  - Deduplication: re-copying the same text bumps the existing entry to the top
 *    (most-recent) rather than inserting a duplicate. This matches how every
 *    clipboard manager behaves and keeps the ring useful.
 *  - Thread safety: clipboard events arrive from the OS hook thread while search
 *    / retrieval happen on the UI/network thread, so all state is mutex-guarded.
 *
 * Sync model: the ring is a local view; peers exchange entries out-of-band via
 * the existing clipboard relay. This class is deliberately transport-agnostic so
 * it can be unit-tested without a network.
 */
class ClipboardHistory {
public:
    // A single clipboard entry. `id` is stable and monotonic within this ring.
    struct Entry {
        unsigned long long id;
        std::string text;
    };

    // capacity = maximum entries retained (oldest evicted beyond this).
    explicit ClipboardHistory(size_t capacity = 50);

    // Push a newly copied value. If the same text already exists it is moved to
    // most-recent (and its id bumped) rather than duplicated. Empty text is
    // ignored (an empty clipboard copy is not a useful history entry).
    // Returns the id of the stored/moved entry, or 0 if ignored.
    unsigned long long Push(const std::string& text);

    // Most-recent first. At most `limit` entries returned (0 = all).
    std::vector<Entry> GetRecent(size_t limit = 0) const;

    // Case-insensitive substring search over the ring. Most-recent first.
    // At most `limit` entries returned (0 = all).
    std::vector<Entry> Search(const std::string& query, size_t limit = 0) const;

    // Retrieve a single entry by id. Returns empty string if not found.
    std::string GetById(unsigned long long id) const;

    // Remove a single entry by id (for user "delete" actions). Returns true if removed.
    bool Remove(unsigned long long id);

    // Clear the entire ring.
    void Clear();

    // Remove all entries (e.g. when a peer disconnects and its shared snippets
    // should no longer be offered). Kept separate from Clear for clarity of intent.
    void ClearPeerEntries(unsigned long long peerId);

    size_t Size() const;
    size_t Capacity() const { return m_capacity; }
    bool Empty() const { return Size() == 0; }

private:
    // Normalize to lowercase for case-insensitive compare.
    static std::string ToLower(const std::string& s);

    mutable std::mutex m_mutex;
    std::deque<Entry> m_ring;      // front = oldest, back = newest
    size_t m_capacity;
    unsigned long long m_nextId;   // monotonically increasing entry id
};
