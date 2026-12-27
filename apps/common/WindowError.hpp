// Why a program could not open its window, in words that name the real cause. On Windows the page
// needs the WebView2 Runtime, and WebView2 keeps its files in one folder per program name: two copies
// of the same program from different folders share it, and the second can be refused.
// C++17, header only.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "webview/webview.h"

#include <exception>
#include <string>

#ifdef _WIN32
#include <windows.h>
#include <tlhelp32.h>
#endif

namespace suite {

enum class WindowTrouble {
    NO_RUNTIME, // WebView2 is not installed
    REFUSED,    // it is installed, but did not give us a page
    OTHER       // something else went wrong while the program started
};

inline WindowTrouble windowTrouble(const std::exception &e)
{
    const auto *w = dynamic_cast<const webview::exception *>(&e);
    if (!w) return WindowTrouble::OTHER;
    return w->error().code() == WEBVIEW_ERROR_MISSING_DEPENDENCY ? WindowTrouble::NO_RUNTIME : WindowTrouble::REFUSED;
}

// The text for the person. other: the file name of a second copy that is running, empty if there is none; folder: where
// it is, if known.
inline std::string windowErrorText(const std::string &title, WindowTrouble why, const std::string &what, const std::string &other, const std::string &folder)
{
    const std::string start = title + " could not open its window.\n\n", detail = what.empty() ? "" : "\n\n(" + what + ")";
    if (why == WindowTrouble::NO_RUNTIME)
        return start + "The Microsoft Edge WebView2 Runtime is missing. It is part of Windows 10 and 11; Microsoft offers it as a free download." + detail;
    if (why == WindowTrouble::OTHER) return start + (what.empty() ? "The cause is unknown." : what);
    if (!other.empty())
        return start + "Another copy of this program (" + other + ") is running" + (folder.empty() ? "." : ", from this folder:\n" + folder) +
               "\n\nTwo copies from different folders may not work at the same time. Close the other one and start this one again." + detail;
    return start + "The Microsoft Edge WebView2 Runtime is installed, but it did not start. Close other windows of " + title +
           ", also one started as administrator, and try again. If that does not help, restart the computer." + detail;
}

#ifdef _WIN32
inline std::string utf8(const std::wstring &w)
{
    std::string s(size_t(WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr)), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), &s[0], int(s.size()), nullptr, nullptr);
    return s;
}

// Our file name if it is running from another folder too, else empty; and that folder if Windows tells it.
inline std::string otherCopy(std::string &folder)
{
    wchar_t own[MAX_PATH * 4];
    const DWORD len = GetModuleFileNameW(nullptr, own, DWORD(sizeof own / sizeof *own));
    const std::wstring me(own, len), name = me.substr(me.find_last_of(L'\\') + 1);
    const HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (all == INVALID_HANDLE_VALUE) return "";
    PROCESSENTRY32W p{};
    p.dwSize = sizeof p;
    bool found = false;
    for (BOOL more = Process32FirstW(all, &p); more && !found; more = Process32NextW(all, &p)) {
        if (p.th32ProcessID == GetCurrentProcessId() || lstrcmpiW(p.szExeFile, name.c_str()) != 0) continue;
        std::wstring path;
        if (const HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, p.th32ProcessID)) {
            wchar_t b[MAX_PATH * 4];
            DWORD n = DWORD(sizeof b / sizeof *b);
            if (QueryFullProcessImageNameW(h, 0, b, &n)) path.assign(b, n);
            CloseHandle(h);
        }
        if (!path.empty() && lstrcmpiW(path.c_str(), me.c_str()) == 0) continue; // our own other windows
        found = true;
        folder = path.empty() ? "" : utf8(path.substr(0, path.find_last_of(L'\\')));
    }
    CloseHandle(all);
    return found ? utf8(name) : "";
}

// Shows it. more: a sentence of the program's own, at the end.
inline void showWindowError(const std::string &title, const std::exception &e, const std::string &more = "")
{
    const WindowTrouble why = windowTrouble(e);
    std::string folder;
    const std::string other = why == WindowTrouble::REFUSED ? otherCopy(folder) : "";
    const std::string text = windowErrorText(title, why, e.what(), other, folder) + (more.empty() ? "" : "\n\n" + more);
    const auto wide = [](const std::string &s) {
        std::wstring w(size_t(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0)), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &w[0], int(w.size()));
        return w;
    };
    MessageBoxW(nullptr, wide(text).c_str(), wide(title).c_str(), MB_ICONERROR);
}
#endif

} // namespace suite
