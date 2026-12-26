// What the programs need from the window system besides the web view: notice
// that the window closes, keep it on top, bring it to the front, open a page in
// the browser, start another program. Windows, Linux (GTK 3) and macOS (Cocoa,
// through the Objective-C runtime, so no .mm file is needed). C++17, header only.
// `window` is what webview's window() returns: HWND, GtkWindow* or NSWindow*.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "SuiteNames.hpp"

#include <csignal>
#include <filesystem>
#include <string>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#else
#include <sys/wait.h>
#include <unistd.h>
#ifdef __APPLE__
#include <CoreGraphics/CoreGraphics.h>
#include <dispatch/dispatch.h>
#include <objc/message.h>
#include <objc/runtime.h>
#else
#include <glib-unix.h>
#include <gtk/gtk.h>
#endif
#endif

namespace suite {

typedef void (*CloseFn)();
inline CloseFn &closeFn()
{
    static CloseFn fn = nullptr;
    return fn;
}

#ifdef __APPLE__
namespace mac {
template <typename R, typename... A> R send(id obj, const char *sel, A... a)
{
    return reinterpret_cast<R (*)(id, SEL, A...)>(objc_msgSend)(obj, sel_registerName(sel), a...);
}
inline id cls(const char *name) { return reinterpret_cast<id>(objc_getClass(name)); }
inline id str(const char *s) { return send<id>(cls("NSString"), "stringWithUTF8String:", s); }
inline id app() { return send<id>(cls("NSApplication"), "sharedApplication"); }

inline void addItem(id menu, const char *title, const char *action, const char *key)
{
    id item = send<id>(send<id>(cls("NSMenuItem"), "alloc"), "initWithTitle:action:keyEquivalent:", str(title),
                       sel_registerName(action), str(key));
    send<void>(menu, "addItem:", item);
}
inline void addMenu(id bar, id menu)
{
    id item = send<id>(send<id>(cls("NSMenuItem"), "alloc"), "init");
    send<void>(bar, "addItem:", item);
    send<void>(item, "setSubmenu:", menu);
}
// Without a menu bar, Cmd-C, Cmd-V and Cmd-Q do nothing in a web view window.
inline void menuBar()
{
    id bar = send<id>(send<id>(cls("NSMenu"), "alloc"), "init");
    id program = send<id>(send<id>(cls("NSMenu"), "alloc"), "init");
    addItem(program, "Hide", "hide:", "h");
    addItem(program, "Quit", "terminate:", "q");
    addMenu(bar, program);
    id edit = send<id>(send<id>(cls("NSMenu"), "alloc"), "initWithTitle:", str("Edit"));
    addItem(edit, "Undo", "undo:", "z");
    addItem(edit, "Redo", "redo:", "Z");
    addItem(edit, "Cut", "cut:", "x");
    addItem(edit, "Copy", "copy:", "c");
    addItem(edit, "Paste", "paste:", "v");
    addItem(edit, "Select All", "selectAll:", "a");
    addMenu(bar, edit);
    send<void>(app(), "setMainMenu:", bar);
}
} // namespace mac
#endif

#ifdef _WIN32
// The arguments of this program in UTF-8, as every path of the suite is. __argv has them in the system's own encoding, and a
// letter that is not in it is lost there. Stays alive as long as the program: argv() points into it.
class Arguments {
public:
    Arguments()
    {
        int n = 0;
        LPWSTR *all = CommandLineToArgvW(GetCommandLineW(), &n);
        for (int i = 0; all && i < n; i++) {
            const int len = WideCharToMultiByte(CP_UTF8, 0, all[i], -1, nullptr, 0, nullptr, nullptr); // with the 0
            _args.emplace_back(size_t(len > 0 ? len : 1), '\0');
            WideCharToMultiByte(CP_UTF8, 0, all[i], -1, &_args.back()[0], len, nullptr, nullptr);
        }
        if (all) LocalFree(all);
        for (std::string &a : _args) _at.push_back(&a[0]);
        _at.push_back(nullptr);
    }
    Arguments(const Arguments &) = delete;
    Arguments &operator=(const Arguments &) = delete;
    int argc() const { return int(_args.size()); }
    char **argv() { return _at.data(); }

private:
    std::vector<std::string> _args;
    std::vector<char *> _at;
};
#endif

// Calls fn on the window's thread when the user closes the window (or, on macOS, quits the program).
inline void onClose(void *window, CloseFn fn)
{
    closeFn() = fn;
#ifdef _WIN32
    SetWindowSubclass(static_cast<HWND>(window), [](HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) -> LRESULT {
        // WM_ENDSESSION: Windows shuts down or signs out, and ends the program soon after; with wp = 0 it does not after all
        if (msg == WM_CLOSE || (msg == WM_ENDSESSION && wp) || msg == WM_DESTROY) closeFn()();
        return DefSubclassProc(h, msg, wp, lp);
    }, 1, 0);
#elif defined(__APPLE__)
    mac::menuBar();
    Class c = objc_allocateClassPair(reinterpret_cast<Class>(objc_getClass("NSObject")), "RSR200CloseObserver", 0);
    if (!c) return;
    class_addMethod(c, sel_registerName("closed:"), reinterpret_cast<IMP>(+[](id, SEL, id) { closeFn()(); }), "v@:@");
    objc_registerClassPair(c);
    id observer = mac::send<id>(reinterpret_cast<id>(c), "new");
    id center = mac::send<id>(mac::cls("NSNotificationCenter"), "defaultCenter");
    const SEL closed = sel_registerName("closed:");
    mac::send<void>(center, "addObserver:selector:name:object:", observer, closed, mac::str("NSWindowWillCloseNotification"), static_cast<id>(window));
    mac::send<void>(center, "addObserver:selector:name:object:", observer, closed, mac::str("NSApplicationWillTerminateNotification"), static_cast<id>(nullptr));
#else
    g_signal_connect(G_OBJECT(window), "delete-event", G_CALLBACK(+[](GtkWidget *, GdkEvent *, gpointer) -> gboolean {
        closeFn()();
        return FALSE;
    }), nullptr);
#endif
}

// Calls fn on the window's thread when the system or another program asks this one to end: at the end
// of a session on Linux, `kill`, Ctrl-C. Windows has no such signals, its messages are in onClose.
inline void onQuitSignal(CloseFn fn)
{
    static CloseFn quit;
    quit = fn;
#if defined(__APPLE__)
    for (int s : {SIGTERM, SIGINT, SIGHUP}) {
        std::signal(s, [](int) {}); // not SIG_IGN: programs started from here would inherit it
        dispatch_source_t d = dispatch_source_create(DISPATCH_SOURCE_TYPE_SIGNAL, uintptr_t(s), 0, dispatch_get_main_queue());
        dispatch_source_set_event_handler_f(d, [](void *) { quit(); });
        dispatch_resume(d);
    }
#elif !defined(_WIN32)
    for (int s : {SIGTERM, SIGINT, SIGHUP}) g_unix_signal_add(s, [](gpointer) -> gboolean { quit(); return G_SOURCE_CONTINUE; }, nullptr);
#endif
}

// Asks fn before the user closes the window: false keeps it open (the page then puts the
// question, and requestClose() closes it once fn agrees). Call it after onClose. On macOS, Quit in the menu does not ask.
typedef bool (*MayCloseFn)();
inline MayCloseFn &mayCloseFn()
{
    static MayCloseFn fn = nullptr;
    return fn;
}
inline void askBeforeClose(void *window, MayCloseFn fn)
{
    mayCloseFn() = fn;
#ifdef _WIN32
    SetWindowSubclass(static_cast<HWND>(window), [](HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) -> LRESULT {
        if (msg == WM_CLOSE && !mayCloseFn()()) return 0;
        return DefSubclassProc(h, msg, wp, lp);
    }, 2, 0); // the newest subclass is asked first
#elif defined(__APPLE__)
    class_addMethod(object_getClass(static_cast<id>(window)), sel_registerName("windowShouldClose:"),
                    reinterpret_cast<IMP>(+[](id, SEL, id) -> BOOL { return mayCloseFn()() ? YES : NO; }), "c@:@");
#else
    const guint signal = g_signal_lookup("delete-event", GTK_TYPE_WIDGET);
    g_signal_handlers_disconnect_matched(G_OBJECT(window), G_SIGNAL_MATCH_ID, signal, 0, nullptr, nullptr, nullptr); // onClose's: it is called below
    g_signal_connect(G_OBJECT(window), "delete-event", G_CALLBACK(+[](GtkWidget *, GdkEvent *, gpointer) -> gboolean {
        if (!mayCloseFn()()) return TRUE;
        closeFn()();
        return FALSE;
    }), nullptr);
#endif
}

inline void requestClose(void *window)
{
#ifdef _WIN32
    PostMessageW(static_cast<HWND>(window), WM_CLOSE, 0, 0);
#elif defined(__APPLE__)
    mac::send<void>(static_cast<id>(window), "close");
#else
    (void)window;
    g_idle_add([](gpointer) -> gboolean { closeFn()(); return G_SOURCE_REMOVE; }, nullptr);
#endif
}

// Honoured by Windows, macOS and X11 window managers; Wayland compositors decide for themselves.
inline void keepOnTop(void *window, bool top)
{
#ifdef _WIN32
    SetWindowPos(static_cast<HWND>(window), top ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
#elif defined(__APPLE__)
    mac::send<void>(static_cast<id>(window), "setLevel:", long(top ? 3 : 0)); // NSFloatingWindowLevel, NSNormalWindowLevel
#else
    gtk_window_set_keep_above(GTK_WINDOW(window), top ? TRUE : FALSE);
#endif
}

// To the front, also when it was minimized.
inline void bringToFront(void *window)
{
#ifdef _WIN32
    const HWND h = static_cast<HWND>(window);
    if (IsIconic(h)) ShowWindow(h, SW_RESTORE);
    SetForegroundWindow(h);
    if (GetForegroundWindow() != h) { // Windows may refuse that: the click went to the web view, a program of its own
        ShowWindow(h, SW_MINIMIZE);
        ShowWindow(h, SW_RESTORE); // a maximized window comes back maximized
    }
#elif defined(__APPLE__)
    mac::send<void>(static_cast<id>(window), "makeKeyAndOrderFront:", static_cast<id>(nullptr));
    mac::send<void>(mac::app(), "activateIgnoringOtherApps:", BOOL(YES));
#else
    gtk_window_present(GTK_WINDOW(window));
#endif
}

inline void minimize(void *window)
{
#ifdef _WIN32
    ShowWindow(static_cast<HWND>(window), SW_MINIMIZE);
#elif defined(__APPLE__)
    mac::send<void>(static_cast<id>(window), "miniaturize:", static_cast<id>(nullptr));
#else
    gtk_window_iconify(GTK_WINDOW(window));
#endif
}

// Maximized, also when it is minimized now and would come back maximized.
inline bool isLarge(void *window)
{
#ifdef _WIN32
    WINDOWPLACEMENT p{};
    p.length = sizeof(p);
    const HWND h = static_cast<HWND>(window);
    return IsZoomed(h) || (IsIconic(h) && GetWindowPlacement(h, &p) && (p.flags & WPF_RESTORETOMAXIMIZED));
#elif defined(__APPLE__)
    return mac::send<BOOL>(static_cast<id>(window), "isZoomed");
#else
    return gtk_window_is_maximized(GTK_WINDOW(window)) != FALSE;
#endif
}

#ifdef _WIN32
// When the scale of the screen changes (Remote Desktop from another computer does that), webview gives
// its window a new size of its own, also a maximized one. This puts a maximized one back on the whole screen.
inline void staysLarge(void *window)
{
    SetWindowSubclass(static_cast<HWND>(window), [](HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) -> LRESULT {
        const LRESULT r = DefSubclassProc(h, msg, wp, lp);
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        if (msg == WM_DPICHANGED && IsZoomed(h) && GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi)) {
            const UINT dpi = HIWORD(wp); // the frame of a maximized window lies outside the screen
            const int edge = GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi), x = GetSystemMetricsForDpi(SM_CXSIZEFRAME, dpi) + edge, y = GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) + edge;
            const RECT &a = mi.rcWork;
            SetWindowPos(h, nullptr, a.left - x, a.top - y, a.right - a.left + 2 * x, a.bottom - a.top + 2 * y, SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return r;
    }, 3, 0);
}
#endif

inline void makeLarge(void *window)
{
#ifdef _WIN32
    ShowWindow(static_cast<HWND>(window), SW_MAXIMIZE);
#elif defined(__APPLE__)
    if (!isLarge(window)) mac::send<void>(static_cast<id>(window), "zoom:", static_cast<id>(nullptr));
#else
    gtk_window_maximize(GTK_WINDOW(window));
#endif
}

// How large the inside of a new window can be, in the units webview's set_size takes, so that it fits above the task bar.
struct Room { int width = 5000, height = 5000; };
inline Room roomOnScreen()
{
#ifdef _WIN32
    RECT r{};
    if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &r, 0)) return {};
    const HDC dc = GetDC(nullptr);
    const int dc96 = GetDeviceCaps(dc, LOGPIXELSY), dpi = dc96 > 96 ? dc96 : 96;
    ReleaseDC(nullptr, dc);
    const int w = MulDiv(int(r.right - r.left), 96, dpi) - 16, h = MulDiv(int(r.bottom - r.top), 96, dpi) - 48; // title bar and frame
    return {w < 360 ? 360 : w, h < 360 ? 360 : h};
#else
    return {}; // the window managers of Linux and macOS see to it
#endif
}

// The inside of the window in the units webview's set_size takes; false while it is maximized or minimized.
inline bool contentSize(void *window, int &width, int &height)
{
#ifdef _WIN32
    const HWND h = static_cast<HWND>(window);
    RECT r;
    if (IsZoomed(h) || IsIconic(h) || !GetClientRect(h, &r)) return false;
    const HDC dc = GetDC(h);
    const int dc96 = GetDeviceCaps(dc, LOGPIXELSX), dpi = dc96 > 96 ? dc96 : 96;
    ReleaseDC(h, dc);
    width = MulDiv(r.right, 96, dpi);
    height = MulDiv(r.bottom, 96, dpi);
#elif defined(__APPLE__)
    if (mac::send<BOOL>(static_cast<id>(window), "isZoomed")) return false;
    id view = static_cast<id>(window); // with its title bar: that is what webview's set_size sets here
#if defined(__x86_64__)
    CGRect r;
    reinterpret_cast<void (*)(CGRect *, id, SEL)>(objc_msgSend_stret)(&r, view, sel_registerName("frame"));
#else
    const CGRect r = mac::send<CGRect>(view, "frame");
#endif
    width = int(r.size.width);
    height = int(r.size.height);
#else
    if (gtk_window_is_maximized(GTK_WINDOW(window))) return false;
    gtk_window_get_size(GTK_WINDOW(window), &width, &height);
#endif
    return width > 0 && height > 0;
}

#ifndef _WIN32
// Starts a program that outlives this one. `args` without the program itself.
inline bool startProgram(const std::string &program, const std::vector<std::string> &args)
{
    std::vector<char *> a{const_cast<char *>(program.c_str())};
    for (const std::string &s : args) a.push_back(const_cast<char *>(s.c_str()));
    a.push_back(nullptr);
    const pid_t p = ::fork();
    if (p == 0) { // twice, so no zombie stays behind
        if (::fork() == 0) {
            ::setsid();
            for (int fd = 3; fd < 1024; fd++) ::close(fd); // our network ports and radio stay ours
            ::execvp(a[0], a.data());
            ::_exit(1);
        }
        ::_exit(0);
    }
    if (p > 0) ::waitpid(p, nullptr, 0);
    return p > 0;
}

// Another program of the suite: next to this one, or on macOS in its own .app next to this .app.
inline std::string siblingProgram(const std::string &name)
{
    const std::string me = programPath();
    const std::string dir = me.substr(0, me.find_last_of('/') + 1);
    if (dir.empty()) return "";
    std::vector<std::string> places{dir + name};
#ifdef __APPLE__
    places.push_back(dir + "../../../" + name + ".app/Contents/MacOS/" + name);
#endif
    for (const std::string &p : places)
        if (::access(p.c_str(), X_OK) == 0) return p;
    return "";
}
#endif

// Starts another program of the suite. False when it is not installed next to this one.
inline bool startSibling(const std::string &name, const std::vector<std::string> &args = {})
{
#ifdef _WIN32
    (void)args; // settings=... is for tests, which run elsewhere
    std::vector<wchar_t> me(32768);
    const DWORD n = GetModuleFileNameW(nullptr, me.data(), DWORD(me.size()));
    if (!n || n >= me.size()) return false;
    const std::filesystem::path exe = std::filesystem::path(me.data()).parent_path() / std::filesystem::u8path(name + ".exe");
    std::error_code ec;
    if (!std::filesystem::exists(exe, ec)) return false;
    return reinterpret_cast<intptr_t>(ShellExecuteW(nullptr, L"open", exe.c_str(), nullptr, exe.parent_path().c_str(), SW_SHOWNORMAL)) > 32;
#else
    const std::string exe = siblingProgram(name);
    return !exe.empty() && startProgram(exe, args);
#endif
}

// A web address or a file in the program the user has for it.
inline bool openWithSystem(const std::string &what)
{
#ifdef _WIN32
    const int n = MultiByteToWideChar(CP_UTF8, 0, what.c_str(), -1, nullptr, 0);
    std::vector<wchar_t> w(size_t(n > 0 ? n : 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, what.c_str(), -1, w.data(), n);
    return reinterpret_cast<intptr_t>(ShellExecuteW(nullptr, L"open", w.data(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
#elif defined(__APPLE__)
    return startProgram("open", {what});
#else
    return startProgram("xdg-open", {what});
#endif
}

} // namespace suite
