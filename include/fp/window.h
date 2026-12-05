// ============================================================
//  window.h — Win32 平台层
//  职责：窗口生命周期、DWM 材质、DPI、输入归一化、帧循环
// ============================================================
#pragma once
#include "fp/core.h"
#include <windows.h>
#include <functional>
#include <string>

namespace fp {

// ------------------------------------------------------------
//  归一化输入事件（与 Win32 解耦，上层只认这个）
// ------------------------------------------------------------
enum class EvType {
    MouseMove, MouseDown, MouseUp, MouseWheel, MouseLeave,
    KeyDown, KeyUp, Char, DpiChanged, FocusLost, Resize
};

struct Event {
    EvType type = EvType::MouseMove;
    Vec2   pos{};          // DIP 坐标，客户区左上为原点
    float  wheel = 0;      // 滚轮：向上为正
    int    button = 0;     // 0 左 1 右 2 中
    int    key = 0;        // VK_*
    wchar_t ch = 0;
    bool   shift = false, ctrl = false, alt = false;
};

// ------------------------------------------------------------
class Window {
public:
    using EventFn  = std::function<void(const Event&)>;
    using FrameFn  = std::function<bool(float dt)>;   // 返回 true 表示还有动画在跑
    using PaintFn  = std::function<void()>;
    using HitTestFn= std::function<int(int x, int y)>; // 返回 HT* 值，0 表示默认

    bool create(const wchar_t* title, int w, int h);
    // 显示窗口。放在材质设置之后调用：DWM 只在首次合成前读一次非客户区，
    // 先设材质再 SWP_FRAMECHANGED，首帧才不会残留系统标题栏。
    void show();
    void destroy();

    // 主循环：空闲时阻塞在消息队列，有动画时锁 vsync
    int  run();

    void invalidate() { m_dirty = true; }
    void requestQuit() { m_quit = true; PostMessageW(m_hwnd, WM_NULL, 0, 0); }

    HWND  hwnd() const { return m_hwnd; }
    float scale() const { return m_scale; }
    Vec2  sizeDip() const { return m_sizeDip; }
    bool  isMaximized() const { return m_maximized; }
    bool  isActive() const { return m_active; }

    void minimize();
    void toggleMaximize();
    void close();
    void setDarkMode(bool dark);
    // 尝试启用系统材质（Win11 22H2+）：0 无 1 Mica 2 Acrylic
    void setBackdrop(int kind);
    void startDragMove();
    void startDragResize(int edge);   // 1左 2右 3上 4下

    EventFn   onEvent;
    FrameFn   onFrame;
    PaintFn   onPaint;
    HitTestFn onHitTest;

    double now() const;

private:
    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
    LRESULT handle(HWND, UINT, WPARAM, LPARAM);
    void    updateSize();
    Event   makeEvent(EvType t, LPARAM lp) const;
    int     mods() const;

    HWND  m_hwnd = nullptr;
    float m_scale = 1.f;
    Vec2  m_sizeDip{};
    bool  m_quit = false;
    bool  m_dirty = true;
    bool  m_maximized = false;
    bool  m_active = true;
    bool  m_trackingLeave = false;
    Clock m_clock;
    Vec2  m_lastMouse{};
    bool  m_firstFrame = true;
};

} // namespace fp
