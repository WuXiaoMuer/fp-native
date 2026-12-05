#include "fp/render.h"
#include <d2d1helper.h>
#include <dwrite.h>
#include <map>

//  MSVC 链接这些库；GCC/MinGW 由 CMake 的 target_link_libraries 处理。
#ifdef _MSC_VER
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#endif

namespace fp {

static D2D1_COLOR_F toD2D(Color c) { return D2D1::ColorF(c.r, c.g, c.b, c.a); }
static D2D1_RECT_F toD2D(Rect r)   { return D2D1::RectF(r.x, r.y, r.right(), r.bottom()); }

// ------------------------------------------------------------
bool Painter::init(HWND hwnd, float dpiScale) {
    m_dpi = dpiScale;

    ID2D1Factory* fac = nullptr;
    HRESULT hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &fac);
    if (FAILED(hr)) return false;
    m_factory.attach(fac);

    IDWriteFactory* dw = nullptr;
    hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)&dw);
    if (FAILED(hr)) return false;
    m_dw.attach(dw);

    RECT rc;
    GetClientRect(hwnd, &rc);

    D2D1_RENDER_TARGET_PROPERTIES rtp = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT,
        D2D1::PixelFormat(DXGI_FORMAT_UNKNOWN, D2D1_ALPHA_MODE_PREMULTIPLIED),
        dpiScale * 96.f, dpiScale * 96.f);

    D2D1_HWND_RENDER_TARGET_PROPERTIES hwp = D2D1::HwndRenderTargetProperties(
        hwnd, D2D1::SizeU(rc.right - rc.left, rc.bottom - rc.top),
        D2D1_PRESENT_OPTIONS_NONE);

    ID2D1HwndRenderTarget* rt = nullptr;
    hr = m_factory->CreateHwndRenderTarget(rtp, hwp, &rt);
    if (FAILED(hr)) return false;
    m_rt.attach(rt);

    m_rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    m_rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    // 灰度抗锯齿在深色背景上比 ClearType 干净（无彩边），且不受背景透明影响

    ID2D1SolidColorBrush* br = nullptr;
    if (SUCCEEDED(m_rt->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &br)))
        m_brush.attach(br);

    return m_brush.p != nullptr;
}

void Painter::shutdown() {
    m_formatCache.clear();
    m_formats.clear();
    m_brush.reset();
    m_rt.reset();
    m_dw.reset();
    m_factory.reset();
}

void Painter::resize(UINT w, UINT h) {
    if (!m_rt) return;
    if (w == 0 || h == 0) return;
    m_rt->Resize(D2D1::SizeU(w, h));
}

bool Painter::begin() {
    if (!m_rt) return false;
    m_rt->BeginDraw();
    m_rt->SetTransform(D2D1::Matrix3x2F::Identity());
    m_base = D2D1::Matrix3x2F::Identity();
    m_xformStack.clear();
    m_clipStack.clear();
    m_opacityStack.clear();
    m_translateStack.clear();
    m_inFrame = true;
    return true;
}

void Painter::end() {
    if (!m_rt || !m_inFrame) return;
    HRESULT hr = m_rt->EndDraw();
    if (hr == static_cast<HRESULT>(D2DERR_RECREATE_TARGET)) {
        HWND hwnd = m_rt->GetHwnd();
        float dpi = m_dpi;
        shutdown();
        if (hwnd) init(hwnd, dpi);
        ++m_gen;
        if (onRecreate) onRecreate();   // 通知上层丢弃所有 RT 绑定资源
    }
    m_inFrame = false;
}

void Painter::pushClip(Rect r) {
    if (!m_rt) return;
    m_clipStack.push_back(toD2D(r));
    m_rt->PushAxisAlignedClip(toD2D(r), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
}

void Painter::popClip() {
    if (!m_rt || m_clipStack.empty()) return;
    m_clipStack.pop_back();
    m_rt->PopAxisAlignedClip();
}

void Painter::pushOpacity(float o) {
    float cur = m_opacityStack.empty() ? 1.f : m_opacityStack.back();
    m_opacityStack.push_back(cur * clampf(o, 0, 1));
}

void Painter::popOpacity() {
    if (!m_opacityStack.empty()) m_opacityStack.pop_back();
}

void Painter::pushTranslate(Vec2 d) {
    if (!m_rt) return;
    m_translateStack.push_back(m_base);
    m_base = m_base * D2D1::Matrix3x2F::Translation(d.x, d.y);
    m_rt->SetTransform(m_base);
}

void Painter::popTranslate() {
    if (!m_rt || m_translateStack.empty()) return;
    m_base = m_translateStack.back();
    m_translateStack.pop_back();
    m_rt->SetTransform(m_base);
}

void Painter::makeBrush(Color c) {
    if (m_opacityStack.size() > 0) c.a *= m_opacityStack.back();
    m_brush->SetColor(toD2D(c));
}

// ------------------------------------------------------------
void Painter::clear(Color c) {
    if (!m_rt) return;
    m_rt->Clear(toD2D(c));
}

void Painter::fillRect(Rect r, Color c) {
    if (!m_rt || r.empty()) return;
    makeBrush(c);
    m_rt->FillRectangle(toD2D(r), m_brush.get());
}

void Painter::fillRoundRect(Rect r, float radius, Color c) {
    if (!m_rt || r.empty()) return;
    float rad = std::min(radius, std::min(r.w, r.h) * 0.5f);
    if (rad <= 0.01f) { fillRect(r, c); return; }
    makeBrush(c);
    m_rt->FillRoundedRectangle(D2D1::RoundedRect(toD2D(r), rad, rad), m_brush.get());
}

void Painter::fillRoundRect(Rect r, float rx, float ry, Color c) {
    if (!m_rt || r.empty()) return;
    rx = std::min(rx, r.w * 0.5f);
    ry = std::min(ry, r.h * 0.5f);
    makeBrush(c);
    m_rt->FillRoundedRectangle(D2D1::RoundedRect(toD2D(r), rx, ry), m_brush.get());
}

void Painter::strokeRoundRect(Rect r, float radius, Color c, float width) {
    if (!m_rt || r.empty()) return;
    float rad = std::min(radius, std::min(r.w, r.h) * 0.5f);
    makeBrush(c);
    // 描边要居中于路径，向内收半个线宽避免被裁切
    Rect rr = r.inset(width * 0.5f);
    m_rt->DrawRoundedRectangle(D2D1::RoundedRect(toD2D(rr), std::max(0.f, rad - width * 0.5f), std::max(0.f, rad - width * 0.5f)),
                               m_brush.get(), width);
}

void Painter::strokeRect(Rect r, Color c, float width) {
    if (!m_rt || r.empty()) return;
    makeBrush(c);
    m_rt->DrawRectangle(toD2D(r.inset(width * 0.5f)), m_brush.get(), width);
}

void Painter::fillCircle(Vec2 center, float radius, Color c) {
    if (!m_rt || radius <= 0) return;
    makeBrush(c);
    m_rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(center.x, center.y), radius, radius), m_brush.get());
}

void Painter::fillEllipse(Rect r, Color c) {
    if (!m_rt || r.empty()) return;
    makeBrush(c);
    m_rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(r.center().x, r.center().y), r.w * 0.5f, r.h * 0.5f), m_brush.get());
}

void Painter::line(Vec2 a, Vec2 b, Color c, float width) {
    if (!m_rt) return;
    makeBrush(c);
    m_rt->DrawLine(D2D1::Point2F(a.x, a.y), D2D1::Point2F(b.x, b.y), m_brush.get(), width);
}

void Painter::fillVGradient(Rect r, Color top, Color bottom, float radius) {
    if (!m_rt || r.empty()) return;
    if (m_opacityStack.size() > 0) {
        float o = m_opacityStack.back();
        top.a *= o; bottom.a *= o;
    }
    D2D1_GRADIENT_STOP stops[2] = {
        {0.f, toD2D(top)},
        {1.f, toD2D(bottom)},
    };
    ID2D1GradientStopCollection* coll = nullptr;
    if (FAILED(m_rt->CreateGradientStopCollection(stops, 2, D2D1_GAMMA_2_2, D2D1_EXTEND_MODE_CLAMP, &coll)))
        return;
    ID2D1LinearGradientBrush* br = nullptr;
    HRESULT hr = m_rt->CreateLinearGradientBrush(
        D2D1::LinearGradientBrushProperties(D2D1::Point2F(r.x, r.y), D2D1::Point2F(r.x, r.bottom())),
        coll, &br);
    coll->Release();
    if (FAILED(hr) || !br) return;

    float rad = std::min(radius, std::min(r.w, r.h) * 0.5f);
    if (rad > 0.01f)
        m_rt->FillRoundedRectangle(D2D1::RoundedRect(toD2D(r), rad, rad), br);
    else
        m_rt->FillRectangle(toD2D(r), br);
    br->Release();
}

void Painter::softShadow(Rect r, float radius, Color c, float blur, float spread) {
    if (!m_rt || r.empty()) return;
    // 用若干层递减 alpha 的圆角矩形堆出柔化边缘。
    // 比 GaussianBlur 效果层便宜得多，且随动画逐帧变化时不会有滤镜开销。
    const int kLayers = 7;
    for (int i = kLayers - 1; i >= 0; --i) {
        float t = (float)i / (float)(kLayers - 1);       // 0=最外层
        float grow = spread + blur * t;
        float a = c.a * (1.f - t) * (1.f - t) * 0.42f;
        if (a <= 0.001f) continue;
        Rect rr = r.inset(-grow);
        fillRoundRect(rr, radius + grow, c.withA(a));
    }
}

void Painter::topHighlight(Rect r, float radius, Color c) {
    if (!m_rt || r.w <= 2) return;
    Rect lineR = {r.x + radius * 0.6f, r.y + 0.5f, std::max(0.f, r.w - radius * 1.2f), 1.f};
    fillRect(lineR, c);
}

// ------------------------------------------------------------
IDWriteTextFormat* Painter::format(const FontSpec& f, float maxWidth, int align, bool wrap, bool ellipsis) {
    // key 包含所有影响布局的属性
    static wchar_t keybuf[512];
    swprintf(keybuf, 512, L"%ls|%.2f|%d|%d|%d|%d|%d|%.0f",
             f.family, f.size, f.weight, f.italic ? 1 : 0, align, wrap ? 1 : 0, ellipsis ? 1 : 0,
             maxWidth > 10000.f ? 10000.f : maxWidth);

    // 用宽字符串做 key 的简易 map（成员持有，随 Painter 生命周期释放）
    auto it = m_formatCache.find(keybuf);
    if (it != m_formatCache.end()) return it->second.get();

    IDWriteTextFormat* fmt = nullptr;
    HRESULT hr = m_dw->CreateTextFormat(
        f.family, nullptr,
        (DWRITE_FONT_WEIGHT)f.weight,
        f.italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL,
        f.size, L"zh-CN", &fmt);
    if (FAILED(hr) || !fmt) return nullptr;

    fmt->SetTextAlignment(align == 1 ? DWRITE_TEXT_ALIGNMENT_CENTER
                          : align == 2 ? DWRITE_TEXT_ALIGNMENT_TRAILING
                                       : DWRITE_TEXT_ALIGNMENT_LEADING);
    fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    fmt->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);

    if (ellipsis && !wrap) {
        IDWriteInlineObject* sign = nullptr;
        if (SUCCEEDED(m_dw->CreateEllipsisTrimmingSign(fmt, &sign)) && sign) {
            DWRITE_TRIMMING trim = {DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
            fmt->SetTrimming(&trim, sign);
            sign->Release();
        }
    }

    Com<IDWriteTextFormat> c;
    c.attach(fmt);
    m_formatCache[keybuf] = std::move(c);
    return m_formatCache[keybuf].get();
}

Painter::TextMetrics Painter::measure(const std::wstring& text, const FontSpec& f, float maxWidth) {
    TextMetrics m;
    if (!m_dw || text.empty()) {
        m.height = f.size * 1.35f;
        return m;
    }
    // 关键：绝不能把 1e9 之类的哨兵值直接交给 DWrite。
    // CreateTextLayout 会按 maxWidth 预留行缓冲，超大值会瞬间吃掉巨量内存。
    float mw = clampf(maxWidth, 1.f, 8192.f);

    IDWriteTextFormat* fmt = format(f, mw, 0, false, false);
    if (!fmt) { m.height = f.size * 1.35f; return m; }

    IDWriteTextLayout* layout = nullptr;
    if (FAILED(m_dw->CreateTextLayout(text.c_str(), (UINT32)text.size(), fmt, mw, 4096.f, &layout)) || !layout)
        return m;

    DWRITE_TEXT_METRICS tm{};
    if (SUCCEEDED(layout->GetMetrics(&tm))) {
        m.width = tm.widthIncludingTrailingWhitespace;
        m.height = tm.height;
    }
    layout->Release();
    return m;
}

void Painter::drawText(const std::wstring& text, Rect r, const FontSpec& f, Color c,
                       int align, bool vcenter, bool wrap, bool ellipsis) {
    if (!m_rt || !m_dw || text.empty() || r.empty()) return;

    IDWriteTextFormat* fmt = format(f, r.w, align, wrap, ellipsis);
    if (!fmt) return;

    IDWriteTextLayout* layout = nullptr;
    HRESULT hr = m_dw->CreateTextLayout(text.c_str(), (UINT32)text.size(), fmt, r.w, r.h, &layout);
    if (FAILED(hr) || !layout) return;

    if (vcenter) layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    else         layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);

    makeBrush(c);
    m_rt->DrawTextLayout(D2D1::Point2F(r.x, r.y), layout, m_brush.get(),
                         D2D1_DRAW_TEXT_OPTIONS_CLIP);
    layout->Release();
}

void Painter::drawGlyph(const std::wstring& glyph, Rect r, float size, Color c, int align) {
    FontSpec f;
    f.family = L"Segoe Fluent Icons";
    f.size = size;
    f.weight = 400;
    drawText(glyph, r, f, c, align, true, false, false);
}

} // namespace fp
