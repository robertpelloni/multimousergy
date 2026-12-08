#pragma once
#include <string>

/**
 * CursorTheme - Value object describing how a remote (secondary) cursor is skinned.
 *
 * Why: Remote cursors rendered on the overlay are drawn with a color, a scale, and
 * optionally a custom bitmap loaded from disk. Until now those three inputs lived as
 * loose fields on AppSettings/OverlayEngine with no validation, so a bad scale (0,
 * negative, absurdly large) or an empty/bogus theme path produced an invisible or
 * comically oversized cursor and no clear reason why. This type gathers the knobs
 * into one validated, unit-testable object that is transport-agnostic and free of
 * OS/network hooks (the same shape as ClipboardHistory / CommandPalette /
 * SessionRecorder).
 *
 * Design decisions:
 *  - Pure value object: no Win32 handles here. OverlayEngine still owns the actual
 *    GDI/D3D bitmap; CursorTheme only decides *what* is valid and what to draw.
 *  - Validation is explicit and total. Scale is clamped to [MIN_SCALE, MAX_SCALE]
 *    because a cursor smaller than a few pixels is unusable and one larger than 8x
 *    obscures the very content the user is pointing at. Color channels clamp to
 *    [0,255]. An invalid theme path is treated as "no custom theme" (fall back to the
 *    vector arrow) rather than failing the whole overlay.
 *  - Custom-vs-vector is a first-class query (HasCustomBitmap) so callers can decide
 *    whether to load a bitmap or synthesize the default arrow without string checks.
 *  - Immutability after construction is not enforced (the overlay retunes scale live
 *    from NetMuxFramework::SetCursorScale), but every mutation is validated.
 */
class CursorTheme {
public:
    static constexpr float MIN_SCALE = 0.1f;
    static constexpr float MAX_SCALE = 8.0f;

    CursorTheme() = default;
    CursorTheme(unsigned char r, unsigned char g, unsigned char b, float scale,
                const std::string& bitmapPath = std::string())
        : m_r(r), m_g(g), m_b(b) {
        SetScale(scale);
        SetBitmapPath(bitmapPath);
    }

    // Color: each channel clamps to [0,255].
    void SetColor(unsigned char r, unsigned char g, unsigned char b) {
        m_r = r;
        m_g = g;
        m_b = b;
    }
    unsigned char R() const { return m_r; }
    unsigned char G() const { return m_g; }
    unsigned char B() const { return m_b; }

    // Scale: clamped to [MIN_SCALE, MAX_SCALE]. Non-finite input falls back to 1.0.
    void SetScale(float scale);
    float Scale() const { return m_scale; }

    // Custom bitmap path. Empty or whitespace-only is normalized to "" (no custom theme).
    void SetBitmapPath(const std::string& path);
    const std::string& BitmapPath() const { return m_bitmapPath; }

    // True when a usable custom bitmap path is set (overlay should load a file).
    bool HasCustomBitmap() const { return !m_bitmapPath.empty(); }

    // A 32x32 tile is the conventional cursor footprint; scales off this.
    int EffectiveSize(int baseSize) const;

private:
    unsigned char m_r = 255;
    unsigned char m_g = 255;
    unsigned char m_b = 255;
    float m_scale = 1.0f;
    std::string m_bitmapPath;
};
