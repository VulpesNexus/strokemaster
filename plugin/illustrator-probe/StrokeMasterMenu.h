// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vixen420. With an Adobe SDK linking exception: see LICENSE-EXCEPTION.
// StrokeMaster's interface where it has no panel yet (macOS): Window > StrokeMaster, a submenu with the panel's
// commands, its switches (checked while they are on), Restore Defaults, and About StrokeMaster. The functions are
// those of StrokeMasterPanel.h, so PluginMain and the bridge call the same ones on both systems. Nothing but the
// SDK is used: Illustrator draws the menu and the message.
#pragma once

#include "PanelRows.h"
#include "AIMenu.h"
#include "AIMenuGroups.h"
#include "AIUser.h"
#include "../ui/StrokeMasterAboutRes.h"
#ifdef __APPLE__
#include <sys/sysctl.h>
#endif

// The number of the test build, the only place that sets it: About StrokeMaster and the report show it, and build-mac.sh reads
// it here for the archive's name. Every build that is handed out takes the next one.
#define SM_MAC_TEST 1

namespace sm_panel {

constexpr char kVersion[] = SM_STRINGIFY(SM_VERSION_MAJOR) "." SM_STRINGIFY(SM_VERSION_MINOR) "." SM_STRINGIFY(SM_VERSION_PATCH) ", Mac test " SM_STRINGIFY(SM_MAC_TEST);

struct Menu {
    SPBasicSuite* basic = nullptr;
    AIMenuSuite* menus = nullptr;
    bool* correctPending = nullptr;   // State::correctPending
    int* alignPending = nullptr;      // State::alignPending (1 Outside, 2 Inside, 3 Restore)
    bool timerOk = false;             // without the timer a command could never run: it stays disabled
    SPAccessSuite* access = nullptr;
    SPAccessRef lock = nullptr;
    AIMenuItemHandle title = nullptr;
    // Each item, and what it does: a switch's key, or "correct", "align-outside", "align-inside", "align-restore",
    // "restore", or "about".
    struct Entry { AIMenuItemHandle item; const char* what; const Row* row; };
    std::vector<Entry> entries;
    const Entry* asked = nullptr;     // the item that PluginMain asked OwnsMenuItem about
    bool saved = true;                // whether the switches could be saved the last time
    int pressed = 0;                  // Correct Selection chosen (ui-status)
    const region_probe::State* state = nullptr;   // set by PluginMain, for what came of the last correction (ui-status)
};
inline Menu& The() { static Menu menu; return menu; }

inline std::string Plain(const wchar_t* text) { std::string out; for (; text && *text; ++text) out += static_cast<char>(*text); return out; }   // the rows are ASCII

inline ai::UnicodeString Text(const std::string& s) { return ai::UnicodeString(s.c_str(), static_cast<ai::UnicodeString::offset_type>(s.size()), kAIUTF8CharacterEncoding); }

// Whether a switch's parents are on; a switch below one that is off keeps its state and is disabled.
inline bool Reachable(const Row& row) {
    const auto& sw = region_probe::Switches();
    for (auto parent = row.parent; parent;) {
        if (!(sw.*parent)) return false;
        const Row* up = nullptr;
        for (const Row& r : Rows()) if (r.field == parent) up = &r;
        parent = up ? up->parent : nullptr;
    }
    return true;
}

inline void Show(const Menu::Entry& e) {
    const auto& sw = region_probe::Switches();
    bool enabled = true;
    if (e.row) { The().menus->CheckItem(e.item, sw.*(e.row->field)); enabled = Reachable(*e.row); }
    else if (std::strcmp(e.what, "correct") == 0 || std::strncmp(e.what, "align-", 6) == 0) enabled = sw.enabled && The().timerOk;
    if (enabled) The().menus->EnableItem(e.item); else The().menus->DisableItem(e.item);
}

inline void Refresh() { if (The().menus) for (const auto& e : The().entries) Show(e); }

inline void Alert(const std::string& text) {
    const void* s = nullptr;
    SPBasicSuite* basic = The().basic;
    if (!basic || basic->AcquireSuite(kAIUserSuite, kAIUserSuiteVersion, &s) || !s) return;
    static_cast<const AIUserSuite*>(s)->MessageAlert(Text(text));
    basic->ReleaseSuite(kAIUserSuite, kAIUserSuiteVersion);
}

// What an item of this name does. Correct Selection and the Align commands only queue the work for the plugin's undoable
// timer, as the panel does. False for a name there is not, or an item that is disabled.
inline bool Do(const char* what) {
    Menu& m = The();
    auto& sw = region_probe::Switches();
    if (std::strcmp(what, "correct") == 0) {
        if (!sw.enabled || !m.timerOk || !m.correctPending) return false;
        *m.correctPending = true;
        ++m.pressed;
        return true;
    }
    if (std::strncmp(what, "align-", 6) == 0) {
        if (!sw.enabled || !m.timerOk || !m.alignPending) return false;
        *m.alignPending = what[6] == 'o' ? 1 : what[6] == 'i' ? 2 : 3;
        return true;
    }
    if (std::strcmp(what, "about") == 0) {
        Alert(std::string("StrokeMaster ") + kVersion + "\n\n"
              "This is a first trial on the Mac. Use it on new documents or on copies.\n\n"
              "\"Correct Selection\" corrects the strokes of the selected text and shapes. While \"Correct automatically\" is on, new and "
              "edited art is corrected as you work. The corrections are saved in the file as Illustrator's own attributes.\n\n"
              "https://github.com/VulpesNexus/strokemaster\n\n"
              "Copyright \xC2\xA9 2026 Vixen420. Free software under the GNU General Public License, version 3 or later, with an "
              "Adobe Illustrator SDK linking exception. It comes with ABSOLUTELY NO WARRANTY.");
        return true;
    }
    if (std::strcmp(what, "restore") == 0) sw = ai_settings::Settings{};
    else {
        const Row* row = nullptr;
        for (const Row& r : Rows()) if (r.key && std::strcmp(r.key, what) == 0) row = &r;
        if (!row || !Reachable(*row)) return false;
        sw.*(row->field) = !(sw.*(row->field));
    }
    m.saved = ai_settings::Save(sw);
    Refresh();
    if (!m.saved) Alert("The switches could not be saved: they are in force until Illustrator quits.");
    return true;
}

inline bool Startup(SPBasicSuite* basic, SPPluginRef self, bool* correctPending, int* alignPending, bool timerOk) {
    Menu& m = The();
    m.basic = basic; m.correctPending = correctPending; m.alignPending = alignPending; m.timerOk = timerOk;
    const void* s = nullptr;
    // Kept in memory, as the panel's Startup does it: the items, the switches, and the effects' handles are in static storage.
    if (!basic->AcquireSuite(kSPAccessSuite, kSPAccessSuiteVersion, &s) && s) {
        m.access = static_cast<SPAccessSuite*>(const_cast<void*>(s));
        m.access->AcquirePlugin(self, &m.lock);
    }
    s = nullptr;
    if (basic->AcquireSuite(kAIMenuSuite, kAIMenuVersion, &s) || !s) return false;
    m.menus = static_cast<AIMenuSuite*>(const_cast<void*>(s));
    if (!EnsureUnicode(basic)) return false;
    const auto add = [&](const char* group, const char* key, const std::string& text, AIMenuItemHandle& item) {
        AIPlatformAddMenuItemDataUS data;
        data.groupName = group;
        data.itemText = Text(text);
        return !m.menus->AddMenuItem(self, key, &data, kMenuItemWantsUpdateOption, &item) && item;
    };
    // Groups inside the submenu, each under a separator. Their names are in one namespace with every plugin's, hence the prefix.
    static const char* const groups[] = {"StrokeMaster Commands", "StrokeMaster Switch", "StrokeMaster Stacking", "StrokeMaster Corners",
                                         "StrokeMaster Contours", "StrokeMaster Edits", "StrokeMaster Last"};
    constexpr size_t last = sizeof groups / sizeof groups[0] - 1;
    AIMenuGroup made = nullptr;
    if (!add(kOtherPalettesMenuGroup, "StrokeMaster Menu", "StrokeMaster", m.title) ||
        m.menus->AddMenuGroupAsSubMenu(groups[0], kMenuGroupNoOptions, m.title, &made)) return false;
    for (size_t i = 1; i <= last; ++i)
        if (m.menus->AddMenuGroup(groups[i], kMenuGroupSeparatorOption, groups[i - 1], &made)) return false;
    // An item's shortcut name, which scripts choose it by (app.executeMenuCommand), is "StrokeMaster " and what it does.
    const auto entry = [&](const char* group, const char* what, const std::string& text, const Row* row) {
        AIMenuItemHandle item = nullptr;
        if (add(group, ("StrokeMaster " + std::string(what)).c_str(), text, item)) m.entries.push_back({item, what, row});
    };
    entry(groups[0], "correct", "Correct Selection", nullptr);
    entry(groups[0], "align-outside", "Align Selection Outside", nullptr);
    entry(groups[0], "align-inside", "Align Selection Inside", nullptr);
    entry(groups[0], "align-restore", "Restore Alignment", nullptr);
    size_t at = 1;   // the switch of all of them, then one group for each heading
    for (const Row& r : Rows()) { if (!r.field) { if (at + 1 < last) ++at; } else entry(groups[at], r.key, Plain(r.label), &r); }
    entry(groups[last], "restore", "Restore Defaults", nullptr);
    entry(groups[last], "about", "About StrokeMaster...", nullptr);
    Refresh();
    return true;
}

inline bool OwnsMenuItem(AIMenuItemHandle item) {
    Menu& m = The();
    m.asked = nullptr;
    for (const auto& e : m.entries) if (e.item == item) m.asked = &e;
    return m.asked || (item && item == m.title);
}
inline void ToggleShown() { if (The().asked) Do(The().asked->what); }   // an item was chosen
inline void UpdateMenu() { if (The().asked) Show(*The().asked); }       // the menu is about to be shown: each item is asked about by itself

inline void Shutdown() {
    Menu& m = The();
    if (m.basic && m.menus) m.basic->ReleaseSuite(kAIMenuSuite, kAIMenuVersion);
    if (m.access && m.lock) m.access->ReleasePlugin(m.lock);
    if (m.basic && m.access) m.basic->ReleaseSuite(kSPAccessSuite, kSPAccessSuiteVersion);
    m = Menu{};
}

// Which half of the plugin runs, for the report: a script cannot tell.
inline const char* Processor() {
#if defined(__aarch64__)
    return "Apple silicon";
#elif defined(__APPLE__)
    int translated = 0;
    size_t size = sizeof translated;
    return !sysctlbyname("sysctl.proc_translated", &translated, &size, nullptr, 0) && translated ? "Apple silicon, through Rosetta" : "Intel";
#else
    return "not a Mac";
#endif
}

// The bridge's "ui-status", as JSON: this build, what came of the last correction ("correct", as the bridge's own "correct" says it), and the
// menu as Illustrator itself has it. The report is made from it.
std::string Status() {
    const Menu& m = The();
    const auto yes = [](bool on) { return on ? "true" : "false"; };
    std::string out = std::string("{\"version\":\"") + kVersion + "\",\"processor\":\"" + Processor() + "\",\"panel\":false,\"menu\":" + yes(m.title) +
                      ",\"pressed\":" + std::to_string(m.pressed) + ",\"saved\":" + yes(m.saved) +
                      (m.state ? ",\"correct\":" + region_probe::CorrectJson(*m.state) : "") + ",\"items\":[";
    const auto item = [&](const char* what, AIMenuItemHandle handle) {
        AIMenuGroup group = nullptr;
        const char* name = nullptr;
        ai::UnicodeString text;
        ASBoolean enabled = false;
        AIBoolean checked = false;
        if (!m.menus->GetItemMenuGroup(handle, &group) && group) m.menus->GetMenuGroupName(group, &name);
        m.menus->GetItemText(handle, text);
        m.menus->IsItemEnabled(handle, &enabled);
        m.menus->IsItemChecked(handle, &checked);
        out += std::string(out.back() == '[' ? "" : ",") + "{\"item\":\"" + what + "\",\"group\":\"" + (name ? name : "") + "\",\"text\":\"" + text.as_UTF8() +
               "\",\"checked\":" + yes(checked) + ",\"enabled\":" + yes(enabled) + "}";
    };
    if (m.title) item("menu", m.title);
    for (const auto& e : m.entries) item(e.what, e.item);
    return out + "]}";
}
// The bridge's "ui-press": an item by what it does, as chosen in the menu, but not the message, which would wait for an answer.
bool Press(const char* what) { return std::strcmp(what, "about") != 0 && Do(what); }
bool Shot() { return false; }

} // namespace sm_panel
