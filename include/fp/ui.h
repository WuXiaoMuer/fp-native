// ============================================================
//  ui.h — 设计令牌 / 主题 / 视图基类 / 通用小部件
// ============================================================
#pragma once
#include "fp/core.h"
#include "fp/render.h"
#include <windows.h>
#include <functional>
#include <string>
#include <vector>

namespace fp {

// ------------------------------------------------------------
//  设计令牌：颜色语义化。所有绘制只引用令牌，不写死颜色，
//  这样主题切换只是把令牌值做一次弹簧过渡。
// ------------------------------------------------------------
enum Tok {
    TokBg = 0, TokBgElevated, TokBgSidebar, TokBgTopBar, TokBgInput,
    TokBgRowHover, TokBgRowSel, TokBgRowSelSoft,
    TokStroke, TokStrokeSoft, TokDivider,
    TokText, TokTextDim, TokTextFaint,
    TokAccent, TokAccentSoft, TokAccentText,
    TokShadow, TokScrollThumb, TokScrollThumbHover,
    TokBtnHover, TokBtnPress, TokDanger,
    TokCount
};

struct Theme {
    Color c[TokCount];
    bool dark = true;
};

Theme themeDark();
Theme themeLight();

struct AnimatedTheme {
    AnimC v[TokCount];
    bool dark = true;

    void snapTo(const Theme& t) {
        for (int i = 0; i < TokCount; ++i) { v[i].snap(t.c[i]); v[i].spring = Spring::critical(320.f); }
        dark = t.dark;
    }
    void set(const Theme& t) {
        for (int i = 0; i < TokCount; ++i) { v[i].spring = Spring::critical(300.f); v[i].set(t.c[i]); }
        dark = t.dark;
    }
    bool update(float dt) {
        bool any = false;
        for (int i = 0; i < TokCount; ++i) any |= v[i].update(dt);
        return any;
    }
    Color operator[](int t) const { return v[t].value; }
};

// ------------------------------------------------------------
//  视图基类
// ------------------------------------------------------------
struct Event;

struct View {
    Rect  bounds{};
    float opacity = 1.f;
    bool  visible = true;

    virtual ~View() = default;
    virtual void layout(Rect r) { bounds = r; }
    virtual void update(float) {}
    virtual void paint(Painter&, const AnimatedTheme&) {}
    virtual bool hit(Vec2 pt) const { return visible && bounds.contains(pt); }
    virtual bool onEvent(const Event&) { return false; }
    virtual bool animating() const { return false; }
};

// ------------------------------------------------------------
//  字体常量
// ------------------------------------------------------------
namespace fonts {
inline FontSpec ui(float size, int weight = 400) {
    FontSpec f; f.family = L"Microsoft YaHei UI"; f.size = size; f.weight = weight; return f;
}
inline FontSpec mono(float size) {
    FontSpec f; f.family = L"Consolas"; f.size = size; f.weight = 400; return f;
}
inline FontSpec icon(float size) {
    FontSpec f; f.family = L"Segoe Fluent Icons"; f.size = size; f.weight = 400; return f;
}
} // namespace fonts

// ------------------------------------------------------------
//  自绘控件：圆角按钮（图标或文字），带 hover/press 弹簧
// ------------------------------------------------------------
struct Button {
    Rect bounds{};
    bool  visible = true;
    bool  hover = false, press = false, enabled = true;
    bool  isToggle = false, toggled = false;
    std::wstring glyph;      // 图标字形（Fluent Icons）
    std::wstring label;      // 文字（glyph 为空时用）
    float glyphSize = 14.f;
    float fontSize = 13.f;
    float radius = 8.f;

    AnimF hoverA{0.f};
    AnimF pressA{0.f};
    AnimF toggleA{0.f};

    bool update(float dt) {
        hoverA.spring = Spring::snappy();
        pressA.spring = Spring::instant();
        toggleA.spring = Spring::snappy();
        bool a = hoverA.update(dt);
        a |= pressA.update(dt);
        a |= toggleA.update(dt);
        return a;
    }
    void setHover(bool h) { hover = h; hoverA.set(h ? 1.f : 0.f); }
    void setPress(bool p) { press = p; pressA.set(p ? 1.f : 0.f); }

    void paint(Painter& p, const AnimatedTheme& th, bool accentStyle = false);
    bool hit(Vec2 pt) const { return enabled && bounds.contains(pt); }
};

// ------------------------------------------------------------
//  滚动条：自动淡出，hover 加宽
// ------------------------------------------------------------
struct ScrollBar {
    float scroll = 0, content = 0, viewport = 0;
    AnimF alpha{0.f};
    AnimF width{7.f};
    bool dragging = false;
    float dragStartY = 0, dragStartScroll = 0;
    double lastActivity = 0;

    bool update(float dt, double now, bool wantVisible);
    void paint(Painter& p, const AnimatedTheme& th, Rect track);
    bool hitTest(Vec2 pt, Rect track) const;
    float thumbTop(Rect track) const;
    float thumbHeight(Rect track) const;
    // 返回新的 scroll 值
    float dragTo(float y, Rect track) const;
};

// ------------------------------------------------------------
//  文本工具
// ------------------------------------------------------------
std::wstring ellipsize(const std::wstring& s, Painter& p, const FontSpec& f, float maxW);
std::wstring toLower(std::wstring s);
std::wstring fmt(const wchar_t* f, ...);

} // namespace fp
