// ============================================================
//  core.h — 纯计算层：几何 / 颜色 / 缓动 / 隐式动画 / 时间
//  不依赖任何平台 API，可单测
// ============================================================
#pragma once
#include <cmath>
#include <algorithm>
#include <cstdint>

namespace fp {

// ------------------------------------------------------------
//  基础数学
// ------------------------------------------------------------
constexpr float kPi = 3.14159265358979f;

inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float lerpf(float a, float b, float t)    { return a + (b - a) * t; }
inline float signf(float v)                      { return v < 0 ? -1.f : (v > 0 ? 1.f : 0.f); }
inline float smoothstep(float t)                 { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }

struct Vec2 {
    float x = 0, y = 0;
    Vec2() = default;
    Vec2(float x_, float y_) : x(x_), y(y_) {}
    Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
    Vec2 operator/(float s) const { return {x / s, y / s}; }
    Vec2& operator+=(Vec2 o) { x += o.x; y += o.y; return *this; }
    Vec2& operator-=(Vec2 o) { x -= o.x; y -= o.y; return *this; }
    float length() const { return std::sqrt(x * x + y * y); }
    Vec2 normalized() const { float l = length(); return l > 1e-6f ? Vec2{x / l, y / l} : Vec2{0, 0}; }
    bool operator==(Vec2 o) const { return x == o.x && y == o.y; }
};

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    Rect() = default;
    Rect(float x_, float y_, float w_, float h_) : x(x_), y(y_), w(w_), h(h_) {}

    static Rect fromLTRB(float l, float t, float r, float b) { return {l, t, r - l, b - t}; }

    float right()  const { return x + w; }
    float bottom() const { return y + h; }
    Vec2  center() const { return {x + w * 0.5f, y + h * 0.5f}; }
    Vec2  origin() const { return {x, y}; }
    Vec2  size()   const { return {w, h}; }

    bool contains(Vec2 p) const { return p.x >= x && p.x < right() && p.y >= y && p.y < bottom(); }
    bool empty() const { return w <= 0 || h <= 0; }

    Rect inset(float d) const { return {x + d, y + d, w - 2 * d, h - 2 * d}; }
    Rect inset(float l, float t, float r, float b) const { return {x + l, y + t, w - l - r, h - t - b}; }
    Rect insetX(float d) const { return {x + d, y, w - 2 * d, h}; }
    Rect insetY(float d) const { return {x, y + d, w, h - 2 * d}; }
    Rect offset(float dx, float dy) const { return {x + dx, y + dy, w, h}; }
    Rect offset(Vec2 d) const { return {x + d.x, y + d.y, w, h}; }

    Rect intersect(Rect o) const {
        float l = std::max(x, o.x), t = std::max(y, o.y);
        float r = std::min(right(), o.right()), b = std::min(bottom(), o.bottom());
        return {l, t, std::max(0.f, r - l), std::max(0.f, b - t)};
    }
    bool intersects(Rect o) const {
        return x < o.right() && right() > o.x && y < o.bottom() && bottom() > o.y;
    }
    // 以中心缩放
    Rect scaledAboutCenter(float s) const {
        float nw = w * s, nh = h * s;
        return {x + (w - nw) * 0.5f, y + (h - nh) * 0.5f, nw, nh};
    }
    // 取整到物理像素（避免模糊）
    Rect snapped() const {
        float l = std::floor(x + 0.5f), t = std::floor(y + 0.5f);
        float r = std::floor(right() + 0.5f), b = std::floor(bottom() + 0.5f);
        return {l, t, r - l, b - t};
    }
};

// ------------------------------------------------------------
//  颜色（线性 sRGB 的近似：直接在 sRGB 空间混合，UI 场景够用）
// ------------------------------------------------------------
struct Color {
    float r = 0, g = 0, b = 0, a = 1;
    Color() = default;
    Color(float r_, float g_, float b_, float a_ = 1.f) : r(r_), g(g_), b(b_), a(a_) {}

    static Color hex(uint32_t rgb, float alpha = 1.f) {
        return {((rgb >> 16) & 0xFF) / 255.f, ((rgb >> 8) & 0xFF) / 255.f, (rgb & 0xFF) / 255.f, alpha};
    }
    Color withA(float na) const { return {r, g, b, na}; }
    Color mulA(float k) const { return {r, g, b, a * k}; }

    Color operator+(Color o) const { return {r + o.r, g + o.g, b + o.b, a + o.a}; }
    Color operator-(Color o) const { return {r - o.r, g - o.g, b - o.b, a - o.a}; }
    Color operator*(float s) const { return {r * s, g * s, b * s, a * s}; }
    bool operator==(const Color& o) const { return r == o.r && g == o.g && b == o.b && a == o.a; }
    bool operator!=(const Color& o) const { return !(*this == o); }

    // 线性插值（含 alpha），用于主题过渡
    Color mix(Color o, float t) const {
        return {lerpf(r, o.r, t), lerpf(g, o.g, t), lerpf(b, o.b, t), lerpf(a, o.a, t)};
    }
    Color lighten(float k) const { return mix(Color{1, 1, 1, a}, k); }
    Color darken(float k)  const { return mix(Color{0, 0, 0, a}, k); }
};

// ------------------------------------------------------------
//  缓动（只用于一次性 tween，弹簧动画不用这些）
// ------------------------------------------------------------
namespace ease {
inline float outCubic(float t)   { t = clampf(t, 0, 1); float u = 1 - t; return 1 - u * u * u; }
inline float outQuint(float t)   { t = clampf(t, 0, 1); float u = 1 - t; return 1 - u * u * u * u * u; }
inline float outExpo(float t)    { t = clampf(t, 0, 1); return t >= 1 ? 1 : static_cast<float>(1 - std::pow(2.f, -10 * t)); }
inline float inOutCubic(float t) {
    t = clampf(t, 0, 1);
    return t < 0.5f ? 4 * t * t * t : static_cast<float>(1 - std::pow(-2 * t + 2, 3) / 2);
}
inline float outBack(float t, float s = 1.70158f) {
    t = clampf(t, 0, 1);
    float c3 = s + 1;
    return static_cast<float>(1 + c3 * std::pow(t - 1, 3) + s * std::pow(t - 1, 2));
}
} // namespace ease

// ------------------------------------------------------------
//  隐式动画：所有可见属性都是一个朝目标收敛的弹簧
//
//  第一性原理：UI 动画的本质不是"播放一段曲线"，而是
//  "值从当前状态平滑迁移到新目标，且迁移过程遵守惯性"。
//  因此只需要 (value, velocity, target) 三个量 + 物理积分。
//
//  好处：
//   · 目标中途改变无需重启动画，速度天然连续（鼠标快速划过不抖）
//   · 阻尼比控制手感：<1 回弹，=1 临界（不过冲），>1 迟滞
//   · 与帧率无关（内部子步进）
// ------------------------------------------------------------
struct Spring {
    float stiffness = 520.f;   // k
    float damping   = 34.f;    // c
    float mass      = 1.f;

    static Spring snappy()   { return {620.f, 40.f, 1.f}; }   // 快、几乎无过冲
    static Spring bouncy()   { return {420.f, 22.f, 1.f}; }   // 有回弹
    static Spring gentle()   { return {240.f, 26.f, 1.f}; }   // 柔和
    static Spring instant()  { return {4000.f, 200.f, 1.f}; } // 近似瞬变
    static Spring critical(float k) { return {k, 2.f * std::sqrt(k), 1.f}; } // 不过冲
};

template <class T>
struct Animated {
    T value{}, target{};
    T velocity{};
    Spring spring = Spring::snappy();
    bool active = false;

    Animated() = default;
    explicit Animated(T v) : value(v), target(v) {}

    void snap(T v) { value = v; target = v; velocity = T{}; active = false; }
    void set(T t) {
        if (t == target) return;
        target = t;
        active = true;
    }
    // 直接设值并保留速度（用于拖拽：拖拽时值是外部给定的，但要留下速度做惯性）
    void setDirect(T v) { value = v; target = v; }

    // 返回 true 表示本帧值发生变化
    bool update(float dt) {
        if (!active) return false;
        // 子步进保证高刚度下稳定（刚度 4000 时 1/60 会炸）
        const float h = 1.f / 480.f;
        float remain = clampf(dt, 0.f, 0.1f);
        while (remain > 0.f) {
            float step = std::min(h, remain);
            T accel = (target - value) * (spring.stiffness / spring.mass) - velocity * (spring.damping / spring.mass);
            velocity = velocity + accel * step;
            value = value + velocity * step;
            remain -= step;
        }
        // 收敛判定：位移足够小且速度足够小
        T d = target - value;
        if (dist2(d) < 0.0009f && dist2(velocity) < 0.0009f) {
            value = target;
            velocity = T{};
            active = false;
        }
        return true;
    }

    bool settling() const { return active; }

private:
    static float dist2(const T& v) { return v.x * v.x + v.y * v.y; }
};

// float / Color 需要不同的收敛度量，做特化
template <>
inline float Animated<float>::dist2(const float& v) { return v * v; }
template <>
inline float Animated<Color>::dist2(const Color& v) {
    // 颜色按通道最大偏差判断，位移用 rgb 差
    float d = std::max({std::fabs(v.r), std::fabs(v.g), std::fabs(v.b), std::fabs(v.a)});
    return d * d;
}

using AnimF  = Animated<float>;
using AnimV2 = Animated<Vec2>;
using AnimC  = Animated<Color>;

// ------------------------------------------------------------
//  简单补间（时长 + 缓动），用于必须精确控时长的场合
// ------------------------------------------------------------
template <class T>
struct Tween {
    T from{}, to{};
    float t = 0, duration = 0.25f;
    bool playing = false;
    float (*curve)(float) = &ease::outCubic;

    void play(T from_, T to_, float dur, float (*c)(float) = &ease::outCubic) {
        from = from_; to = to_; duration = dur; curve = c; t = 0; playing = true;
    }
    bool update(float dt) {
        if (!playing) return false;
        t += dt;
        if (t >= duration) { t = duration; playing = false; }
        return true;
    }
    float progress() const { return duration <= 0 ? 1.f : curve(t / duration); }
};

// ------------------------------------------------------------
//  时间
// ------------------------------------------------------------
struct Clock {
    double last = 0;
    float  dt = 0;
    double elapsed = 0;

    void tick(double now) {
        if (last == 0) { last = now; dt = 0; return; }
        dt = (float)(now - last);
        last = now;
        if (dt > 0.1f) dt = 0.1f;   // 掉帧钳制，避免弹簧爆炸
        if (dt < 0) dt = 0;
        elapsed += dt;
    }
};

} // namespace fp
