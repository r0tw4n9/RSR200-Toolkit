// The settings folder of the suite: <installation>/data on Windows, made at the first
// start of an unpacked download, else a folder where the system keeps settings, with
// the one-time takeover of the settings of earlier programs. Also where recordings go.
// The old folders stay as they are, so those programs keep working. C++17, header only.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "SuiteNames.hpp"

#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>
#include <system_error>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h> // before windows.h, for programs that use sockets
#include <windows.h>
#include <sddl.h>
#include <shlobj.h>
#endif

namespace suite {

// Copies folder `old` to `target`, whole or not at all: two programs that start
// at the same time must not see half of it.
inline bool copyFolderOnce(const std::filesystem::path &old, const std::filesystem::path &target)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    if (fs::exists(target, ec) || !fs::is_directory(old, ec)) return false;
    fs::create_directories(target.parent_path(), ec);
    fs::path tmp = target;
    tmp += ".copy-" + std::to_string(std::random_device{}());
    fs::copy(old, tmp, fs::copy_options::recursive, ec);
    if (!ec) {
        std::error_code ignore;
        fs::remove_all(tmp / "link", ignore); // messages between running programs, not settings
        fs::rename(tmp, target, ec);
    }
    if (!ec) return true;
    fs::remove_all(tmp, ec);
    return false;
}

// Where the system keeps the settings of programs.
inline std::filesystem::path settingsBase()
{
    namespace fs = std::filesystem;
#ifdef _WIN32
    PWSTR w = nullptr;
    fs::path base = ".";
    if (SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &w) == S_OK && w) base = w;
    if (w) CoTaskMemFree(w);
    return base;
#else
    const char *home = std::getenv("HOME");
#ifdef __APPLE__
    return fs::path(home ? home : ".") / "Library" / "Application Support";
#else
    const char *x = std::getenv("XDG_CONFIG_HOME");
    return x && *x ? fs::path(x) : fs::path(home ? home : ".") / ".config";
#endif
#endif
}

// <base>/SoapyRSR200; made if missing, from the settings of an earlier program if there are any.
inline std::filesystem::path settingsDir(const std::filesystem::path &base)
{
    const std::filesystem::path dir = base / settingsFolder();
    for (const char *const *old = oldSettingsFolders(); *old; old++)
        if (copyFolderOnce(base / *old, dir)) break;
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir;
}

// The installation a folder with programs belongs to: programs are in <installation>/bin, or directly in it.
inline std::filesystem::path installation(const std::filesystem::path &programs)
{
    std::string name = programs.filename().u8string();
    for (char &c : name) c = c >= 'A' && c <= 'Z' ? char(c + 32) : c;
    return name == "bin" ? programs.parent_path() : programs;
}

// <installation>/data for the folder with the programs, empty if there is none. It is made by
// installing (tools/setup-data.ps1) or by the first program that starts (dataPlan() below).
inline std::filesystem::path installedData(const std::filesystem::path &programs)
{
    const std::filesystem::path data = installation(programs) / "data";
    std::error_code ec;
    return std::filesystem::is_directory(data, ec) ? data : std::filesystem::path();
}

// Whether something is kept in the user's own settings folder, or in that of an earlier program.
// rsr200.conf alone does not count: the drivers in other programs make it, too.
inline bool hasSettings(const std::filesystem::path &base)
{
    const auto some = [](const std::filesystem::path &dir) {
        std::error_code ec;
        for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string name = it->path().filename().u8string();
            if (name != "link" && name != "rsr200.conf") return true;
        }
        return false;
    };
    if (some(base / settingsFolder())) return true;
    for (const char *const *old = oldSettingsFolders(); *old; old++)
        if (some(base / *old)) return true;
    return false;
}

// In the user's settings folder: "leave my settings here", made by the user.
inline const char *stayFile() { return "stay-here.txt"; }

// What to do about <installation>/data.
enum class DataPlan {
    USE,     // it is there
    MAKE,    // nothing is kept yet: make it
    ASK,     // there are settings in the user's folder: they stay there
    STAY,    // the user wants them to stay there
    BLOCKED, // no place for data: not writable, Program Files, or opened inside a zip file
    NONE     // no installation (programs outside a folder bin): a build that is only tried out
};
// good: whether the installation is a place for data, see goodPlace()
inline DataPlan dataPlan(const std::filesystem::path &programs, const std::filesystem::path &base, bool good)
{
    const std::filesystem::path root = installation(programs);
    if (!installedData(programs).empty()) return good ? DataPlan::USE : DataPlan::BLOCKED;
    if (root == programs) return DataPlan::NONE;
    if (!good) return DataPlan::BLOCKED;
    std::error_code ec;
    if (std::filesystem::exists(base / settingsFolder() / stayFile(), ec)) return DataPlan::STAY;
    return hasSettings(base) ? DataPlan::ASK : DataPlan::MAKE;
}

// Whether `path` is `folder` or in it. Both must be written the same way.
inline bool isBelow(const std::filesystem::path &path, const std::filesystem::path &folder)
{
    const auto low = [](std::string s) {
        for (char &c : s) c = c == '\\' ? '/' : c >= 'A' && c <= 'Z' ? char(c + 32) : c;
        while (!s.empty() && s.back() == '/') s.pop_back();
        return s + "/";
    };
    const std::string f = low(folder.u8string());
    return f != "/" && low(path.u8string()).compare(0, f.size(), f) == 0;
}

// A new folder that only this user, administrators and Windows itself may open. A disk without access rights (a USB stick) ignores that.
inline bool makePrivateFolder(const std::filesystem::path &dir)
{
#ifdef _WIN32
    std::wstring rights;
    HANDLE token = nullptr;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        alignas(TOKEN_USER) unsigned char b[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE];
        DWORD n = 0;
        LPWSTR me = nullptr;
        if (GetTokenInformation(token, TokenUser, b, sizeof b, &n) && ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER *>(b)->User.Sid, &me)) {
            rights = std::wstring(L"D:P(A;OICI;FA;;;") + me + L")(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)";
            LocalFree(me);
        }
        CloseHandle(token);
    }
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof sa;
    if (rights.empty() || !ConvertStringSecurityDescriptorToSecurityDescriptorW(rights.c_str(), SDDL_REVISION_1, &sa.lpSecurityDescriptor, nullptr)) return false;
    const bool ok = CreateDirectoryW(dir.c_str(), &sa) != 0;
    LocalFree(sa.lpSecurityDescriptor);
    return ok;
#else
    std::error_code ec;
    if (!std::filesystem::create_directory(dir, ec)) return false;
    std::filesystem::permissions(dir, std::filesystem::perms::owner_all, ec);
    return !ec;
#endif
}

// Makes the folder `data`, empty or with a copy of all that is in `from`, which stays as it is.
// It appears only when it is complete, and one that is there already is never touched.
inline bool makeData(const std::filesystem::path &data, const std::filesystem::path &from = {})
{
    namespace fs = std::filesystem;
    std::error_code ec;
    if (fs::exists(data, ec)) return false;
    fs::path tmp = data;
    tmp += ".new-" + std::to_string(std::random_device{}());
    if (!makePrivateFolder(tmp)) return false;
    if (!from.empty()) {
        fs::directory_iterator it(from, ec);
        for (const fs::directory_iterator end; !ec && it != end;) {
            if (it->path().filename() != "link") fs::copy(it->path(), tmp / it->path().filename(), fs::copy_options::recursive, ec); // link: messages between running programs
            if (!ec) it.increment(ec);
        }
        fs::recursive_directory_iterator all;
        if (!ec) all = fs::recursive_directory_iterator(tmp, ec); // every file as long as it was
        for (const fs::recursive_directory_iterator end; !ec && all != end;) {
            if (all->is_regular_file(ec) && !ec) {
                const auto was = fs::file_size(from / all->path().lexically_relative(tmp), ec);
                if (!ec && was != all->file_size(ec) && !ec) ec = std::make_error_code(std::errc::io_error);
            }
            if (!ec) all.increment(ec);
        }
    }
    if (!ec) fs::rename(tmp, data, ec); // fails when another program was faster
    if (!ec) return true;
    std::error_code ignore;
    fs::remove_all(tmp, ignore);
    return false;
}

#ifdef _WIN32
inline std::filesystem::path ownProgramFile()
{
    std::wstring b(32768, L'\0');
    b.resize(GetModuleFileNameW(nullptr, &b[0], DWORD(b.size())));
    return b;
}

// Whether this user may make files in the folder. Asks Windows, writes nothing.
inline bool mayWrite(const std::filesystem::path &folder)
{
    const HANDLE h = CreateFileW(folder.c_str(), FILE_ADD_FILE | FILE_ADD_SUBDIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                 nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    CloseHandle(h);
    return true;
}

// Whether data may be kept in the installation. Not in Program Files, also when started as administrator,
// and not in the folder for temporary files: there Windows puts a program that is started inside a zip file.
inline bool goodPlace(const std::filesystem::path &root)
{
    wchar_t b[MAX_PATH + 2], full[32768];
    for (const wchar_t *name : {L"ProgramFiles", L"ProgramFiles(x86)", L"ProgramW6432"}) {
        const DWORD n = GetEnvironmentVariableW(name, b, MAX_PATH);
        if (n && n < MAX_PATH && isBelow(root, b)) return false;
    }
    const DWORD n = GetTempPathW(MAX_PATH + 1, b);
    if (n && n <= MAX_PATH) {
        const DWORD m = GetLongPathNameW(b, full, 32768); // the variable may hold the short form, NAME~1
        if (isBelow(root, b) || (m && m < 32768 && isBelow(root, full))) return false;
    }
    return mayWrite(root);
}

// What this installation should do, asked before settingsDir().
inline DataPlan dataPlan()
{
    const std::filesystem::path programs = ownProgramFile().parent_path(), data = installedData(programs);
    // a folder that is there counts wherever it is: somebody put it there
    return dataPlan(programs, settingsBase(), data.empty() ? goodPlace(installation(programs)) : mayWrite(data));
}

// The installation's data folder, if this user may write there; else empty, and the user's own folder is used.
inline std::filesystem::path installedData()
{
    const std::filesystem::path data = installedData(ownProgramFile().parent_path());
    return !data.empty() && mayWrite(data) ? data : std::filesystem::path();
}
#else
// Linux and macOS keep programs in places that are not for data: always the user's own folder.
inline bool mayWrite(const std::filesystem::path &) { return true; }
inline std::filesystem::path installedData() { return {}; }
inline DataPlan dataPlan() { return DataPlan::NONE; }
#endif

// Where every program of the suite keeps what it stores. Found once: a program that runs stays with its folder.
inline std::filesystem::path settingsDir()
{
    static const std::filesystem::path dir = [] {
#ifdef _WIN32
        if (dataPlan() == DataPlan::MAKE) makeData(installation(ownProgramFile().parent_path()) / "data");
#endif
        const std::filesystem::path data = installedData();
        return data.empty() ? settingsDir(settingsBase()) : data;
    }();
    return dir;
}

// The importer's folder in the settings folder; `base` is where its earlier folder may be.
inline std::filesystem::path importerDir(const std::filesystem::path &base, const std::filesystem::path &settings)
{
    const std::filesystem::path dir = settings / "importer";
    copyFolderOnce(base / oldImporterFolder(), dir);
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir;
}
inline std::filesystem::path importerDir() { return importerDir(settingsBase(), settingsDir()); }

// <base>/<name>, or <base>/<earlier name> when only that one exists.
inline std::filesystem::path documentsFolder(const std::filesystem::path &base, const char *name, const char *oldName)
{
    std::error_code ec;
    if (!std::filesystem::exists(base / name, ec) && std::filesystem::is_directory(base / oldName, ec)) return base / oldName;
    return base / name;
}

// Where recordings go until the user chooses a folder: <installation>/recordings, beside the data folder
// in use. Else, and as long as there are recordings from before, the folder in `documents`.
inline std::filesystem::path recordingsDefault(const std::filesystem::path &settings, const std::filesystem::path &programs, const std::filesystem::path &documents)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path before = documentsFolder(documents, recordingsFolder(), oldRecordingsFolder()), data = installedData(programs);
    if (data.empty() || !fs::equivalent(settings, data, ec)) return before;
    const fs::path here = data.parent_path() / "recordings";
    if (fs::is_directory(here, ec)) return mayWrite(here) ? here : before;
    if (fs::is_directory(before, ec) && !fs::is_empty(before, ec)) return before;
    return mayWrite(data.parent_path()) ? here : before;
}

} // namespace suite
