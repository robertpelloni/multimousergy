#pragma once
#include <string>
#include <vector>
#include <cstdint>

/**
 * UpdateManifest - Versioned descriptor for an auto-update package.
 *
 * Why: DeltaPatcher can move bytes and FileTransferEngine can ship them, but an
 * updater also needs to know *what* it is installing: which version, which files,
 * their expected hashes, and how to reverse it. This is that manifest — a pure,
 * validated value object describing one update package: a semantic version, a list
 * of file entries (target path + expected SHA-256 hex + optional delta-from version),
 * and a rollback marker. It is the missing "what" layer above DeltaPatcher's "how".
 *
 * Design decisions:
 *  - Pure and transport-agnostic: no filesystem, no network, no installer calls. It
 *    only parses/validates/compares, so it is unit-testable in isolation (same shape
 *    as DeltaPatcher, Whiteboard, CursorTheme, ClipboardHistory).
 *  - Semantic-ish version: MAJOR.MINOR.PATCH[-PRERELEASE], e.g. "0.1.103-alpha". Two
 *    numeric parts compare numerically (so 0.1.9 < 0.1.10, not string-compared); the
 *    prerelease tag makes a version *lower* than its plain release (1.0.0-alpha <
 *    1.0.0), matching SemVer. A missing/blank prerelease is a full release.
 *  - Validation is total: an empty version, a malformed version, an empty file list,
 *    or a file entry with a blank path is rejected (IsValid returns false and
 *    ValidationError says why). A manifest that names no files is never installable.
 *  - Rollback: each manifest records the version it supersedes, so an updater can
 *    reverse to a known-good target. We don't implement the restore here — that's
 *    installer territory — but the marker is part of the descriptor.
 */
class UpdateManifest {
public:
    // One file delivered by this update.
    struct FileEntry {
        std::string targetPath;     // relative install path (non-empty)
        std::string sha256Hex;      // expected content hash (64 hex chars, optional)
        std::string deltaFrom;      // version this file is a delta from ("" = full)
    };

    UpdateManifest() = default;

    // --- Version parsing / comparison (static, pure) ---
    // Parses "MAJOR.MINOR.PATCH[-PRERELEASE]". Returns false on any malformed input.
    static bool ParseVersion(const std::string& v, int& major, int& minor, int& patch,
                             std::string& prerelease);
    // Orders two versions. Returns <0, 0, >0 like strcmp. Invalid versions sort as
    // lower than valid ones (and equal to each other) so a corrupt manifest never
    // wins an upgrade comparison.
    static int CompareVersions(const std::string& a, const std::string& b);

    // --- Manifest accessors ---
    void SetVersion(const std::string& v) { m_version = v; }
    const std::string& Version() const { return m_version; }

    void SetRollbackVersion(const std::string& v) { m_rollbackVersion = v; }
    const std::string& RollbackVersion() const { return m_rollbackVersion; }

    // Adds a file entry. Returns false (and stores nothing) if targetPath is empty.
    bool AddFile(const FileEntry& entry);
    const std::vector<FileEntry>& Files() const { return m_files; }
    void ClearFiles() { m_files.clear(); }

    // --- Validation ---
    // True when the manifest is installable: a well-formed version, at least one
    // file, and every entry has a non-empty target path and a well-formed hash
    // (blank hash allowed = unverified; non-blank must be 64 hex chars).
    bool IsValid() const;
    // Human-readable reason IsValid() is false ("" when valid).
    std::string ValidationError() const;

    // True if this manifest is a strict upgrade over `currentVersion`.
    bool IsUpgradeOver(const std::string& currentVersion) const;

    // --- Wire form (transport-agnostic; caller frames it) ---
    // Serializes the manifest (version, rollback, file list) to a compact self-describing blob
    // a feed can host and a client can download + parse. Length-prefixed strings, so arbitrary
    // field bytes are unambiguous (no delimiter injection). Round-trips exactly with
    // Deserialize for any manifest. Matches DeltaPatcher::Serialize's shape by design.
    std::string Serialize() const;
    // Reconstructs a manifest from a Serialize() blob. Sets ok=false (and returns an empty
    // manifest) on truncated, oversized, or otherwise malformed input; never reads past the
    // buffer or over-allocates. The caller then applies IsValid() to decide installability.
    static UpdateManifest Deserialize(const std::string& blob, bool* ok = nullptr);

private:
    std::string m_version;
    std::string m_rollbackVersion;
    std::vector<FileEntry> m_files;

    static bool IsHex(const std::string& s, size_t expectedLen);
};
