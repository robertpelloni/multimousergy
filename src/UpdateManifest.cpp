#include "UpdateManifest.hpp"
#include <cctype>
#include <cstdlib>
#include <cstdint>
#include <cstring>

// --- Wire-form helpers (length-prefixed, little-endian) ---
// The manifest travels from a feed to a client, so decoding must be strictly bounds-checked:
// every length is validated against the remaining bytes and a sane cap before use, so a
// hostile/corrupt blob can't cause an over-read or an unbounded allocation.
namespace {
    // Upper bound on any single length-prefixed field and on the file count. Generous for
    // real manifests (paths < 4096, at most a few thousand files) but blocks absurd allocs.
    constexpr uint32_t kMaxFieldBytes = 4096;
    constexpr uint32_t kMaxFiles = 10000;

    void PutU32(std::string& out, uint32_t v) {
        char b[4] = { (char)(v & 0xFF), (char)((v >> 8) & 0xFF),
                      (char)((v >> 16) & 0xFF), (char)((v >> 24) & 0xFF) };
        out.append(b, 4);
    }
    void PutStr(std::string& out, const std::string& s) {
        PutU32(out, (uint32_t)s.size());
        out.append(s);
    }
    // Reads a u32 at `off`, advancing it. Returns false if fewer than 4 bytes remain.
    bool GetU32(const std::string& in, size_t& off, uint32_t& v) {
        if (off + 4 > in.size()) return false;
        v = (uint8_t)in[off] | ((uint8_t)in[off + 1] << 8)
          | ((uint8_t)in[off + 2] << 16) | ((uint8_t)in[off + 3] << 24);
        off += 4;
        return true;
    }
    // Reads a length-prefixed string. Validates the declared length against remaining bytes
    // and the field cap before copying. Returns false on truncation/oversize.
    bool GetStr(const std::string& in, size_t& off, std::string& s) {
        uint32_t len = 0;
        if (!GetU32(in, off, len)) return false;
        if (len > kMaxFieldBytes) return false;
        if (off + len > in.size()) return false;
        s.assign(in.data() + off, len);
        off += len;
        return true;
    }
}

bool UpdateManifest::IsHex(const std::string& s, size_t expectedLen) {
    if (expectedLen != 0 && s.size() != expectedLen) {
        return false;
    }
    if (s.empty()) {
        return false;
    }
    for (char c : s) {
        if (!std::isxdigit((unsigned char)c)) {
            return false;
        }
    }
    return true;
}

bool UpdateManifest::ParseVersion(const std::string& v, int& major, int& minor,
                                  int& patch, std::string& prerelease) {
    major = minor = patch = 0;
    prerelease.clear();

    // Split off an optional "-PRERELEASE" suffix first.
    std::string numeric = v;
    size_t dash = v.find('-');
    if (dash != std::string::npos) {
        numeric = v.substr(0, dash);
        prerelease = v.substr(dash + 1);
        if (prerelease.empty()) {
            return false; // trailing '-' with no tag is malformed
        }
    }

    // Numeric part must be exactly MAJOR.MINOR.PATCH (all decimal digits).
    size_t p1 = numeric.find('.');
    if (p1 == std::string::npos) return false;
    size_t p2 = numeric.find('.', p1 + 1);
    if (p2 == std::string::npos) return false;
    // No extra dots beyond the third component.
    if (numeric.find('.', p2 + 1) != std::string::npos) return false;

    std::string sMajor = numeric.substr(0, p1);
    std::string sMinor = numeric.substr(p1 + 1, p2 - p1 - 1);
    std::string sPatch = numeric.substr(p2 + 1);
    if (sMajor.empty() || sMinor.empty() || sPatch.empty()) return false;

    auto allDigits = [](const std::string& s) {
        for (char c : s) {
            if (!std::isdigit((unsigned char)c)) return false;
        }
        return true;
    };
    if (!allDigits(sMajor) || !allDigits(sMinor) || !allDigits(sPatch)) return false;

    major = std::atoi(sMajor.c_str());
    minor = std::atoi(sMinor.c_str());
    patch = std::atoi(sPatch.c_str());
    return true;
}

int UpdateManifest::CompareVersions(const std::string& a, const std::string& b) {
    int aMaj, aMin, aPat, bMaj, bMin, bPat;
    std::string aPre, bPre;
    bool aOk = ParseVersion(a, aMaj, aMin, aPat, aPre);
    bool bOk = ParseVersion(b, bMaj, bMin, bPat, bPre);

    // Invalid versions sort below valid ones; two invalids are equal.
    if (!aOk || !bOk) {
        if (aOk && !bOk) return 1;
        if (!aOk && bOk) return -1;
        return 0;
    }

    if (aMaj != bMaj) return aMaj < bMaj ? -1 : 1;
    if (aMin != bMin) return aMin < bMin ? -1 : 1;
    if (aPat != bPat) return aPat < bPat ? -1 : 1;

    // Same numeric triple: a prerelease is LOWER than a plain release (SemVer).
    bool aIsPre = !aPre.empty();
    bool bIsPre = !bPre.empty();
    if (aIsPre != bIsPre) {
        return aIsPre ? -1 : 1; // 1.0.0-alpha < 1.0.0
    }
    if (aIsPre && bIsPre) {
        // Both prerelease: compare tags lexically (deterministic, stable).
        if (aPre < bPre) return -1;
        if (aPre > bPre) return 1;
        return 0;
    }
    return 0;
}

bool UpdateManifest::AddFile(const FileEntry& entry) {
    if (entry.targetPath.empty()) {
        return false;
    }
    m_files.push_back(entry);
    return true;
}

bool UpdateManifest::IsValid() const {
    return ValidationError().empty();
}

std::string UpdateManifest::ValidationError() const {
    int maj, min, pat;
    std::string pre;
    if (m_version.empty()) {
        return "version is empty";
    }
    if (!ParseVersion(m_version, maj, min, pat, pre)) {
        return "version is malformed";
    }
    if (m_files.empty()) {
        return "no file entries";
    }
    for (size_t i = 0; i < m_files.size(); ++i) {
        const FileEntry& f = m_files[i];
        if (f.targetPath.empty()) {
            return "file entry " + std::to_string(i) + " has empty targetPath";
        }
        // Blank hash = unverified (allowed); non-blank must be 64 hex chars (SHA-256).
        if (!f.sha256Hex.empty() && !IsHex(f.sha256Hex, 64)) {
            return "file entry " + std::to_string(i) + " has malformed sha256Hex";
        }
    }
    return "";
}

bool UpdateManifest::IsUpgradeOver(const std::string& currentVersion) const {
    // Must itself be valid and strictly newer than the running version.
    if (!IsValid()) {
        return false;
    }
    return CompareVersions(m_version, currentVersion) > 0;
}

std::string UpdateManifest::Serialize() const {
    // Layout: version, rollbackVersion, u32 fileCount, then per-file (targetPath, sha256Hex,
    // deltaFrom), each length-prefixed. Deterministic and byte-exact on round-trip.
    std::string out;
    PutStr(out, m_version);
    PutStr(out, m_rollbackVersion);
    PutU32(out, (uint32_t)m_files.size());
    for (const auto& f : m_files) {
        PutStr(out, f.targetPath);
        PutStr(out, f.sha256Hex);
        PutStr(out, f.deltaFrom);
    }
    return out;
}

UpdateManifest UpdateManifest::Deserialize(const std::string& blob, bool* ok) {
    UpdateManifest m;
    if (ok) *ok = false;

    size_t off = 0;
    std::string version, rollback;
    if (!GetStr(blob, off, version)) return m;
    if (!GetStr(blob, off, rollback)) return m;

    uint32_t fileCount = 0;
    if (!GetU32(blob, off, fileCount)) return m;
    if (fileCount > kMaxFiles) return m;

    for (uint32_t i = 0; i < fileCount; ++i) {
        FileEntry f;
        if (!GetStr(blob, off, f.targetPath)) return m;
        if (!GetStr(blob, off, f.sha256Hex)) return m;
        if (!GetStr(blob, off, f.deltaFrom)) return m;
        // AddFile enforces the non-empty-targetPath invariant; a blank path means the blob
        // is malformed, so reject the whole thing rather than silently dropping a file.
        if (!m.AddFile(f)) return m;
    }

    // No trailing garbage: a valid blob must be fully consumed.
    if (off != blob.size()) return m;

    m.m_version = version;
    m.m_rollbackVersion = rollback;
    if (ok) *ok = true;
    return m;
}
