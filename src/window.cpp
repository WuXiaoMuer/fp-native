#include "fp/window.h"
#include <dwmapi.h>
#include <windowsx.h>

//  MSVC 链接这些库；GCC/MinGW 由 CMake 的 target_link_libraries 处理。
#ifdef _MSC_VER
#pragma comment(lib, "dwmapi.lib")
#endif

// Win11 DWM 属性（旧 SDK 头里没有）
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif
#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif
#ifndef DWMWCP_ROUND
#define DWMWCP_ROUND 2
#endif
#ifndef DWMSBT_MAINWINDOW
#define DWMSBT_MAINWINDOW 2
#define DWMSBT_TRANSIENTWINDOW 3
#define DWMSBT_TABBEDWINDOW 4
#endif

namespace fp {

static const wchar_t* kClass = L"FPilotNativeWindow";
static const UINT_PTR kLeaveTimer = 1;

// ------------------------------------------------------------
bool Window::create(const wchar_t* title, int w, int h) {
    // Per-Monitor V2 DPI
    //  SetProcessDpiAwarenessContext is looked up by name: it is missing on Windows 7 and on Server 2008,
    //  so the app has to work without it. The cast from FARPROC goes through a union, because casting a
    //  function pointer to another function pointer directly is a warning on GCC and an error on MSVC.
    using SetCtxFn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
    union ProcCast {
        FARPROC generic;
        SetCtxFn typed;
    };
    ProcCast proc{};
    proc.generic = GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext");
    if (proc.generic)
        proc.typed(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    HINSTANCE inst = GetModuleHandleW(nullptr);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    // CS_DBLCLKS 必须注册，否则系统不会生成 WM_LBUTTONDBLCLK，
    // 双击打开目录/文件永远只能触发两次单击。
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = &Window::WndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;           // 完全自绘
    wc.lpszClassName = kClass;
    wc.hIcon = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR);
    wc.hIconSm = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR);
    if (!wc.hIcon) wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    if (!wc.hIconSm) wc.hIconSm = wc.hIcon;
    if (!RegisterClassExW(&wc)) return false;

    m_scale = (float)GetDpiForSystem() / 96.f;

    // 客户区将覆盖整个窗口（WM_NCCALCSIZE 返回 0），
    // 所以创建尺寸就是客户区尺寸，不能再走 AdjustWindowRect 加边框。
    int pxW = (int)(w * m_scale + 0.5f);
    int pxH = (int)(h * m_scale + 0.5f);

    m_hwnd = CreateWindowExW(
        0, kClass, title,
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT,
        pxW, pxH,
        nullptr, nullptr, inst, this);

    if (!m_hwnd) return false;

    // DWM：圆角 + 深色边框
    int corner = DWMWCP_ROUND;
    DwmSetWindowAttribute(m_hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
    BOOL dark = TRUE;
    DwmSetWindowAttribute(m_hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    // 边框颜色设为透明，让内容自己决定观感
    COLORREF none = 0xFFFFFFFE; // DWMWA_COLOR_NONE
    DwmSetWindowAttribute(m_hwnd, DWMWA_BORDER_COLOR, &none, sizeof(none));

    updateSize();
    return true;
}

void Window::show() {
    if (!m_hwnd) return;
    // 关键一步：强制 DWM 重新计算非客户区。
    // 少了它，窗口第一次出现时会带着系统标题栏，直到最大化/还原才消失
    // （因为只有那些操作才会触发 NC 区域重算）。
    SetWindowPos(m_hwnd, nullptr, 0, 0, 0, 0,
                 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    ShowWindow(m_hwnd, SW_SHOW);
    UpdateWindow(m_hwnd);
}

void Window::destroy() {
    if (m_hwnd) { DestroyWindow(m_hwnd); m_hwnd = nullptr; }
}

void Window::setBackdrop(int kind) {
    if (!m_hwnd) return;
    int v = kind == 2 ? DWMSBT_TRANSIENTWINDOW : (kind == 1 ? DWMSBT_MAINWINDOW : 0);
    DwmSetWindowAttribute(m_hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &v, sizeof(v));
    // 注意：绝不能把 MARGINS 设成 -1。那会把整个客户区标记为"框架扩展"，
    // DWM 会在这块区域上自己再画一遍系统标题栏，与自绘标题栏重叠。
    MARGINS m = {0, 0, 0, 0};
    DwmExtendFrameIntoClientArea(m_hwnd, &m);
}

void Window::setDarkMode(bool dark) {
    if (!m_hwnd) return;
    BOOL d = dark ? TRUE : FALSE;
    DwmSetWindowAttribute(m_hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &d, sizeof(d));
}

void Window::minimize()       { if (m_hwnd) ShowWindow(m_hwnd, SW_MINIMIZE); }
void Window::toggleMaximize() { if (m_hwnd) ShowWindow(m_hwnd, IsZoomed(m_hwnd) ? SW_RESTORE : SW_MAXIMIZE); }
void Window::close()          { if (m_hwnd) PostMessageW(m_hwnd, WM_CLOSE, 0, 0); }

void Window::startDragMove() {
    if (!m_hwnd) return;
    ReleaseCapture();
    SendMessageW(m_hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
}

void Window::startDragResize(int edge) {
    if (!m_hwnd) return;
    static const int map[] = {0, HTLEFT, HTRIGHT, HTTOP, HTBOTTOM,
                              HTTOPLEFT, HTTOPRIGHT, HTBOTTOMLEFT, HTBOTTOMRIGHT};
    int ht = (edge >= 0 && edge < 9) ? map[edge] : HTBOTTOMRIGHT;
    ReleaseCapture();
    SendMessageW(m_hwnd, WM_NCLBUTTONDOWN, ht, 0);
}

double Window::now() const {
    static LARGE_INTEGER freq = {};
    if (freq.QuadPart == 0) QueryPerformanceFrequency(&freq);
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart / (double)freq.QuadPart;
}

int Window::mods() const {
    int m = 0;
    if (GetKeyState(VK_SHIFT) & 0x8000) m |= 1;
    if (GetKeyState(VK_CONTROL) & 0x8000) m |= 2;
    if (GetKeyState(VK_MENU) & 0x8000) m |= 4;
    return m;
}

void Window::updateSize() {
    if (!m_hwnd) return;
    RECT rc;
    GetClientRect(m_hwnd, &rc);
    m_sizeDip = Vec2{(float)(rc.right - rc.left) / m_scale, (float)(rc.bottom - rc.top) / m_scale};
}

Event Window::makeEvent(EvType t, LPARAM lp) const {
    Event e;
    e.type = t;
    e.pos = Vec2{GET_X_LPARAM(lp) / m_scale, GET_Y_LPARAM(lp) / m_scale};
    int m = mods();
    e.shift = (m & 1) != 0; e.ctrl = (m & 2) != 0; e.alt = (m & 4) != 0;
    return e;
}

// ------------------------------------------------------------
LRESULT CALLBACK Window::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    Window* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = (CREATESTRUCTW*)lp;
        self = (Window*)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)self);
        self->m_hwnd = hwnd;
    } else {
        self = (Window*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    }
    if (self) return self->handle(hwnd, msg, wp, lp);
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT Window::handle(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    // ---- 无边框：客户区覆盖整个窗口 ----
    case WM_NCCALCSIZE:
        if (wp == TRUE) {
            auto* p = (NCCALCSIZE_PARAMS*)lp;
            if (IsZoomed(hwnd)) {
                // 最大化时绝不能交给 DefWindowProc：那会把系统标题栏区域还回来，
                // DWM 立刻重新画一遍 caption。这里自己把客户区从窗口矩形内缩
                // 一个边框宽度——最大化时窗口矩形故意比屏幕大一圈，不内缩会被裁边。
                UINT dpi = GetDpiForWindow(hwnd);
                int fx = GetSystemMetricsForDpi(SM_CXSIZEFRAME, dpi) +
                         GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
                int fy = GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) +
                         GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
                p->rgrc[0].left   += fx;
                p->rgrc[0].right  -= fx;
                p->rgrc[0].top    += fy;
                p->rgrc[0].bottom -= fy;
            }
            return 0;
        }
        break;

    case WM_NCHITTEST: {
        // 系统边框用于 resize
        RECT rc;
        GetWindowRect(hwnd, &rc);
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        int bw = (int)(6 * m_scale);
        bool l = x < rc.left + bw, r = x >= rc.right - bw;
        bool t = y < rc.top + bw, b = y >= rc.bottom - bw;
        if (!IsZoomed(hwnd)) {
            if (t && l) return HTTOPLEFT;
            if (t && r) return HTTOPRIGHT;
            if (b && l) return HTBOTTOMLEFT;
            if (b && r) return HTBOTTOMRIGHT;
            if (l) return HTLEFT;
            if (r) return HTRIGHT;
            if (t) return HTTOP;
            if (b) return HTBOTTOM;
        }
        if (onHitTest) {
            POINT p{x, y};
            ScreenToClient(hwnd, &p);
            int r2 = onHitTest((int)(p.x / m_scale), (int)(p.y / m_scale));
            if (r2) return r2;
        }
        return HTCLIENT;
    }

    case WM_GETMINMAXINFO: {
        auto* mm = (MINMAXINFO*)lp;
        mm->ptMinTrackSize.x = (LONG)(720 * m_scale);
        mm->ptMinTrackSize.y = (LONG)(480 * m_scale);
        return 0;
    }

    case WM_SIZE: {
        bool wasMax = m_maximized;
        m_maximized = IsZoomed(hwnd) != FALSE;
        updateSize();
        if (onEvent && wasMax != m_maximized) {
            Event e; e.type = EvType::Resize; e.pos = m_sizeDip;
            onEvent(e);
        }
        if (onEvent && wp != SIZE_MINIMIZED) {
            Event e; e.type = EvType::Resize; e.pos = m_sizeDip;
            onEvent(e);
        }
        m_dirty = true;
        return 0;
    }

    case WM_DPICHANGED: {
        m_scale = (float)HIWORD(wp) / 96.f;
        auto* r = (RECT*)lp;
        SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        updateSize();
        if (onEvent) { Event e; e.type = EvType::DpiChanged; e.pos = m_sizeDip; onEvent(e); }
        m_dirty = true;
        return 0;
    }

    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(hwnd, &ps);
        EndPaint(hwnd, &ps);
        m_dirty = true;   // 真正绘制交给主循环，避免重入
        return 0;
    }

    // ---- 输入 ----
    case WM_MOUSEMOVE: {
        if (!m_trackingLeave) {
            TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
            m_trackingLeave = true;
        }
        if (onEvent) onEvent(makeEvent(EvType::MouseMove, lp));
        return 0;
    }

    case WM_MOUSELEAVE:
        m_trackingLeave = false;
        if (onEvent) { Event e; e.type = EvType::MouseLeave; onEvent(e); }
        return 0;

    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: {
        SetCapture(hwnd);
        SetFocus(hwnd);
        if (onEvent) {
            Event e = makeEvent(EvType::MouseDown, lp);
            e.button = msg == WM_LBUTTONDOWN ? 0 : (msg == WM_RBUTTONDOWN ? 1 : 2);
            onEvent(e);
        }
        return 0;
    }

    case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP: {
        ReleaseCapture();
        if (onEvent) {
            Event e = makeEvent(EvType::MouseUp, lp);
            e.button = msg == WM_LBUTTONUP ? 0 : (msg == WM_RBUTTONUP ? 1 : 2);
            onEvent(e);
        }
        return 0;
    }

    case WM_LBUTTONDBLCLK: {
        if (onEvent) {
            Event e = makeEvent(EvType::MouseDown, lp);
            e.button = 0; e.key = 1;   // key=1 标记双击
            onEvent(e);
        }
        return 0;
    }

    case WM_MOUSEWHEEL: {
        if (onEvent) {
            POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(hwnd, &p);
            Event e;
            e.type = EvType::MouseWheel;
            e.pos = Vec2{p.x / m_scale, p.y / m_scale};
            e.wheel = (float)GET_WHEEL_DELTA_WPARAM(wp) / (float)WHEEL_DELTA;
            int m = mods();
            e.shift = (m & 1) != 0; e.ctrl = (m & 2) != 0; e.alt = (m & 4) != 0;
            onEvent(e);
        }
        return 0;
    }

    case WM_KEYDOWN: case WM_SYSKEYDOWN: {
        if (onEvent) {
            Event e;
            e.type = EvType::KeyDown;
            e.key = (int)wp;
            int m = mods();
            e.shift = (m & 1) != 0; e.ctrl = (m & 2) != 0; e.alt = (m & 4) != 0;
            onEvent(e);
        }
        // Alt 不吞掉，交给 DefWindowProc 处理系统菜单
        if (wp == VK_F4 && (GetKeyState(VK_MENU) & 0x8000)) break;
        return 0;
    }

    case WM_KEYUP: {
        if (onEvent) {
            Event e; e.type = EvType::KeyUp; e.key = (int)wp;
            onEvent(e);
        }
        return 0;
    }

    case WM_CHAR: {
        if (onEvent) {
            Event e; e.type = EvType::Char; e.ch = (wchar_t)wp;
            onEvent(e);
        }
        return 0;
    }

    case WM_ACTIVATE:
        m_active = LOWORD(wp) != WA_INACTIVE;
        if (onEvent) { Event e; e.type = m_active ? EvType::Resize : EvType::FocusLost; onEvent(e); }
        m_dirty = true;
        return 0;

    case WM_SETTINGCHANGE:
    case WM_THEMECHANGED:
        m_dirty = true;
        return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        m_quit = true;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ------------------------------------------------------------
int Window::run() {
    m_clock.last = 0;
    MSG msg;

    while (!m_quit) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) { m_quit = true; break; }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (m_quit) break;

        m_clock.tick(now());
        float dt = m_clock.dt;

        bool animating = onFrame ? onFrame(dt) : false;

        if (animating || m_dirty || m_firstFrame) {
            if (onPaint) onPaint();
            m_dirty = false;
            m_firstFrame = false;
            DwmFlush();     // 锁垂直同步，避免撕裂与空转
        } else {
            // 完全空闲：阻塞在消息队列，CPU 占用归零
            MsgWaitForMultipleObjectsEx(0, nullptr, 1000, QS_ALLINPUT, 0);
            m_clock.last = 0;   // 唤醒后重置时间基准，防止弹簧跳变
        }
    }
    return 0;
}

} // namespace fp
