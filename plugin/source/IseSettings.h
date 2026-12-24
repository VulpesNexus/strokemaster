// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vixen420. With an Adobe SDK linking exception: see LICENSE-EXCEPTION.
//========================================================================================
//
//  StrokeMaster switches, shared by the engine plugin (which reads them at the start of each
//  spread it draws) and the StrokeMaster panel (which writes them). They live in a small text
//  file, %APPDATA%\StrokeMaster\settings.txt, one "key=0|1" per line; a missing file or key
//  means the default, which is every correction on except separate stories and Close holes.
//  Standard C++ and Windows only, so the core tests and both plugins can include it.
//
//  The research build's control file (ISE_XF_CONTROL), when set, replaces these switches
//  entirely, so censuses and certifications measure what they ask for.
//
//========================================================================================
#pragma once

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace ise_settings {

struct Settings {
    bool enabled = true;         // the whole plugin; off: InDesign draws everything itself
    // Live text
    bool textBehind = true;      // strokes behind the fills of other letters (route W)
    bool textStory = true;       // ... across a story's threaded frames (route X)
    bool textStories = false;    // ... and across separate stories (off by default; Q26)
    bool textMiter = true;       // no miter spikes on text strokes (needs textBehind)
    // Shapes, frames, and outlined text
    bool shapes = true;          // the plugin draws page-item strokes
    bool shapeMiter = true;      // no miter spikes on shapes and outlined text (Center's interior miters clipped to the fill;
                                 // a switch of its own, chosen on 2026-10-31)
    bool wholePoints = true;     // past the miter limit, a shape's own points kept whole
    bool glyphTips = true;       // within the limit, glyph tips trimmed (live text too, 2026-10-31)
    bool effectCorners = true;   // corner-effect corners beveled past the limit, trimmed within
    bool patternPoints = true;   // whole points on dashed, dotted, and striped strokes
    bool wordOutline = true;     // Outside dashes and built-in stripes along one outline per word
    bool overlaps = true;        // overlapping contours: Outside and Inside go around the filled shape
    bool inside = true;          // Inside strokes
    bool openPaths = true;       // open paths (Center, Miter)
    bool transparency = true;    // items with opacity, blending, or object-level effects
    bool closeHoles = false;     // every hole a text stroke's outline encloses filled (opt-in, chosen on 2026-10-31)
};

/** The switches by name, in the file's order. */
struct Key { const char* name; bool Settings::*field; };
inline const Key* Keys(size_t* count)
{
    static const Key keys[] = {
        {"enabled", &Settings::enabled},
        {"text_behind", &Settings::textBehind},
        {"text_story", &Settings::textStory},
        {"text_stories", &Settings::textStories},
        {"text_miter", &Settings::textMiter},
        {"shapes", &Settings::shapes},
        {"shape_miter", &Settings::shapeMiter},
        {"whole_points", &Settings::wholePoints},
        {"glyph_tips", &Settings::glyphTips},
        {"effect_corners", &Settings::effectCorners},
        {"pattern_points", &Settings::patternPoints},
        {"word_outline", &Settings::wordOutline},
        {"overlaps", &Settings::overlaps},
        {"inside", &Settings::inside},
        {"open_paths", &Settings::openPaths},
        {"transparency", &Settings::transparency},
        {"close_holes", &Settings::closeHoles},
    };
    *count = sizeof keys / sizeof keys[0];
    return keys;
}

/** %APPDATA%\StrokeMaster, or empty when APPDATA is not set. */
inline std::wstring Folder()
{
    const wchar_t* appData = _wgetenv(L"APPDATA");
    if (appData == nullptr || *appData == 0) return std::wstring();
    return std::wstring(appData) + L"\\StrokeMaster";
}

/** The file, or the one STROKEMASTER_SETTINGS names: the tests' own, so they never read or write
    the user's switches (as the Illustrator plugin's IllustratorSettings.h, 2026-10-31). */
inline std::wstring FilePath()
{
    const wchar_t* over = _wgetenv(L"STROKEMASTER_SETTINGS");
    if (over != nullptr && *over != 0) return over;
    const std::wstring folder = Folder();
    return folder.empty() ? folder : folder + L"\\settings.txt";
}

/** The file's last write time, or false when there is no file. */
inline bool Stamp(FILETIME* stamp)
{
    const std::wstring path = FilePath();
    WIN32_FILE_ATTRIBUTE_DATA attrs;
    if (path.empty() || !GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &attrs)) return false;
    *stamp = attrs.ftLastWriteTime;
    return true;
}

/** Reads the file into `out`, starting from the defaults; false when there is no file. */
inline bool Load(Settings* out)
{
    *out = Settings();
    const std::wstring path = FilePath();
    if (path.empty()) return false;
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (f == nullptr) return false;
    size_t count = 0;
    const Key* keys = Keys(&count);
    char line[256];
    while (std::fgets(line, sizeof line, f)) {
        char key[64] = {0}, value[64] = {0};
        if (std::sscanf(line, " %63[^= ] = %63s", key, value) != 2) continue;
        // 1 or 0 (true, on, false, off too); anything else keeps the default (any value but 0
        // read as on, so "enabled=false" turned it on: the review of 2026-11-01).
        const bool on = !std::strcmp(value, "1") || !_stricmp(value, "true") || !_stricmp(value, "on");
        const bool off = !std::strcmp(value, "0") || !_stricmp(value, "false") || !_stricmp(value, "off");
        for (size_t i = 0; i < count; ++i)
            if (std::strcmp(key, keys[i].name) == 0 && (on || off)) out->*(keys[i].field) = on;
    }
    std::fclose(f);
    return true;
}

/** Writes every switch to the file, creating its folder; replaces the file in one step, so a
    drawing thread never reads half of it. */
inline bool Save(const Settings& s)
{
    const std::wstring path = FilePath(), temp = path + L".tmp";
    if (path.empty()) return false;
    // Its folder, cut at the last separator of either kind (a path with forward slashes made a
    // folder named after the file: the review of 2026-11-01).
    const size_t cut = path.find_last_of(L"\\/");
    if (cut != std::wstring::npos) CreateDirectoryW(path.substr(0, cut).c_str(), nullptr);
    FILE* f = _wfopen(temp.c_str(), L"wb");
    if (f == nullptr) return false;
    size_t count = 0;
    const Key* keys = Keys(&count);
    std::fputs("# StrokeMaster switches (the StrokeMaster panel writes this file): 1 on, 0 off\n", f);
    for (size_t i = 0; i < count; ++i) std::fprintf(f, "%s=%d\n", keys[i].name, s.*(keys[i].field) ? 1 : 0);
    const bool ok = std::fclose(f) == 0;
    return ok && MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}

} // namespace ise_settings
