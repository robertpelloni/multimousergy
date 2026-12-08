#pragma once
// UpdateFeedBuilder - generate an auto-update feed (manifest + downloadable artifacts).
//
// Why: the client side of auto-update is complete (DeltaPatcher moves bytes, UpdateManifest
// says what, UpdatePlanner says how, UpdateInstaller writes + verifies + rolls back), but
// nothing yet *produces* the package those pieces consume. This is the missing server/build
// side: given the old and new contents of a build, it emits (a) a validated UpdateManifest
// describing the version + per-file expected hashes + delta-from markers, and (b) the
// downloadable artifact bytes for each file (a serialized DeltaPatcher patch when we can
// diff against the previous version, else the full new content). Hosting those bytes at a
// URL is the only external step left.
//
// Design decisions:
//  - Pure and transport-agnostic: no filesystem, no network. It maps in-memory old/new file
//    sets to a manifest + artifact list, so the whole feed generation is unit-testable and a
//    build pipeline can call it without a server (same shape as the rest of the auto-update
//    core).
//  - Delta when possible, full otherwise: a file that existed in the previous version gets a
//    DeltaPatcher diff (small download); a new/added file ships full. The manifest's
//    `deltaFrom` records which version a delta was built against so UpdatePlanner only
//    DeltaApplies when the client actually holds that base (and downgrades to FullWrite
//    otherwise). This keeps the feed honest: an artifact is never a delta the client can't
//    reconstruct.
//  - Verification is baked in: every artifact carries the SHA-256 of the *new* content, the
//    same value UpdateInstaller verifies before committing. Building the feed and installing
//    it therefore agree on the expected hash by construction.
//  - Round-trip closable: BuildFeed -> UpdatePlanner::BuildPlan -> UpdateInstaller::ApplyToMap
//    reconstructs exactly the new contents. That end-to-end property is what the unit test
//    locks.

#include "UpdateManifest.hpp"
#include <string>
#include <vector>

class UpdateFeedBuilder {
public:
    // One file in the build. `oldContent`/`hasOld` describe the previous version's copy (used
    // to make a delta); leave hasOld=false for a file that is new in this release.
    struct FeedFile {
        std::string targetPath;   // relative install path (non-empty)
        std::string newContent;   // the bytes this release should have
        std::string oldContent;   // the previous release's bytes (only if hasOld)
        bool hasOld = false;
    };

    // One downloadable artifact the feed hosts.
    struct FeedArtifact {
        std::string targetPath;
        std::string sha256Hex;    // SHA-256 of NEW content (the verify-before-commit value)
        std::string deltaFrom;    // version the delta is against ("" = full content)
        bool isDelta = false;
        std::string bytes;        // serialized DeltaPatcher patch (delta) OR full new content
        size_t fullSize = 0;      // uncompressed new-content size (for progress/telemetry)
    };

    struct Feed {
        UpdateManifest manifest;
        std::vector<FeedArtifact> artifacts;
    };

    // Build the feed. `newVersion` must be a valid version; `oldVersion` is the version the
    // deltas are built against (blank = first release, everything ships full). Returns a feed
    // whose manifest is IsValid() whenever every file has a non-blank path. Duplicate paths
    // keep the last entry (mirroring a real file map).
    static Feed Build(const std::string& newVersion, const std::string& oldVersion,
                      const std::vector<FeedFile>& files);

    // Convenience: build the SHA-256 hex of a string's bytes (exposed so callers/tests can
    // compute currentHashes for UpdatePlanner without re-implementing the hash).
    static std::string Sha256Hex(const std::string& data);
};
