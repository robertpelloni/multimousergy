#include "CursorTheme.hpp"
#include <cmath>

void CursorTheme::SetScale(float scale) {
    // Non-finite input (NaN / +/-inf) would propagate through the render math and
    // make the cursor vanish or explode; fall back to the neutral 1.0 rather than
    // trusting it. (std::isfinite catches NaN and both infinities.)
    if (!std::isfinite(scale)) {
        m_scale = 1.0f;
        return;
    }
    // Clamp into the usable range: below MIN_SCALE a cursor is effectively
    // invisible; above MAX_SCALE it hides the content the user is pointing at.
    if (scale < MIN_SCALE) {
        m_scale = MIN_SCALE;
    } else if (scale > MAX_SCALE) {
        m_scale = MAX_SCALE;
    } else {
        m_scale = scale;
    }
}

void CursorTheme::SetBitmapPath(const std::string& path) {
    // A path of only whitespace is not a loadable file; treat it as "no custom
    // theme" so the overlay falls back to the default vector arrow instead of
    // attempting a doomed LoadImage and logging a failure.
    bool onlyWhitespace = true;
    for (char c : path) {
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') {
            onlyWhitespace = false;
            break;
        }
    }
    m_bitmapPath = onlyWhitespace ? std::string() : path;
}

int CursorTheme::EffectiveSize(int baseSize) const {
    if (baseSize <= 0) {
        return 0;
    }
    // Round to nearest int so a fractional scale still yields a sane pixel size.
    int scaled = (int)(baseSize * m_scale + 0.5f);
    return scaled > 0 ? scaled : 1;
}
