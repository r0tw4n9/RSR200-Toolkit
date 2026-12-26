// Names and places that every program of the suite shares, and the names the
// same things had in earlier programs. Settings made with those are taken over
// once; nothing else in this project mentions them (tools/check-names.sh).
//
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>
#ifndef _WIN32
#include <limits.h>
#include <stdlib.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#include <stdint.h>
#endif
#endif

namespace suite {

// Folder below %APPDATA%, ~/.config or ~/Library/Application Support
inline const char *settingsFolder() { return "SoapyRSR200"; }

// Earlier settings folders in the same place, newest first; nullptr ends the list.
inline const char *const *oldSettingsFolders()
{
    static const char *const names[] = {nullptr};
    return names;
}

// Earlier folder of the importer's profiles (Windows and macOS; Linux).
#if defined(_WIN32) || defined(__APPLE__)
inline const char *oldImporterFolder() { return "FrequencyListManager"; }
#else
inline const char *oldImporterFolder() { return "frequency-list-manager"; }
#endif
// Earlier prefix of its logins in the Windows Credential Manager.
inline const char *oldCredentialPrefix() { return "FrequencyListManager:"; }

// Folders in the user's documents, and their earlier names: an earlier folder that exists stays in use.
inline const char *logbookFolder() { return "RSR200 Logbook"; }
inline const char *oldLogbookFolder() { return "RSR200 Logbook"; }
inline const char *recordingsFolder() { return "RSR200 Recordings"; }
inline const char *oldRecordingsFolder() { return "Receiver recordings"; }

// Sections of rsr200.conf are named after programs (lower case, without ".exe").
// A program that was renamed still reads the section of its earlier name.
inline std::string currentProgramName(const std::string &name)
{
    if (name == "rsr200_tcp") return "rsr200_server";
    return name;
}

#ifndef _WIN32
// Full path of the running program, "" if the system does not say.
inline std::string programPath()
{
#ifdef __APPLE__
    char raw[4096], real[PATH_MAX];
    uint32_t n = sizeof(raw);
    if (_NSGetExecutablePath(raw, &n) != 0) return std::string();
    return ::realpath(raw, real) ? std::string(real) : std::string(raw);
#else
    char buf[4096];
    const ssize_t n = ::readlink("/proc/self/exe", buf, sizeof(buf));
    return n > 0 && n < ssize_t(sizeof(buf)) ? std::string(buf, size_t(n)) : std::string();
#endif
}
#endif

} // namespace suite
