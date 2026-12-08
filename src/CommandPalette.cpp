#include "CommandPalette.hpp"

// Fuzzy-match scoring rubric (ScoreMatch):
//   A query matches a title if the query's characters appear in order
//   (subsequence) in the title, case-insensitive. "No match" scores 0.
//   Scoring favors the *quality* of the match, not just its existence:
//     +12  base for each matched character
//     +8   consecutive-match bonus (match immediately follows previous match)
//     +10  word-boundary bonus (match at title start or after a space)
//     +5   exact-case bonus (query char matches title case) — minor nudge
//   Then a small penalty for title length so a tight match beats a sprawling one
//   at equal character scores. Ties break deterministically at the call site.
//
//   Why subsequence + scoring (vs. plain substring): users type abbreviations
//   ("op" for "Open Panel"), and a substring match would return nothing. Scoring
//   turns a fuzzy hit into a ranked list, which is what a command palette is for.

int CommandPalette::ScoreMatch(const std::string& query, const std::string& title) {
    if (query.empty()) return 0;
    if (title.empty()) return 0;

    std::string q = ToLower(query);
    std::string t = ToLower(title);

    int score = 0;
    size_t ti = 0;
    bool prevMatched = false;
    for (size_t qi = 0; qi < q.size(); ++qi) {
        char qc = q[qi];
        // Find this query char in the remaining title.
        size_t found = t.find(qc, ti);
        if (found == std::string::npos) return 0;  // not a subsequence -> no match

        // Base points for the matched character.
        score += 12;

        // Consecutive-match bonus: this match directly follows the previous one.
        if (prevMatched && found == ti) score += 8;

        // Word-boundary bonus: at start, or preceded by a space in the original.
        if (found == 0 || title[found - 1] == ' ') score += 10;

        // Exact-case nudge (use the original-case chars).
        if (query[qi] == title[found]) score += 5;

        ti = found + 1;
        prevMatched = true;
    }

    // Length penalty: prefer tighter titles at equal char scores (1 pt per extra char,
    // capped so it can't dominate the match quality).
    int lenPenalty = (int)(title.size() - query.size());
    if (lenPenalty > 30) lenPenalty = 30;
    score -= lenPenalty;

    return score;
}

bool CommandPalette::Register(const std::string& id,
                              const std::string& title,
                              const std::string& category,
                              std::function<void()> handler) {
    // Reject empty id / empty handler, and duplicate ids (a silent replace would
    // hide wiring bugs where two modules register the same command id).
    if (id.empty() || !handler) return false;

    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_commands.find(id) != m_commands.end()) return false;

    Command c;
    c.id = id;
    c.title = title;
    c.category = category;
    c.handler = std::move(handler);
    m_commands.emplace(id, std::move(c));
    return true;
}

bool CommandPalette::Unregister(const std::string& id) {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_commands.erase(id) > 0;
}

std::vector<CommandPalette::Result> CommandPalette::Search(const std::string& query, size_t limit) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<Result> results;
    results.reserve(m_commands.size());

    for (const auto& [id, cmd] : m_commands) {
        Result r;
        r.id = id;
        r.title = cmd.title;
        r.category = cmd.category;
        r.score = query.empty() ? 0 : ScoreMatch(query, cmd.title);
        // For a non-empty query, a zero score means no match — skip it.
        if (!query.empty() && r.score <= 0) continue;
        results.push_back(std::move(r));
    }

    // Rank: higher score first; ties break by title then id for determinism.
    std::sort(results.begin(), results.end(),
              [](const Result& a, const Result& b) {
                  if (a.score != b.score) return a.score > b.score;
                  if (a.title != b.title) return a.title < b.title;
                  return a.id < b.id;
              });

    if (limit > 0 && results.size() > limit) results.resize(limit);
    return results;
}

bool CommandPalette::Dispatch(const std::string& id) const {
    std::function<void()> handler;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_commands.find(id);
        if (it == m_commands.end()) return false;
        handler = it->second.handler;
    }
    // Run the handler outside the lock so a handler that itself calls back into
    // the palette (e.g. dispatching a related command) cannot deadlock.
    handler();
    return true;
}

bool CommandPalette::Has(const std::string& id) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_commands.find(id) != m_commands.end();
}

size_t CommandPalette::Size() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_commands.size();
}

void CommandPalette::Clear() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_commands.clear();
}

std::string CommandPalette::ToLower(const std::string& s) {
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}
