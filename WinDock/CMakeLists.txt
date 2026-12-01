cmake_minimum_required(VERSION 3.20)
project(WinDock LANGUAGES CXX)

add_executable(WinDock WIN32 src/main.cpp)

target_compile_features(WinDock PRIVATE cxx_std_20)

target_compile_definitions(WinDock PRIVATE
    UNICODE
    _UNICODE
)

target_link_libraries(WinDock PRIVATE
    user32
    gdi32
    shell32
    dwmapi
    advapi32
)
