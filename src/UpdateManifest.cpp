#include "UpdateManifest.hpp"
#include <cctype>
#include <cstdlib>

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
