cmake_minimum_required(VERSION 3.20)

project(fp_native
  VERSION       0.1.0
  LANGUAGES     CXX
  DESCRIPTION   "Hand-written Win32 + Direct2D + DirectWrite + DWM UI toolkit"
  HOMEPAGE_URL  "https://github.com/WuXiaoMuer/fp-native")

# ============================================================
#  选项
# ============================================================
option(FP_NATIVE_BUILD_SHARED "Build as a shared library"      OFF)
option(FP_NATIVE_BUILD_TESTS  "Build the test suite"            ON)
option(FP_NATIVE_BUILD_EXAMPLES "Build the examples"            ON)
option(FP_NATIVE_BUILD_CORE_ONLY "Build only the portable core" OFF)
option(FP_NATIVE_INSTALL      "Generate install/export targets" ON)
option(FP_NATIVE_WERROR       "Treat warnings as errors"        OFF)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

# ============================================================
#  平台
#
#  render / window / ui 依赖 Win32；只有 core.h 是纯计算、可以编到别的平台。
#  FP_NATIVE_BUILD_CORE_ONLY=ON 时放宽这个限制，只编 core 层。
# ============================================================
if(NOT WIN32 AND NOT FP_NATIVE_BUILD_CORE_ONLY)
    message(FATAL_ERROR
        "fp-native targets Windows only (Win32 + Direct2D + DirectWrite + DWM).\n"
        "Only the header-only core layer (fp/core.h) is portable.\n"
        "Configure with -DFP_NATIVE_BUILD_CORE_ONLY=ON to build just that.")
endif()

set(FP_NATIVE_SOURCES
    src/render.cpp
    src/ui.cpp
    src/window.cpp)

set(FP_NATIVE_HEADERS
    include/fp/core.h
    include/fp/render.h
    include/fp/ui.h
    include/fp/window.h)

# ============================================================
#  core 层：纯头文件，零平台依赖，可移植
# ============================================================
add_library(fp_native_core INTERFACE)
target_include_directories(fp_native_core INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(fp_native_core INTERFACE cxx_std_17)

# ============================================================
#  主库
# ============================================================
if(FP_NATIVE_BUILD_CORE_ONLY)
    add_library(fp_native INTERFACE)
    target_link_libraries(fp_native INTERFACE fp_native_core)
    set(FP_NATIVE_SOURCES "")
elseif(FP_NATIVE_BUILD_SHARED)
    add_library(fp_native SHARED ${FP_NATIVE_SOURCES})
    # 源码里没有 __declspec 导出宏：自动导出全部符号，零改动支持 DLL。
    set_target_properties(fp_native PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
else()
    add_library(fp_native STATIC ${FP_NATIVE_SOURCES})
endif()

add_library(fp_native::fp_native ALIAS fp_native)

#  An INTERFACE target (the core-only mode) takes INTERFACE properties, not PUBLIC ones: CMake refuses
#  "target_include_directories may only set INTERFACE properties on INTERFACE targets".
if(FP_NATIVE_BUILD_CORE_ONLY)
    set(FP_NATIVE_SCOPE INTERFACE)
else()
    set(FP_NATIVE_SCOPE PUBLIC)
endif()

target_include_directories(fp_native ${FP_NATIVE_SCOPE}
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(fp_native ${FP_NATIVE_SCOPE} cxx_std_17)

# ------------------------------------------------------------
#  可移植性宏（三条都是实测踩出来的硬前提，缺一个就编不过）
#
#  UNICODE / _UNICODE
#      window.cpp 里 LoadCursorW(nullptr, IDC_ARROW) 和 LoadIconW(nullptr,
#      IDI_APPLICATION) 在没有 UNICODE 时，IDC_ARROW 是 ANSI 宏，传给 W 版 API
#      直接类型不匹配。
#  NOMINMAX
#      windows.h 把 min/max 定义成宏，会毁掉 render.cpp 里所有 std::min/std::max。
#  WIN32_LEAN_AND_MEAN
#      少拉一堆用不到的 Win32 头。
# ------------------------------------------------------------
target_compile_definitions(fp_native ${FP_NATIVE_SCOPE}
    UNICODE
    _UNICODE
    NOMINMAX
    WIN32_LEAN_AND_MEAN)

#  源文件是 UTF-8 无 BOM。MSVC 默认按 ANSI 代码页读，中文注释会变成语法错误。
#  In the core-only mode `fp_native` is an INTERFACE target: it has no sources, so PRIVATE options would not
#  reach a compiler at all — but CMake rejects them outright. Warnings the build is judged on therefore live
#  on the test and example targets in that mode (tests/CMakeLists.txt sets them there).
if(FP_NATIVE_BUILD_CORE_ONLY)
    #  Nothing to compile in the library itself.
elseif(MSVC)
    target_compile_options(fp_native ${FP_NATIVE_SCOPE} /utf-8)
    target_compile_options(fp_native PRIVATE /W4 /permissive-)
    if(FP_NATIVE_WERROR)
        target_compile_options(fp_native PRIVATE /WX)
    endif()
else()
    target_compile_options(fp_native PRIVATE -Wall -Wextra)
    if(FP_NATIVE_WERROR)
        target_compile_options(fp_native PRIVATE -Werror)
    endif()
endif()
#  The /utf-8 flag decides how MSVC reads the Chinese comments in the sources. It has to be there in every
#  mode, including core-only (the headers carry those comments).
if(MSVC AND FP_NATIVE_BUILD_CORE_ONLY)
    target_compile_options(fp_native INTERFACE /utf-8)
endif()

#  系统库：d2d1 / dwrite / dwmapi / ole32 / uuid / gdi32
if(WIN32 AND NOT FP_NATIVE_BUILD_CORE_ONLY)
    target_link_libraries(fp_native PUBLIC d2d1 dwrite dwmapi ole32 uuid gdi32 user32)
endif()

set_target_properties(fp_native PROPERTIES
    OUTPUT_NAME fp_native
    DEBUG_POSTFIX d
)

#  VERSION/SOVERSION only mean something for a shared library. On a static one some generators emit an
#  exported target without IMPORTED_LOCATION, and the downstream find_package() then fails at configure time
#  ("IMPORTED_LOCATION not set for imported target").
if(FP_NATIVE_BUILD_SHARED)
    set_target_properties(fp_native PROPERTIES
        VERSION   ${PROJECT_VERSION}
        SOVERSION ${PROJECT_VERSION_MAJOR})
endif()

# ============================================================
#  安装与导出
# ============================================================
if(FP_NATIVE_INSTALL AND NOT FP_NATIVE_BUILD_CORE_ONLY)
    install(TARGETS fp_native
        EXPORT fp_nativeTargets
        ARCHIVE  DESTINATION ${CMAKE_INSTALL_LIBDIR}
        LIBRARY  DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME  DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(DIRECTORY include/fp DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

    install(EXPORT fp_nativeTargets
        FILE      fp_nativeTargets.cmake
        NAMESPACE fp_native::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/fp_native)

    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/fp_nativeConfigVersion.cmake"
        VERSION       ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion)
    configure_package_config_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/fp_nativeConfig.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/fp_nativeConfig.cmake"
        INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/fp_native)
    install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/fp_nativeConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/fp_nativeConfigVersion.cmake"
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/fp_native)

    #  供下游 find_package(fp_native) 使用（构建树内）
    export(EXPORT fp_nativeTargets
        FILE "${CMAKE_CURRENT_BINARY_DIR}/fp_nativeTargets.cmake"
        NAMESPACE fp_native::)
endif()

# ============================================================
#  示例与测试
# ============================================================
if(FP_NATIVE_BUILD_EXAMPLES AND WIN32 AND NOT FP_NATIVE_BUILD_CORE_ONLY)
    add_subdirectory(examples)
endif()
if(FP_NATIVE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
