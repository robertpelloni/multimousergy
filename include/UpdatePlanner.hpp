#pragma once
#include <string>
#include <vector>
#include <map>
#include "UpdateManifest.hpp"

/**
 * UpdatePlanner - Decides how to install an UpdateManifest against current state.
 *
 * Why: DeltaPatcher moves bytes and UpdateManifest describes the target, but an updater
 * must decide *how* to reach that target from what's already installed: which files can
 * be reconstructed from a delta against a base we still hold, which need a full write,
 * and what to verify afterward. This is that decision layer — pure planning logic that
 * turns (manifest, current-file-state) into an ordered, verifiable install plan. It does
 * no I/O; the installer executes the plan. This closes the auto-update pure core:
 * DeltaPatcher (bytes) -> UpdateManifest (what) -> UpdatePlanner (how) -> [installer I/O].
 *
 * Design decisions:
 *  - Pure and transport-agnostic: inputs are a manifest and an in-memory map of
 *    currently-installed file hashes; output is a plan. No filesystem, no network.
 *    Unit-testable in isolation (same shape as the other pure models here).
 *  - Per-file install mode: DeltaApply when the entry names a delta-from version AND we
 *    still hold that base file's content (caller supplies it); otherwise FullWrite. A
 *    delta we can't apply (missing base) safely downgrades to FullWrite rather than
 *    failing — the updater must always be able to reach the target.
 *  - Verification is first-class in the plan: every step carries the expected SHA-256 so
 *    the installer can confirm the written bytes before declaring success.
 *  - Rollback is captured as the manifest's rollback version so the installer can reverse
 *    to a known-good target if verification fails.
 */
class UpdatePlanner {
public:
    // How a single file reaches its target state.
    enum class InstallMode {
        FullWrite,   // write the whole file (no usable delta base)
        DeltaApply,  // reconstruct via DeltaPatcher from a held base
        Skip,        // already at target (hash matches) — nothing to do
    };

    struct InstallStep {
        InstallMode mode = InstallMode::FullWrite;
        std::string targetPath;
        std::string expectedSha256Hex;  // verify after write ("" = unverified)
        std::string deltaFrom;          // DeltaApply only: base version
    };

    struct Plan {
        std::string version;            // target version being installed
        std::string rollbackVersion;    // version to reverse to on failure
        std::vector<InstallStep> steps; // ordered install steps
        size_t skipped = 0;             // files already at target
        bool valid = false;             // false when the manifest itself is invalid
    };

    // currentHashes: map of targetPath -> SHA-256 hex of what's installed now
    // (empty string = absent/unverified). baseAvailable: set of targetPaths whose
    // delta base content the caller still holds (so DeltaApply is possible).
    static Plan BuildPlan(const UpdateManifest& manifest,
                          const std::map<std::string, std::string>& currentHashes,
                          const std::map<std::string, bool>& baseAvailable);

    // True if the plan has no work (every file already at target) — a no-op update.
    static bool IsNoOp(const Plan& plan);
};
