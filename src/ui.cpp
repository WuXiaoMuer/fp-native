#include "fp/ui.h"
#include <cstdarg>
#include <cwchar>
#include <algorithm>

namespace fp {

// ------------------------------------------------------------
Theme themeDark() {
    Theme t;
    t.dark = true;
    t.c[TokBg]            = Color::hex(0x141417);
    t.c[TokBgElevated]    = Color::hex(0x1E1E22);
    t.c[TokBgSidebar]     = Color::hex(0x18181B);
    t.c[TokBgTopBar]      = Color::hex(0x1A1A1E);
    t.c[TokBgInput]       = Color{1, 1, 1, 0.055f};
    t.c[TokBgRowHover]    = Color{1, 1, 1, 0.055f};
    t.c[TokBgRowSel]      = Color::hex(0x4C9AFF, 0.20f);
    t.c[TokBgRowSelSoft]  = Color::hex(0x4C9AFF, 0.10f);
    t.c[TokStroke]        = Color{1, 1, 1, 0.10f};
    t.c[TokStrokeSoft]    = Color{1, 1, 1, 0.055f};
    t.c[TokDivider]       = Color{1, 1, 1, 0.065f};
    t.c[TokText]          = Color::hex(0xF2F2F5);
    t.c[TokTextDim]       = Color::hex(0xA2A2AC);
    t.c[TokTextFaint]     = Color::hex(0x6E6E79);
    t.c[TokAccent]        = Color::hex(0x4C9AFF);
    t.c[TokAccentSoft]    = Color::hex(0x4C9AFF, 0.16f);
    t.c[TokAccentText]    = Color::hex(0xFFFFFF);
    t.c[TokShadow]        = Color{0, 0, 0, 0.60f};
    t.c[TokScrollThumb]   = Color{1, 1, 1, 0.20f};
    t.c[TokScrollThumbHover] = Color{1, 1, 1, 0.38f};
    t.c[TokBtnHover]      = Color{1, 1, 1, 0.075f};
    t.c[TokBtnPress]      = Color{1, 1, 1, 0.13f};
    t.c[TokDanger]        = Color::hex(0xE81123);
    return t;
}

Theme themeLight() {
    Theme t;
    t.dark = false;
    t.c[TokBg]            = Color::hex(0xFAFAFB);
    t.c[TokBgElevated]    = Color::hex(0xFFFFFF);
    t.c[TokBgSidebar]     = Color::hex(0xE9E9EE);
    t.c[TokBgTopBar]      = Color::hex(0xFFFFFF);
    t.c[TokBgInput]       = Color{0, 0, 0, 0.045f};
    t.c[TokBgRowHover]    = Color{0, 0, 0, 0.05f};
    t.c[TokBgRowSel]      = Color::hex(0x0A84FF, 0.15f);
    t.c[TokBgRowSelSoft]  = Color::hex(0x0A84FF, 0.075f);
    t.c[TokStroke]        = Color{0, 0, 0, 0.11f};
    t.c[TokStrokeSoft]    = Color{0, 0, 0, 0.06f};
    t.c[TokDivider]       = Color{0, 0, 0, 0.075f};
    t.c[TokText]          = Color::hex(0x1B1B1F);
    t.c[TokTextDim]       = Color::hex(0x5B5B66);
    t.c[TokTextFaint]     = Color::hex(0x8C8C97);
    t.c[TokAccent]        = Color::hex(0x0A6CE0);
    t.c[TokAccentSoft]    = Color::hex(0x0A84FF, 0.12f);
    t.c[TokAccentText]    = Color::hex(0xFFFFFF);
    t.c[TokShadow]        = Color{0, 0, 0, 0.18f};
    t.c[TokScrollThumb]   = Color{0, 0, 0, 0.22f};
    t.c[TokScrollThumbHover] = Color{0, 0, 0, 0.40f};
    t.c[TokBtnHover]      = Color{0, 0, 0, 0.055f};
    t.c[TokBtnPress]      = Color{0, 0, 0, 0.10f};
    t.c[TokDanger]        = Color::hex(0xC42B1C);
    return t;
}

// ------------------------------------------------------------
void Button::paint(Painter& p, const AnimatedTheme& th, bool accentStyle) {
    if (!visible) return;
    float h = hoverA.value, pr = pressA.value, tg = toggleA.value;

    Color base = accentStyle ? th[TokAccent] : th[TokText];

    // 背景
    Color bg = th[TokBtnHover].mulA(h);
    if (accentStyle) bg = th[TokAccentSoft].mulA(std::max(h * 0.9f, tg * 0.8f));
    if (tg > 0.01f && !accentStyle) bg = th[TokAccentSoft].mulA(tg * (0.55f + 0.45f * h));
    bg = bg.mix(th[TokBtnPress].mulA(std::max(0.55f, h)), pr * 0.75f);
    if (bg.a > 0.002f) p.fillRoundRect(bounds, radius, bg);

    // 内容
    Color fg = accentStyle ? th[TokAccentText] : th[TokText];
    if (!enabled) fg = th[TokTextFaint];
    else if (tg > 0.5f && !accentStyle) fg = th[TokAccent].mix(th[TokText], 1.f - tg);

    // 按下时整体轻微缩小（视觉反馈，不改布局）
    Rect r = bounds;
    if (pr > 0.01f) r = r.scaledAboutCenter(1.f - 0.04f * pr);

    if (!glyph.empty()) {
        FontSpec f = fonts::icon(glyphSize);
        p.drawText(glyph, r, f, fg, 1, true, false, false);
    } else if (!label.empty()) {
        FontSpec f = fonts::ui(fontSize, 500);
        p.drawText(label, r.insetX(8.f), f, fg, 1, true, false, true);
    }
}

// ------------------------------------------------------------
bool ScrollBar::update(float dt, double now, bool wantVisible) {
    bool active = wantVisible || dragging || (now - lastActivity < 1.2);
    alpha.spring = Spring::gentle();
    width.spring = Spring::snappy();
    alpha.set(active ? 1.f : 0.f);
    width.set((dragging || wantVisible) ? 9.f : 6.f);
    bool a = alpha.update(dt);
    a |= width.update(dt);
    return a;
}

float ScrollBar::thumbHeight(Rect track) const {
    if (content <= viewport || content <= 0) return track.h;
    float h = track.h * (viewport / content);
    return clampf(h, 28.f, track.h);
}

float ScrollBar::thumbTop(Rect track) const {
    float th = thumbHeight(track);
    float maxScroll = std::max(0.f, content - viewport);
    if (maxScroll <= 0.01f) return track.y;
    float t = clampf(scroll / maxScroll, 0.f, 1.f);
    return track.y + t * (track.h - th);
}

void ScrollBar::paint(Painter& p, const AnimatedTheme& theme, Rect track) {
    float a = alpha.value;
    if (a < 0.01f || content <= viewport + 0.5f) return;

    float w = width.value;
    float thh = thumbHeight(track);
    float ty = thumbTop(track);
    Rect r = {track.x + (track.w - w) * 0.5f, ty, w, thh};

    Color c = theme[TokScrollThumb].mix(theme[TokScrollThumbHover], clampf((w - 6.f) / 3.f, 0.f, 1.f));
    c.a *= a;
    p.fillRoundRect(r, w * 0.5f, c);
}

bool ScrollBar::hitTest(Vec2 pt, Rect track) const {
    if (content <= viewport + 0.5f) return false;
    float th = thumbHeight(track);
    float ty = thumbTop(track);
    Rect r = {track.x - 2.f, ty - 2.f, track.w + 4.f, th + 4.f};
    return r.contains(pt);
}

float ScrollBar::dragTo(float y, Rect track) const {
    float th = thumbHeight(track);
    float range = std::max(1.f, track.h - th);
    float maxScroll = std::max(0.f, content - viewport);
    float t = clampf((y - dragStartY) / range, 0.f, 1.f);
    return dragStartScroll + t * maxScroll;
}

// ------------------------------------------------------------
std::wstring ellipsize(const std::wstring& s, Painter& p, const FontSpec& f, float maxW) {
    if (s.empty() || maxW <= 0) return s;
    auto m = p.measure(s, f, 1e9f);
    if (m.width <= maxW) return s;
    // 二分找最长可容纳前缀
    std::wstring ell = L"…";
    float ellW = p.measure(ell, f, 1e9f).width;
    size_t lo = 0, hi = s.size();
    while (lo < hi) {
        size_t mid = (lo + hi + 1) / 2;
        float w = p.measure(s.substr(0, mid), f, 1e9f).width;
        if (w + ellW <= maxW) lo = mid; else hi = mid - 1;
    }
    return s.substr(0, lo) + ell;
}

std::wstring toLower(std::wstring s) {
    std::transform(s.begin(), s.end(), s.begin(), ::towlower);
    return s;
}

std::wstring fmt(const wchar_t* f, ...) {
    wchar_t buf[1024];
    va_list ap;
    va_start(ap, f);
    vswprintf(buf, 1024, f, ap);
    va_end(ap);
    return buf;
}

} // namespace fp
