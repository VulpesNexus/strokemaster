// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vixen420. With an Adobe SDK linking exception: see LICENSE-EXCEPTION.
// StrokeMasterMenu.h (the interface without a panel) against an imitation of Illustrator's menu, message, string, and
// access suites: what the submenu holds, what is checked and enabled, and what choosing an item does. macOS and Linux.
#include "RegionProbe.cpp"
#include <cstdlib>
#include <iostream>

namespace {
int checks = 0;
void Check(bool ok, const char* what) { ++checks; if (!ok) { std::cerr << "FAIL: " << what << '\n'; std::exit(1); } }

struct FakeItem { size_t group; std::string key, text; bool checked = false, enabled = true; };
std::vector<FakeItem*> items;
std::vector<std::string> groups = {kOtherPalettesMenuGroup}, messages;   // the group of the Window menu is there from the start
int locks = 0, acquired = 0, released = 0;
SPBasicSuite basic{};
AILiveEffectSuite live{};
AITimerSuite timer{};
AIMenuSuite menus{};
AIUserSuite user{};
AIUnicodeStringSuite unicode{};
SPBlocksSuite blocks{};
SPAccessSuite access_{};
int effects = 0;

std::string*& Impl(const ai::UnicodeString& s) { return *reinterpret_cast<std::string**>(const_cast<ai::UnicodeString*>(&s)); }
FakeItem* Of(AIMenuItemHandle h) { return reinterpret_cast<FakeItem*>(h); }
AIMenuGroup GroupAt(size_t i) { return reinterpret_cast<AIMenuGroup>(static_cast<std::intptr_t>(i + 1)); }
FakeItem* Named(const std::string& key) { for (FakeItem* i : items) if (i->key == "StrokeMaster " + key) return i; Check(false, key.c_str()); return nullptr; }

void SetUp() {
    basic.AcquireSuite = [](const char* n, ai::int32, const void** o) -> SPErr {
        const std::pair<const char*, const void*> suites[] = {{kAILiveEffectSuite, &live}, {kAITimerSuite, &timer}, {kAIMenuSuite, &menus},
            {kAIUserSuite, &user}, {kAIUnicodeStringSuite, &unicode}, {kSPBlocksSuite, &blocks}, {kSPAccessSuite, &access_}};
        *o = nullptr;
        for (const auto& s : suites) if (!std::strcmp(n, s.first)) { *o = s.second; ++acquired; return 0; }
        return -1;
    };
    basic.ReleaseSuite = [](const char*, ai::int32) -> SPErr { ++released; return 0; };
    basic.AllocateBlock = [](size_t size, void** o) -> SPErr { *o = std::malloc(size); return 0; };
    basic.FreeBlock = [](void* b) -> SPErr { std::free(b); return 0; };
    blocks.AllocateBlock = [](size_t size, const char*, void** o) -> SPErr { *o = std::malloc(size); return 0; };
    blocks.FreeBlock = [](void* b) -> SPErr { std::free(b); return 0; };
    live.CountLiveEffects = [](ai::int32* n) -> AIErr { *n = 0; return 0; };
    live.AddLiveEffect = [](AILiveEffectData*, AILiveEffectHandle* h) -> AIErr { *h = reinterpret_cast<AILiveEffectHandle>(static_cast<std::intptr_t>(++effects)); return 0; };
    timer.AddTimerWithOptions = [](SPPluginRef, const char*, ai::int32, AITimerOptions, AITimerHandle* h) -> AIErr { *h = reinterpret_cast<AITimerHandle>(static_cast<std::intptr_t>(77)); return 0; };
    access_.AcquirePlugin = [](SPPluginRef, SPAccessRef* a) -> SPErr { ++locks; *a = reinterpret_cast<SPAccessRef>(static_cast<std::intptr_t>(5)); return 0; };
    access_.ReleasePlugin = [](SPAccessRef) -> SPErr { --locks; return 0; };
    unicode.Initialize = [](ai::UnicodeString& s, const char* text, ai::UnicodeString::offset_type n, AICharacterEncoding) -> AIErr { Impl(s) = new std::string(text, static_cast<size_t>(n)); return 0; };
    unicode.Copy = [](ai::UnicodeString& s, const ai::UnicodeString& from) -> AIErr { Impl(s) = Impl(from) ? new std::string(*Impl(from)) : nullptr; return 0; };
    unicode.Assign = [](ai::UnicodeString& s, const ai::UnicodeString& from) -> AIErr { std::string* t = Impl(from) ? new std::string(*Impl(from)) : nullptr; delete Impl(s); Impl(s) = t; return 0; };
    unicode.Destroy = [](ai::UnicodeString& s) -> AIErr { delete Impl(s); Impl(s) = nullptr; return 0; };
    unicode.GetAs = [](const ai::UnicodeString& s, AICharacterEncoding, ai::AutoBuffer<char>& b, ai::UnicodeString::size_type& n) -> AIErr {
        n = Impl(s) ? Impl(s)->size() : 0;
        b = ai::AutoBuffer<char>(n);
        if (n) std::memcpy(b.GetBuffer(), Impl(s)->data(), n);
        return 0;
    };
    menus.AddMenuItem = [](SPPluginRef, const char* key, AIPlatformAddMenuItemDataUS* data, AIMenuItemOption options, AIMenuItemHandle* o) -> AIErr {
        const size_t group = static_cast<size_t>(std::find(groups.begin(), groups.end(), data->groupName) - groups.begin());
        Check(options == kMenuItemWantsUpdateOption, "every item asks to be updated");
        Check(group < groups.size(), "an item goes to a group that is there");
        for (const FakeItem* i : items) Check(i->key != key, "each item has a shortcut name of its own");
        items.push_back(new FakeItem{group, key, *Impl(data->itemText)});
        *o = reinterpret_cast<AIMenuItemHandle>(items.back());
        return 0;
    };
    menus.AddMenuGroupAsSubMenu = [](const char* name, AIMenuGroupOption, AIMenuItemHandle item, AIMenuGroup* g) -> AIErr {
        Check(Of(item) == items[0], "the submenu belongs to the item StrokeMaster");
        groups.push_back(name); *g = GroupAt(groups.size() - 1); return 0;
    };
    menus.AddMenuGroup = [](const char* name, AIMenuGroupOption options, const char* near, AIMenuGroup* g) -> AIErr {
        Check(options == kMenuGroupSeparatorOption && groups.back() == near, "each further group follows the last one, under a separator");
        groups.push_back(name); *g = GroupAt(groups.size() - 1); return 0;
    };
    menus.CheckItem = [](AIMenuItemHandle i, AIBoolean on) -> AIErr { Of(i)->checked = on; return 0; };
    menus.EnableItem = [](AIMenuItemHandle i) -> AIErr { Of(i)->enabled = true; return 0; };
    menus.DisableItem = [](AIMenuItemHandle i) -> AIErr { Of(i)->enabled = false; return 0; };
    menus.IsItemChecked = [](AIMenuItemHandle i, AIBoolean* on) -> AIErr { *on = Of(i)->checked; return 0; };
    menus.IsItemEnabled = [](AIMenuItemHandle i, ASBoolean* on) -> AIErr { *on = Of(i)->enabled; return 0; };
    menus.GetItemText = [](AIMenuItemHandle i, ai::UnicodeString& s) -> AIErr { s = sm_panel::Text(Of(i)->text); return 0; };
    menus.GetItemMenuGroup = [](AIMenuItemHandle i, AIMenuGroup* g) -> AIErr { *g = GroupAt(Of(i)->group); return 0; };
    menus.GetMenuGroupName = [](AIMenuGroup g, const char** name) -> AIErr { *name = groups[static_cast<size_t>(reinterpret_cast<std::intptr_t>(g)) - 1].c_str(); return 0; };
    user.MessageAlert = [](const ai::UnicodeString& s) { messages.push_back(*Impl(s)); };
}
char* Writable(const char* s) { return const_cast<char*>(s); }
void* globals = nullptr;
void Send(const char* selector, FakeItem* item) {
    AIMenuMessage m{};
    m.d.basic = &basic; m.d.globals = globals;
    m.menuItem = reinterpret_cast<AIMenuItemHandle>(item);
    Check(!PluginMain(Writable(kCallerAIMenu), Writable(selector), &m), "a menu message is taken");
}
void Choose(const std::string& key) { Send(kSelectorAIGoMenuItem, Named(key)); }
region_probe::State& State() { return *static_cast<region_probe::State*>(globals); }
bool Said(const char* text) { return !messages.empty() && messages.back().find(text) != std::string::npos; }

// What each switch disables while it is off; the master switch, everything but itself, Restore Defaults, and About StrokeMaster.
const std::vector<std::pair<std::string, std::vector<std::string>>> below = {
    {"text_behind", {"text_story", "text_stories", "object_strokes"}}, {"text_story", {"text_stories"}}, {"glyph_tips", {"flat_tips"}},
    {"whole_points", {"pattern_points", "outside_dashes"}}, {"pattern_points", {"outside_dashes"}}, {"follow_edits", {"open_documents"}}};
bool DisabledBy(const std::string& off, const std::string& item) {
    if (off == "enabled") return item != "enabled" && item != "restore" && item != "about";
    for (const auto& b : below) if (b.first == off) return std::find(b.second.begin(), b.second.end(), item) != b.second.end();
    return false;
}
}
namespace ise { namespace topology { Result process(Request const&) noexcept { Result r{}; r.status = Status::Refused; return r; } } }

int main() {
    const platform::Path file = platform::OwnSettingsFile("strokemaster-menu-settings.txt");
    SetUp();
    SPInterfaceMessage m{};
    m.d.basic = &basic;
    Check(!PluginMain(Writable(kSPInterfaceCaller), Writable(kSPInterfaceStartupSelector), &m) && m.d.globals, "the plugin starts");
    globals = m.d.globals;
    Check(locks == 1, "and stays in memory");
    Check(items.size() == 1 + 4 + 16 + 2 && groups.size() == 1 + 7, "a submenu with four commands, sixteen switches, Restore Defaults, and About StrokeMaster");
    Check(items[0]->text == "StrokeMaster" && groups[items[0]->group] == kOtherPalettesMenuGroup, "in the Window menu, where the panel's item is on Windows");
    std::string text;
    for (const FakeItem* i : items) text += groups[i->group] + " | " + i->text + (i->checked ? " [x]" : "") + (i->enabled ? "" : " (disabled)") + "\n";
    std::cout << text;

    // The switches: checked while they are on, saved at once, and each one's effect on those below it.
    const ai_settings::Settings d;
    size_t n = 0;
    const ai_settings::Key* keys = ai_settings::Keys(&n);
    auto& sw = region_probe::Switches();
    Check(sw == d, "without a file, the switches are the defaults");
    for (size_t i = 0; i < n; ++i) Check(Named(keys[i].name)->checked == d.*(keys[i].field), "a switch is checked while it is on");
    Check(!sw.followEdits && !Named("follow_edits")->checked && Named("follow_edits")->enabled && !Named("open_documents")->enabled,
          "Correct automatically is off at first");
    ai_settings::Settings all;
    for (size_t i = 0; i < n; ++i) all.*(keys[i].field) = true;
    sw = all;
    for (size_t i = 0; i < n; ++i) {
        ai_settings::Settings but = all;
        but.*(keys[i].field) = false;
        Choose(keys[i].name);
        Check(sw == but && ai_settings::Load() == but, "a switch that is chosen changes, alone, and is saved");
        for (const FakeItem* item : items) {
            const std::string what = item->key.substr(std::strlen("StrokeMaster "));
            if (item != items[0]) Check(item->enabled != DisabledBy(keys[i].name, what), "what is below a switch that is off is disabled, and nothing else");
        }
        for (size_t k = 0; k < n; ++k) Check(Named(keys[k].name)->checked == (k != i), "and keeps its own state");
        for (size_t k = 0; k < n; ++k) if (DisabledBy(keys[i].name, keys[k].name)) { Choose(keys[k].name); Check(sw == but, "it cannot be chosen"); }
        Choose(keys[i].name);
        Check(sw == all && ai_settings::Load() == all, "chosen again, it is on again");
    }

    // The commands.
    Choose("correct");
    Check(State().correctPending && State().alignPending == 0, "Correct Selection is queued for the timer");
    State().correctPending = false;
    Choose("align-outside"); Check(State().alignPending == 1, "Align Selection Outside too");
    Choose("align-inside"); Check(State().alignPending == 2, "Inside");
    Choose("align-restore"); Check(State().alignPending == 3, "Restore Alignment");
    State().alignPending = 0;
    Choose("enabled");
    for (const char* what : {"correct", "align-outside", "align-inside", "align-restore"}) Choose(what);
    Check(!State().correctPending && !State().alignPending, "with StrokeMaster off, nothing is queued");
    Check(sw.followEdits && ai_settings::Load().followEdits, "Correct automatically stays on once it was turned on, for the next sessions, too");
    Choose("restore");
    Check(sw == d && ai_settings::Load() == d && Named("correct")->enabled && !Named("text_stories")->checked && !Named("follow_edits")->checked,
          "Restore Defaults restores them all, and turns Correct automatically off again");
    Named("enabled")->checked = false;
    Send(kSelectorAIUpdateMenuItem, Named("enabled"));
    Check(Named("enabled")->checked, "an update shows the switches as they are");
    Check(messages.empty(), "nothing so far has shown a message");
    Choose("about");
    const std::string version = sm_panel::kVersion;
    Check(messages.size() == 1 && version.find("1.2.2, Mac test ") == 0 && messages[0].find("StrokeMaster " + version + "\n") == 0, "About StrokeMaster says which build this is");
    Check(Said("While \"Correct automatically\" is on,") && Said("on copies") && Said("ABSOLUTELY NO WARRANTY"), "what it does to documents, and its license");
    Send(kSelectorAIGoMenuItem, items[0]);
    Send(kSelectorAIGoMenuItem, nullptr);
    Check(messages.size() == 1 && sw == d, "an item that is another's does nothing");

    // The bridge.
    Check(sm_panel::Press("overlaps") && !sw.overlaps && !sm_panel::Press("nothing") && !sm_panel::Press("about") && messages.size() == 1, "ui-press chooses an item, but not the message");
    const std::string status = sm_panel::Status();
    std::cout << status << "\n";
    Check(status.find("{\"version\":\"" + version + "\",\"processor\":\"") == 0, "ui-status says which build this is, too");
    Check(status.find("\"pressed\":1,") != std::string::npos && status.find(",\"correct\":{\"gate\":\"ready\",") != std::string::npos,
          "that Correct Selection was chosen once, and that nothing came of it yet");
    State().correctPending = true;
    AITimerMessage tick{};
    tick.d.basic = &basic; tick.d.globals = globals;
    tick.timer = reinterpret_cast<AITimerHandle>(static_cast<std::intptr_t>(77));
    PluginMain(Writable(kCallerAITimer), Writable(kSelectorAIGoTimer), &tick);
    Check(!State().correctPending && sm_panel::Status().find(",\"correct\":{\"gate\":\"correct.suites\",") != std::string::npos,
          "and, after the timer, what came of it: here, that suites are missing");
    size_t listed = 0;
    for (size_t at = 0; (at = status.find("{\"item\":", at)) != std::string::npos; ++at) ++listed;
    Check(listed == items.size() && status.find("{\"item\":\"menu\",\"group\":\"" kOtherPalettesMenuGroup "\",\"text\":\"StrokeMaster\"") != std::string::npos &&
          status.find("\"text\":\"Overlapping contours get one outline\",\"checked\":false,\"enabled\":true}") != std::string::npos,
          "ui-status lists the items as Illustrator has them");

    _putenv_s("STROKEMASTER_SETTINGS", "/no-such-folder/deeper/settings.txt");
    Choose("overlaps");
    Check(sw.overlaps && messages.size() == 2 && Said("could not be saved") && sm_panel::Status().find("\"saved\":false") != std::string::npos,
          "switches that cannot be saved are in force, and a message says so");
    SPInterfaceMessage e{};
    e.d.basic = &basic; e.d.globals = globals;
    Check(!PluginMain(Writable(kSPInterfaceCaller), Writable(kSPInterfaceShutdownSelector), &e) && !e.d.globals, "the plugin stops");
    Check(locks == 0 && acquired == released, "and gives back what it held");
    unlink(file.c_str());
    std::cout << "menu: " << checks << " checks passed\n";
}
