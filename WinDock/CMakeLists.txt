cmake_minimum_required(VERSION 3.20)
project(WinDock LANGUAGES CXX)

add_executable(WinDock WIN32
    src/main.cpp
    src/taskbar.cpp
    src/apps.cpp
    src/dock.cpp
    src/preview.cpp
    src/menu.cpp
    src/config.cpp
    src/globals.cpp
)

if (MSVC)
    target_link_options(WinDock PRIVATE "/ENTRY:wWinMainCRTStartup")
endif()

target_compile_features(WinDock PRIVATE cxx_std_20)
target_compile_definitions(WinDock PRIVATE UNICODE _UNICODE)

target_link_libraries(WinDock PRIVATE
    user32
    gdi32
    shell32
    dwmapi
    advapi32
    gdiplus
)
