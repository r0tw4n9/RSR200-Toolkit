// Opens the web view window of a program. On Windows the web view keeps a profile (cache, what a
// page stores); in an installation with a data folder it goes there, one folder per program.
// C++17, header only.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "SuiteDirs.hpp"
#include "webview/webview.h"

namespace suite {

#ifdef _WIN32
// The variable is only set while the window opens: programs started from here must not inherit our profile.
struct WebProfile {
    WebProfile()
    {
        const std::filesystem::path data = installedData();
        if (data.empty()) return;
        const std::filesystem::path dir = data / "webview" / ownProgramFile().filename();
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        if (!ec) set = SetEnvironmentVariableW(NAME, dir.c_str()) != 0; // read in webview.h, see cmake/SuiteWebview.cmake
    }
    ~WebProfile()
    {
        if (set) SetEnvironmentVariableW(NAME, nullptr);
    }
    WebProfile(const WebProfile &) = delete;
    static constexpr const wchar_t *NAME = L"WEBVIEW2_USER_DATA_FOLDER";
    bool set = false;
};
#endif

inline webview::webview openWebview(bool debug)
{
#ifdef _WIN32
    const WebProfile profile;
#endif
    return webview::webview(debug, nullptr);
}

} // namespace suite
