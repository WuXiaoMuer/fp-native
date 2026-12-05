# ============================================================
#  测试：core.h 的纯计算层（几何 / 颜色 / 弹簧）无需窗口，可直接跑
# ============================================================
add_executable(fp_core_tests core_test.cpp)
target_link_libraries(fp_core_tests PRIVATE fp_native::fp_native)
add_test(NAME fp_core_tests COMMAND fp_core_tests)

add_executable(fp_geometry_tests geometry_test.cpp)
target_link_libraries(fp_geometry_tests PRIVATE fp_native::fp_native)
add_test(NAME fp_geometry_tests COMMAND fp_geometry_tests)
