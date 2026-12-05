# fp-native

**Win32 + Direct2D + DirectWrite + DWM 的手写 Windows UI 工具库。**
没有 Qt、没有 Electron、没有 WebView —— 只有系统 API 和自己画的每一像素。

从 [File Pilot](https://github.com/WuXiaoMuer) 的原生界面里抽出来的通用层。

---

## 为什么要单独一个库

任何 UI 系统，剥到最底层只剩五件事。这个库就是按这五层建的，每一层都能单独替换。

| 层 | 本质 | 本库的实现 |
|---|---|---|
| **像素** | 屏幕上的一块位图，由 GPU 合成 | `ID2D1HwndRenderTarget`，DWM 负责圆角/阴影/系统材质 |
| **时间** | 所有可见属性的自变量 | `Window::run()` 的帧循环，`dt` 由 `QueryPerformanceCounter` 提供 |
| **状态** | 一棵视图树 + 每个节点的时间可变属性 | `View` 基类 + 调用方持有的 retained 状态 |
| **输入** | 消息队列 → 归一化事件流 | `WM_*` → `Event{类型, 坐标(DIP), 修饰键}` |
| **动画** | **不是时间线，是向目标收敛的物理过程** | 半隐式欧拉弹簧积分 |

---

## 核心决策：隐式弹簧动画，而不是关键帧时间线

传统做法是「播放一段 300ms 的曲线」。这里不用。每个可动属性都是三元组：

```
value    当前值
velocity 当前速度
target   目标值
```

每帧做一次物理积分（内部 1/480s 子步进，保证高刚度下稳定）：

```
a = -k·(x - target) - c·v
v += a·dt
x += v·dt
```

好处不是「省代码」，而是**行为正确**：

- 目标中途改变时**速度天然连续**。鼠标快速划过 10 行，不会每行都从头重启动画——这是时间线方案必须手写「打断/接管」逻辑才能达到的效果。
- 阻尼比直接控制手感：`c < 2√k` 回弹，`= 2√k` 临界阻尼（不过冲，用于颜色），`> 2√k` 迟滞。
- 与帧率解耦（60Hz 和 240Hz 下同样的墙钟时间收敛到同一位置）。

代码在 `include/fp/core.h` 的 `Animated<T>`，`T` 可以是 `float` / `Vec2` / `Color`。

**颜色也是动画**：主题不是「两套配色硬切」。每个语义化令牌（`TokBg` / `TokText` / `TokAccent`…）都是 `Animated<Color>`，切主题时所有颜色做临界阻尼过渡，不会出现中间态的怪色。

---

## 目录结构

```
fp-native/
├── include/fp/          公共 API（头文件即接口）
│   ├── core.h           纯计算层：几何 / 颜色 / 缓动 / 弹簧动画 / 时钟（无平台依赖）
│   ├── render.h         Direct2D + DirectWrite 封装：圆角、渐变、软阴影、文本、裁剪栈
│   ├── ui.h             设计令牌 / 主题 / 自绘按钮 / 滚动条 / 文本工具
│   └── window.h         Win32 平台层：无边框窗口、DWM 材质、DPI、输入归一化、vsync 帧循环
├── src/                 对应的 .cpp
├── examples/demo.cpp    最小示例：自绘按钮 + 弹簧动画
├── tests/               纯计算层的回归测试（不开窗口，CI 直接跑）
└── CMakeLists.txt
```

---

## 快速上手

### CMake 依赖方式

```cmake
find_package(fp_native REQUIRED)
target_link_libraries(my_app PRIVATE fp_native::fp_native)
```

或者直接源码引入：

```cmake
add_subdirectory(fp-native)
target_link_libraries(my_app PRIVATE fp_native::fp_native)
```

### 最小程序

```cpp
#include "fp/window.h"
#include "fp/ui.h"
#include "fp/render.h"

using namespace fp;

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    Window win;
    AnimatedTheme theme;
    theme.snapTo(themeDark());

    win.onPaint = [&] {
        Painter& p = win.painter;
        p.begin();
        p.fillRect(p.bounds(), theme[TokBg]);
        p.drawText(L"Hello", Rect{24, 24, 300, 32}, fonts::ui(20, 600), theme[TokText]);
        p.end();
    };
    win.onFrame = [&](float dt) { return theme.update(dt); };

    win.create(L"demo", 520, 320);
    win.show();
    win.run();
    return 0;
}
```

完整示例见 `examples/demo.cpp`。

---

## 本地构建

### 方式一：CMake（推荐）

需要 CMake ≥ 3.20 和一个 C++17 编译器。

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

MSVC 用户先开一个「Developer Command Prompt」，然后直接：

```bat
cmake -S . -B build -G Ninja
cmake --build build
```

### 方式二：零安装快速路径（MinGW-w64）

不想装 CMake 的话，直接用 g++：

```bat
g++ -std=c++17 -O2 -DUNICODE -D_UNICODE -municode -mwindows ^
    -Iinclude src\render.cpp src\ui.cpp src\window.cpp ^
    -o fp_demo.exe ^
    -ld2d1 -ldwrite -ldwmapi -lole32 -lshell32 -lshlwapi -lwindowscodecs -luuid -lgdi32
```

> **注意**：`-DUNICODE -D_UNICODE` 必须加。缺了它，Windows 头文件里的 `IDC_ARROW` / `IDI_APPLICATION` 会退化成 ANSI 宏，传给 `LoadCursorW` / `LoadIconW` 直接编译失败。

---

## 设计令牌

所有绘制只引用语义化令牌，不写死颜色，主题切换就只是把令牌值做一次弹簧过渡。

```cpp
enum Tok {
    TokBg, TokBgElevated, TokBgSidebar, TokBgTopBar, TokBgInput,
    TokBgRowHover, TokBgRowSel, TokBgRowSelSoft,
    TokStroke, TokStrokeSoft, TokDivider,
    TokText, TokTextDim, TokTextFaint,
    TokAccent, TokAccentSoft, TokAccentText,
    TokShadow, TokScrollThumb, TokScrollThumbHover,
    TokBtnHover, TokBtnPress, TokDanger,
    TokCount
};
```

---

## 自动化

| 工作流 | 触发 | 做什么 |
|---|---|---|
| `.github/workflows/ci.yml` | push / PR | Windows MSVC + MinGW-w64 构建与测试；Linux/macOS 编译可移植的纯计算层并跑测试；clang-format 检查；clang-tidy 静态分析 |
| `.github/workflows/release.yml` | 打 `v*` tag | 多平台构建 → CTest → 安装 → 打包 → 校验和 → 发 Release |

上游只发源码，本库是 header + 静态库，随包附 `SHA256SUMS`。

---

## 实现中踩到的坑（值得记下来）

1. **`WM_NCCALCSIZE` 返回 0 只改客户区矩形，不阻止 DWM 画 caption。** DWM 在窗口首次合成前就缓存了非客户区状态，之后只有 frame 变化才重算——所以首帧会残留系统标题栏，直到最大化/还原把它顶掉。修法：把 DWM 材质设置提到 `ShowWindow` 之前，并在 `ShowWindow` 前调一次 `SetWindowPos(..., SWP_FRAMECHANGED)`。另外最大化时**不能**把 `WM_NCCALCSIZE` 交给 `DefWindowProc`（那会把标题栏区域原样还回来），要自己按 `SM_CXSIZEFRAME + SM_CXPADDEDBORDER` 内缩。

2. **`DwmExtendFrameIntoClientArea(-1)` 会让 DWM 在整个客户区上再画一遍系统标题栏**，与自绘标题栏重叠。正确做法是 MARGINS 全 0，材质只走 `DWMWA_SYSTEMBACKDROP_TYPE`。

3. **`D2DERR_RECREATE_TARGET` 时必须通知上层释放所有 RT 绑定资源**。否则缓存的 `ID2D1Bitmap`（Shell 图标）会二次 `Release`，直接踩烂堆，表现为随机 `0xC0000374`。本库用 `Painter::onRecreate` 回调解决。

4. **`CreateTextLayout` 的 `maxWidth` 绝不能用 `1e9` 这类哨兵值**。DWrite 会按这个宽度预留行缓冲，瞬间吃掉巨量内存。所有测量入口都 clamp 到 8192。

5. **mingw + msvcrt 的 `swprintf` 里 `%s` 是窄字符串**，传 `wchar_t*` 只会输出第一个字符。全部改用 `%ls`。

6. **GCC 14.2 mingw 在 `-O0` 下对 `return s.substr(0, pos)` 这条路径生成了 `ud2`**（未定义指令），触发 `SIGILL`。换成 `resize` 就地截断后正常。

7. **无边框窗口不注册 `CS_DBLCLKS` 就永远收不到 `WM_LBUTTONDBLCLK`。** 双击看起来「时好时坏」，本质是系统只发两次 `WM_LBUTTONDOWN`。注册窗口类时补上即可。

---

## 已知限制

- 只支持 Windows。`core.h` 是纯计算、可以编到别的平台，但 `render` / `window` / `ui` 依赖 Win32。
- 毛玻璃用 DWM 系统材质，不做 D2D 高斯模糊（那需要 `ID2D1Effect` + 背景捕获，另开一条渲染路径）。
- 不做文本输入控件和布局引擎——这两块留给上层，库只提供绘制、输入归一化和动画原语。

---

## 许可

MIT
