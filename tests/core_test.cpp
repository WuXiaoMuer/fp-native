// ============================================================
//  core_test.cpp — 弹簧动画与颜色的回归测试
//
//  这些是纯计算，不开窗口，CI 上可以直接跑。
// ============================================================
#include "fp/core.h"

#include <cstdio>
#include <cmath>

using namespace fp;

static int g_failed = 0;

#define CHECK(cond, msg)                                                                           \
    do {                                                                                           \
        if(!(cond)) {                                                                              \
            std::printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, msg);                            \
            ++g_failed;                                                                            \
        }                                                                                          \
    } while(0)

static bool near(float a, float b, float eps = 1e-3f) {
    return std::fabs(a - b) <= eps;
}

static void test_spring_converges() {
    std::printf("spring converges to target\n");
    AnimF a;
    a.spring = Spring::snappy();
    a.set(1.f);
    for(int i = 0; i < 600; ++i)
        a.update(1.f / 60.f);
    CHECK(near(a.value, 1.f), "value should reach the target");
    CHECK(!a.active, "should be settled");
}

static void test_spring_keeps_velocity_when_target_changes() {
    std::printf("spring keeps velocity when the target changes mid-flight\n");
    AnimF a;
    a.spring = Spring::snappy();
    a.set(1.f);
    for(int i = 0; i < 6; ++i)
        a.update(1.f / 60.f);
    const float v_before = a.velocity;
    a.set(0.f); // 中途改目标
    CHECK(a.velocity != 0.f, "velocity must not be reset to zero");
    CHECK(near(a.velocity, v_before, 0.5f), "velocity stays continuous");
}

static void test_critical_damping_does_not_overshoot() {
    std::printf("critical damping does not overshoot\n");
    AnimF a;
    a.spring = Spring::critical(300.f);
    a.set(1.f);
    float peak = 0.f;
    for(int i = 0; i < 600; ++i) {
        a.update(1.f / 60.f);
        if(a.value > peak)
            peak = a.value;
    }
    CHECK(peak <= 1.0001f, "critical damping must not exceed the target");
}

static void test_bouncy_overshoots() {
    std::printf("under-damped spring overshoots\n");
    AnimF a;
    a.spring = Spring::bouncy();
    a.set(1.f);
    float peak = 0.f;
    for(int i = 0; i < 600; ++i) {
        a.update(1.f / 60.f);
        if(a.value > peak)
            peak = a.value;
    }
    CHECK(peak > 1.01f, "bouncy spring should exceed the target");
}

static void test_frame_rate_independence() {
    std::printf("the same wall time converges the same way at any frame rate\n");
    AnimF slow, fast;
    slow.spring = Spring::snappy();
    fast.spring = Spring::snappy();
    slow.set(1.f);
    fast.set(1.f);
    for(int i = 0; i < 60; ++i)
        slow.update(1.f / 60.f);
    for(int i = 0; i < 240; ++i)
        fast.update(1.f / 240.f);
    CHECK(near(slow.value, fast.value, 0.02f), "values should match across frame rates");
}

static void test_color_mix() {
    std::printf("color mix\n");
    Color a = Color::hex(0x000000);
    Color b = Color::hex(0xFFFFFF);
    Color m = a.mix(b, 0.5f);
    CHECK(near(m.r, 0.5f, 0.01f), "r channel mid");
    CHECK(near(m.g, 0.5f, 0.01f), "g channel mid");
    CHECK(near(m.b, 0.5f, 0.01f), "b channel mid");
}

static void test_clamp_and_lerp() {
    std::printf("clamp and lerp\n");
    CHECK(near(clampf(5.f, 0.f, 1.f), 1.f), "clamp high");
    CHECK(near(clampf(-5.f, 0.f, 1.f), 0.f), "clamp low");
    CHECK(near(lerpf(0.f, 10.f, 0.25f), 2.5f), "lerp");
    CHECK(near(smoothstep(0.5f), 0.5f), "smoothstep midpoint");
}

static void test_color_spring_converges() {
    std::printf("color spring converges\n");
    AnimC c;
    c.spring = Spring::critical(300.f);
    c.set(Color::hex(0xFF0000));
    for(int i = 0; i < 600; ++i)
        c.update(1.f / 60.f);
    CHECK(near(c.value.r, 1.f, 0.01f), "red channel reaches 1");
    CHECK(near(c.value.g, 0.f, 0.01f), "green channel reaches 0");
    CHECK(!c.active, "should be settled");
}

static void test_clock_clamps_long_frames() {
    std::printf("clock clamps long frames\n");
    Clock c;
    c.tick(100.0); // 第一次：只记录起点，dt 为 0
    c.tick(110.0); // 10 秒的断帧
    // elapsed is a double; near() takes floats, so the cast is explicit (MSVC C4244 under /WX).
    CHECK(near(static_cast<float>(c.dt), 0.1f), "dt is clamped to 0.1s");
    CHECK(
        near(static_cast<float>(c.elapsed), 0.1f),
        "elapsed accumulates the clamped dt, not the raw gap");
}

int main() {
    std::printf("fp-native core tests\n");
    test_spring_converges();
    test_spring_keeps_velocity_when_target_changes();
    test_critical_damping_does_not_overshoot();
    test_bouncy_overshoots();
    test_frame_rate_independence();
    test_color_mix();
    test_clamp_and_lerp();
    test_color_spring_converges();
    test_clock_clamps_long_frames();

    if(g_failed == 0) {
        std::printf("all core tests passed\n");
        return 0;
    }
    std::printf("%d test(s) failed\n", g_failed);
    return 1;
}
