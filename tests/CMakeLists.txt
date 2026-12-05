# ============================================================
#  测试：core.h 的纯计算层（几何 / 颜色 / 弹簧）不需要窗口，可直接跑。
#
#  core-only 模式下库本身是 INTERFACE（没有编译单元），所以警告开关落在
#  这些测试目标上，CI 的严格性才不会因为模式的切换而丢掉。
# ============================================================
add_executable(fp_core_tests core_test.cpp)
target_link_libraries(fp_core_tests PRIVATE fp_native::fp_native)
add_test(NAME fp_core_tests COMMAND fp_core_tests)

add_executable(fp_geometry_tests geometry_test.cpp)
target_link_libraries(fp_geometry_tests PRIVATE fp_native::fp_native)
add_test(NAME fp_geometry_tests COMMAND fp_geometry_tests)

foreach(tgt fp_core_tests fp_geometry_tests)
    if(MSVC)
        target_compile_options(${tgt} PRIVATE /W4 /utf-8)
        if(FP_NATIVE_WERROR)
            target_compile_options(${tgt} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${tgt} PRIVATE -Wall -Wextra)
        if(FP_NATIVE_WERROR)
            target_compile_options(${tgt} PRIVATE -Werror)
        endif()
    endif()
endforeach()
