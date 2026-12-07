cmake_minimum_required(VERSION 3.24)
project(MinecraftNative LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "MinecraftNative requires a Windows target.")
endif()

set(JAVA_HOME "$ENV{JAVA_HOME}" CACHE PATH "JDK root used for JNI and JVMTI headers")
if(NOT EXISTS "${JAVA_HOME}/include/jni.h"
   OR NOT EXISTS "${JAVA_HOME}/include/jvmti.h"
   OR NOT EXISTS "${JAVA_HOME}/include/win32/jni_md.h")
    message(FATAL_ERROR "Set JAVA_HOME to a Windows JDK (JDK 8 recommended).")
endif()

include(FetchContent)
FetchContent_Declare(imgui
    URL https://codeload.github.com/ocornut/imgui/tar.gz/refs/tags/v1.91.9b
    URL_HASH SHA256=8e1bbc76c71d74fef2fb85db7e7ca8eba13d6a86623c54992b60162db554ffdb
)
FetchContent_MakeAvailable(imgui)

add_library(MinecraftNative SHARED
    src/dllmain.cpp
    src/game_sdk.cpp
    src/jvm_session.cpp
    src/overlay.cpp
    src/pause_menu.cpp
    src/radar_window.cpp
    src/runtime.cpp
    src/runtime.def
    src/swap_hook.cpp
    src/tick_hook.cpp
    src/tick_modules.cpp
    "${imgui_SOURCE_DIR}/imgui.cpp"
    "${imgui_SOURCE_DIR}/imgui_draw.cpp"
    "${imgui_SOURCE_DIR}/imgui_tables.cpp"
    "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_opengl2.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp"
)
target_include_directories(MinecraftNative PUBLIC include)
target_include_directories(MinecraftNative SYSTEM PRIVATE
    "${JAVA_HOME}/include" "${JAVA_HOME}/include/win32" "${imgui_SOURCE_DIR}"
)
target_link_libraries(MinecraftNative PRIVATE comctl32 dwmapi gdi32 imm32 opengl32 shell32 user32)
target_compile_features(MinecraftNative PUBLIC cxx_std_17)
target_compile_definitions(MinecraftNative PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
set_target_properties(MinecraftNative PROPERTIES CXX_EXTENSIONS OFF PREFIX "")

if(MSVC)
    target_compile_options(MinecraftNative PRIVATE /W4 /permissive-)
    set_property(TARGET MinecraftNative PROPERTY MSVC_RUNTIME_LIBRARY
        "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    )
else()
    target_compile_options(MinecraftNative PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(MINGW)
    target_link_options(MinecraftNative PRIVATE -static)
endif()
