// ============================================================
//  geometry_test.cpp — 几何运算的回归测试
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

static bool near(float a, float b, float eps = 1e-4f) {
    return std::fabs(a - b) <= eps;
}

static void test_rect_basics() {
    std::printf("rect basics\n");
    Rect r{10.f, 20.f, 100.f, 50.f};
    CHECK(near(r.right(), 110.f), "right edge");
    CHECK(near(r.bottom(), 70.f), "bottom edge");
    CHECK(near(r.center().x, 60.f), "center x");
    CHECK(near(r.center().y, 45.f), "center y");
}

static void test_rect_contains() {
    std::printf("rect contains\n");
    Rect r{0.f, 0.f, 10.f, 10.f};
    CHECK(r.contains({5.f, 5.f}), "inside");
    CHECK(r.contains({0.f, 0.f}), "top-left corner is inside");
    CHECK(!r.contains({10.f, 5.f}), "right edge is outside (half-open)");
    CHECK(!r.contains({-1.f, 5.f}), "left of the rect");
}

static void test_rect_inset_and_offset() {
    std::printf("rect inset and offset\n");
    Rect r{10.f, 10.f, 100.f, 100.f};
    Rect i = r.inset(5.f);
    CHECK(near(i.x, 15.f) && near(i.y, 15.f), "inset moves the origin");
    CHECK(near(i.w, 90.f) && near(i.h, 90.f), "inset shrinks the size");
    Rect o = r.offset(5.f, -5.f);
    CHECK(near(o.x, 15.f) && near(o.y, 5.f), "offset moves the origin");
}

static void test_rect_intersect() {
    std::printf("rect intersect\n");
    Rect a{0.f, 0.f, 100.f, 100.f};
    Rect b{50.f, 50.f, 100.f, 100.f};
    Rect c = a.intersect(b);
    CHECK(near(c.x, 50.f) && near(c.y, 50.f), "intersection origin");
    CHECK(near(c.w, 50.f) && near(c.h, 50.f), "intersection size");
    Rect d = a.intersect(Rect{200.f, 200.f, 10.f, 10.f});
    CHECK(d.empty(), "disjoint rects give an empty intersection");
    CHECK(a.intersects(b), "overlapping rects intersect");
    CHECK(!a.intersects(Rect{200.f, 200.f, 10.f, 10.f}), "disjoint rects do not");
}

static void test_rect_snapped() {
    std::printf("rect snapped to whole pixels\n");
    Rect r{10.4f, 20.6f, 100.2f, 50.1f};
    Rect s = r.snapped();
    CHECK(near(s.x, 10.f), "snapped x");
    CHECK(near(s.y, 21.f), "snapped y");
    CHECK(near(s.w, 101.f), "snapped width");
}

static void test_scaled_about_center() {
    std::printf("rect scaled about its center\n");
    Rect r{0.f, 0.f, 100.f, 100.f};
    Rect s = r.scaledAboutCenter(0.5f);
    CHECK(near(s.w, 50.f) && near(s.h, 50.f), "size halves");
    CHECK(near(s.x, 25.f) && near(s.y, 25.f), "center is preserved");
}

static void test_vec2() {
    std::printf("vec2 math\n");
    Vec2 a{3.f, 4.f};
    CHECK(near(a.length(), 5.f), "length");
    Vec2 n = a.normalized();
    CHECK(near(n.length(), 1.f, 1e-4f), "normalized length is 1");
    Vec2 zero = Vec2{0.f, 0.f}.normalized();
    CHECK(near(zero.x, 0.f) && near(zero.y, 0.f), "normalizing a zero vector is safe");
}

int main() {
    std::printf("fp-native geometry tests\n");
    test_rect_basics();
    test_rect_contains();
    test_rect_inset_and_offset();
    test_rect_intersect();
    test_rect_snapped();
    test_scaled_about_center();
    test_vec2();

    if(g_failed == 0) {
        std::printf("all geometry tests passed\n");
        return 0;
    }
    std::printf("%d test(s) failed\n", g_failed);
    return 1;
}
