// ============================================================
//  demo.cpp — fp-native 最小示例
//
//  展示：创建无边框窗口、自绘按钮、弹簧动画、主题、命中测试。
// ============================================================
#include "fp/window.h"
#include "fp/ui.h"
#include "fp/render.h"

#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <string>

using namespace fp;

namespace {

struct Demo {
    Window win;
    Painter painter;
    AnimatedTheme theme;
    Button button;
    int clicks = 0;
    bool ready = false;

    void run() {
        theme.snapTo(themeDark());

        button.label = L"Click me";
        button.glyph = L"\uE72E"; // Segoe Fluent Icons
        button.glyphSize = 16.f;
        button.fontSize = 14.f;

        win.onPaint = [this] { paint(); };
        win.onFrame = [this](float dt) { return frame(dt); };
        win.onEvent = [this](const Event& e) { handle(e); };
        win.onHitTest = [](int, int) { return HTCLIENT; };

        if(!win.create(L"fp-native demo", 520, 320))
            return;

        painter.init(win.hwnd(), win.scale());
        painter.onRecreate = [this] {
            // 设备丢失后所有绑定到旧 RT 的资源必须释放
            ready = true;
        };
        ready = true;

        win.setDarkMode(true);
        win.setBackdrop(2); // Acrylic
        win.show();
        win.run();
    }

    bool frame(float dt) {
        bool a = button.update(dt);
        a |= theme.update(dt);
        if(a)
            win.invalidate();
        return a;
    }

    void paint() {
        painter.begin();
        Rect r{0.f, 0.f, painter.rt() ? painter.rt()->GetPixelSize().width : 0.f,
               painter.rt() ? painter.rt()->GetPixelSize().height : 0.f};
        if(r.w <= 0 || r.h <= 0) {
            painter.end();
            return;
        }

        painter.fillRect(r, theme[TokBg]);

        painter.drawText(L"fp-native", Rect{28.f, 24.f, 300.f, 32.f}, fonts::ui(20.f, 600),
                         theme[TokText]);
        painter.drawText(L"Win32 + Direct2D + DirectWrite, no Qt, no WebView.",
                         Rect{28.f, 54.f, 460.f, 22.f}, fonts::ui(13.f), theme[TokTextDim]);

        button.bounds = Rect{28.f, 100.f, 160.f, 40.f};
        button.paint(painter, theme, false);

        painter.drawText(L"Clicks: " + std::to_wstring(clicks), Rect{28.f, 168.f, 200.f, 22.f},
                         fonts::ui(13.f), theme[TokTextDim]);

        painter.end();
    }

    void handle(const Event& e) {
        switch(e.type) {
        case EvType::MouseMove: {
            bool h = button.hit(e.pos);
            if(h != button.hover) {
                button.setHover(h);
                win.invalidate();
            }
            break;
        }
        case EvType::MouseDown: {
            if(button.hit(e.pos)) {
                button.setPress(true);
                win.invalidate();
            }
            break;
        }
        case EvType::MouseUp: {
            if(button.press) {
                button.setPress(false);
                if(button.hit(e.pos))
                    ++clicks;
                win.invalidate();
            }
            break;
        }
        case EvType::MouseLeave: {
            if(button.hover) {
                button.setHover(false);
                win.invalidate();
            }
            break;
        }
        case EvType::KeyDown: {
            if(e.key == VK_ESCAPE)
                win.requestQuit();
            break;
        }
        default:
            break;
        }
    }
};

} // namespace

//  -mwindows 要求入口是 WinMain（ANSI）/ wWinMain（Unicode）。
//  库把 UNICODE 定义为 PUBLIC，所以这里用 wWinMain 与之匹配。
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    {
        Demo d;
        d.run();
    }
    CoUninitialize();
    return 0;
}
