#pragma once
#include <string>
#include <map>
#include <vector>
#include "UpdatePlanner.hpp"
#include "DeltaPatcher.hpp"

/**
 * UpdateInstaller - Executes an UpdatePlanner::Plan (the "do it" step of auto-update).
 *
 * Why: The auto-update pure core can compute a delta (DeltaPatcher), describe the target
 * (UpdateManifest), and decide how to install it (UpdatePlanner) — but nothing actually
 * wrote a byte or verified a file. This is the executing layer: given a plan and the
 * payload bytes, it resolves each file's final content (applying a delta or writing full),
 * verifies every written file against the plan's expected SHA-256, and rolls back to the
 * prior state on any failure. It completes the arc:
 *   DeltaPatcher (bytes) -> UpdateManifest (what) -> UpdatePlanner (how) -> UpdateInstaller (do).
 *
 * Design decisions:
 *  - Split into a pure in-memory core (ApplyToMap) and a thin disk adapter (ApplyToDisk).
 *    The map form operates on a std::map<path,bytes> "filesystem" so the resolve/verify/
 *    rollback logic is unit-testable with no real I/O — same shape as the rest of the
 *    pure core. The disk form is a thin std::filesystem wrapper that reuses the same logic.
 *  - Verify-before-commit is the core safety property: a file's SHA-256 is checked against
 *    the plan's expected hash *before* it counts as installed. A mismatch is a hard failure
 *    that triggers rollback — a corrupt/partial update must never be reported as success.
 *  - Rollback is snapshot-based: the installer records the prior contents of every file it
 *    is about to touch, and on failure restores them exactly. This makes an aborted update
 *    a no-op rather than leaving a half-written tree (the classic updater failure mode).
 *  - Atomicity is per-batch (all-or-nothing across the plan), not per-write; that is the
 *    guarantee an updater needs. Individual writes are not individually atomic on disk —
 *    the batch rollback provides the safety net.
 *  - Payload resolution: a FullWrite step takes payload fullContent; a DeltaApply step
 *    applies payload.patch to payload.baseContent via DeltaPatcher. The installer never
 *    guesses content — if the payload lacks what a step needs, that is a hard error.
 */
class UpdateInstaller {
public:
    // The bytes needed to install one target file.
    struct FilePayload {
        bool isDelta = false;
        std::string fullContent;              // FullWrite: the complete new bytes
        std::string baseContent;              // DeltaApply: the old bytes to patch
        DeltaPatcher::Patch patch;            // DeltaApply: the changed-region patch
    };
    using PayloadMap = std::map<std::string, FilePayload>;   // keyed by targetPath
    using FileMap = std::map<std::string, std::string>;       // path -> bytes (in-memory FS)

    struct Result {
        bool ok = false;
        std::vector<std::string> written;     // paths written and verified
        std::string error;                    // first failure reason ("" on success)
        bool rolledBack = false;              // true if prior state was restored
    };

    // Pure: execute the plan against an in-memory file map. Fully unit-testable.
    // On any failure the map is restored to its pre-call contents (rolledBack=true).
    static Result ApplyToMap(FileMap& files, const UpdatePlanner::Plan& plan,
                             const PayloadMap& payload);

    // Disk adapter: execute the plan against a real root directory (relative targetPaths).
    // Same verify/rollback semantics; returns Result describing what happened.
    static Result ApplyToDisk(const std::string& rootDir, const UpdatePlanner::Plan& plan,
                              const PayloadMap& payload);
};
