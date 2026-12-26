// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vixen420. With an Adobe SDK linking exception: see LICENSE-EXCEPTION.
// What the shared code asks of Windows, on macOS: the process number, a comparison, and the file of the switches. Nothing but
// POSIX, so the test suites run on Linux too.
#pragma once

#include <pwd.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

// Under their Windows names, so that the lines that use them are the same on both systems.
inline unsigned long GetCurrentProcessId() { return static_cast<unsigned long>(getpid()); }
inline int _strnicmp(const char* a, const char* b, size_t n) { return strncasecmp(a, b, n); }
inline int _putenv_s(const char* name, const char* value) { return setenv(name, value, 1); }   // for the tests

namespace platform {

using Path = std::string;   // UTF-8

/** ~/Library/Application Support/StrokeMaster/settings-illustrator.txt, or the file STROKEMASTER_SETTINGS names
    (the tests, so they never read or write the user's switches); empty when neither is known. */
inline Path SettingsFile()
{
    if (const char* over = std::getenv("STROKEMASTER_SETTINGS")) if (*over) return over;
    const char* home = std::getenv("HOME");
    if (!home || !*home) { const passwd* user = getpwuid(getuid()); home = user ? user->pw_dir : nullptr; }
    if (!home || !*home) return Path();
    return Path(home) + "/Library/Application Support/StrokeMaster/settings-illustrator.txt";
}

/** The start of the file, at most `most` bytes, and a zero after them; false when it cannot be opened. */
inline bool ReadText(const Path& path, char* out, size_t most)
{
    FILE* f = path.empty() ? nullptr : std::fopen(path.c_str(), "rb");
    if (!f) return false;
    const size_t got = std::fread(out, 1, most, f);
    std::fclose(f);
    out[got] = 0;
    return true;
}

/** Writes the file (and its folder); false when it could not. Written beside it, then moved over it in one step. */
inline bool WriteText(const Path& path, const std::string& text)
{
    if (path.empty()) return false;
    const Path temp = path + ".tmp";
    const size_t cut = path.rfind('/');
    if (cut != Path::npos && cut) mkdir(path.substr(0, cut).c_str(), 0755);
    FILE* f = std::fopen(temp.c_str(), "wb");
    if (!f) return false;
    const bool ok = std::fwrite(text.data(), 1, text.size(), f) == text.size() && std::fflush(f) == 0 && fsync(fileno(f)) == 0;
    if (std::fclose(f) != 0 || !ok || std::rename(temp.c_str(), path.c_str()) != 0) { unlink(temp.c_str()); return false; }
    return true;
}

/** For the tests: a settings file of their own among the temporary files, not there yet, and STROKEMASTER_SETTINGS set to it. */
inline Path OwnSettingsFile(const char* name)
{
    const char* folder = std::getenv("TMPDIR");
    Path path = folder && *folder ? folder : "/tmp";
    if (path.back() != '/') path += '/';
    path += name;
    unlink(path.c_str());
    _putenv_s("STROKEMASTER_SETTINGS", path.c_str());
    return path;
}

} // namespace platform
