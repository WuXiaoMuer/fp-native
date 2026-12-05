// ============================================================
//  render.h — Direct2D / DirectWrite 封装
//  只做一件事：把抽象的绘制意图翻译成 GPU 命令
// ============================================================
#pragma once
#include "fp/core.h"
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <unordered_map>
#include <map>

namespace fp {

// COM 智能指针
template <class T>
struct Com {
    T* p = nullptr;
    Com() = default;
    Com(const Com&) = delete;
    Com& operator=(const Com&) = delete;
    Com(Com&& o) noexcept : p(o.p) { o.p = nullptr; }
    Com& operator=(Com&& o) noexcept {
        if (this != std::addressof(o)) { reset(); p = o.p; o.p = nullptr; }
        return *this;
    }
    ~Com() { reset(); }
    T** operator&() { return &p; }
    T* operator->() const { return p; }
    T* get() const { return p; }
    explicit operator bool() const { return p != nullptr; }
    void reset() { if (p) { p->Release(); p = nullptr; } }
    void attach(T* q) { reset(); p = q; }
};

// ------------------------------------------------------------
//  字体描述
// ------------------------------------------------------------
struct FontSpec {
    const wchar_t* family = L"Segoe UI Variable Display";
    float size = 13.f;
    int weight = 400;          // DWRITE_FONT_WEIGHT
    bool italic = false;

    bool operator==(const FontSpec& o) const {
        return family == o.family && size == o.size && weight == o.weight && italic == o.italic;
    }
};

struct FontSpecHash {
    size_t operator()(const FontSpec& f) const {
        size_t h = (size_t)f.family;
        h = h * 1315423911u + (size_t)(f.size * 100);
        h = h * 1315423911u + (size_t)f.weight;
        return h ^ (f.italic ? 7 : 0);
    }
};

// ------------------------------------------------------------
//  绘制器
// ------------------------------------------------------------
class Painter {
public:
    bool init(HWND hwnd, float dpiScale);
    void shutdown();
    void resize(UINT w, UINT h);
    bool begin();                       // 开始一帧
    void end();                         // 结束一帧（Present）

    void pushClip(Rect r);
    void popClip();
    void pushOpacity(float o);
    void popOpacity();
    void pushTranslate(Vec2 d);
    void popTranslate();

    // 图元
    void clear(Color c);
    void fillRect(Rect r, Color c);
    void fillRoundRect(Rect r, float radius, Color c);
    void fillRoundRect(Rect r, float rx, float ry, Color c);
    void strokeRoundRect(Rect r, float radius, Color c, float width = 1.f);
    void strokeRect(Rect r, Color c, float width = 1.f);
    void fillCircle(Vec2 c, float radius, Color col);
    void fillEllipse(Rect r, Color c);
    void line(Vec2 a, Vec2 b, Color c, float width = 1.f);
    // 垂直渐变（顶→底）
    void fillVGradient(Rect r, Color top, Color bottom, float radius = 0.f);
    // 外发光/阴影：用多层递减 alpha 的圆角矩形近似（廉价且可控）
    void softShadow(Rect r, float radius, Color c, float blur, float spread = 0.f);
    // 边框高光（顶部 1px 亮线，模拟材质）
    void topHighlight(Rect r, float radius, Color c);

    // 文本
    struct TextMetrics { float width = 0, height = 0; };
    TextMetrics measure(const std::wstring& text, const FontSpec& f, float maxWidth = 1e9f);
    // align: 0 左 1 中 2 右；vcenter 默认 true
    void drawText(const std::wstring& text, Rect r, const FontSpec& f, Color c,
                  int align = 0, bool vcenter = true, bool wrap = false, bool ellipsis = true);
    // 单个字形/emoji 图标也用文本画
    void drawGlyph(const std::wstring& glyph, Rect r, float size, Color c, int align = 1);

    ID2D1RenderTarget* rt() { return m_rt.get(); }
    float dpi() const { return m_dpi; }

    // 设备丢失重建时触发：上层必须释放所有绑定到旧 render target 的资源
    // （位图、画刷等），否则会对已释放对象二次 Release，直接踩烂堆。
    std::function<void()> onRecreate;
    int generation() const { return m_gen; }

private:
    IDWriteTextFormat* format(const FontSpec& f, float maxWidth = 1e9f, int align = 0, bool wrap = false, bool ellipsis = true);
    void makeBrush(Color c);

    Com<ID2D1Factory>        m_factory;
    Com<ID2D1HwndRenderTarget> m_rt;
    Com<IDWriteFactory>      m_dw;
    Com<ID2D1SolidColorBrush> m_brush;

    std::unordered_map<FontSpec, Com<IDWriteTextFormat>, FontSpecHash> m_formats;
    std::map<std::wstring, Com<IDWriteTextFormat>> m_formatCache;
    std::vector<D2D1_MATRIX_3X2_F> m_xformStack;

    std::vector<D2D1_RECT_F> m_clipStack;
    std::vector<float>       m_opacityStack;
    std::vector<D2D1_MATRIX_3X2_F> m_translateStack;
    D2D1_MATRIX_3X2_F m_base = D2D1::Matrix3x2F::Identity();

    float m_dpi = 1.f;
    bool  m_inFrame = false;
    int   m_gen = 0;
};

} // namespace fp
