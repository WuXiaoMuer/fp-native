# ============================================================
#  示例：最小可用窗口 —— 自绘一个带圆角和弹簧动画的按钮
# ============================================================
add_executable(fp_demo demo.cpp)
target_link_libraries(fp_demo PRIVATE fp_native::fp_native)
set_target_properties(fp_demo PROPERTIES
    WIN32_EXECUTABLE TRUE
    OUTPUT_NAME fp_demo
)

#  MinGW：库把 UNICODE 定义为 PUBLIC，GUI 入口就得是 wWinMain，
#  链接器也要 -municode 才去找它（否则找 WinMain，报 undefined reference）。
#  MSVC 不需要这个开关。
if(MINGW)
    target_link_options(fp_demo PRIVATE -municode)
endif()
