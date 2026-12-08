#pragma once
#include <string>
#include <vector>
#include <functional>
#include <map>
#include <mutex>
#include <algorithm>
#include <cctype>

/**
 * CommandPalette - Registry of named commands with fuzzy search and dispatch.
 *
 * Why: In a multi-cursor session, users need to trigger actions quickly — on the
 * local machine or on a specific remote peer — without hunting through menus. A
 * Ctrl+Shift+P style palette (familiar from VS Code / Raycast) with fuzzy search
 * over a command registry is the fastest interaction. This class is the registry
 * + search + dispatch core; keybinding and UI rendering are separate concerns.
 *
 * Design decisions:
 *  - Commands carry an id, human title, category (for grouping in the UI), and a
 *    handler. Handlers are `void()` — actions that need arguments take them via
 *    captured state in the std::function, keeping the dispatch signature simple
 *    and uniform. (Alternative considered: std::function<bool(const std::string&)>
 *    for arg-taking commands. Rejected for now — it complicates every handler for
 *    a rare case; a future "typed command" can wrap this.)
 *  - Fuzzy subsequence matching with scoring: a query matches a command if the
 *    query's characters appear in order in the title (case-insensitive).
 *    Scoring rewards consecutive matches and word-boundary starts, so "op"
 *    ranks "Open Panel" above "Copy Overlay Path". This is the standard palette
 *    feel users expect.
 *  - Deterministic ranking: equal-score ties break by title (then id) so results
 *    are stable across calls — important for tests and for UI muscle-memory.
 *  - Duplicate ids are rejected on registration (returns false) rather than
 *    silently replacing — a silent replace would hide wiring bugs where two
 *    modules register the same command id.
 *  - Thread safety: registrations typically happen at startup and dispatch on the
 *    UI thread, but search can be invoked from anywhere; state is mutex-guarded.
 *
 * Scope note: this is intentionally transport-agnostic. "Remote" dispatch means
 * the caller routes the selected command to a peer over the network layer; this
 * class only resolves *which* command and runs the local handler. That keeps it
 * unit-testable without a network.
 */
class CommandPalette {
public:
    // A registered command. `handler` runs the action when dispatched.
    struct Command {
        std::string id;        // unique, stable key
        std::string title;     // human-readable, searched by fuzzy match
        std::string category;  // grouping label (e.g. "File", "Peer", "View")
        std::function<void()> handler;
    };

    // A search result with its relevance score (higher = better match).
    struct Result {
        std::string id;
        std::string title;
        std::string category;
        int score;
    };

    CommandPalette() = default;

    // Register a command. Returns false (and stores nothing) if the id is empty,
    // the handler is empty, or the id is already registered.
    bool Register(const std::string& id,
                  const std::string& title,
                  const std::string& category,
                  std::function<void()> handler);

    // Unregister by id. Returns true if a command was removed.
    bool Unregister(const std::string& id);

    // Fuzzy-search commands by query. Empty query returns all commands
    // (score 0, stable order). Most-relevant first. At most `limit` results
    // (0 = all).
    std::vector<Result> Search(const std::string& query, size_t limit = 0) const;

    // Dispatch a command by id: runs its handler. Returns false if no such id.
    bool Dispatch(const std::string& id) const;

    // True if a command with this id is registered.
    bool Has(const std::string& id) const;

    size_t Size() const;
    void Clear();

    // Exposed for testing and for callers that want to score without dispatching.
    // Returns match score (0 = no match); higher is better. See cpp for the
    // scoring rubric.
    static int ScoreMatch(const std::string& query, const std::string& title);

private:
    static std::string ToLower(const std::string& s);

    mutable std::mutex m_mutex;
    std::map<std::string, Command> m_commands;  // keyed by id (sorted = stable)
};
