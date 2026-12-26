# The webview library (MIT, github.com/webview/webview) for all programs with a
# window, as target webview::core: WebView2 on Windows (its SDK headers come from
# NuGet), WebKitGTK 4.1 with GTK 3 on Linux, WKWebView on macOS.
# suite_window_program(<target> <title> <icon.ico>) adds what such a program needs.
include_guard(GLOBAL)
foreach(_o BUILD_TESTS BUILD_EXAMPLES BUILD_DOCS INSTALL_TARGETS INSTALL_DOCS ENABLE_CHECKS ENABLE_PACKAGING
        BUILD_SHARED_LIBRARY BUILD_STATIC_LIBRARY)
    set(WEBVIEW_${_o} OFF CACHE BOOL "" FORCE)
endforeach()
if(MINGW) # MinGW has no EventToken.h, which the WebView2 headers need: webview brings one
    set(WEBVIEW_USE_COMPAT_MINGW ON CACHE BOOL "" FORCE)
endif()
# GTK 3: it can keep a window on top (GTK 4 cannot)
set(WEBVIEW_WEBKITGTK_API "4.1" CACHE STRING "")
include(FetchContent)
FetchContent_Declare(webview
    GIT_REPOSITORY https://github.com/webview/webview.git
    GIT_TAG 3ab4b5d722438fc8a13e6ca830c5e2372d19a01d # 0.12.0
    GIT_SHALLOW FALSE)
FetchContent_MakeAvailable(webview)
# webview always puts the profile of WebView2 below %APPDATA%. This makes it take the folder from the
# variable that Microsoft's own loader reads (webview brings its own loader, which does not).
set(_file "${webview_SOURCE_DIR}/core/include/webview/webview.h")
set(_old "PathCombineW(userDataFolder, dataPath, currentExeName);")
set(_new "const DWORD profileLength = GetEnvironmentVariableW(L\"WEBVIEW2_USER_DATA_FOLDER\", userDataFolder, MAX_PATH);
    if (!profileLength || profileLength >= MAX_PATH) ${_old}")
file(READ "${_file}" _text)
if(NOT _text MATCHES "WEBVIEW2_USER_DATA_FOLDER")
    string(FIND "${_text}" "${_old}" _at)
    if(_at EQUAL -1)
        message(FATAL_ERROR "webview.h has changed: the folder of WebView2's profile is set elsewhere now")
    endif()
    string(REPLACE "${_old}" "${_new}" _text "${_text}")
    file(WRITE "${_file}" "${_text}")
endif()

set(SUITE_DIR "${CMAKE_CURRENT_LIST_DIR}/.." CACHE INTERNAL "")

function(suite_window_program target title icon)
    include("${SUITE_DIR}/cmake/SuiteVersion.cmake")
    target_include_directories(${target} PRIVATE "${SUITE_DIR}/apps/common" "${SUITE_DIR}/driver/src")
    target_link_libraries(${target} PRIVATE webview::core)
    if(WIN32)
        target_link_libraries(${target} PRIVATE shell32 ole32 uuid comctl32 gdi32 user32)
        if(MSVC) # one exe without the Visual C++ runtime DLLs
            set_property(TARGET ${target} PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
        endif()
    elseif(APPLE)
        target_link_libraries(${target} PRIVATE "-framework Cocoa" "-framework CoreGraphics" objc)
        set_target_properties(${target} PROPERTIES MACOSX_BUNDLE ON
            MACOSX_BUNDLE_INFO_PLIST "${SUITE_DIR}/cmake/Info.plist.in"
            MACOSX_BUNDLE_BUNDLE_NAME "${title}"
            MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.r0tw4n9.${target}"
            MACOSX_BUNDLE_BUNDLE_VERSION "${SUITE_VERSION}"
            MACOSX_BUNDLE_SHORT_VERSION_STRING "${SUITE_VERSION}")
        # the .icns from the .ico, with macOS's own tools
        find_program(SIPS sips)
        find_program(ICONUTIL iconutil)
        if(SIPS AND ICONUTIL)
            add_custom_command(TARGET ${target} POST_BUILD COMMAND sh "${SUITE_DIR}/cmake/make-icns.sh"
                "${icon}" "$<TARGET_BUNDLE_CONTENT_DIR:${target}>/Resources/program.icns" VERBATIM)
        endif()
    endif()
    install(TARGETS ${target} RUNTIME DESTINATION bin BUNDLE DESTINATION .)
endfunction()
