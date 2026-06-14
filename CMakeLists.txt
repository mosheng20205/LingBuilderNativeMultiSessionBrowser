cmake_minimum_required(VERSION 3.20)
project(LingBuilderNativeMultiSessionBrowser LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_VS_GLOBALS "VcpkgApplocalDeps=false")

set(CNBROWSER_INCLUDE_DIR
    "${CMAKE_CURRENT_LIST_DIR}/../../src/Runtime/cnbrowser/include"
    CACHE PATH "Path to the cnbrowser include directory")
set(CNBROWSER_LIB
    "${CMAKE_CURRENT_LIST_DIR}/../../runtime/win64/cnbrowser.lib"
    CACHE FILEPATH "Path to the Win64 cnbrowser import library")
set(CNBROWSER_DLL
    "${CMAKE_CURRENT_LIST_DIR}/../../runtime/win64/cnbrowser.dll"
    CACHE FILEPATH "Path to the Win64 cnbrowser runtime DLL")

if (NOT EXISTS "${CNBROWSER_INCLUDE_DIR}/cnbrowser.h")
    message(FATAL_ERROR "cnbrowser.h not found. Set -DCNBROWSER_INCLUDE_DIR=...")
endif()

if (NOT EXISTS "${CNBROWSER_LIB}")
    message(FATAL_ERROR "cnbrowser.lib not found. Set -DCNBROWSER_LIB=...")
endif()

if (NOT EXISTS "${CNBROWSER_DLL}")
    message(FATAL_ERROR "cnbrowser.dll not found. Set -DCNBROWSER_DLL=...")
endif()

# WIN32 here selects the Windows GUI subsystem. Build this project with the
# Visual Studio x64 generator/platform for a Win64(x64) executable.
add_executable(LingBuilderNativeMultiSessionBrowser WIN32
    src/main.cpp
    src/app.rc
)

target_include_directories(LingBuilderNativeMultiSessionBrowser PRIVATE
    "${CNBROWSER_INCLUDE_DIR}"
)

target_link_libraries(LingBuilderNativeMultiSessionBrowser PRIVATE
    user32
    dwmapi
    gdi32
    msimg32
    comdlg32
    shell32
    shlwapi
    "${CNBROWSER_LIB}"
)

target_compile_definitions(LingBuilderNativeMultiSessionBrowser PRIVATE
    UNICODE
    _UNICODE
    NOMINMAX
)

if (MSVC)
    target_compile_options(LingBuilderNativeMultiSessionBrowser PRIVATE /utf-8)
endif()

add_custom_command(TARGET LingBuilderNativeMultiSessionBrowser POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CNBROWSER_DLL}"
        "$<TARGET_FILE_DIR:LingBuilderNativeMultiSessionBrowser>/cnbrowser.dll"
    COMMENT "Copy cnbrowser.dll to the output directory"
)

add_custom_command(TARGET LingBuilderNativeMultiSessionBrowser POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_LIST_DIR}/src/assets/welcome.html"
        "$<TARGET_FILE_DIR:LingBuilderNativeMultiSessionBrowser>/welcome.html"
    COMMENT "Copy welcome.html to the output directory"
)
