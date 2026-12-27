// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vixen420. With an Adobe SDK linking exception: see LICENSE-EXCEPTION.

// What the plugin writes into an object's appearance: the glyph-tip fills, Close holes' fill, the
// order of the fields, and the alignment commands; and how it groups stories. RegionProbe.cpp's own
// functions run against a small imitation of Illustrator (paths, text frames, groups, styles, and
// dictionaries in memory). No Illustrator, and nothing is drawn: how the result looks needs the host.
#include "RegionProbe.cpp"
#include "AINotifier.h"
#include <cstdlib>
#include <functional>
#include <iostream>
#include <map>
#include <regex>
using namespace region_probe;

namespace {
int checks = 0;
void Check(bool ok, const char* what) { ++checks; if (!ok) { std::cerr << "FAIL: " << what << '\n'; std::exit(1); } }

// The imitation's objects. Handles are their addresses; only what is read of a text is freed, the program is short.
struct Value { int kind = 0; double real = 0; int integer = 0; bool boolean = false; std::string text; struct Dict* inner = nullptr; };   // inner: kind 5, a dictionary
struct Dict { std::map<std::string, Value> v; };
struct Effect { std::string name; Dict* params; };
struct Field {
    bool isFill = false;
    AIFillStyle fill{};
    AIStrokeStyle stroke{};
    std::vector<Effect*> effects;
    std::string paintEffect;            // "Adobe Stroke Offset" on an Outside or Inside stroke
    Dict* paintParams = nullptr;
    AIBoolean visible = true;
    bool opaque = true;                 // the field's own opacity 100% and blending mode Normal
};
struct Style { std::vector<Field*> fields; int contents = -1; std::vector<Effect*> post; bool clear = false; };   // post: effects on the whole object; clear: its opacity is not 100%
struct Item {
    short type = kUnknownArt;
    bool layer = false;
    Item* parent = nullptr;
    std::vector<Item*> children;
    Style* style = nullptr;
    std::vector<AIPathSegment> segments;
    bool closed = true;
    Dict* dict = nullptr;
    // A text frame's story, and its characters' one fill and one stroke. With `words`, the characters are
    // the story's (below), and `room` is how many of them this frame shows.
    int story = -1;
    struct Words* words = nullptr;
    int room = 0;
    bool charStroke = true;
    AIFillStyle charFill{};
    AIStrokeStyle charStrokeStyle{};
    AIRealRect box{};
    ai::int32 attributes = 0;
    double opacity = 1;
    size_t stamp = 0;
    bool isolated = false, masked = false, disposed = false, blank = false;   // masked: it has an opacity mask; blank: no text
    AIKnockout knockout = kAIKnockoutInherit;
};
// A story's text as Illustrator has it: one text that runs through its frames in their order. Each character
// keeps its paint wherever it flows, and the last frame's range holds the text that no frame shows.
struct Letter {
    bool stroke = true, fillFirst = true;
    AIFillStyle fill{};
    AIStrokeStyle line{};               // the stroke it has while its stroke is on
    bool styled = false;                // that stroke comes from a character or paragraph style
    bool none = false;                  // its color was set to None, by a script
    bool weighed = false;               // a weight of its own beside a style's stroke: None in a panel leaves one of 1 pt
};
// What Illustrator reports of a letter's stroke, as read in 30.8.3 and 31.0.1 on 2026-12-26. While it is on: all of it. While it
// is off: no color, and the path style has none either and a weight of 1, whatever the stroke was; only the weight attribute
// stays. What is set on the letter itself is only what differs from the document's default, a black stroke of 1 pt: the color, also
// while the stroke is off (None is a color there, of the kind none), and the weight, where 1.005 is still 1, but 1.01 is not. Of a
// stroke that a style gives, nothing is.
AIColor NoColor() { AIColor c{}; c.kind = kNoneColor; return c; }
bool Black(const AIColor& c) { return c.kind == kThreeColor && !c.c.rgb.red && !c.c.rgb.green && !c.c.rgb.blue; }
bool OwnColor(const Letter& l) { return l.none || (!l.styled && !Black(l.line.color)); }
bool OwnWidth(const Letter& l) { return l.weighed || (!l.styled && l.line.width != 1); }
AIReal Weight(double w) { return static_cast<AIReal>(std::fabs(w - 1) < .0075 ? 1 : w); }
AIStrokeStyle PathStroke(const Letter& l) {
    AIStrokeStyle k = l.line;
    if (!l.stroke || l.none) k.color = NoColor();
    if (!l.stroke) k.width = 1;
    return k;
}
struct Paint { bool assigned = false; AIColor color{}; };   // an ATE paint; Illustrator dies when an unassigned one is converted
struct Words { std::vector<Letter> text; std::vector<Item*> frames; };
struct Span { Item* frame = nullptr; int from = 0, to = 0; };   // a text range
Span Extent(Item* i) {
    if (!i->words) return {i, 0, i->blank ? 0 : 6};
    Span s{i, 0, 0};
    for (Item* f : i->words->frames) {
        const int left = static_cast<int>(i->words->text.size()) - s.to;
        s.from = s.to;
        s.to += f == i->words->frames.back() ? left : (std::min)(left, f->room);
        if (f == i) break;
    }
    return s;
}
std::vector<Letter> Letters(const Span& s) {
    if (s.frame->words) return {s.frame->words->text.begin() + s.from, s.frame->words->text.begin() + s.to};
    return std::vector<Letter>(static_cast<size_t>(s.to - s.from), Letter{s.frame->charStroke, true, s.frame->charFill, s.frame->charStrokeStyle});
}
bool Alike(const Letter& a, const Letter& b) {
    return a.stroke == b.stroke && a.styled == b.styled && a.none == b.none && a.weighed == b.weighed && a.fillFirst == b.fillFirst && !std::memcmp(&a.fill, &b.fill, sizeof a.fill) && !std::memcmp(&a.line, &b.line, sizeof a.line);
}
// A character feature set, read from a range or to be written. lined: with a whole stroke, `line`, and its miter limit in `limit`.
struct Chars { std::vector<Letter> read; int stroke = -1, fillFirst = -1; double limit = 0, width = 0; bool local = false, cleared = false, lined = false; AIStrokeStyle line{}; };
struct Runs { std::vector<Span> each; size_t at = 0; };
Item* page = nullptr;                   // the document's layer, which GetMatchingArt searches
size_t edits = 1;                       // Illustrator's global time stamp: one more with every change of art
void Edited(Item* i) { i->stamp = ++edits; }
// Illustrator refuses the change these count down to: a move, a change of characters, an appearance, a path's paint.
int refuseMove = 0, refuseChars = 0, refuseStyle = 0, refusePaint = 0;
int refuseAlign = 0;    // its own alignment of a stroke
int refuseDelete = 0;   // an entry of a dictionary taken off; -1, always
bool longRuns = false;                  // a frame's runs go on into the next frame (seen to end with the frame, but not promised)
bool refuseBlank = false;               // and changes of the characters of a frame without text (whether it does is not known)
// It refuses any change of locked art too ("An art object must be unlocked before making changes to it": AIArt.h).
bool Refused(Item* i, int& countdown) { return (countdown > 0 && --countdown == 0) || (i->attributes & kArtLocked); }

SPBasicSuite basic{};
AILiveEffectSuite live{};
AIArtSuite art{};
AIPathSuite path{};
AIPathStyleSuite paint{};
AIArtStyleSuite styles{};
AIArtStyleParserSuite parser{};
AIDictionarySuite dict{};
AITextFrameSuite text{};
AIPaintStyleSuite paintStyle{};
AIMatchingArtSuite matching{};
AIMdMemorySuite memory{};
ATE::TextRangeSuite ranges{};
ATE::CharFeaturesSuite features{};
ATE::TextFrameSuite frames{};
ATE::TextRunsIteratorSuite runs{};
ATE::ApplicationPaintSuite paints{};
AIBlendStyleSuite blend{};
AIMaskSuite masks{};
AIATEPaintSuite atePaint{};
AIDocumentSuite document{};
AIDocumentListSuite documentList{};
AINotifierSuite notifier{};
AITimerSuite timer{};
AIUndoSuite undo{};
AIBeautifulStrokesSuite widths{};
AIEntrySuite entries{};
AIArraySuite arrays{};
bool strokeOptions = false;             // the three above are there: only the checks of the alignment commands need width profiles

// Documents as Illustrator 30.8.3 and 31.0.1 handled them on 2026-12-26: a document opened later can have the handle of a closed
// one. File > Revert closes the document and opens it again, with the same handle or another; Save and Save As keep the handle. What
// is opened has art with later time stamps, which are the application's, not the document's. Illustrator tells the plugins at once
// that a document was opened (made, too) or closed, with its handle, also several times within one script, and of a closed one when
// it is gone from the list. After a Revert that is called off it says "opened" as well. Unless a check opens one of these, each
// page is a document of its own, and nothing is told.
struct Document { char* handle = nullptr; Item* page = nullptr; };
std::vector<Document> opened;                       // the active one first
std::vector<char*> closedHandles;
std::vector<std::string> wanted;                    // the notifiers the plugin asked for
bool listed = false, notifies = false;              // the two suites are there
bool typingNow = false, noDocument = false;         // text has the focus, and GetDocument fails for a moment (seen after a Revert)
void* globals = nullptr;                            // the plugin's, once it was started
int undoSteps = 0;                                  // undo steps asked for (AIUndoSuite::SetKind)

template<class T, class U> T As(U u) { return reinterpret_cast<T>(u); }
Item* I(AIArtHandle a) { return As<Item*>(a); }
Field* F(AIParserPaintField f) { return As<Field*>(f); }
Style* S(AIStyleParser p) { return As<Style*>(p); }
AIArtHandle Handle(Item* i) { return As<AIArtHandle>(i); }

std::map<std::string, std::string*>& Names() { static std::map<std::string, std::string*> names; return names; }
std::string* Name(const char* n) { auto& p = Names()[n]; if (!p) p = new std::string(n); return p; }
const std::string& KeyText(AIDictKey k) { return *As<const std::string*>(k); }
Value& Entry(AIDictionaryRef d, AIDictKey k) { return As<Dict*>(d)->v[KeyText(k)]; }
const Value* Find(ConstAIDictionaryRef d, AIDictKey k, int kind) {
    auto* x = As<Dict*>(const_cast<void*>(static_cast<const void*>(d)));
    if (!x) return nullptr;
    const auto it = x->v.find(KeyText(k));
    return it == x->v.end() || it->second.kind != kind ? nullptr : &it->second;
}
// A style and its parser are copies of one another, as Illustrator's are.
Style* Copy(const Style* s) { auto* o = new Style(*s); for (Field*& f : o->fields) f = new Field(*f); return o; }

Dict* OffsetParams(bool inside) { auto* d = new Dict; Value v; v.kind = 3; v.boolean = inside; d->v["StrokeOffsetInside"] = v; return d; }
Field* FirstStroke(Item* i) { for (Field* f : i->style->fields) if (!f->isFill) return f; return nullptr; }
// Of a compound path with an open contour, Illustrator drops an alignment that a command gave it when that command is over at the
// latest: the stroke is Center then. If the command had hidden the stroke, it shows again, in Illustrator already within the command,
// here after it (read back in 30.8.3 and 31.0.1 on 2026-12-27).
void DropAlignments(Item* i) {
    if (i->type == kCompoundPathArt && std::any_of(i->children.begin(), i->children.end(), [](const Item* c) { return !c->closed; }))
        for (Field* f : i->style->fields) if (!f->isFill && f->paintEffect == "Adobe Stroke Offset") { f->paintEffect.clear(); f->paintParams = nullptr; f->visible = true; }
    for (Item* c : i->children) DropAlignments(c);
}

void SetUp() {
    basic.AcquireSuite = [](const char* n, ai::int32, const void** o) -> SPErr {
        const std::pair<const char*, const void*> suites[] = {
            {kAILiveEffectSuite, &live}, {kAIDictionarySuite, &dict}, {kAIArtStyleParserSuite, &parser}, {kAIPaintStyleSuite, &paintStyle},
            {kAIMatchingArtSuite, &matching}, {kAIMdMemorySuite, &memory}, {kAIArtSuite, &art}, {kAIPathSuite, &path}, {kAIPathStyleSuite, &paint},
            {kAITextFrameSuite, &text}, {kTextRangeSuite, &ranges}, {kCharFeaturesSuite, &features}, {kTextFrameSuite, &frames},
            {kTextRunsIteratorSuite, &runs}, {kApplicationPaintSuite, &paints}, {kAIArtStyleSuite, &styles}, {kAIBlendStyleSuite, &blend}, {kAIMaskSuite, &masks}, {kAIATEPaintSuite, &atePaint},
            {kAIDocumentSuite, &document}, {kAIUndoSuite, &undo}, {kAITimerSuite, &timer},
            {listed ? kAIDocumentListSuite : "", &documentList}, {notifies ? kAINotifierSuite : "", &notifier},
            {strokeOptions ? kAIBeautifulStrokesSuite : "", &widths}, {strokeOptions ? kAIEntrySuite : "", &entries}, {strokeOptions ? kAIArraySuite : "", &arrays}};
        *o = nullptr;
        for (const auto& s : suites) if (!std::strcmp(n, s.first)) { *o = s.second; return 0; }
        return -1;
    };
    basic.ReleaseSuite = [](const char*, ai::int32) -> SPErr { return 0; };
    dict.Key = [](const char* k) -> AIDictKey { return As<AIDictKey>(Name(k)); };
    dict.Release = [](AIDictionaryRef) -> ai::int32 { return 0; };
    dict.SetRealEntry = [](AIDictionaryRef d, AIDictKey k, AIReal v) -> AIErr { Value x; x.kind = 1; x.real = v; Entry(d, k) = x; return 0; };
    dict.SetIntegerEntry = [](AIDictionaryRef d, AIDictKey k, ai::int32 v) -> AIErr { Value x; x.kind = 2; x.integer = v; Entry(d, k) = x; return 0; };
    dict.SetBooleanEntry = [](AIDictionaryRef d, AIDictKey k, AIBoolean v) -> AIErr { Value x; x.kind = 3; x.boolean = v != 0; Entry(d, k) = x; return 0; };
    dict.SetStringEntry = [](AIDictionaryRef d, AIDictKey k, const char* v) -> AIErr { Value x; x.kind = 4; x.text = v; Entry(d, k) = x; return 0; };
    dict.DeleteEntry = [](AIDictionaryRef d, AIDictKey k) -> AIErr {
        if (refuseDelete < 0 || (refuseDelete > 0 && --refuseDelete == 0)) return 1;
        As<Dict*>(d)->v.erase(KeyText(k));
        return 0;
    };
    dict.GetRealEntry = [](ConstAIDictionaryRef d, AIDictKey k, AIReal* v) -> AIErr { const auto* x = Find(d, k, 1); if (!x) return 1; *v = static_cast<AIReal>(x->real); return 0; };
    dict.GetIntegerEntry = [](ConstAIDictionaryRef d, AIDictKey k, ai::int32* v) -> AIErr { const auto* x = Find(d, k, 2); if (!x) return 1; *v = x->integer; return 0; };
    dict.GetBooleanEntry = [](ConstAIDictionaryRef d, AIDictKey k, AIBoolean* v) -> AIErr { const auto* x = Find(d, k, 3); if (!x) return 1; *v = x->boolean; return 0; };
    dict.GetStringEntry = [](ConstAIDictionaryRef d, AIDictKey k, const char** v) -> AIErr { const auto* x = Find(d, k, 4); if (!x) return 1; *v = x->text.c_str(); return 0; };
    live.GetLiveEffectHandleByName = [](const char* n, AILiveEffectHandle* h) -> AIErr { *h = As<AILiveEffectHandle>(Name(n)); return 0; };
    live.GetLiveEffectName = [](AILiveEffectHandle h, const char** n) -> AIErr { *n = As<std::string*>(h)->c_str(); return 0; };
    live.CreateLiveEffectParameters = [](AILiveEffectParameters* o) -> AIErr { *o = As<AILiveEffectParameters>(new Dict); return 0; };
    art.GetArtType = [](AIArtHandle a, short* t) -> AIErr { *t = I(a)->type; return 0; };
    art.GetArtParent = [](AIArtHandle a, AIArtHandle* p) -> AIErr { *p = Handle(I(a)->parent); return 0; };
    art.GetArtFirstChild = [](AIArtHandle a, AIArtHandle* c) -> AIErr { *c = I(a)->children.empty() ? nullptr : Handle(I(a)->children[0]); return 0; };
    art.GetArtSibling = [](AIArtHandle a, AIArtHandle* c) -> AIErr {
        Item* x = I(a);
        *c = nullptr;
        if (x->parent) for (size_t i = 0; i + 1 < x->parent->children.size(); ++i) if (x->parent->children[i] == x) *c = Handle(x->parent->children[i + 1]);
        return 0;
    };
    art.HasDictionary = [](AIArtHandle a) -> AIBoolean { return I(a)->dict != nullptr; };
    art.GetDictionary = [](AIArtHandle a, AIDictionaryRef* d) -> AIErr { if (!I(a)->dict) I(a)->dict = new Dict; *d = As<AIDictionaryRef>(I(a)->dict); return 0; };
    art.IsArtLayerGroup = [](AIArtHandle a, ASBoolean* b) -> AIErr { *b = I(a)->layer; return 0; };
    path.GetPathSegmentCount = [](AIArtHandle a, ai::int16* n) -> AIErr { *n = static_cast<ai::int16>(I(a)->segments.size()); return 0; };
    path.GetPathClosed = [](AIArtHandle a, AIBoolean* c) -> AIErr { *c = I(a)->closed; return 0; };
    path.GetPathSegments = [](AIArtHandle a, ai::int16 from, ai::int16 n, AIPathSegment* o) -> AIErr { for (int i = 0; i < n; ++i) o[i] = I(a)->segments[from + i]; return 0; };
    styles.GetArtStyle = [](AIArtHandle a, AIArtStyleHandle* s) -> AIErr {
        if (I(a)->opacity != 1 && !I(a)->style) I(a)->style = new Style;
        if (I(a)->style) I(a)->style->clear = I(a)->opacity != 1;
        *s = As<AIArtStyleHandle>(I(a)->style);
        return 0;
    };
    styles.SetArtStyle = [](AIArtHandle a, AIArtStyleHandle s) -> AIErr {
        if (Refused(I(a), refuseStyle)) return 1;
        I(a)->style = As<Style*>(s);
        Edited(I(a));
        return 0;
    };
    paint.GetPathStyle = [](AIArtHandle a, AIPathStyle* o, AIBoolean*) -> AIErr {
        *o = AIPathStyle{};
        for (Field* f : I(a)->style->fields) {
            if (f->isFill && !o->fillPaint && f->effects.empty()) { o->fillPaint = true; o->fill = f->fill; }
            if (!f->isFill && !o->strokePaint) { o->strokePaint = true; o->stroke = f->stroke; }
        }
        return 0;
    };
    paint.SetPathStyle = [](AIArtHandle a, const AIPathStyle* o) -> AIErr {
        if (refusePaint > 0 && --refusePaint == 0) return 1;
        I(a)->style = Copy(I(a)->style);
        if (Field* f = FirstStroke(I(a))) f->stroke = o->stroke;
        return 0;
    };
    // Taken for a compound path with an open contour, too, and read back so until the command is over (DropAlignments).
    paintStyle.SetStrokeAlignment = [](AIArtHandle a, ai::uint32 align) -> AIErr {
        if (refuseAlign > 0 && --refuseAlign == 0) return 1;
        I(a)->style = Copy(I(a)->style);
        if (Field* f = FirstStroke(I(a))) {
            f->paintEffect = align == kAIStrokeAlignmentCenter ? "" : "Adobe Stroke Offset";
            f->paintParams = align == kAIStrokeAlignmentCenter ? nullptr : OffsetParams(align == kAIStrokeAlignmentInside);
        }
        return 0;
    };
    parser.NewParser = [](AIStyleParser* p) -> AIErr { *p = As<AIStyleParser>(new Style); return 0; };
    parser.DisposeParser = [](AIStyleParser) -> AIErr { return 0; };
    parser.ParseStyle = [](AIStyleParser p, AIArtStyleHandle s) -> AIErr { *S(p) = *Copy(As<Style*>(s)); return 0; };
    parser.CreateNewStyle = [](AIStyleParser p, AIArtStyleHandle* s) -> AIErr { *s = As<AIArtStyleHandle>(Copy(S(p))); return 0; };
    parser.ContainsTransparency = [](AIStyleParser p) -> AIBoolean {
        for (const Field* f : S(p)->fields) if (!f->opaque) return true;
        return S(p)->clear;
    };
    parser.ContainsEffects = [](AIStyleParser p) -> AIBoolean {
        for (const Field* f : S(p)->fields) if (!f->effects.empty()) return true;
        return !S(p)->post.empty();
    };
    parser.DisposePaintField = [](AIParserPaintField) -> AIErr { return 0; };
    parser.DisposeParserLiveEffect = [](AIParserLiveEffect) -> AIErr { return 0; };
    parser.CountPreEffects = [](AIStyleParser) -> ai::int32 { return 0; };
    parser.CountPostEffects = [](AIStyleParser p) -> ai::int32 { return static_cast<ai::int32>(S(p)->post.size()); };
    parser.GetNthPostEffect = [](AIStyleParser p, ai::int32 n, AIParserLiveEffect* e) -> AIErr { *e = As<AIParserLiveEffect>(S(p)->post[n]); return 0; };
    parser.CountPaintFields = [](AIStyleParser p) -> ai::int32 { return static_cast<ai::int32>(S(p)->fields.size()); };
    parser.GetNthPaintField = [](AIStyleParser p, ai::int32 n, AIParserPaintField* f) -> AIErr {
        if (n < 0 || n >= static_cast<ai::int32>(S(p)->fields.size())) return 1;
        *f = As<AIParserPaintField>(S(p)->fields[n]);
        return 0;
    };
    parser.GetGroupContentsPosition = [](AIStyleParser p) -> ai::int32 { return S(p)->contents; };
    parser.MoveGroupContentsPosition = [](AIStyleParser p, ai::int32 n) -> AIErr { S(p)->contents = n; return 0; };
    parser.InsertNthPaintField = [](AIStyleParser p, ai::int32 n, AIParserPaintField f) -> AIErr {
        auto& v = S(p)->fields;
        v.insert(n < 0 ? v.end() : v.begin() + n, F(f));
        if (n >= 0 && n < S(p)->contents) ++S(p)->contents;   // the letters stay where they were among the fields (read back on 2026-12-27)
        return 0;
    };
    parser.RemovePaintField = [](AIStyleParser p, AIParserPaintField f, AIBoolean) -> AIErr {
        auto& v = S(p)->fields;
        const auto at = std::find(v.begin(), v.end(), F(f));
        if (at - v.begin() < S(p)->contents) --S(p)->contents;
        v.erase(at);
        return 0;
    };
    parser.CountEffectsOfPaintField = [](AIParserPaintField f) -> ai::int32 { return static_cast<ai::int32>(F(f)->effects.size()); };
    parser.GetNthEffectOfPaintField = [](AIParserPaintField f, ai::int32 n, AIParserLiveEffect* e) -> AIErr { *e = As<AIParserLiveEffect>(F(f)->effects[n]); return 0; };
    parser.InsertNthEffectOfPaintField = [](AIStyleParser, AIParserPaintField f, ai::int32 n, AIParserLiveEffect e) -> AIErr {
        auto& v = F(f)->effects;
        v.insert(n < 0 ? v.end() : v.begin() + n, As<Effect*>(e));
        return 0;
    };
    parser.NewParserLiveEffect = [](AILiveEffectHandle h, AILiveEffectParameters p, AIParserLiveEffect* o) -> AIErr {
        *o = As<AIParserLiveEffect>(new Effect{*As<std::string*>(h), As<Dict*>(p)});
        return 0;
    };
    parser.GetLiveEffectParams = [](AIParserLiveEffect e, AILiveEffectParameters* p) -> AIErr { *p = As<AILiveEffectParameters>(As<Effect*>(e)->params); return 0; };
    parser.GetLiveEffectNameAndVersion = [](AIParserLiveEffect e, const char** n, ai::int32*, ai::int32*) -> AIErr { *n = As<Effect*>(e)->name.c_str(); return 0; };
    parser.IsFill = [](AIParserPaintField f) -> AIBoolean { return F(f)->isFill; };
    parser.IsStroke = [](AIParserPaintField f) -> AIBoolean { return !F(f)->isFill; };
    parser.GetPaintFieldVisible = [](AIParserPaintField f, AIBoolean* v) -> AIErr { *v = F(f)->visible; return 0; };
    parser.SetParserPaintFieldVisible = [](AIParserPaintField f, AIBoolean v) -> AIErr { F(f)->visible = v; return 0; };
    parser.IsNormalOpaquePaintBlend = [](AIParserPaintField f) -> AIBoolean { return F(f)->opaque; };
    parser.GetFill = [](AIParserPaintField f, AIFillStyle* o, AIArtStylePaintData*) -> AIErr { *o = F(f)->fill; return 0; };
    parser.GetStroke = [](AIParserPaintField f, AIStrokeStyle* o, AIArtStylePaintData*) -> AIErr { *o = F(f)->stroke; return 0; };
    parser.SetStroke = [](AIParserPaintField f, AIStrokeStyle* o, AIArtStylePaintData*) -> AIErr { F(f)->stroke = *o; return 0; };
    parser.GetFocusStroke = [](AIStyleParser p, AIParserPaintField* f) -> AIErr {
        for (Field* x : S(p)->fields) if (!x->isFill) { *f = As<AIParserPaintField>(x); return 0; }
        return 1;
    };
    parser.GetPaintLiveEffectInfo = [](AIParserPaintField f, AILiveEffectHandle* h, AILiveEffectParameters* p) -> AIErr {
        *h = F(f)->paintEffect.empty() ? nullptr : As<AILiveEffectHandle>(Name(F(f)->paintEffect.c_str()));
        *p = As<AILiveEffectParameters>(F(f)->paintParams);
        return 0;
    };
    parser.NewPaintFieldFill = [](const AIFillStyle* f, AIBoolean, const AIArtStylePaintData*, AIParserPaintField* o) -> AIErr {
        auto* x = new Field;
        x->isFill = true;
        x->fill = *f;
        *o = As<AIParserPaintField>(x);
        return 0;
    };
    // Stories, their characters, the selection, and the art tree, for Correct Selection as a whole. A frame
    // made without a story has no characters.
    text.GetATETextRange = [](AIArtHandle a, TextRangeRef* r) -> AIErr {
        *r = I(a)->story < 0 ? nullptr : As<TextRangeRef>(new Span(Extent(I(a))));
        return I(a)->story < 0;
    };
    text.GetATETextFrame = [](AIArtHandle, TextFrameRef* f) -> AIErr { *f = nullptr; return 1; };
    // Every letter is a "v" of thin arms: a 7 pt stroke's miter in its crotch comes out below the point of 35 degrees.
    text.CreateOutline = [](AIArtHandle a, AIArtHandle* o) -> AIErr {
        auto* g = new Item;
        g->type = kGroupArt;
        g->style = new Style;
        const Span s = Extent(I(a));
        for (int i = s.from; i < s.to; ++i) {
            auto* v = new Item;
            v->type = kPathArt;
            v->style = new Style;
            for (const auto& [x, y] : {std::pair{5.4, 300.}, std::pair{100., 0.}, std::pair{194.6, 300.},
                                        std::pair{179.9, 300.}, std::pair{100., 7.}, std::pair{20.1, 300.}}) {
                AIPathSegment q{};
                q.p.h = static_cast<AIReal>(x + 200 * i); q.p.v = static_cast<AIReal>(y);
                q.in = q.out = q.p;
                v->segments.push_back(q);
            }
            v->parent = g;
            g->children.push_back(v);
        }
        g->parent = I(a)->parent;
        g->parent->children.push_back(g);
        *o = Handle(g);
        return 0;
    };
    art.DuplicateArt = [](AIArtHandle a, ai::int16, AIArtHandle, AIArtHandle* o) -> AIErr {
        auto* x = new Item(*I(a));
        x->parent->children.push_back(x);
        *o = Handle(x);
        return 0;
    };
    text.GetStoryIndex = [](AIArtHandle a, ai::int32* n) -> AIErr { *n = I(a)->story; return I(a)->story < 0; };
    ranges.Release = [](TextRangeRef r) { delete As<Span*>(r); };
    ranges.GetSize = [](TextRangeRef r, ATETextDOM::Int32* n) -> ATE::ATEErr { *n = As<Span*>(r)->to - As<Span*>(r)->from; return {}; };
    ranges.GetStart = [](TextRangeRef r, ATETextDOM::Int32* n) -> ATE::ATEErr { *n = As<Span*>(r)->from; return {}; };
    ranges.GetEnd = [](TextRangeRef r, ATETextDOM::Int32* n) -> ATE::ATEErr { *n = As<Span*>(r)->to; return {}; };
    ranges.SetStart = [](TextRangeRef r, ATETextDOM::Int32 n) -> ATE::ATEErr { As<Span*>(r)->from = n; return {}; };
    ranges.SetEnd = [](TextRangeRef r, ATETextDOM::Int32 n) -> ATE::ATEErr { As<Span*>(r)->to = n; return {}; };
    ranges.Clone = [](TextRangeRef r, TextRangeRef* o) -> ATE::ATEErr { *o = As<TextRangeRef>(new Span(*As<Span*>(r))); return {}; };
    ranges.GetContents_AsUnicode = [](TextRangeRef r, ATETextDOM::Unicode* o, ATETextDOM::Int32 most, ATETextDOM::Int32* n) -> ATE::ATEErr {
        *n = (std::min)(most, As<Span*>(r)->to - As<Span*>(r)->from);
        std::fill(o, o + *n, static_cast<ATETextDOM::Unicode>('V'));
        return {};
    };
    ranges.GetUniqueCharFeatures = [](TextRangeRef r, ATE::CharFeaturesRef* f) -> ATE::ATEErr {
        *f = As<ATE::CharFeaturesRef>(new Chars{Letters(*As<Span*>(r))});
        return {};
    };
    ranges.GetUniqueLocalCharFeatures = [](TextRangeRef r, ATE::CharFeaturesRef* f) -> ATE::ATEErr {
        auto* read = new Chars{Letters(*As<Span*>(r))};
        read->local = true;
        *f = As<ATE::CharFeaturesRef>(read);
        return {};
    };
    ranges.ReplaceOrAddLocalCharFeatures = [](TextRangeRef r, const ATE::CharFeaturesRef f) -> ATE::ATEErr {
        const Span& s = *As<Span*>(r);
        const Chars& to = *As<Chars*>(f);
        if (Refused(s.frame, refuseChars) || (refuseBlank && s.from == s.to)) return static_cast<ATE::ATEErr>(1);
        Edited(s.frame);
        if (!s.frame->words) {   // alike throughout, so what is set on one of its characters is set on all
            if (to.lined) { const AIReal had = s.frame->charStrokeStyle.miterLimit; s.frame->charStrokeStyle = to.line; s.frame->charStrokeStyle.miterLimit = had; }
            if (to.stroke >= 0) s.frame->charStroke = to.stroke != 0;
            if (to.limit > 0) s.frame->charStrokeStyle.miterLimit = static_cast<AIReal>(to.limit);
            if (to.width > 0) s.frame->charStrokeStyle.width = Weight(to.width);
            return {};
        }
        for (int i = s.from; i < s.to; ++i) {
            Letter& l = s.frame->words->text[static_cast<size_t>(i)];
            // A whole stroke of their own, which they show from then on, whatever a style gives them (read back on 2026-12-27).
            if (to.lined) { const AIReal had = l.line.miterLimit; l.line = to.line; l.line.width = Weight(to.line.width); l.line.miterLimit = had; l.none = l.styled = false; }
            // On, where a style has it on, too: Illustrator 30.8.3 leaves what switched it off (2026-12-26).
            if (to.stroke >= 0 && !(to.stroke && l.styled)) l.stroke = to.stroke != 0;
            if (to.fillFirst >= 0) l.fillFirst = to.fillFirst != 0;
            if (to.limit > 0) l.line.miterLimit = static_cast<AIReal>(to.limit);
            if (to.width > 0) l.line.width = Weight(to.width);
        }
        return {};
    };
    // The whole of what is set on the characters replaced by features that were read from them.
    ranges.SetLocalCharFeatures = [](TextRangeRef r, const ATE::CharFeaturesRef f) -> ATE::ATEErr {
        const Span& s = *As<Span*>(r);
        const Chars& to = *As<Chars*>(f);
        Check(to.local && static_cast<int>(to.read.size()) == s.to - s.from, "features that replace all were read from these characters");
        if (Refused(s.frame, refuseChars)) return static_cast<ATE::ATEErr>(1);
        Edited(s.frame);
        if (!s.frame->words) return {};
        for (int i = s.from; i < s.to; ++i) {
            Letter& l = s.frame->words->text[static_cast<size_t>(i)];
            l = to.read[static_cast<size_t>(i - s.from)];
            if (to.cleared) l.stroke = l.styled;   // as the style has it
            if (to.width > 0) l.line.width = Weight(to.width);
            if (to.fillFirst >= 0) l.fillFirst = to.fillFirst != 0;
        }
        return {};
    };
    features.ClearStroke = [](ATE::CharFeaturesRef f) -> ATE::ATEErr { As<Chars*>(f)->cleared = true; return {}; };
    ranges.GetTextRunsIterator = [](TextRangeRef r, ATE::TextRunsIteratorRef* o) -> ATE::ATEErr {
        const Span all = *As<Span*>(r);
        const auto letters = Letters(all);
        auto* found = new Runs;
        for (int i = 0; i < static_cast<int>(letters.size()); ++i)
            if (i && Alike(letters[i], letters[i - 1])) ++found->each.back().to;
            else found->each.push_back({all.frame, all.from + i, all.from + i + 1});
        if (longRuns && all.frame->words && !found->each.empty())
            for (const auto& text = all.frame->words->text; static_cast<size_t>(found->each.back().to) < text.size() && Alike(text[static_cast<size_t>(found->each.back().to)], letters.back()); ) ++found->each.back().to;
        *o = As<ATE::TextRunsIteratorRef>(found);
        return {};
    };
    runs.Release = [](ATE::TextRunsIteratorRef i) { delete As<Runs*>(i); };
    runs.IsDone = [](ATE::TextRunsIteratorRef i, ATE::ATEBool8* done) -> ATE::ATEErr { *done = As<Runs*>(i)->at >= As<Runs*>(i)->each.size(); return {}; };
    runs.Next = [](ATE::TextRunsIteratorRef i) -> ATE::ATEErr { ++As<Runs*>(i)->at; return {}; };
    runs.Item = [](ATE::TextRunsIteratorRef i, TextRangeRef* r) -> ATE::ATEErr { *r = As<TextRangeRef>(new Span(As<Runs*>(i)->each[As<Runs*>(i)->at])); return {}; };
    features.Release = [](ATE::CharFeaturesRef f) { delete As<Chars*>(f); };
    features.Initialize = [](ATE::CharFeaturesRef* f) -> ATE::ATEErr { *f = As<ATE::CharFeaturesRef>(new Chars); return {}; };
    features.SetStroke = [](ATE::CharFeaturesRef f, ATE::ATEBool8 on) -> ATE::ATEErr { As<Chars*>(f)->stroke = on ? 1 : 0; return {}; };
    features.SetFillFirst = [](ATE::CharFeaturesRef f, ATE::ATEBool8 on) -> ATE::ATEErr { As<Chars*>(f)->fillFirst = on ? 1 : 0; return {}; };
    features.GetMiterLimit = [](ATE::CharFeaturesRef f, ATE::ATEBool8* assigned, ATETextDOM::Float* limit) -> ATE::ATEErr {
        const auto& all = As<Chars*>(f)->read;
        *assigned = !all.empty() && std::all_of(all.begin(), all.end(), [&](const Letter& l) { return l.line.miterLimit == all[0].line.miterLimit; });
        *limit = all.empty() ? 4 : all[0].line.miterLimit;
        return {};
    };
    features.SetMiterLimit = [](ATE::CharFeaturesRef f, ATETextDOM::Float limit) -> ATE::ATEErr { As<Chars*>(f)->limit = limit; return {}; };
    features.GetStroke = [](ATE::CharFeaturesRef f, ATE::ATEBool8* assigned, ATE::ATEBool8* on) -> ATE::ATEErr {
        const auto& all = As<Chars*>(f)->read;
        const bool local = As<Chars*>(f)->local;
        // On the letters themselves: on, or off against a style that has one.
        *assigned = !all.empty() && std::all_of(all.begin(), all.end(), [&](const Letter& l) { return l.stroke == all[0].stroke && (!local || l.stroke != l.styled); });
        *on = *assigned && all[0].stroke;
        return {};
    };
    features.SetLineWidth = [](ATE::CharFeaturesRef f, ATETextDOM::Float width) -> ATE::ATEErr { As<Chars*>(f)->width = width; return {}; };
    features.GetLineWidth = [](ATE::CharFeaturesRef f, ATE::ATEBool8* assigned, ATETextDOM::Float* width) -> ATE::ATEErr {
        const auto& all = As<Chars*>(f)->read;
        const bool local = As<Chars*>(f)->local;
        *assigned = !all.empty() && std::all_of(all.begin(), all.end(), [&](const Letter& l) { return l.line.width == all[0].line.width && (!local || OwnWidth(l)); });
        *width = *assigned ? all[0].line.width : 0;
        return {};
    };
    // Never null, and to be released: a reference proves nothing.
    features.GetStrokeColor = [](ATE::CharFeaturesRef f, ATE::ATEBool8* assigned, ATE::ApplicationPaintRef* color) -> ATE::ATEErr {
        const auto& all = As<Chars*>(f)->read;
        const bool local = As<Chars*>(f)->local;
        const auto has = [&](const Letter& l) { return local ? (l.none ? NoColor() : l.line.color) : PathStroke(l).color; };
        auto* found = new Paint;
        found->assigned = !all.empty() && std::all_of(all.begin(), all.end(), [&](const Letter& l) {
            const AIColor one = has(l), first = has(all[0]);
            return !std::memcmp(&one, &first, sizeof one) && (local ? OwnColor(l) : l.stroke); });
        if (found->assigned) found->color = has(all[0]);
        *assigned = found->assigned;
        *color = As<ATE::ApplicationPaintRef>(found);
        return {};
    };
    paints.Release = [](ATE::ApplicationPaintRef p) { delete As<Paint*>(p); };
    atePaint.GetAIColor = [](ATE::ApplicationPaintRef p, AIColor* o) -> AIErr {
        if (!p || !As<Paint*>(p)->assigned) Check(false, "no color is asked of a paint that is not assigned: Illustrator dies there");
        *o = As<Paint*>(p)->color;
        return 0;
    };
    features.GetLineJoin = [](ATE::CharFeaturesRef, ATE::ATEBool8* assigned, ATE::LineJoinType* join) -> ATE::ATEErr { *assigned = true; *join = ATE::kMiterJoin; return {}; };
    features.GetFillFirst = [](ATE::CharFeaturesRef f, ATE::ATEBool8* assigned, ATE::ATEBool8* first) -> ATE::ATEErr {
        const auto& all = As<Chars*>(f)->read;
        *assigned = !all.empty() && std::all_of(all.begin(), all.end(), [&](const Letter& l) { return l.fillFirst == all[0].fillFirst; });
        *first = all.empty() || all[0].fillFirst;
        return {};
    };
    features.GetFill = [](ATE::CharFeaturesRef, ATE::ATEBool8* assigned, ATE::ATEBool8* on) -> ATE::ATEErr { *assigned = *on = true; return {}; };
    atePaint.GetAIPathStyleAndMap = [](ATE::CharFeaturesRef f, AIPathStyle* o, AIPathStyleMap* m) -> AIErr {
        const auto& all = As<Chars*>(f)->read;
        const bool local = As<Chars*>(f)->local;
        *o = AIPathStyle{};
        std::memset(m, 1, sizeof *m);   // the same for every character
        if (all.empty()) return 0;
        const AIStrokeStyle first = PathStroke(all[0]);
        o->fillPaint = true;
        o->fill = all[0].fill;
        o->strokePaint = all[0].stroke;
        o->stroke = first;
        for (const Letter& l : all) {
            const AIStrokeStyle one = PathStroke(l);
            if (l.stroke != all[0].stroke || (local && (!l.stroke || l.styled))) m->strokePaint = false;
            if (std::memcmp(&l.fill.color, &all[0].fill.color, sizeof l.fill.color)) std::memset(&m->fill.color, 0, sizeof m->fill.color);
            if (!l.stroke || std::memcmp(&one.color, &first.color, sizeof one.color) || (local && !OwnColor(l))) std::memset(&m->stroke.color, 0, sizeof m->stroke.color);
            if (one.width != first.width || (local && !OwnWidth(l))) m->stroke.width = false;
        }
        return 0;
    };
    // The parts of a path style that the map names, as character features.
    atePaint.GetCharFeatures = [](const AIPathStyle* from, const AIPathStyleMap* m, ATE::CharFeaturesRef f) -> AIErr {
        Chars& to = *As<Chars*>(f);
        Check(m->strokePaint && m->stroke.width && m->stroke.color.kind, "a stroke for characters is given with its color and its weight");
        to.lined = true;
        to.line = from->stroke;
        if (m->stroke.miterLimit) to.limit = from->stroke.miterLimit;
        return 0;
    };
    blend.GetOpacity = [](AIArtHandle a) -> AIReal { return static_cast<AIReal>(I(a)->opacity); };
    blend.GetBlendingMode = [](AIArtHandle) -> AIBlendingMode { return kAINormalBlendingMode; };
    blend.GetIsolated = [](AIArtHandle a) -> AIBoolean { return I(a)->isolated; };
    blend.GetKnockout = [](AIArtHandle a) -> AIKnockout { return I(a)->knockout; };
    masks.GetMask = [](AIArtHandle a, AIMaskRef* m) -> AIErr { *m = I(a)->masked ? As<AIMaskRef>(a) : nullptr; return 0; };
    masks.Release = [](AIMaskRef) -> ai::int32 { return 0; };
    parser.ContainsPaint = [](AIStyleParser p) -> AIBoolean {
        for (const Field* f : S(p)->fields) if ((f->isFill ? f->fill.color.kind : f->stroke.color.kind) != kNoneColor) return true;
        return false;
    };
    parser.NewPaintFieldStroke = [](const AIStrokeStyle* k, const AIArtStylePaintData*, AIParserPaintField* o) -> AIErr {
        auto* x = new Field;
        x->stroke = *k;
        *o = As<AIParserPaintField>(x);
        return 0;
    };
    art.GetGlobalTimeStamp = []() -> size_t { return edits; };
    art.GetArtTimeStamp = [](AIArtHandle a, AIArtTimeStampOptions, size_t* t) -> AIErr {
        const auto latest = [](const auto& self, const Item* i) -> size_t { size_t v = i->stamp; for (const Item* c : i->children) v = (std::max)(v, self(self, c)); return v; };
        *t = latest(latest, I(a));
        return 0;
    };
    document.GetDocument = [](AIDocumentHandle* d) -> AIErr {
        *d = !globals ? As<AIDocumentHandle>(page) : opened.empty() || noDocument ? nullptr : As<AIDocumentHandle>(opened[0].handle);
        return *d ? 0 : 1;
    };
    documentList.Count = [](ai::int32* n) -> AIErr { *n = static_cast<ai::int32>(opened.size()); return 0; };
    documentList.GetNthDocument = [](AIDocumentHandle* d, ai::int32 n) -> AIErr {
        if (n < 0 || static_cast<size_t>(n) >= opened.size()) return 1;
        *d = As<AIDocumentHandle>(opened[static_cast<size_t>(n)].handle);
        return 0;
    };
    notifier.AddNotifier = [](SPPluginRef, const char*, const char* type, AINotifierHandle* h) -> AIErr {
        wanted.push_back(type);
        *h = As<AINotifierHandle>(Name(type));
        return 0;
    };
    timer.AddTimerWithOptions = [](SPPluginRef, const char*, ai::int32, AITimerOptions, AITimerHandle* h) -> AIErr { *h = As<AITimerHandle>(Name("timer")); return 0; };
    live.CountLiveEffects = [](ai::int32* n) -> AIErr { *n = 0; return 0; };
    live.AddLiveEffect = [](AILiveEffectData* d, AILiveEffectHandle* h) -> AIErr { *h = As<AILiveEffectHandle>(Name(d->name)); return 0; };
    basic.AllocateBlock = [](size_t size, void** o) -> SPErr { *o = std::malloc(size); return 0; };
    basic.FreeBlock = [](void* b) -> SPErr { std::free(b); return 0; };
    document.HasTextFocus = [](AIBoolean* typing) -> AIErr { *typing = typingNow; return 0; };
    document.RedrawDocument = []() -> AIErr { return 0; };
    undo.CountTransactions = [](ai::int32* past, ai::int32* future) -> AIErr { *past = *future = 0; return 0; };
    undo.SetKind = [](ai::int32) -> AIErr { ++undoSteps; return 0; };
    memory.MdMemoryDisposeHandle = [](AIMdMemoryHandle) -> AIErr { return 0; };
    matching.GetMatchingArt = [](AIMatchingArtSpec* specs, ai::int16 n, AIArtHandle*** o, ai::int32* count) -> AIErr {
        auto* found = new std::vector<AIArtHandle>;
        const auto walk = [&](const auto& self, Item* i) -> void {
            for (int k = 0; k < n; ++k)
                if (specs[k].type == i->type && (i->attributes & specs[k].whichAttr) == specs[k].attr) { found->push_back(Handle(i)); break; }
            for (Item* c : i->children) self(self, c);
        };
        for (Item* c : page->children) walk(walk, c);
        *count = static_cast<ai::int32>(found->size());
        *o = found->empty() ? nullptr : new AIArtHandle*(found->data());
        return 0;
    };
    matching.GetSelectedArt = [](AIArtHandle*** o, ai::int32* count) -> AIErr {
        AIMatchingArtSpec specs[] = {{kTextFrameArt, kArtSelected, kArtSelected}, {kGroupArt, kArtSelected, kArtSelected},
                                     {kPathArt, kArtSelected, kArtSelected}, {kCompoundPathArt, kArtSelected, kArtSelected}};
        return matching.GetMatchingArt(specs, 4, o, count);
    };
    matching.IsSomeArtSelected = []() -> AIBoolean { ai::int32 n = 0; AIArtHandle** o = nullptr; matching.GetSelectedArt(&o, &n); return n > 0; };
    matching.DeselectAll = []() -> AIErr {
        const auto walk = [](const auto& self, Item* i) -> void { i->attributes &= ~kArtSelected; for (Item* c : i->children) self(self, c); };
        walk(walk, page);
        return 0;
    };
    art.ValidArt = [](AIArtHandle a, AIBoolean) -> AIBoolean { return !I(a)->disposed; };
    art.GetArtUserAttr = [](AIArtHandle a, ai::int32 which, ai::int32* v) -> AIErr { *v = I(a)->attributes & which; return 0; };
    art.SetArtUserAttr = [](AIArtHandle a, ai::int32 which, ai::int32 v) -> AIErr {
        I(a)->attributes = (I(a)->attributes & ~which) | (v & which);
        return 0;
    };
    art.GetArtBounds = [](AIArtHandle a, AIRealRect* r) -> AIErr {
        *r = I(a)->box;
        if (I(a)->type == kGroupArt && !I(a)->children.empty()) {
            *r = I(a)->children[0]->box;
            for (const Item* c : I(a)->children) {
                r->left = (std::min)(r->left, c->box.left); r->right = (std::max)(r->right, c->box.right);
                r->bottom = (std::min)(r->bottom, c->box.bottom); r->top = (std::max)(r->top, c->box.top);
            }
        }
        return 0;
    };
    art.DisposeArt = [](AIArtHandle a) -> AIErr {
        auto& v = I(a)->parent->children;
        v.erase(std::find(v.begin(), v.end(), I(a)));
        I(a)->parent = nullptr;
        const auto gone = [](const auto& self, Item* i) -> void { i->disposed = true; for (Item* c : i->children) self(self, c); };
        gone(gone, I(a));
        return 0;
    };
    art.ReorderArt = [](AIArtHandle a, ai::int16 order, AIArtHandle prep) -> AIErr {
        if (Refused(I(a), refuseMove)) return 1;
        Item *x = I(a), *q = I(prep);
        Edited(x);
        if (x->parent) { auto& v = x->parent->children; v.erase(std::find(v.begin(), v.end(), x)); }
        x->parent = order == kPlaceInsideOnBottom ? q : q->parent;
        auto& v = x->parent->children;
        if (order == kPlaceInsideOnBottom) v.push_back(x);
        else v.insert(std::find(v.begin(), v.end(), q) + (order == kPlaceBelow ? 1 : 0), x);
        return 0;
    };
    art.NewArt = [](ai::int16 type, ai::int16 order, AIArtHandle prep, AIArtHandle* o) -> AIErr {
        auto* x = new Item;
        x->type = type;
        // As Illustrator stores a group's style: a fill of no color above Contents (read back 2026-12-25).
        auto* none = new Field;
        none->isFill = true;
        none->fill.color.kind = kNoneColor;
        x->style = new Style;
        x->style->fields = {none};
        x->style->contents = 1;
        *o = Handle(x);
        return art.ReorderArt(*o, order, prep);
    };
    gCloseHoles = As<AILiveEffectHandle>(Name(closeHolesIdentity));
    gFlatTips = As<AILiveEffectHandle>(Name(flatTipsIdentity));
    // Width profiles and the alignment of dashes, as Illustrator keeps them: a dictionary within the parameters of the stroke. A profile
    // that is cleared leaves the dictionary, empty (read back on 2026-12-27).
    static const auto within = [](Dict* outer) { Value& v = outer->v[kAIBeautifulStrokesParamsDictKey]; if (!v.inner) { v.kind = 5; v.inner = new Dict; } return v.inner; };
    static const auto cloned = [](const auto& self, const Dict* from) -> Dict* { auto* to = new Dict(*from); for (auto& [key, v] : to->v) if (v.inner) v.inner = self(self, v.inner); return to; };
    dict.Clone = [](ConstAIDictionaryRef from, AIDictionaryRef* to) -> AIErr { *to = As<AIDictionaryRef>(cloned(cloned, As<Dict*>(const_cast<void*>(static_cast<const void*>(from))))); return 0; };
    dict.IsKnown = [](ConstAIDictionaryRef d, AIDictKey k) -> AIBoolean { return As<Dict*>(const_cast<void*>(static_cast<const void*>(d)))->v.count(KeyText(k)) != 0; };
    dict.Set = [](AIDictionaryRef d, AIDictKey k, AIEntryRef e) -> AIErr { Entry(d, k) = *As<Value*>(e); return 0; };
    entries.FromReal = [](AIReal v) -> AIEntryRef { auto* x = new Value; x->kind = 1; x->real = v; return As<AIEntryRef>(x); };
    entries.FromStrokeStyle = [](const AIStrokeStyle*) -> AIEntryRef { auto* x = new Value; x->kind = 6; return As<AIEntryRef>(x); };
    arrays.CreateArray = [](AIArrayRef* a) -> AIErr { *a = As<AIArrayRef>(new std::vector<double>); return 0; };
    arrays.AppendEntry = [](AIArrayRef a, AIEntryRef e) -> AIErr { As<std::vector<double>*>(a)->push_back(As<Value*>(e)->real); return 0; };
    arrays.Release = [](AIArrayRef) -> ai::int32 { return 0; };
    widths.CreateParamsDict = [](AILiveEffectParameters outer, AIDictionaryRef& inner) -> AIErr { inner = As<AIDictionaryRef>(within(As<Dict*>(outer))); return 0; };
    widths.SetWidthSource = [](AIDictionaryRef d, StrokeWidthSource source) -> AIErr {
        if (source == kConstantWidth) for (const char* k : {"width source", "left", "right"}) As<Dict*>(d)->v.erase(k);
        else { Value& v = As<Dict*>(d)->v["width source"]; v.kind = 2; v.integer = source; }
        return 0;
    };
    widths.GetWidthSource = [](ConstAIDictionaryRef d) -> StrokeWidthSource {
        const auto& v = As<Dict*>(const_cast<void*>(static_cast<const void*>(d)))->v;
        return v.count("width source") ? static_cast<StrokeWidthSource>(v.at("width source").integer) : kConstantWidth;
    };
    widths.SetUncenteredWidthProfile = [](AIDictionaryRef d, AIArrayRef, AIArrayRef left, AIArrayRef right) -> AIErr {
        for (const auto& [key, side] : {std::pair{"left", left}, std::pair{"right", right}}) { Value& v = As<Dict*>(d)->v[key]; v.kind = 1; v.real = (*As<std::vector<double>*>(side))[0]; }
        return 0;
    };
    widths.SetDashAdjustment = [](AIDictionaryRef d, AIBoolean on) -> AIErr { if (on) { Value& v = As<Dict*>(d)->v["dashes"]; v.kind = 3; v.boolean = true; } else As<Dict*>(d)->v.erase("dashes"); return 0; };
    widths.GetDashAdjustment = [](ConstAIDictionaryRef d, AIBoolean*) -> AIBoolean { return As<Dict*>(const_cast<void*>(static_cast<const void*>(d)))->v.count("dashes") != 0; };
    widths.GetArrowheadOptions = [](ConstAIDictionaryRef, AIPatternHandle* begin, AIPatternHandle* end, AIReal*, AIReal*, ArrowTipAlignment*, AIBoolean*, AIBoolean*) -> AIErr { *begin = *end = nullptr; return 0; };
    widths.GetArtStrokeParams = [](AIArtHandle a, AIDictionaryRef& inner, AIStrokeStyle* stroke, AIBoolean* brush, AIReal*, AIBoolean* accept) -> AIErr {
        const Field* f = FirstStroke(I(a));
        inner = f && f->paintParams && f->paintParams->v.count(kAIBeautifulStrokesParamsDictKey) ? As<AIDictionaryRef>(f->paintParams->v[kAIBeautifulStrokesParamsDictKey].inner) : nullptr;
        if (stroke && f) *stroke = f->stroke;
        if (brush) *brush = false;
        if (accept) *accept = f && f->paintEffect.empty();
        return 0;
    };
    parser.SetPaintLiveEffectInfo = [](AIParserPaintField f, AILiveEffectHandle h, AILiveEffectParameters p) -> AIErr {
        F(f)->paintEffect = h ? *As<std::string*>(h) : std::string();
        F(f)->paintParams = As<Dict*>(p);
        return 0;
    };
}

// Art to correct. A stroke is half gray, a fill white, so a fill of the stroke's color shows.
Field* StrokeField(double width, double limit, AILineJoin join = kAIMiterJoin, ai::uint32 align = kAIStrokeAlignmentCenter) {
    auto* f = new Field;
    f->stroke.color.kind = kGrayColor;
    f->stroke.color.c.g.gray = static_cast<AIReal>(.5);
    f->stroke.width = static_cast<AIReal>(width);
    f->stroke.join = join;
    f->stroke.miterLimit = static_cast<AIReal>(limit);
    if (align != kAIStrokeAlignmentCenter) { f->paintEffect = "Adobe Stroke Offset"; f->paintParams = OffsetParams(align == kAIStrokeAlignmentInside); }
    return f;
}
Style* StrokeOverFill(Field* stroke) {
    auto* fill = new Field;
    fill->isFill = true;
    fill->fill.color.kind = kGrayColor;
    fill->fill.color.c.g.gray = 1;
    auto* s = new Style;
    s->fields = {stroke, fill};
    return s;
}
Item* Path(const std::vector<ise_miter::Pt>& points, Style* style) {
    auto* i = new Item;
    i->type = kPathArt;
    i->style = style;
    for (const auto& q : points) {
        AIPathSegment g{};
        g.p.h = static_cast<AIReal>(q.x);
        g.p.v = static_cast<AIReal>(q.y);
        g.in = g.out = g.p;
        i->segments.push_back(g);
    }
    return i;
}
Item* Put(Item* parent, Item* child) { child->parent = parent; parent->children.push_back(child); return child; }
Item* Group(bool layer) { auto* g = new Item; g->type = kGroupArt; g->layer = layer; g->style = new Style; g->style->contents = 0; return g; }
Item* Compound(Style* style) { auto* c = new Item; c->type = kCompoundPathArt; c->style = style; return c; }
// A square ring, as an outlined "O" is: a compound path on a layer of its own.
Item* SquareRing(Field* stroke) {
    auto* c = Compound(StrokeOverFill(stroke));
    Put(c, Path({{0, 0}, {100, 0}, {100, 100}, {0, 100}}, c->style));
    Put(c, Path({{30, 30}, {30, 70}, {70, 70}, {70, 30}}, c->style));
    return Put(Group(true), c);
}
Item* Text(std::vector<Field*> fields, int contents) {
    auto* t = new Item;
    t->type = kTextFrameArt;
    t->style = new Style;
    t->style->fields = std::move(fields);
    t->style->contents = contents;
    return t;
}

const FixSuites suites{art, path, paint, paintStyle, styles, parser, text, ranges, features, frames};
// Correct Selection's fix on these items; `again`: the automatic correction after an edit.
NativeFixStats Correct(const std::vector<Item*>& items, bool again = false) {
    std::vector<AIArtHandle> handles;
    for (Item* i : items) handles.push_back(Handle(i));
    NativeFixStats st{};
    FixItems(&basic, suites, handles, st, again);
    return st;
}
NativeAlignStats Align(Item* i, const char* mode) { NativeAlignStats st; NativeAlignItem(&basic, suites, Handle(i), mode, st); return st; }

// A threaded story of `count` frames at x, on top of the page, its stroke `gray` and 7 pt wide.
struct Story { std::vector<Item*> frames; };
Story Threaded(int index, double x, double gray = .5, int count = 2) {
    Story s;
    for (int k = 0; k < count; ++k) {
        Item* f = Text({}, 0);
        f->story = index;
        f->charFill.color.kind = kGrayColor;
        f->charFill.color.c.g.gray = static_cast<AIReal>(.1 * index);
        f->charStrokeStyle = StrokeField(7, 4)->stroke;
        f->charStrokeStyle.color.c.g.gray = static_cast<AIReal>(gray);
        f->box.left = static_cast<AIReal>(x); f->box.right = static_cast<AIReal>(x + 185);
        f->box.top = static_cast<AIReal>(200 - 25 * k); f->box.bottom = f->box.top - 100;
        f->parent = page;
        page->children.insert(page->children.begin(), f);
        s.frames.push_back(f);
    }
    return s;
}
void MoveTo(const Story& s, double x) {
    for (Item* f : s.frames) { f->box.left = static_cast<AIReal>(x); f->box.right = static_cast<AIReal>(x + 185); }
}
State& Plugin() { static State state; return state; }
// Correct Selection on these stories; `alone`: as automatic correction runs it.
CorrectStats Press(const std::vector<Story>& stories, bool alone = false) {
    SPMessageData message{};
    message.basic = &basic;
    matching.DeselectAll();
    for (const Story& s : stories) for (Item* f : s.frames) f->attributes |= kArtSelected;
    if (alone) { const NoSeparate noSeparate; CorrectSelection(message, Plugin()); }
    else CorrectSelection(message, Plugin());
    return Plugin().correct;
}
// Automatic correction of new art.
void Auto(const std::vector<Item*>& fresh) {
    SPMessageData message{};
    message.basic = &basic;
    std::vector<AIArtHandle> handles;
    for (Item* i : fresh) handles.push_back(Handle(i));
    AutoCorrect(message, Plugin(), suites, handles);
}
void SwitchChanged(bool opening = false) { SPMessageData message{}; message.basic = &basic; Reapply(message, Plugin(), suites, opening); }
// The plugin's timer: the first tick on a page takes everything there as seen.
void Tick() { SPMessageData message{}; message.basic = &basic; Refix(message, Plugin()); }
// The same through the plugin's entry, as Illustrator calls it: its start, a tick of its timer, and a notifier it asked for.
State& Started() { return *As<State*>(globals); }
SPMessageData Sent() { SPMessageData d{}; d.basic = &basic; d.globals = globals; return d; }
char* Writable(const char* s) { return const_cast<char*>(s); }
void Start(bool withList, bool withNotifiers) {
    listed = withList; notifies = withNotifiers;
    wanted.clear(); opened.clear(); closedHandles.clear();
    globals = nullptr;
    SPInterfaceMessage m{};
    m.d = Sent();
    Check(!PluginMain(Writable(kSPInterfaceCaller), Writable(kSPInterfaceStartupSelector), &m) && m.d.globals, "the plugin starts");
    globals = m.d.globals;
}
void Stop() {
    SPInterfaceMessage m{};
    m.d = Sent();
    PluginMain(Writable(kSPInterfaceCaller), Writable(kSPInterfaceShutdownSelector), &m);
    globals = nullptr; listed = notifies = false;
}
void Pulse(int times = 1) {
    while (times--) {
        AITimerMessage m{};
        m.d = Sent();
        m.timer = As<AITimerHandle>(Name("timer"));
        Check(!PluginMain(Writable(kCallerAITimer), Writable(kSelectorAIGoTimer), &m), "a tick");
        if (page) DropAlignments(page);
    }
}
void Tell(const char* type, char* handle) {
    if (std::find(wanted.begin(), wanted.end(), type) == wanted.end()) return;
    AINotifierMessage m{};
    m.d = Sent();
    m.type = type;
    m.notifyData = handle;
    Check(!PluginMain(Writable(kCallerAINotify), Writable(kSelectorAINotify), &m), "a notifier");
}
// A file's contents: its art is made as it is read, with new time stamps.
using File = std::function<void()>;
void Read(Document& d, const File& file) {
    page = d.page = Group(true);
    file();
    const auto made = [](const auto& self, Item* i) -> void { Edited(i); for (Item* c : i->children) self(self, c); };
    made(made, page);
    ++edits;
}
void Open(const File& file, bool reused = true) {
    Document d;
    if (reused && !closedHandles.empty()) { d.handle = closedHandles.back(); closedHandles.pop_back(); }
    else d.handle = new char;
    opened.insert(opened.begin(), d);
    Read(opened[0], file);
    Tell(kAIDocumentOpenedNotifier, opened[0].handle);
}
void Close() {
    char* const handle = opened[0].handle;
    closedHandles.push_back(handle);
    opened.erase(opened.begin());
    page = opened.empty() ? nullptr : opened[0].page;
    Tell(kAIDocumentClosedNotifier, handle);
}
void Revert(const File& file, bool sameHandle = true) { Close(); Open(file, sameHandle); }
void RevertCalledOff() { Tell(kAIDocumentOpenedNotifier, opened[0].handle); }
void Activate(const Item* wantedPage) {
    const auto at = std::find_if(opened.begin(), opened.end(), [&](const Document& d) { return d.page == wantedPage; });
    std::rotate(opened.begin(), at, at + 1);
    page = opened[0].page;
}
// A threaded story whose frames show as many letters as `rooms` says. All
// `letters` have the story's one fill and one stroke; what the frames do not show is overset.
Story Flowing(int index, double x, int letters, const std::vector<int>& rooms, double gray = .5) {
    Story s = Threaded(index, x, gray, static_cast<int>(rooms.size()));
    auto* w = new Words;
    w->text.assign(static_cast<size_t>(letters), Letter{true, true, s.frames[0]->charFill, s.frames[0]->charStrokeStyle});
    w->frames = s.frames;
    for (size_t i = 0; i < rooms.size(); ++i) { s.frames[i]->words = w; s.frames[i]->room = rooms[i]; Edited(s.frames[i]); }
    return s;
}
// Illustrator threads one more frame on to the story: it takes what the last one did not show.
Item* Further(Story& s, int room) {
    Item* f = Threaded(s.frames[0]->story, s.frames[0]->box.left, .5, 1).frames[0];
    f->words = s.frames[0]->words;
    f->room = room;
    f->words->frames.push_back(f);
    s.frames.push_back(f);
    Edited(f);
    return f;
}
// A frame made higher or lower: text flows from or into those after it, and all of them are edited.
void Resize(Item* f, int room) {
    f->room = room;
    bool after = false;
    for (Item* each : f->words->frames) if ((after = after || each == f)) Edited(each);
}
// Hidden, or shown again, in the Layers panel, which counts as an edit of the object (the SDK's note on its time stamps).
void Hide(Item* i, bool on) { i->attributes = on ? i->attributes | kArtHidden : i->attributes & ~kArtHidden; Edited(i); }
// Object > Ungroup: what the group itself drew goes with it.
void TakeApart(Item* g) { for (Item* i : std::vector<Item*>(g->children)) art.ReorderArt(Handle(i), kPlaceAbove, Handle(g)); art.DisposeArt(Handle(g)); }
void Deleted(Story& s, Item* f) {
    auto& v = f->words->frames;
    const size_t at = static_cast<size_t>(std::find(v.begin(), v.end(), f) - v.begin());
    v.erase(v.begin() + at);
    s.frames.erase(std::find(s.frames.begin(), s.frames.end(), f));
    art.DisposeArt(Handle(f));
    if (at == v.size() && at) Edited(v.back());
    for (size_t i = at; i < v.size(); ++i) Edited(v[i]);
}
// How many strokes the letters in a frame have, its own, its frame's, and its group's: "1" is right, "0" shows the
// fill only, "2" has a stroke drawn twice, "01" has letters of both kinds.
std::string Painted(const Item* f) {
    int under = 0;
    for (const Item* i : {f, static_cast<const Item*>(f->parent)})
        if (i->style) for (const Field* k : i->style->fields) under += !k->isFill && k->stroke.color.kind != kNoneColor;
    std::set<int> found;
    for (const Letter& l : Letters(Extent(const_cast<Item*>(f)))) found.insert(under + l.stroke);
    std::string out;
    for (int n : found) out += std::to_string(n);
    return out;
}
// A stroke set to None by a script, as Illustrator writes it: the letters keep the weight, and their color is None. A route
// switches the stroke off and leaves the color.
void NoStroke(Letter& l) { l.stroke = false; l.none = true; }
// Text as Illustrator makes it, before any stroke, and text set to None in a panel: off, and what it would have is the document's
// own, black and 1 pt.
void NeverStroked(Letter& l) { l.stroke = l.none = l.styled = l.weighed = false; l.line = StrokeField(1, 4)->stroke; l.line.color = AIColor{}; l.line.color.kind = kThreeColor; }
std::string Painted(const Story& s) { std::string out; for (const Item* f : s.frames) out += (out.empty() ? "" : " ") + Painted(f); return out; }
// The stroke that an object's appearance has, changed in the Appearance panel.
void StrokeByHand(Item* i, const std::function<void(AIStrokeStyle&)>& change) {
    i->style = Copy(i->style);
    for (Field* f : i->style->fields) if (!f->isFill) change(f->stroke);
    Edited(i);
}
void StrokeOffByHand(Item* i) {
    i->style = Copy(i->style);
    auto& own = i->style->fields;
    own.erase(std::remove_if(own.begin(), own.end(), [](const Field* f) { return !f->isFill; }), own.end());
    Edited(i);
}
// What a run's features say of its stroke, "assigned/value" of the stroke, its color, and its weight, and then its path style, as
// the measurements were noted.
std::string Reported(const Letter& l, bool local) {
    auto* f = new Chars{{l}};
    f->local = local;
    const auto ref = As<ATE::CharFeaturesRef>(f);
    ATE::ATEBool8 as = false, on = false, ac = false, aw = false;
    ATETextDOM::Float w = 0;
    ATE::ApplicationPaintRef p = nullptr;
    AIColor c = NoColor();
    AIPathStyle ps{};
    AIPathStyleMap map{};
    features.GetStroke(ref, &as, &on);
    features.GetStrokeColor(ref, &ac, &p);
    features.GetLineWidth(ref, &aw, &w);
    if (ac) atePaint.GetAIColor(p, &c);
    paints.Release(p);
    atePaint.GetAIPathStyleAndMap(ref, &ps, &map);
    features.Release(ref);
    char b[200];
    std::snprintf(b, sizeof b, "%d/%d %s %d/%g", as, on, ac ? ColorSig(&basic, c).c_str() : "-", aw, static_cast<double>(w));
    if (!local) std::snprintf(b + std::strlen(b), 80, " %s %s %g", ps.strokePaint ? "on" : "off", ColorSig(&basic, ps.stroke.color).c_str(), static_cast<double>(ps.stroke.width));
    return b;
}
bool Together(const Story& a, const Story& b) { return a.frames[0]->parent != page && a.frames[0]->parent == b.frames[0]->parent; }
// The page as text, top first: "3 [2 2] [1 1]" is a frame of story 3 over two groups; a shape is "x".
std::string Tree(const Item* i = page) {
    std::string out;
    for (const Item* c : i->children)
        out += (out.empty() ? "" : " ") + (c->type == kTextFrameArt ? std::to_string(c->story) : c->type == kGroupArt ? "[" + Tree(c) + "]" : "x");
    return out;
}
// Whether a frame has a stroke that paints: its characters', its own, or its group's.
bool Stroked(const Item* f) {
    for (const Item* i : {f, static_cast<const Item*>(f->parent)})
        if (i->style) for (const Field* k : i->style->fields) if (!k->isFill && k->stroke.color.kind != kNoneColor) return true;
    return f->charStroke;
}

const Value* Param(const Field* f, const char* key) {
    for (const Effect* e : f->effects) { const auto it = e->params->v.find(key); if (it != e->params->v.end()) return &it->second; }
    return nullptr;
}
std::vector<Field*> Tips(const Item* i) {
    std::vector<Field*> out;
    for (Field* f : i->style->fields) if (Param(f, kTipFillKey)) out.push_back(f);
    return out;
}
int Holes(const Item* i) {
    int n = 0;
    for (const Field* f : i->style->fields) for (const Effect* e : f->effects) n += e->name == closeHolesIdentity;
    return n;
}
bool TipsReach(const Item* i, size_t count, double reach) {
    const auto tips = Tips(i);
    for (const Field* f : tips) { const Value* v = Param(f, "ofst"); if (!v || std::fabs(v->real - reach) > 1e-4) return false; }
    return tips.size() == count;
}
bool Near(double a, double b, double by = 1e-3) { return std::fabs(a - b) <= by; }

// An item as it is drawn, and as its panels show it: its fields, top first, and its letters.
std::string Look(const Item* i) {
    std::string out;
    char b[160];
    const auto params = [&](const Dict* d) {
        if (d) for (const auto& [key, v] : d->v) if (key != kCloseHolesLimit) { std::snprintf(b, sizeof b, " %s=%g", key.c_str(), v.kind == 1 ? v.real : v.kind == 2 ? v.integer : v.boolean); out += b; }
    };
    const auto line = [&](const AIStrokeStyle& k) {
        std::snprintf(b, sizeof b, " %s w%g l%g d%d", ColorSig(&basic, k.color).c_str(), static_cast<double>(k.width), static_cast<double>(k.miterLimit), static_cast<int>(k.dash.length));
        out += b;
    };
    const auto& fields = i->style->fields;
    for (size_t k = 0; k <= fields.size(); ++k) {
        if (static_cast<int>(k) == i->style->contents) out += "letters; ";
        if (k == fields.size()) break;
        const Field* f = fields[k];
        out += f->isFill ? "fill " + ColorSig(&basic, f->fill.color) : "stroke";
        if (!f->isFill) line(f->stroke);
        if (!f->visible) out += " hidden";
        if (!f->opaque) out += " see-through";
        for (const Effect* e : f->effects) { out += " " + e->name; params(e->params); }
        if (f->paintParams && f->paintParams->v.count("StrokeOffsetInside")) out += f->paintParams->v["StrokeOffsetInside"].boolean ? " Inside" : " Outside";
        if (f->paintParams && f->paintParams->v.count(kAIBeautifulStrokesParamsDictKey)) params(f->paintParams->v[kAIBeautifulStrokesParamsDictKey].inner);
        out += "; ";
    }
    if (i->story >= 0) for (const Letter& l : Letters(Extent(const_cast<Item*>(i)))) { out += l.stroke ? "| on" : "| off"; line(l.line); out += l.fillFirst ? "" : " behind its fill"; }
    return out;
}
// Text as Illustrator stores it: a stroke of no color above the letters, and a fill of none beneath them (read back on 2026-12-27).
Story Typed(int index, const std::vector<int>& rooms, const std::function<void(int, Letter&)>& change = {}) {
    Story s = Flowing(index, 0, 6, rooms);
    for (Item* f : s.frames) {
        auto *above = StrokeField(1, 10), *beneath = new Field;
        above->stroke.color.kind = beneath->fill.color.kind = kNoneColor;
        beneath->isFill = true;
        f->style->fields = {above, beneath};
        f->style->contents = 1;
    }
    for (int i = 0; change && i < 6; ++i) change(i, s.frames[0]->words->text[static_cast<size_t>(i)]);
    return s;
}

// The panel's Align Selection Outside, Align Selection Inside, and Restore Alignment, where Illustrator itself draws no alignment.
// (Until 2026-12-27, Restore Alignment left the fills of the correction on text, and the other side was refused without a word.)
void AlignSelection() {
    // inside: Inside is drawn for it. exact: Restore Alignment leaves no miter limit of the correction's. filled: with Close holes on, it leaves
    // the fill, which reaches no farther than after a correction without an alignment.
    struct Kind { const char* what; bool inside, exact; File draw; bool filled = false; };
    const auto thorn = [](double x, bool hair) {   // open at its foot, along all of it or by 4 pt; a point past the miter limit of 4
        std::vector<ise_miter::Pt> points = {{x, 0}, {x + 20, 120}, {x + 40, 0}};
        if (hair) points.push_back({x + 4, 0});
        Item* i = Path(points, new Style);
        i->closed = false;
        return i;
    };
    const auto compound = [&](bool hair) {
        Item* c = Put(page, Compound(StrokeOverFill(StrokeField(8, 4))));
        Put(c, Path({{0, 0}, {0, 100}, {100, 100}, {100, 0}}, c->style));
        Put(c, thorn(150, hair));
    };
    const auto other = [](Letter& l) { l.line.color.c.g.gray = static_cast<AIReal>(.8); };
    const auto dashed = [](Field* f) { f->stroke.dash.length = 2; f->stroke.dash.array[0] = 12; f->stroke.dash.array[1] = 6; return f; };
    const auto ring = [](Style* s) {   // as an outlined "O" is: a square with a square hole
        Item* c = Put(page, Compound(s));
        Put(c, Path({{0, 0}, {100, 0}, {100, 100}, {0, 100}}, s));
        Put(c, Path({{30, 30}, {30, 70}, {70, 70}, {70, 30}}, s));
    };
    const std::vector<Kind> kinds = {
        {"an open path", true, false, [&] { Item* i = thorn(0, false); i->style = StrokeOverFill(StrokeField(8, 4)); i->style->fields[1]->fill.color.kind = kNoneColor; Put(page, i); }, true},
        {"a compound path open by more than the weight", false, false, [&] { compound(false); }},
        {"a compound path open by less than the weight", true, false, [&] { compound(true); }},
        {"text", true, true, [&] { Typed(1, {9}); }},
        {"text with a limit of its own", true, true, [&] { Typed(1, {9}, [](int, Letter& l) { l.line.miterLimit = 3; }); }},
        {"text with strokes of two colors", false, false, [&] { Typed(1, {9}, [&](int i, Letter& l) { if (i > 2) other(l); }); }},
        {"text with fills of two colors", false, true, [&] { Typed(1, {9}, [](int i, Letter& l) { if (i > 2) l.fill.color.c.g.gray = static_cast<AIReal>(.7); }); }},
        {"threaded text", true, true, [&] { Typed(1, {3, 9}); }},
        {"text with a style's stroke", true, true, [&] { Typed(1, {9}, [](int, Letter& l) { l.styled = true; }); }},
    };
    auto& sw = Switches();
    const ai_settings::Settings was = sw;
    strokeOptions = true;
    Start(true, true);
    std::vector<Item*> items;
    const char* what = "";
    const auto fresh = [&](const Kind& k) { Close(); Open(k.draw); Pulse(2); what = k.what; items = page->children; };
    const auto looks = [&] { std::string out; for (const Item* i : items) out += Look(i) + "\n"; return out; };
    const auto aligned = [&] { std::string out; for (Item* i : items) { const AlignRecord r = ReadAlignRecord(&basic, art, Handle(i)); out += r.as + std::to_string(r.side) + " " + std::to_string(r.weight) + "\n"; } return out; };
    // `whole` false: but for the miter limits of a correction that stays.
    const auto is = [&](std::string now, std::string right, const char* why, bool whole = true) {
        if (!whole) for (std::string* s : {&now, &right}) *s = std::regex_replace(*s, std::regex(" l[0-9.]+| mlim=[0-9.]+"), "");
        if (now != right) std::cerr << what << ", " << why << ":\n" << now << "not\n" << right;
        Check(now == right, why);
    };
    enum { kCorrect, kOutside, kInside, kRestore };
    const auto choose = [&](int command) {
        matching.DeselectAll();
        for (Item* i : items) i->attributes |= kArtSelected;
        const int steps = undoSteps;
        if (command == kCorrect) Started().correctPending = true; else Started().alignPending = command;
        Pulse();
        Check(undoSteps == steps + 1, "a command is one undo step");
        matching.DeselectAll();
        return looks();
    };
    sw = ai_settings::Settings{};
    Open([] {});
    for (bool holes : {false, true}) for (const Kind& k : kinds) {
        sw.closeHoles = holes;
        fresh(k);
        const std::string usual = choose(kCorrect);
        fresh(k);
        const std::string before = looks(), outside = choose(kOutside), noted = aligned(), &restored = holes && k.filled ? usual : before;
        Check(outside != before, "Outside is drawn");
        is(choose(kOutside), outside, "Outside once more changes nothing");
        const std::string inside = choose(kInside);
        if (k.inside) Check(inside != outside && inside != before, "Inside takes the place of Outside");
        else { is(inside, outside, "where Inside is refused, Outside stays"); is(aligned(), noted, "with what is noted of it"); }
        is(choose(kInside), inside, "Inside once more changes nothing");
        is(choose(kOutside), outside, "and Outside takes the place of Inside", false);
        is(aligned(), noted, "as if Inside had never been");
        is(choose(kRestore), restored, "Restore Alignment brings back what was there", k.exact);
        is(choose(kRestore), restored, "and once more changes nothing", k.exact);
        for (Item* i : items) Check(ReadAlignRecord(&basic, art, Handle(i)).as.empty(), "with nothing noted of an alignment");
        if (k.exact) is(choose(kCorrect), usual, "and the next correction does what it does on new text");
        if (!k.inside) continue;
        fresh(k);
        is(choose(kInside), inside, "Inside after Outside is what it is at once", false);
        is(choose(kRestore), restored, "and Restore Alignment brings back what was there", k.exact);
    }
    // Edited afterward, an item is corrected like new art, and is not taken for one changed by hand.
    sw = ai_settings::Settings{};
    for (const Kind& k : kinds) {
        const auto edited = [&] { for (Item* i : items) Edited(i); Pulse(2); return looks(); };
        fresh(k);
        const std::string usual = edited();
        fresh(k);
        choose(kOutside);
        choose(kRestore);
        is(edited(), usual, "after Restore Alignment, an edit is corrected as in new art");
        for (Item* i : items) Check(Marked(art, dict, Handle(i), nullptr) && !Released(art, dict, Handle(i)), "and stays with automatic correction");
    }
    // Refused by Illustrator at any step of the way, the item is as it was, with the old alignment.
    sw = ai_settings::Settings{};
    sw.followEdits = false;
    for (const Kind& k : kinds) for (int from : {kOutside, kInside}) for (int* refuse : {&refuseStyle, &refuseChars, &refusePaint}) for (int at = 1; k.inside && at < 9; ++at) {
        const int to = from == kOutside ? kInside : kOutside;
        fresh(k);
        items.resize(1);
        choose(from);
        const std::string turned = choose(to), turnedNoted = aligned();
        fresh(k);
        items.resize(1);
        const std::string old = choose(from), noted = aligned();
        *refuse = at;
        NativeAlignStats st;
        Check(!NativeAlignItem(&basic, suites, Handle(items[0]), to == kInside ? "inside" : "outside", st), "a change that Illustrator refuses is no error for the rest of the selection");
        const bool hit = *refuse == 0;
        *refuse = 0;
        if (aligned() == noted) is(looks(), old, "a change that Illustrator refuses leaves the old alignment");
        else { is(aligned(), turnedNoted, "or it has the new one"); is(choose(to), turned, "as without the refusal", false); }
        if (!hit) break;
    }
    // The same when Illustrator does not take the note of the old alignment off, once or ever.
    for (const Kind& k : kinds) for (int from : {kOutside, kInside}) for (int refuse : {1, -1}) {
        if (!k.inside) continue;
        fresh(k);
        const std::string old = choose(from), noted = aligned();
        refuseDelete = refuse;
        for (Item* i : items) { Align(i, from == kOutside ? "inside" : "outside"); if (refuse > 0) refuseDelete = refuse; }
        refuseDelete = 0;
        is(looks(), old, "an alignment whose note stays is not turned");
        is(aligned(), noted, "nor noted otherwise");
    }
    // Two letters given another stroke since: it stays, and so does the alignment.
    for (int from : {kOutside, kInside}) {
        fresh(kinds[3]);
        choose(from);
        for (size_t i : {4, 5}) { Letter& l = items[0]->words->text[i]; l.stroke = true; other(l); l.line.width = 3; }
        const std::string own = looks();
        is(choose(from == kOutside ? kInside : kOutside), own, "a stroke that letters were given since is not replaced", false);
    }
    // An opacity or an effect that the Appearance panel has given since to a field that these commands made, or its eye switched off: where the
    // other side would take that away, the item stays as it is. An open path keeps its stroke's field, and all that is set on it.
    for (const Kind& k : kinds) for (int from : {kOutside, kInside}) for (const char* since : {"see-through", "Adobe Roughen", "hidden"}) {
        if (!k.inside) continue;
        const bool path = k.what == kinds[0].what;
        if (path && *since == 'h') continue;   // a path without a stroke that shows is none that can be aligned
        sw = ai_settings::Settings{};
        sw.followEdits = false;
        fresh(k);
        choose(from);
        for (Item* i : items) {
            i->style = Copy(i->style);
            Field* row = nullptr;   // the lowest stroke that paints, or the fill in the stroke's color right beneath the shrunk one
            for (Field* f : i->style->fields) if (!f->isFill && f->visible && f->stroke.color.kind != kNoneColor) row = f;
            if (from == kInside && !path) row = i->style->fields[1];
            if (*since == 's') row->opaque = false; else if (*since == 'h') row->visible = false; else row->effects.push_back(new Effect{since, new Dict});
        }
        const std::string styled = choose(from), noted = aligned(), turned = choose(from == kOutside ? kInside : kOutside);   // corrected with it before
        if (path) { Check(turned != styled && turned.find(since) != std::string::npos, "what was set on a path's stroke since is there on the other side, too"); continue; }
        is(turned, styled, "what was set since is not taken away by the other side");
        is(aligned(), noted, "and the alignment stays noted");
    }
    {
        fresh(kinds[3]);
        choose(kInside);
        items[0]->style = Copy(items[0]->style);
        items[0]->style->fields[0]->opaque = false;
        const std::string styled = choose(kInside);
        is(choose(kOutside), styled, "nor is an opacity of the shrunk fill");
    }
    // A fill or a stroke of the text object's own above the letters, where the Appearance panel's Add New Fill and Add New Stroke put it, in the
    // place of the one of no color (read back on 2026-12-27). The two fills of an Inside would cover it.
    for (bool stroked : {false, true}) {
        sw = ai_settings::Settings{};
        sw.followEdits = false;
        fresh({stroked ? "text with a stroke of its own above the letters" : "text with a fill of its own above the letters", false, true, [&] {
            Style* s = Typed(1, {9}).frames[0]->style;
            if (stroked) s->fields[0] = StrokeField(3, 4);
            else { s->fields[1]->fill.color.kind = kGrayColor; s->fields[1]->fill.color.c.g.gray = static_cast<AIReal>(.7); }
            s->contents = 2;
        }});
        const std::string before = looks(), outside = choose(kOutside), noted = aligned();
        Check(outside != before, "Outside is drawn beneath such text");
        is(choose(kInside), outside, "Inside after it does not cover the object's own paint");
        is(aligned(), noted, "and Outside stays noted");
        is(choose(kRestore), before, "Restore Alignment brings back what was there");
        Check(Align(items[0], "inside").refused == 1, "Inside at once is refused, too");
        is(looks(), before, "and nothing has changed");
    }
    // Text taken out of automatic correction by a change by hand, here of the color of the fill that the correction put above its letters.
    {
        sw = ai_settings::Settings{};
        fresh(kinds[5]);
        Edited(items[0]);
        Pulse(2);
        choose(kOutside);
        Check(ReadRouteRecord(art, dict, Handle(items[0])) == kRouteFill, "text with strokes of two colors gets a fill above its letters");
        items[0]->style = Copy(items[0]->style);
        items[0]->style->fields[0]->fill.color.c.g.gray = static_cast<AIReal>(.25);
        Edited(items[0]);
        Pulse(2);
        Check(Released(art, dict, Handle(items[0])), "recolored by hand, it is taken out of automatic correction");
        choose(kRestore);
        Check(Released(art, dict, Handle(items[0])) && ReadAlignRecord(&basic, art, Handle(items[0])).as.empty(), "Restore Alignment does not take it back into it");
    }
    // A stroke of the text object's own that was dragged beneath the letters, as a second outline is made (read back on 2026-12-27). The
    // correction gives it fills for the glyph tips, also while the letters' stroke is drawn Inside.
    for (int width : {3, 14, 20}) {
        sw = ai_settings::Settings{};
        sw.followEdits = false;
        const Kind two{"text with two outlines", true, false, [&] {
            Style* s = Typed(1, {9}).frames[0]->style;
            Field* own = StrokeField(width, 4);
            own->stroke.color.c.g.gray = static_cast<AIReal>(.8);
            s->fields = {s->fields[1], own};
        }};
        fresh(two);
        const std::string before = looks(), inside = choose(kInside);
        is(choose(kRestore), before, "Restore Alignment after an Inside brings back both outlines", false);
        fresh(two);
        const std::string outside = choose(kOutside), noted = aligned();
        is(choose(kInside), inside, "with two outlines, too, Inside after Outside is what it is at once", false);
        is(choose(kOutside), outside, "and Outside after that is what it was", false);
        is(aligned(), noted, "with what is noted of it");
        is(choose(kRestore), before, "and Restore Alignment brings back both outlines", false);
    }
    // A ring, as an outlined "O" is: Illustrator draws both sides itself. The correction moves an Outside stroke beneath the fill, where an
    // Inside one would not show.
    {
        fresh({"a ring", true, true, [&] { ring(StrokeOverFill(StrokeField(8, 4))); }});
        const std::string inside = choose(kInside), outside = choose(kOutside);
        Check(items[0]->style->fields[0]->isFill, "the Outside stroke of a ring goes beneath its fill");
        is(choose(kInside), inside, "Inside after Outside is above it again");
        is(choose(kOutside), outside, "and Outside goes beneath it as before");
        refuseAlign = 1;
        Check(Align(items[0], "inside").refused == 1, "Illustrator can refuse the Inside of a ring");
        is(looks(), outside, "then nothing has changed");
    }
    // The same with a dashed stroke that was set Outside in the Stroke panel and that Dashed outside strokes has doubled.
    for (bool follow : {false, true}) {
        sw = ai_settings::Settings{};
        sw.followEdits = follow;
        sw.outsideDashes = true;
        fresh({"a dashed ring", true, true, [&] { ring(StrokeOverFill(dashed(StrokeField(8, 4, kAIMiterJoin, kAIStrokeAlignmentOutside)))); }});
        if (follow) { Edited(items[0]); Pulse(2); } else choose(kCorrect);
        Check(ReadAlignRecord(&basic, art, Handle(items[0])).dashes, "the dashed Outside stroke of a ring is doubled");
        for (int again = 0; again < 2; ++again) {
            choose(kInside);
            Check(!items[0]->style->fields[0]->isFill && ReadAlignment(&basic, suites, Handle(items[0])) == kAIStrokeAlignmentInside && FirstStroke(items[0])->stroke.width == 8, "Inside is above the fill, where it shows");
            choose(kOutside);
        }
    }
    // Refused at any step of the way, both rings are as they were, and that is no error for the rest of the selection.
    for (bool dash : {false, true}) for (int* refuse : {&refuseAlign, &refuseStyle, &refusePaint}) {
        sw = ai_settings::Settings{};
        sw.outsideDashes = dash;
        fresh({dash ? "a dashed ring" : "a ring", true, true, [&] { ring(StrokeOverFill(dash ? dashed(StrokeField(8, 4, kAIMiterJoin, kAIStrokeAlignmentOutside)) : StrokeField(8, 4))); }});
        if (dash) { Edited(items[0]); Pulse(2); } else choose(kOutside);
        const std::string old = looks(), noted = aligned();
        if (dash) Check(Align(items[0], "outside").refused == 0, "a dashed stroke that the option has doubled is Outside already");
        for (int at = 1, hit = 1; hit; ++at) {
            *refuse = at;
            NativeAlignStats st;
            Check(!NativeAlignItem(&basic, suites, Handle(items[0]), "inside", st), "a step that Illustrator refuses for a ring is no error for the rest of the selection");
            hit = *refuse == 0;
            *refuse = 0;
            if (st.refused) { is(looks(), old, "the ring is as it was"); is(aligned(), noted, "with what is noted of it"); }
            else {
                Check(!items[0]->style->fields[0]->isFill && ReadAlignment(&basic, suites, Handle(items[0])) == kAIStrokeAlignmentInside, "or its Inside shows");
                hit = 0;
            }
        }
    }
    // A dashed path without a fill, aligned Inside and then joined: Dashed outside strokes needs a fill, but Illustrator draws the Outside.
    {
        sw = ai_settings::Settings{};
        sw.outsideDashes = true;
        fresh({"a dashed path joined since", true, true, [&] { kinds[0].draw(); dashed(page->children[0]->style->fields[0]); }});
        choose(kInside);
        Check(!ReadAlignRecord(&basic, art, Handle(items[0])).as.empty(), "an open dashed path is drawn Inside");
        items[0]->closed = true;
        Edited(items[0]);
        Pulse(2);
        const NativeAlignStats st = Align(items[0], "outside");
        Check(st.native == 1 && st.refused == 0, "Outside of a closed path is not refused where only the option for its dashes is");
        Check(ReadAlignment(&basic, suites, Handle(items[0])) == kAIStrokeAlignmentOutside && ReadAlignRecord(&basic, art, Handle(items[0])).as.empty(), "and Illustrator draws it");
        fresh({"a dashed ring", true, true, [&] { ring(StrokeOverFill(dashed(StrokeField(8, 4)))); }});
        const NativeAlignStats both = Align(items[0], "outside");
        Check(both.native == 1 && both.doubled == 1 && both.refused == 0, "with a fill, the option doubles the stroke, too");
    }
    // A miter limit set by hand takes a ring out of automatic correction. That its fill was moved is still known, also after Correct Selection.
    for (bool again : {false, true}) for (bool dash : {false, true}) {
        sw = ai_settings::Settings{};
        sw.outsideDashes = dash;
        fresh({"a ring changed by hand", true, true, [&] { ring(StrokeOverFill(dash ? dashed(StrokeField(8, 4, kAIMiterJoin, kAIStrokeAlignmentOutside)) : StrokeField(8, 4))); }});
        if (dash) { Edited(items[0]); Pulse(2); } else choose(kOutside);
        StrokeByHand(items[0], [](AIStrokeStyle& k) { k.miterLimit = 10; });
        Pulse(2);
        Check(Released(art, dict, Handle(items[0])) && items[0]->style->fields[0]->isFill, "a miter limit set by hand takes a ring out of automatic correction");
        if (again) choose(kCorrect);
        choose(kInside);
        Check(!items[0]->style->fields[0]->isFill && ReadAlignment(&basic, suites, Handle(items[0])) == kAIStrokeAlignmentInside, "Inside is above the fill, where it shows, after a change by hand, too");
        if (dash) continue;
        choose(kOutside);
        StrokeByHand(items[0], [](AIStrokeStyle& k) { k.miterLimit = 9; });
        Pulse(2);
        sw.overlaps = false;
        choose(kCorrect);
        Check(!items[0]->style->fields[0]->isFill, "and with the switch off, Correct Selection puts the stroke above the fill again");
    }
    // An Inside of these commands is none of that option's business, and a fill that somebody has put above the stroke stays there.
    for (const Kind& k : kinds) {
        if (!k.inside || k.what[0] != 'a') continue;   // the shapes
        sw = ai_settings::Settings{};
        sw.outsideDashes = true;
        fresh({k.what, true, false, [&] { k.draw(); for (Field* f : page->children[0]->style->fields) if (!f->isFill) dashed(f); }});
        const std::string inside = choose(kInside), noted = aligned();
        if (noted.find("2 ") == std::string::npos) continue;   // no Inside for this kind with dashes
        Edited(items[0]);
        Pulse(2);
        is(looks(), inside, "Dashed outside strokes leaves an Inside alone when the item is edited", false);
        is(aligned(), noted, "and what is noted of it");
    }
    sw = ai_settings::Settings{};
    sw.followEdits = false;
    fresh({"a ring with its fill on top", true, true, [&] { Style* s = StrokeOverFill(StrokeField(8, 4)); std::swap(s->fields[0], s->fields[1]); ring(s); }});
    choose(kInside);
    Check(items[0]->style->fields[0]->isFill, "a fill that was put above the stroke by hand stays there");
    // A dashed Outside stroke that Dashed outside strokes had doubled is Outside again after Restore Alignment, and the fill of Close holes
    // reaches as far as it does.
    sw = ai_settings::Settings{};
    sw.followEdits = false;
    sw.outsideDashes = sw.closeHoles = true;
    fresh({"a dashed square", true, true, [&] { Put(page, Path({{0, 0}, {100, 0}, {100, 100}, {0, 100}}, StrokeOverFill(dashed(StrokeField(8, 4, kAIMiterJoin, kAIStrokeAlignmentOutside))))); }});
    choose(kCorrect);
    Check(choose(kRestore).find("CloseHolesReach=8 ") != std::string::npos, "the fill of Close holes stays beneath a stroke that is Outside again");
    // Aligned text, whose letters have their strokes off for it: a letter with the same stroke pasted in, or another frame of the story that
    // still has it, does not give it back to them (automatic correction and Correct Selection did, in 1.2.2, too).
    for (int side : {kOutside, kInside}) for (bool story : {false, true}) for (bool button : {false, true}) {
        sw = ai_settings::Settings{};
        sw.followEdits = false;
        fresh({"aligned text", true, true, [&] { story ? Typed(1, {3, 9}) : Typed(1, {9}); }});
        const auto all = items;
        items = {*std::max_element(all.begin(), all.end(), [](const Item* a, const Item* b) { return Extent(const_cast<Item*>(a)).from > Extent(const_cast<Item*>(b)).from; })};
        Item* const one = items[0];
        const Letter same = one->words->text[0];
        choose(side);
        const std::string drawn = Look(one).substr(0, Look(one).find('|'));
        if (!story) { one->words->text.push_back(same); one->room = 9; }
        sw.followEdits = !button;
        for (Item* i : all) Edited(i);
        if (button) { items = all; choose(kCorrect); } else Pulse(2);
        const auto letters = Letters(Extent(one));
        Check(std::none_of(letters.begin(), letters.end() - (story ? 0 : 1), [](const Letter& l) { return l.stroke; }), "the letters of aligned text get no stroke of their own back");
        Check(Look(one).substr(0, Look(one).find('|')) == drawn, "and what draws the alignment stays");
    }
    // Aligned on its letters, which have strokes of two colors, a frame draws no other: letters that flow into it need theirs.
    {
        sw = ai_settings::Settings{};
        sw.textStory = false;
        fresh({"a frame with strokes of two colors before one with one", true, true, [&] { Typed(1, {3, 9}, [&](int i, Letter& l) { if (i == 2) other(l); }); }});
        for (Item* i : items) Edited(i);
        Pulse(2);
        const auto all = items;
        items = {*std::max_element(all.begin(), all.end(), [](const Item* a, const Item* b) { return Extent(const_cast<Item*>(a)).from > Extent(const_cast<Item*>(b)).from; })};
        choose(kOutside);
        Check(ReadAlignRecord(&basic, art, Handle(items[0])).as == "type-chars", "the letters themselves are aligned");
        Resize(items[0], 5);
        Pulse(2);
        const auto letters = Letters(Extent(items[0]));
        Check(letters.size() == 5 && std::all_of(letters.begin(), letters.end(), [](const Letter& l) { return l.stroke; }), "letters that flow into a frame aligned on its letters get their stroke back");
    }
    // Nor does an alignment draw the stroke once it was taken off the object by hand: then the letters get theirs back as before.
    {
        sw = ai_settings::Settings{};
        sw.followEdits = false;
        fresh(kinds[3]);
        choose(kOutside);
        StrokeOffByHand(items[0]);
        sw.followEdits = true;
        Pulse(2);
        auto& words = items[0]->words->text;
        words.push_back(words[0]);
        words.back().stroke = true;
        Edited(items[0]);
        Pulse(2);
        Check(Painted(items[0]) == "1", "beside a letter that shows it");
    }
    Stop();
    strokeOptions = false;
    page = Group(true);
    sw = was;
}
}

int main() {
    _putenv_s("STROKEMASTER_SETTINGS", "no-such-file");   // the defaults, never this machine's switches
    SetUp();
    // The imitation says of a character's stroke what Illustrator 30.8.3 and 31.0.1 said on 2026-12-26.
    {
        const auto state = [](const char* what, const Letter& l, const char* unique, const char* local) {
            const std::string u = Reported(l, false), o = Reported(l, true);
            if (u != unique || o != local) std::cerr << u << " and " << o << ", not " << unique << " and " << local << '\n';
            Check(u == unique && o == local, what);
        };
        const auto letter = [](const char* kind, float width, bool on, bool styled = false, bool none = false) {
            Letter l;
            l.stroke = on; l.styled = styled; l.none = none;
            l.line.width = width;
            l.line.color.kind = kThreeColor;
            if (*kind == 'y') { l.line.color.c.rgb.red = 1; l.line.color.c.rgb.green = .75f; }
            return l;
        };
        Letter never;
        NeverStroked(never);
        state("text that never had a stroke, or was set to None in a panel", never, "1/0 - 1/1 off x 1", "0/0 - 0/0");
        state("a stroke", letter("yellow", 7, true), "1/1 r1,0.75,0 1/7 on r1,0.75,0 7", "1/1 r1,0.75,0 1/7");
        state("a stroke switched off", letter("yellow", 7, false), "1/0 - 1/7 off x 1", "0/0 r1,0.75,0 1/7");
        state("a stroke of 1 pt switched off", letter("yellow", 1, false), "1/0 - 1/1 off x 1", "0/0 r1,0.75,0 0/0");
        state("None by a script", letter("yellow", 7, false, false, true), "1/0 - 1/7 off x 1", "0/0 x 1/7");
        state("a black stroke", letter("black", 7, true), "1/1 r0,0,0 1/7 on r0,0,0 7", "1/1 - 1/7");
        state("a black stroke switched off", letter("black", 7, false), "1/0 - 1/7 off x 1", "0/0 - 1/7");
        state("the default stroke", letter("black", 1, true), "1/1 r0,0,0 1/1 on r0,0,0 1", "1/1 - 0/0");
        state("the default stroke switched off", letter("black", 1, false), "1/0 - 1/1 off x 1", "0/0 - 0/0");
        state("a style's stroke", letter("yellow", 7, true, true), "1/1 r1,0.75,0 1/7 on r1,0.75,0 7", "0/0 - 0/0");
        state("a style's stroke switched off", letter("yellow", 7, false, true), "1/0 - 1/7 off x 1", "1/0 - 0/0");
        state("a black stroke of 1.01 pt switched off", letter("black", 1.01f, false), "1/0 - 1/1.01 off x 1", "0/0 - 1/1.01");
        Letter panel = letter("yellow", 1, false, true);
        panel.weighed = true;
        state("a style's stroke, None in a panel", panel, "1/0 - 1/1 off x 1", "1/0 - 1/1");
        state("a style's stroke, None by a script", letter("yellow", 7, false, true, true), "1/0 - 1/7 off x 1", "1/0 x 0/0");
    }
    // What is right and must stay so.
    {
        Item* ring = SquareRing(StrokeField(8, 4));
        Correct({ring});
        Check(TipsReach(ring, 2, 4), "an outlined letter's Center stroke gets a mitered and a round tip fill at half its weight");
        Check(Correct({ring}, true).tips == 0, "tip fills that are right are not written again");
        Item* outside = SquareRing(StrokeField(8, 4, kAIMiterJoin, kAIStrokeAlignmentOutside));
        Correct({outside});
        Check(outside->style->fields[0]->isFill, "an Outside stroke on two contours goes beneath the fill");
        Item* lone = Put(Group(true), Path({{0, 0}, {100, 0}, {50, 86}}, StrokeOverFill(StrokeField(8, 4))));
        Correct({lone});
        Check(Tips(lone).empty(), "a plain triangle gets no tip fill");
        Item* letters = Put(Group(true), Group(false));
        Item* a = Put(letters, Path({{0, 0}, {100, 0}, {50, 86}}, StrokeOverFill(StrokeField(8, 4))));
        Item* b = Put(letters, Path({{120, 0}, {220, 0}, {170, 86}}, StrokeOverFill(StrokeField(8, 4))));
        Correct({a, b});
        Check(Tips(a).size() == 2 && Tips(b).size() == 2, "stroked paths in a group are outlined letters");
    }
    // A Round or Bevel join: a mitered fill beneath it would square its corners.
    for (AILineJoin join : {kAIRoundJoin, kAIBevelJoin}) {
        Item* ring = SquareRing(StrokeField(8, 4, join));
        Correct({ring});
        Check(Tips(ring).empty(), "an outlined letter whose stroke has no miter join gets no tip fill");
        Item* type = Text({StrokeField(8, 4, join)}, 0);
        bool changed = false;
        TipFields(&basic, suites, Handle(type), true, false, 1, 4, changed);
        Check(!changed && Tips(type).empty(), "nor does live text");
        Item* before = SquareRing(StrokeField(8, 4));
        Correct({before});
        FirstStroke(before)->stroke.join = join;
        Correct({before}, true);
        Check(Tips(before).empty(), "tip fills made while the join was Miter come off");
    }
    // Beneath all strokes of a shape, the fills are the widest one's, whatever lies above it.
    {
        Item* ring = SquareRing(StrokeField(3, 4));
        ring->style->fields.insert(ring->style->fields.begin() + 1, StrokeField(14, 4));
        Correct({ring});
        Check(TipsReach(ring, 2, 7), "an outlined letter with two strokes gets the fills of the wider one");
    }
    // An Inside stroke: a tip fill would be a band outside the shape.
    {
        Item* ring = SquareRing(StrokeField(8, 4, kAIMiterJoin, kAIStrokeAlignmentInside));
        Correct({ring});
        Check(Tips(ring).empty(), "an outlined letter's Inside stroke gets no tip fill");
        Item* moved = SquareRing(StrokeField(8, 4));
        Correct({moved});
        paintStyle.SetStrokeAlignment(Handle(moved), kAIStrokeAlignmentInside);
        Correct({moved}, true);
        Check(Tips(moved).empty(), "a stroke since set Inside loses the fills made for Center");
    }
    // A stroke with an opacity or a blending mode of its own: an opaque fill beneath would show through.
    {
        Switches().closeHoles = true;
        Item* ring = SquareRing(StrokeField(8, 4));
        Correct({ring});
        Check(Tips(ring).size() == 2 && Holes(ring) == 1, "an opaque stroke gets the tip fills and Close holes' fill");
        FirstStroke(ring)->opaque = false;
        Correct({ring}, true);
        Check(Tips(ring).empty() && Holes(ring) == 0, "a stroke since made semi-transparent loses both");
        Switches().closeHoles = false;
    }
    // StrokeMaster's own fills are not the user's: one fill and one stroke still count as that.
    {
        Item* ring = SquareRing(StrokeField(8, 4));
        Correct({ring});
        paintStyle.SetStrokeAlignment(Handle(ring), kAIStrokeAlignmentOutside);
        const NativeFixStats again = Correct({ring}, true);
        Check(again.reordered == 1 && ring->style->fields[0]->isFill, "a corrected letter set Outside later gets its fill on top");

        // An open contour, which Illustrator does not align: a stroke of twice the weight beneath the fill.
        Item* open = SquareRing(StrokeField(8, 4));
        open->children[1]->closed = false;
        Correct({open});
        Check(FirstStroke(open)->stroke.width == 8 && open->dict, "the open letter is corrected first");
        const NativeAlignStats aligned = Align(open, "outside");
        Check(aligned.doubled == 1 && aligned.refused == 0, "Align Selection Outside accepts it after a correction");
        Correct({open});
        Check(open->style->fields[0]->isFill && Near(FirstStroke(open)->stroke.width, 16), "twice the weight, beneath the fill");
        const NativeAlignStats restored = Align(open, "restore");
        Check(restored.refused == 0 && !open->style->fields[0]->isFill && Near(FirstStroke(open)->stroke.width, 8),
              "Restore Alignment puts the stroke back above the fill at its weight");
        Check(Tips(open).empty(), "and leaves no tip fill made for the doubled weight");

        for (bool holes : {false, true}) {
            Switches().closeHoles = holes;
            Field* stroke = StrokeField(8, 4, kAIMiterJoin, kAIStrokeAlignmentOutside);
            stroke->stroke.dash.length = 2;
            stroke->stroke.dash.array[0] = 12;
            stroke->stroke.dash.array[1] = 6;
            Item* dashed = SquareRing(stroke);
            Correct({dashed});
            Check(Align(dashed, "dashes").doubled == 1, "the dashed Outside switch works with Close holes on or off");
        }
        Switches().closeHoles = false;
    }
    AlignSelection();
    // Shapes that only share a layer are not the letters of one word.
    {
        Item* layer = Group(true);
        Item* a = Put(layer, Path({{0, 0}, {100, 0}, {50, 86}}, StrokeOverFill(StrokeField(8, 4))));
        Item* b = Put(layer, Path({{500, 0}, {600, 0}, {550, 86}}, StrokeOverFill(StrokeField(8, 4))));
        Correct({a, b});
        Check(Tips(a).empty() && Tips(b).empty(), "two triangles on a layer get no tip fills, as one alone gets none");
        // What 1.2.0 left on the layer.
        auto* left = new Field;
        left->isFill = true;
        left->effects.push_back(new Effect{closeHolesIdentity, new Dict});
        layer->style->fields.push_back(left);
        auto* tip = new Field;
        tip->isFill = true;
        tip->effects.push_back(new Effect{"Adobe Offset Path", new Dict});
        dict.SetIntegerEntry(As<AIDictionaryRef>(tip->effects[0]->params), dict.Key(kTipFillKey), 1);
        layer->style->fields.push_back(tip);
        Switches().closeHoles = true;
        Correct({a, b});
        Check(Holes(a) == 1 && Holes(b) == 1, "Close holes' fill goes on each shape");
        Check(!layer->style || layer->style->fields.empty(), "and neither it nor a tip fill stays on the layer");
        Switches().closeHoles = false;
    }
    // Flat tips on a threaded story: Outline Type comes first, as for the other tip fills. Illustrator
    // outlines the text for the effect without it too, so nothing that shows depends on it.
    {
        Switches().flatTips = true;
        Item* story = Group(false);
        story->style->fields = {StrokeField(8, 2)};
        Put(story, Text({}, 0));
        bool changed = false;
        TipFields(&basic, suites, Handle(story), true, true, 1, 4, changed);
        const auto outlinedFirst = [&] {
            const auto tips = Tips(story);
            return tips.size() == 1 && tips[0]->effects.size() == 2 && tips[0]->effects[0]->name == "Adobe Outline Type" &&
                   tips[0]->effects[1]->name == flatTipsIdentity;
        };
        Check(changed && outlinedFirst(), "a story's flat tip fill outlines the text before StrokeMaster's effect");
        // The fill as 1.2.0 wrote it: the same offset and limit, without Outline Type.
        Field* tip = Tips(story)[0];
        tip->effects.erase(tip->effects.begin());
        dict.SetIntegerEntry(As<AIDictionaryRef>(tip->effects[0]->params), dict.Key(kTipFillKey), 3);
        TipFields(&basic, suites, Handle(story), true, true, 1, 4, changed);
        Check(changed && outlinedFirst(), "a fill of 1.2.0 is replaced");
        TipFields(&basic, suites, Handle(story), true, true, 1, 4, changed);
        Check(!changed, "and the right one is kept");
        Switches().flatTips = false;
    }
    // The limit of a story's tip fills is the one its text had, also at the first correction, which has by then
    // lowered that of the group's stroke for the sharp corners inside the letters.
    for (bool flat : {false, true}) {
        const ai_settings::Settings was = Switches();
        Switches().flatTips = flat;
        Switches().glyphTips = flat;
        page = Group(true);
        Story s = Threaded(1, 0);
        for (int press = 0; press < 2; ++press) {
            Press({s});
            Item* g = s.frames[0]->parent;
            Check(FirstStroke(g) && FirstStroke(g)->stroke.miterLimit < 3.9, "the crotch of a letter lowers the limit of the group's stroke");
            Check(Tips(g).size() == 1 && Near(Param(Tips(g)[0], "mlim")->real, 4), "the tip fill keeps the text's own limit, at the first press as at the next");
        }
        Switches() = was;
    }
    // A closed contour of two anchors is a shape, and does not keep the rest of a letter uncorrected.
    {
        const auto leaf = [](double x, Style* style) {
            Item* i = Path({{x, 0}, {x + 100, 0}}, style);
            i->segments[0].out.h += 30; i->segments[0].out.v = 12;
            i->segments[1].in.h -= 30;  i->segments[1].in.v = 12;
            i->segments[1].out.h -= 30; i->segments[1].out.v = -12;
            i->segments[0].in.h += 30;  i->segments[0].in.v = -12;
            return i;
        };
        Item* lone = Put(Group(true), leaf(0, StrokeOverFill(StrokeField(8, 10))));
        Correct({lone});
        Check(FirstStroke(lone)->stroke.miterLimit < 2, "a leaf's tips are trimmed");
        const std::vector<ise_miter::Pt> thin = {{0, 0}, {100, 0}, {50, 15}};
        Item* letter = Compound(StrokeOverFill(StrokeField(8, 4)));
        Put(letter, Path(thin, letter->style));
        Put(Group(true), letter);
        Correct({letter});
        Item* accented = Compound(StrokeOverFill(StrokeField(8, 4)));
        Put(accented, Path(thin, accented->style));
        Item* round = Put(accented, leaf(200, accented->style));
        // Handles straight up and down: a smooth contour, without a corner of its own.
        for (AIPathSegment& g : round->segments) g.in.h = g.out.h = g.p.h;
        Put(Group(true), accented);
        Correct({accented});
        Check(FirstStroke(letter)->stroke.miterLimit > 6 && Near(FirstStroke(letter)->stroke.miterLimit, FirstStroke(accented)->stroke.miterLimit),
              "a letter with such a contour gets the limit the letter without it gets");
    }
    // Strokes added through the Appearance panel: moved below Characters, then put back.
    {
        const auto order = [](Item* i) { return FieldOrderOf(styles, parser, Handle(i)); };
        const auto recorded = [](Item* i) { return i->dict && i->dict->v.count(kRecordOrderBefore) ? i->dict->v[kRecordOrderBefore].text : std::string(); };
        bool changed = false;
        Item* type = Text({StrokeField(8, 4)}, 1);
        StrokesBelowFills(art, dict, styles, parser, Handle(type), changed);
        Check(changed && order(type) == "CS" && recorded(type) == "SC", "the stroke goes below Characters, its place recorded");
        TipFields(&basic, suites, Handle(type), true, false, 1, 4, changed);
        Check(order(type) == "CFFS" && OrderRecorded(art, dict, Handle(type)), "the tip fills go between them");
        TipFields(&basic, suites, Handle(type), false, false, 1, 0, changed);
        RestoreFieldOrder(art, dict, styles, parser, Handle(type), changed);
        Check(changed && order(type) == "SC" && !OrderRecorded(art, dict, Handle(type)), "the switch turned off puts the stroke back");
        // A stroke added to text that has tip fills already: they are not in the record.
        Item* tipped = Text({StrokeField(8, 4)}, 0);
        TipFields(&basic, suites, Handle(tipped), true, false, 1, 4, changed);
        tipped->style->fields.insert(tipped->style->fields.begin(), StrokeField(2, 4));
        tipped->style->contents = 1;
        StrokesBelowFills(art, dict, styles, parser, Handle(tipped), changed);
        Check(recorded(tipped) == "SCS", "the record holds the user's fields only");
        TipFields(&basic, suites, Handle(tipped), false, false, 1, 0, changed);
        RestoreFieldOrder(art, dict, styles, parser, Handle(tipped), changed);
        Check(changed && order(tipped) == "SCS" && Near(tipped->style->fields[0]->stroke.width, 2), "and they go back to their places");
    }
    // A stroke added in the Appearance panel is judged at the reach its alignment gives it.
    {
        const auto limitOf = [](ai::uint32 align) {
            Item* triangle = Put(Group(true), Path({{0, 0}, {40, 0}, {20, 5}}, StrokeOverFill(StrokeField(1, 4))));
            triangle->style->fields.insert(triangle->style->fields.begin(), StrokeField(20, 4, kAIMiterJoin, align));
            std::vector<ise_miter::Contour> contours;
            Contours(suites, Handle(triangle), contours);
            const AIStrokeStyle own = triangle->style->fields[1]->stroke;
            NativeFixStats st{};
            FixRecord rec;
            FixFieldStrokes(&basic, suites, Handle(triangle), contours, 1, false, false, &own, st, nullptr, rec);
            return static_cast<double>(triangle->style->fields[0]->stroke.miterLimit);
        };
        Check(limitOf(kAIStrokeAlignmentCenter) > 8, "a 20 pt Center stroke keeps the thin triangle's whole points");
        Check(Near(limitOf(kAIStrokeAlignmentOutside), 4), "a 20 pt Outside stroke, twice as far out, cuts them");
    }
    // Illustrator draws no stroke along the open side of a contour, where Offset Path would, and
    // it centers an Outside stroke there: tip fills would draw a line, round ends, or twice the width.
    for (ai::uint32 align : {kAIStrokeAlignmentCenter, kAIStrokeAlignmentOutside}) {
        Item* ring = SquareRing(StrokeField(8, 4, kAIMiterJoin, align));
        Correct({ring});
        Check(Tips(ring).size() == 2, "a closed letter gets its tip fills");
        ring->children[1]->closed = false;
        Correct({ring}, true);
        Check(Tips(ring).empty(), "a letter with an open contour loses them");
        Item* letters = Put(Group(true), Group(false));
        Item* a = Put(letters, Path({{0, 0}, {0, 70}, {70, 70}, {70, 0}}, StrokeOverFill(StrokeField(8, 4, kAIMiterJoin, align))));
        Item* b = Put(letters, Path({{30, 40}, {30, 110}, {100, 110}, {100, 40}}, StrokeOverFill(StrokeField(8, 4, kAIMiterJoin, align))));
        a->closed = false;
        Correct({a, b});
        Check(Tips(a).empty() && Tips(b).size() == 2, "of two paths in a group, only the closed one gets tip fills");
    }
    // Letters whose stroke is their group's: one open letter is enough.
    {
        Item* word = Put(Group(true), Group(false));
        word->style->fields = {StrokeField(8, 4)};
        const auto filled = [] { auto* s = StrokeOverFill(StrokeField(8, 4)); s->fields.erase(s->fields.begin()); return s; };
        Item* a = Put(word, Path({{0, 0}, {0, 70}, {70, 70}, {70, 0}}, filled()));
        Item* b = Put(word, Path({{80, 0}, {80, 70}, {150, 70}, {150, 0}}, filled()));
        Correct({a, b});
        Check(Tips(word).size() == 2, "a group's own stroke gets tip fills on the group");
        // Offset Path draws what is hidden too, open or closed: a line in the group, a letter, one in a group inside it.
        Item* line = Put(word, Path({{0, -20}, {150, -20}}, filled()));
        Item* within = Put(Put(word, Group(false)), Path({{0, -60}, {0, -30}, {30, -30}, {30, -60}}, filled()));
        for (Item* part : {line, b, within, within->parent}) {
            line->closed = part != line;
            part->attributes |= kArtHidden;
            Correct({a}, true);
            Check(Tips(word).empty(), "a hidden part of the group, which Offset Path would draw, costs it its tip fills");
            line->closed = true;
            part->attributes &= ~kArtHidden;
            Correct({a}, true);
            Check(Tips(word).size() == 2, "which come back once it shows again");
        }
        // A corrected letter hidden and shown again, which the timer sees as an edit of it.
        page = word->parent;
        Tick();
        for (bool hidden : {true, false}) {
            Hide(b, hidden);
            Tick();
            Check(Tips(word).size() == (hidden ? 0u : 2u) && FirstStroke(word), "the timer, too, takes them off for a letter just hidden, and gives them back");
        }
        Item* inner = Put(word, Group(false));
        Item* c = Put(inner, Path({{160, 0}, {160, 70}, {230, 70}, {230, 0}}, filled()));
        Correct({a, b}, true);
        Check(Tips(word).size() == 2, "nor does a closed letter in a group inside it");
        c->closed = false;
        Correct({a, b}, true);
        Check(Tips(word).empty(), "an open one there costs the outer group its tip fills");
        c->closed = true;
        Correct({a, b}, true);
        Check(Tips(word).size() == 2, "which come back once it is closed");
        b->closed = false;
        Correct({a, b}, true);
        Check(Tips(word).empty(), "and none once a letter in it is open");
    }
    // Close holes on a group of letters is an effect on the group, which is given its hidden letters too.
    for (bool own : {false, true}) {   // the stroke: each letter's own, or the group's
        Switches().closeHoles = true;
        page = Group(true);
        AIArtHandle made = nullptr;
        art.NewArt(kGroupArt, kPlaceInsideOnBottom, Handle(page), &made);
        Item* word = I(made);
        const auto style = [&] { auto* s = StrokeOverFill(StrokeField(8, 4)); if (!own) s->fields.erase(s->fields.begin()); return s; };
        if (!own) word->style->fields.push_back(StrokeField(8, 4));
        Item* a = Put(word, Path({{0, 0}, {0, 70}, {70, 70}, {70, 0}}, style()));
        Item* b = Put(word, Path({{80, 0}, {80, 70}, {150, 70}, {150, 0}}, style()));
        Item* c = Put(word, Path({{160, 0}, {160, 70}, {230, 70}, {230, 0}}, style()));
        Correct({a, b, c});
        Tick();
        for (int turn = 0; turn < 2; ++turn) {
            Check(Holes(word) == 1 && !Holes(a) && !Holes(b), "letters in a group get one fill for their holes, on the group");
            Hide(b, true);
            Tick();
            Correct({a, c}, true);
            Check(!Holes(word) && Holes(a) == (own ? 1 : 0) && Holes(c) == (own ? 1 : 0), "with one of them hidden, each only its own");
            Hide(b, false);
            Tick();
            Correct({a, c}, true);
        }
        Switches().closeHoles = false;
    }
    // The Round Corners effect on the object, or on a group it is in, rounds the enlarged shape less
    // than the shape itself; a drop shadow changes no outline.
    {
        const auto effect = [](const char* name) { return new Effect{name, new Dict}; };
        Item* ring = SquareRing(StrokeField(8, 4));
        ring->style->post.push_back(effect("Adobe Drop Shadow"));
        Correct({ring});
        Check(Tips(ring).size() == 2, "a letter with a drop shadow gets tip fills");
        ring->style->post.push_back(effect("Adobe Round Corners"));
        Correct({ring}, true);
        Check(Tips(ring).empty(), "a letter given Round Corners loses them");
        Item* word = Put(Group(true), Group(false));
        Item* a = Put(word, Path({{0, 0}, {0, 70}, {70, 70}, {70, 0}}, StrokeOverFill(StrokeField(8, 4))));
        Item* b = Put(word, Path({{30, 40}, {30, 110}, {100, 110}, {100, 40}}, StrokeOverFill(StrokeField(8, 4))));
        word->style->post.push_back(effect("Adobe Round Corners"));
        Correct({a, b});
        Check(Tips(a).empty() && Tips(b).empty(), "nor do letters whose group has the effect");
    }
    // An Outside stroke reaches out by its whole width, and so do its tips.
    {
        Item* ring = SquareRing(StrokeField(8, 4, kAIMiterJoin, kAIStrokeAlignmentOutside));
        Correct({ring});
        Check(TipsReach(ring, 2, 8), "an outlined letter's Outside stroke gets tip fills at its whole weight");
    }
    // Across other text objects: stories that automatic correction gave a group each, and that overlap.
    for (bool holes : {false, true}) {
        auto& sw = Switches();
        const ai_settings::Settings was = sw;
        sw.textStories = true;
        sw.textMiter = false;   // reads glyph outlines, which the imitation has none of
        sw.closeHoles = holes;
        // Two stories 500 pt apart, each corrected on its own.
        const auto two = [](double gray = .5) {
            page = Group(true);
            std::vector<Story> s{Threaded(1, 0), Threaded(2, 500, gray)};
            Press(s, true);
            return s;
        };
        {
            auto s = two();
            Check(s[0].frames[0]->parent == s[0].frames[1]->parent && s[0].frames[0]->parent != page && !Together(s[0], s[1]) &&
                      !s[0].frames[0]->charStroke,
                  "automatic correction gives each story a group of its own");
            Press(s);
            Check(!Together(s[0], s[1]), "stories that lie apart keep them");
            MoveTo(s[1], 30);
            const CorrectStats c = Press(s);
            Check(Together(s[0], s[1]) && c.stories == 2 && c.runs == 1 && c.refused == 0, "moved over each other, Correct Selection joins them");
            Item* g = s[0].frames[0]->parent;
            Check(page->children.size() == 1 && g->children == std::vector<Item*>({s[1].frames[1], s[1].frames[0], s[0].frames[1], s[0].frames[0]}),
                  "in one group, the frames in their order, and no empty group left");
            Check(g->style && Near(FirstStroke(g)->stroke.width, 7) && !s[0].frames[0]->charStroke && !s[1].frames[1]->charStroke &&
                      Holes(g) == (holes ? 1 : 0),
                  "with one stroke beneath all the letters");
            Press(s);
            Check(s[0].frames[0]->parent == g, "and a second press leaves the group as it is");
        }
        {
            auto s = two();
            MoveTo(s[1], 30);
            SwitchChanged();
            Check(Together(s[0], s[1]), "a changed switch joins them too");
            sw.textStories = false;
            SwitchChanged();
            Check(!Together(s[0], s[1]) && s[0].frames[0]->parent != page, "Across other text objects off puts each in its own group");
            sw.textStories = true;
            SwitchChanged();
            Check(Together(s[0], s[1]), "and on again joins them again");
            MoveTo(Threaded(3, 40, .5, 1), 40);
            Story one{{page->children[0]}};
            Press({s[0], s[1], one});
            Check(Together(s[0], one) && Together(s[0], s[1]), "text in a frame of its own joins a group it overlaps");
        }
        {
            auto s = two();
            MoveTo(s[1], 30);
            SwitchChanged(true);
            Check(Together(s[0], s[1]), "so does a document opened with Also documents as they open");
        }
        // The same option on text never corrected: joined at the first opening, and left so by the next.
        for (int count : {1, 2}) {
            page = Group(true);
            Threaded(1, 0, .5, count);
            Threaded(2, 30, .5, count);
            Threaded(3, 500, .5, count);
            SwitchChanged(true);
            Check(Tree() == (count == 1 ? "3 [2 1]" : "[3 3] [2 2 1 1]"), "a document never corrected has its overlapping stories joined as it opens");
            Item* g = page->children[1];
            SwitchChanged(true);
            Check(page->children.size() == 2 && page->children[1] == g, "and the next opening leaves them as they are");
        }
        // Stories whose stroke is their frames' own, from the Appearance panel, not their characters'.
        {
            page = Group(true);
            std::vector<Story> s{Threaded(1, 0), Threaded(2, 500)};
            for (const Story& each : s)
                for (Item* f : each.frames) { f->charStroke = false; f->style->fields = {StrokeField(7, 4)}; f->style->contents = 1; }
            sw.appearanceStrokes = true;
            Press(s, true);
            Check(!Together(s[0], s[1]) && s[0].frames[0]->parent == s[0].frames[1]->parent && FirstStroke(s[0].frames[0]->parent),
                  "a story's strokes from the Appearance panel go to a group of its own too");
            MoveTo(s[1], 30);
            Press(s);
            Check(Together(s[0], s[1]) && Near(FirstStroke(s[0].frames[0]->parent)->stroke.width, 7), "and two such stories are joined");
            sw.appearanceStrokes = was.appearanceStrokes;
        }
        // A frame threaded on to a story afterward, which automatic correction adds to the story's group.
        for (bool atOnce : {false, true}) {
            auto s = two();
            if (atOnce) { page = Group(true); s = {Threaded(1, 0), Threaded(2, 30)}; }
            MoveTo(s[1], 30);
            Press(s);
            Check(Together(s[0], s[1]), "two stories in one group");
            for (int story = 0; story < 2; ++story) {
                Item* f = Threaded(story + 1, 30. * story, .5, 1).frames[0];
                Auto({f});
                Item* g = f->parent;
                Check(g != page && g == s[0].frames[0]->parent && Together(s[0], s[1]) && g->children.size() == static_cast<size_t>(5 + story) &&
                          g->children[0] == f && page->children.size() == 1 && !f->charStroke,
                      "a frame threaded on to one of them joins it, and the two stay together");
            }
        }
        {
            auto s = two();
            MoveTo(s[1], 30);
            Item* g0 = s[0].frames[0]->parent;
            Item* f = Threaded(2, 30, .5, 1).frames[0];
            Auto({f});
            Check(f->parent != page && f->parent == s[1].frames[0]->parent && f->parent->children.size() == 3 &&
                      s[0].frames[0]->parent == g0 && !Together(s[0], s[1]),
                  "stories never joined stay apart, and only the group that has a new frame is made again");
        }
        // The group stays when the new one could not take the frame, or when something set by hand would be lost.
        const auto grownKept = [&](const char* what, bool joined, const auto& change) {
            auto s = two();
            MoveTo(s[1], 30);
            if (joined) Press(s);
            Item *g0 = s[0].frames[0]->parent, *g1 = s[1].frames[0]->parent, *f = Threaded(2, 30, .5, 1).frames[0];
            change(g1, f);
            Auto({f});
            Check(s[0].frames[0]->parent == g0 && s[1].frames[0]->parent == g1 && s[1].frames[1]->parent == g1 && f->parent == page, what);
        };
        for (bool joined : {false, true}) {
            grownKept("a new frame with an opacity of its own leaves the group as it is", joined, [](Item*, Item* f) { f->opacity = .5; });
            grownKept("a group with an opacity mask is kept, whatever frame its story gets", joined, [](Item* g, Item*) { g->masked = true; });
            grownKept("so is one with an opacity", joined, [](Item* g, Item*) { g->opacity = .5; });
        }
        // Strokes from the Appearance panel: the new frame has none, one on its characters, one of another color, or the group's.
        for (bool joined : {false, true})
            for (int kind = 0; kind < 4; ++kind)
                for (int how = 0; how < 3; ++how) {
                    const auto give = [](Item* f, double gray) { f->charStroke = false; f->style->fields = {StrokeField(7, 4)}; f->style->fields[0]->stroke.color.c.g.gray = static_cast<AIReal>(gray); f->style->contents = 1; };
                    page = Group(true);
                    std::vector<Story> s{Threaded(1, 0)};
                    if (joined) s.push_back(Threaded(2, 30));
                    for (const Story& each : s) for (Item* f : each.frames) give(f, .5);
                    sw.appearanceStrokes = true;
                    Press(s);
                    Item *g = s[0].frames[0]->parent, *f = Threaded(1, 0, .5, 1).frames[0];
                    if (kind == 0) f->charStroke = false;
                    if (kind >= 2) give(f, kind == 2 ? .8 : .5);
                    s[0].frames.push_back(f);
                    for (int again = 0; again < 2; ++again) {
                        if (how == 0) Press(s); else if (how == 1) SwitchChanged(); else Auto({f});
                        if (kind < 3) Check(s[0].frames[0]->parent == g && !g->disposed && f->parent == page && Stroked(f) == (kind > 0),
                                            "a frame whose stroke differs from the group's leaves the group as it is");
                        // A changed switch finds art made since the last scan only; the imitation has no time stamps.
                        else if (how != 1) Check(f->parent != page && s[0].frames[0]->parent == f->parent && (!joined || Together(s[0], s[1])),
                                                 "and one with the same stroke joins it");
                    }
                    sw.appearanceStrokes = was.appearanceStrokes;
                }
        // A new frame beside the group, while the story has yet another frame that cannot come along.
        for (int how = 0; how < 5; ++how) {
            page = Group(true);
            Item *top = page, *one = Put(top, Group(true)), *other = Put(top, Group(true));
            page = one;
            Story s = Threaded(1, 0);
            page = top;
            Press({s}, true);
            Item* g = s.frames[0]->parent;
            page = how == 0 ? other : one;
            Item* further = Threaded(1, 200, .5, 1).frames[0];
            if (how == 1) further->attributes |= kArtLocked;
            if (how == 2) further->attributes |= kArtHidden;
            if (how == 4) further->attributes |= kArtIsClipMask;
            page = one;
            Item* f = Threaded(1, 0, .5, 1).frames[0];
            std::swap(one->children[0], one->children[how == 0 ? 0 : 1]);   // the new one next to the group
            page = top;
            s.frames.push_back(f);
            if (how == 0 || how == 4) s.frames.push_back(further);
            for (int again = 0; again < 2; ++again) {
                Press({s});
                if (how != 3) Auto({f});   // 3: it was just not selected
                Check(s.frames[0]->parent == g && s.frames[1]->parent == g && !g->disposed && f->parent == one && Stroked(f),
                      "a story of which another frame cannot come along keeps its group");
            }
        }
        // Two runs of one story, visible artwork between them, and a frame more beside one of them.
        for (bool grouped : {false, true}) {
            page = Group(true);
            Story s = Threaded(1, 0), run = Threaded(1, 200, .5, grouped ? 2 : 1);
            Item* x = Path({{0, 0}, {9, 0}, {9, 9}}, StrokeOverFill(StrokeField(1, 4)));
            x->parent = page;
            page->children.insert(page->children.begin() + (grouped ? 2 : 1), x);
            for (Item* f : run.frames) s.frames.push_back(f);
            Press({s});
            Check(Tree() == (grouped ? "[1 1] x [1 1]" : "1 x [1 1]"), "a story with artwork between its frames has a group for each run");
            Item* f = Threaded(1, 0, .5, 1).frames[0];
            page->children.erase(page->children.begin());
            page->children.insert(page->children.begin() + 2, f);
            s.frames.push_back(f);
            for (int again = 0; again < 2; ++again) {
                Press({s});
                Check(Tree() == (grouped ? "[1 1] x 1 [1 1]" : "1 x [1 1 1]"), "a frame more joins its run, unless the other run has a group");
            }
        }
        // Kept as they are: the same groups, not taken apart and made again.
        const auto kept = [&](const char* what, const auto& change, bool automatic) {
            auto s = two();
            MoveTo(s[1], 30);
            Item *g0 = s[0].frames[0]->parent, *g1 = s[1].frames[0]->parent;
            change(g0, g1);
            if (automatic) SwitchChanged(); else Press(s);
            Check(s[0].frames[0]->parent == g0 && s[1].frames[0]->parent == g1 && !s[0].frames[0]->charStroke, what);
        };
        const auto shape = [] { return Path({{0, 0}, {9, 0}, {9, 9}}, StrokeOverFill(StrokeField(1, 4))); };
        const auto between = [&](Item*, Item*) { Item* x = shape(); x->parent = page; page->children.insert(page->children.begin() + 1, x); };
        kept("a shape that shows between two groups keeps them apart", between, false);
        kept("so does one put into a group", [&](Item* g, Item*) { Put(g, shape()); }, false);
        kept("so does a frame with an opacity of its own, which no new group could take", [](Item*, Item* g) { g->children[0]->opacity = .5; }, false);
        kept("a group with an opacity of its own is left alone", [](Item* g, Item*) { g->opacity = .5; }, false);
        kept("so is one with an effect of its own", [](Item*, Item* g) { g->style->post.push_back(new Effect{"Adobe Drop Shadow", new Dict}); }, false);
        for (bool automatic : {false, true})
            kept("so is one with an opacity mask, which is no part of its appearance", [](Item*, Item* g) { g->masked = true; }, automatic);
        kept("so is one set to isolate its blending", [](Item* g, Item*) { g->isolated = true; }, false);
        kept("so is one set to knock out", [](Item*, Item* g) { g->knockout = kAIKnockoutOn; }, false);
        kept("so is one given another stroke in the Appearance panel", [](Item*, Item* g) { g->style->fields.push_back(StrokeField(12, 4)); }, false);
        kept("a changed switch leaves a group alone that was taken back by hand", [](Item* g, Item*) { MarkReleased(art, dict, Handle(g)); }, true);
        kept("and one whose miter limit was set by hand", [](Item*, Item* g) { FirstStroke(g)->stroke.miterLimit = 9; }, true);
        // A loose text that no group can take: it neither joins nor costs the groups beneath it their place.
        const std::pair<const char*, void (*)(Item*)> own[] = {
            {"an opacity", [](Item* f) { f->opacity = .5; }},
            {"an effect", [](Item* f) { f->style->post.push_back(new Effect{"Adobe Drop Shadow", new Dict}); }},
            {"three strokes", [](Item* f) { f->style->fields = {StrokeField(1, 4), StrokeField(2, 4), StrokeField(3, 4)}; }}};
        for (const auto& [name, change] : own)
            for (bool automatic : {false, true}) {
                const std::string with = std::string("a loose text with ") + name + " of its own over two groups";
                auto s = two();
                MoveTo(s[1], 200);
                Story loose = Threaded(3, 100, .5, 1);   // over both, which do not touch
                change(loose.frames[0]);
                Press({loose});
                Item *g0 = s[0].frames[0]->parent, *g1 = s[1].frames[0]->parent;
                for (int press = 0; press < 2; ++press) {
                    if (automatic) SwitchChanged(); else Press({s[0], s[1], loose});
                    Check(s[0].frames[0]->parent == g0 && s[1].frames[0]->parent == g1 && loose.frames[0]->parent == page,
                          (with + ": the groups stay").c_str());
                }
                MoveTo(s[1], 30);
                if (automatic) SwitchChanged(); else Press({s[0], s[1], loose});
                Check(Together(s[0], s[1]) && loose.frames[0]->parent == page, (with + " that overlap: they are joined without it").c_str());
                Item* g = s[0].frames[0]->parent;
                if (automatic) SwitchChanged(); else Press({s[0], s[1], loose});
                Check(s[0].frames[0]->parent == g, "and the next pass leaves that group as it is");
            }
        // What cannot be joined does not keep the others apart, unless it shows between them, and a
        // second press leaves everything as it is, as does a changed switch.
        const auto settles = [&](const char* what, const std::vector<Story>& s, const std::string& as, bool automatic = false) {
            for (int again = 0; again < 3; ++again) {
                if (automatic || again == 2) SwitchChanged(); else Press(s);
                if (Tree() != as) std::cerr << Tree() << " after pass " << again + 1 << ", not " << as << '\n';
                Check(Tree() == as, what);
            }
        };
        const auto on = [](Item* x, size_t at) { x->parent = page; page->children.insert(page->children.begin() + at, x); };
        const auto shapeOf = [] { return Path({{0, 0}, {9, 0}, {9, 9}}, StrokeOverFill(StrokeField(1, 4))); };
        for (bool automatic : {false, true}) {
            const auto over = [&](int index, double gray, int count, bool grouped) {   // two overlapping groups, and a third story over them
                auto s = two();
                s.push_back(Threaded(index, 1000, gray, count));
                if (grouped) Press({s[2]}, true);
                MoveTo(s[1], 30);
                MoveTo(s[2], 60);
                return s;
            };
            // With Close holes off, one fill may cover different strokes where all fills are alike; here they are not.
            settles("a loose text of another stroke color does not keep two groups apart", over(3, .8, 1, false), "3 [2 2 1 1]", automatic);
            settles("nor does a group of another stroke color", over(3, .8, 2, true), "[3 3] [2 2 1 1]", automatic);
            {
                auto s = over(3, .5, 1, false);
                s[2].frames[0]->charStroke = false;
                settles("nor a loose text without a stroke", s, "3 [2 2 1 1]", automatic);
                Check(!Stroked(s[2].frames[0]), "which gets none");
            }
            {
                auto s = over(3, .5, 2, true);
                on(shapeOf(), 1);
                settles("nor a group above a shape", s, "[3 3] x [2 2 1 1]", automatic);
            }
            {
                auto s = over(3, .5, 63, true);
                std::string many = "3";
                for (int i = 1; i < 63; ++i) many += " 3";
                settles("nor a group with 63 frames, which would make more than 64", s, "[" + many + "] [2 2 1 1]", automatic);
            }
        }
        // Stories whose frames are stacked in turn, as when all the first ones are drawn before the second ones.
        // `order`: the stories of the frames, top first, each story's own from its last to its first.
        const auto turns = [&](const std::vector<int>& order, double step, double odd = .5) {
            page = Group(true);
            std::vector<Story> s;
            for (int story = 1; story <= *std::max_element(order.begin(), order.end()); ++story)
                s.push_back(Threaded(story, step * (story - 1), story == 3 ? odd : .5, static_cast<int>(std::count(order.begin(), order.end(), story))));
            std::vector<size_t> left;
            for (const Story& each : s) left.push_back(each.frames.size());
            page->children.clear();
            for (int story : order) page->children.push_back(s[story - 1].frames[--left[story - 1]]);
            return s;
        };
        const std::vector<int> three{1, 2, 3, 1, 2, 3}, four{1, 2, 3, 4, 1, 2, 3, 4}, texts{1, 2, 1, 3, 1}, around{1, 2, 2, 3, 3, 1};
        for (const auto& order : {three, four, texts, around}) {
            std::string in;
            for (int story : order) in += (in.empty() ? "" : " ") + std::to_string(story);
            const std::string joined = "[" + in + "]";
            settles("stories stacked in turn are joined at the first press", turns(order, 30), joined);
            settles("also where they lie apart", turns(order, 1000), joined);
            {
                auto s = turns(order, 30);
                Press(s, true);
                settles("a changed switch joins those that overlap", s, joined, true);
            }
            for (bool opening : {false, true}) {
                auto s = turns(order, 30);
                std::vector<Item*> all = page->children;
                if (opening) SwitchChanged(true); else { Auto(all); Press(s); }
                Check(Tree() == joined, "so does opening the document, or a press after automatic correction");
                Item* g = page->children[0];
                sw.textStories = false;
                SwitchChanged();
                Check(g->disposed && s[0].frames[0]->parent == page && std::all_of(all.begin(), all.end(), [](Item* f) { return Stroked(f); }), "the switch off takes their group apart");
                sw.textStories = true;
                SwitchChanged();
                Check(Tree() == joined, "and on again joins them again");
            }
            {
                auto s = turns(order, 1000);
                Press(s, true);
                SwitchChanged();
                Check(page->children.size() >= 3, "and leaves those that lie apart");
            }
        }
        // Joined with the others or not at all: one of them that cannot come along keeps them apart, and is not touched.
        settles("a story of another stroke color between two others keeps them apart", turns(three, 30, .8), "1 2 3 1 2 3");
        {
            auto s = turns(three, 30);
            s[2].frames[0]->opacity = .5;
            settles("so does one with a frame that no group can take", s, "1 2 3 1 2 3");
            s = turns(three, 30);
            MoveTo(s[2], 3000);
            Press(s, true);
            SwitchChanged();
            Check(Tree() == "1 2 3 1 2 3", "and, when a switch is changed, one that overlaps neither");
            s = turns(three, 30);
            on(shapeOf(), 3);
            settles("a shape between them too", s, "1 2 3 x 1 2 3");
            // 22 frames each: 66 together.
            std::vector<int> many;
            for (int i = 0; i < 66; ++i) many.push_back(i % 3 + 1);
            s = turns(many, 30);
            const std::string before = Tree();
            settles("and more than 64 frames together", s, before);
            many.resize(63);
            s = turns(many, 30);
            settles("but not 63", s, "[" + Tree() + "]");
        }
        // Stories in a row, each over the next only: joined whatever order they are stacked in. In 2 5 3 1 4, what
        // links two of them lies outside all that is stacked between them.
        const auto row = [&](const std::vector<int>& stacked, int count, double step = 150) {
            page = Group(true);
            std::vector<Story> s;
            for (int story = 1; story <= static_cast<int>(stacked.size()); ++story) s.push_back(Threaded(story, step * (story - 1), .5, count));
            page->children.clear();
            for (int story : stacked) page->children.insert(page->children.end(), s[story - 1].frames.rbegin(), s[story - 1].frames.rend());
            return s;
        };
        const auto one = [] { return page->children.size() == 1; };
        for (int count : {1, 2}) {
            const std::vector<int> five{2, 5, 3, 1, 4};
            const std::string joined = count == 1 ? "[2 5 3 1 4]" : "[2 2 5 5 3 3 1 1 4 4]";
            settles("five stories in a row, stacked 2 5 3 1 4, are joined at the first press", row(five, count), joined);
            auto s = row(five, count);
            std::vector<Item*> all = page->children;
            Auto(all);
            settles("also after automatic correction", s, joined);
            sw.textStories = false;
            SwitchChanged();
            Check(!one() && std::all_of(all.begin(), all.end(), [](Item* f) { return Stroked(f); }), "the switch off takes their group apart");
            sw.textStories = true;
            settles("and on again joins them again", s, joined, true);
            s = row(five, count);
            Auto(page->children);
            settles("so does a changed switch after automatic correction", s, joined, true);
            row(five, count);
            SwitchChanged(true);
            Check(Tree() == joined, "and opening the document");
            SwitchChanged(true);
            Check(Tree() == joined, "which leaves them so the next time");
        }
        for (int count : {1, 2})
            for (int n = 3; n <= (count == 1 ? 6 : 5); ++n) {
                std::vector<int> stacked;
                for (int i = 1; i <= n; ++i) stacked.push_back(i);
                bool all = true;
                do {
                    row(stacked, count);
                    SwitchChanged(true);
                    all = all && one();
                    row(stacked, count);
                    Auto(page->children);
                    SwitchChanged();
                    all = all && one();
                } while (std::next_permutation(stacked.begin(), stacked.end()));
                Check(all, "three to six stories in a row are one group in every stacking");
            }
        // Longer rows, stacked at random but always the same way. More than 64 frames go into several groups.
        const auto shuffled = [](int n) {
            std::vector<int> stacked;
            for (int i = 1; i <= n; ++i) stacked.push_back(i);
            unsigned long long next = 7;
            for (int i = n - 1; i > 0; --i) { next = next * 48271 % 2147483647; std::swap(stacked[i], stacked[next % (i + 1)]); }
            return stacked;
        };
        const auto sizes = [] {
            std::string out;
            for (const Item* c : page->children) out += (out.empty() ? "" : " ") + std::to_string(c->type == kGroupArt ? c->children.size() : 1);
            return out;
        };
        for (const auto& [n, count, as] : {std::tuple{30, 1, "30"}, std::tuple{30, 2, "60"}, std::tuple{64, 1, "64"}, std::tuple{70, 1, "64 6"}, std::tuple{70, 2, "64 64 12"}}) {
            for (bool pressed : {false, true}) {
                auto s = row(shuffled(n), count);
                const std::vector<Item*> before = page->children;
                Auto(before);
                for (int again = 0; again < 3; ++again) {
                    if (pressed && again < 2) Press(s); else SwitchChanged();
                    if (sizes() != as) std::cerr << sizes() << " after pass " << again + 1 << ", not " << as << '\n';
                    Check(sizes() == as, "a long row stacked at random is one group, or as few as 64 frames each allow");
                }
                std::vector<Item*> after;
                for (Item* c : page->children) { if (c->type == kGroupArt) after.insert(after.end(), c->children.begin(), c->children.end()); else after.push_back(c); }
                Check(after == before, "with every frame in the order it had");
            }
        }
        {
            // What something else keeps apart: the rest of the neighborhood is joined without it.
            auto s = row({2, 5, 3, 1, 4}, 2);
            s[4].frames[0]->opacity = .5;
            settles("one of the five that no group can take divides them where it lies", s, "2 2 5 5 3 3 1 1 4 4", true);
            s = row({5, 2, 3, 1, 4}, 2);
            s[4].frames[0]->opacity = .5;
            Press(s, true);
            settles("and on top of them it leaves the others to be joined", s, "5 5 [2 2 3 3 1 1 4 4]", true);
            s = row({2, 5, 3, 1, 4}, 1);
            on(shapeOf(), 3);
            settles("a shape between them: those above it are joined, those below it are not linked", s, "2 5 3 x 1 4", true);
        }
        {
            page = Group(true);
            std::vector<Story> s{Threaded(3, 0)};
            Press(s, true);
            s.push_back(Threaded(4, 30, .5, 1));
            on(shapeOf(), 0);
            s.push_back(Threaded(2, 60, .5, 1));
            s.push_back(Threaded(1, 90, .5, 1));
            settles("a shape between two pairs: each is joined, a group with the text above it as well", s, "[1 2] x [4 3 3]");
        }
        {
            page = Group(true);
            std::vector<Story> s;
            for (int story : {6, 5, 4, 3, 2, 1}) s.push_back(Threaded(story, 15. * story, story == 5 || story == 6 ? .8 : .5, 1));
            s[5].frames[0]->blank = true;
            on(shapeOf(), 2);
            settles("an empty frame goes with one of two colors, and the texts of both are joined", s, "[1 2] x [3 4] [5 6]");
        }
        // One text shares its fill with the second and its stroke with the third: it goes with the third, where the
        // switches allow either (one fill over different strokes needs Close holes off).
        for (bool earlier : {false, true})
            for (const std::vector<int>& stacked : {std::vector<int>{2, 1, 3}, std::vector<int>{1, 2, 3}}) {
                auto s = row(stacked, 1, 30);
                s[1].frames[0]->charFill = s[0].frames[0]->charFill;
                s[1].frames[0]->charStrokeStyle.color.c.g.gray = static_cast<AIReal>(.8);
                const bool open = stacked[0] == 2;   // nothing between the first and the third
                if (earlier) Press({s[0], s[2]});
                settles("a text goes with the one that has its stroke, and only if that is not possible with one that has its fill", s,
                        open ? "2 [1 3]" : holes ? "1 2 3" : "[1 2] 3");
            }
        // A story of which an earlier correction grouped some frames only counts as the same story never corrected.
        for (int how : {0, 1, 2}) {   // pressed, opened (which starts with automatic correction), or opened after it
            page = Group(true);
            std::vector<Story> s{Threaded(1, 0, .5, 3), Threaded(2, 300, .5, 1)};
            s[0].frames[2]->box.left = 600; s[0].frames[2]->box.right = 785;
            std::swap(page->children[0], page->children[1]);
            if (how == 2) { Auto(page->children); Check(Tree() == "1 2 [1 1]", "a text between the frames of a story leaves one of them alone"); }
            if (how) SwitchChanged(true); else Press(s);
            Check(Tree() == "[1 2 1 1]", "a text amid the frames of a story is joined with it, whatever was corrected before");
        }
        // Stories never corrected, and far away a text that cannot share their group.
        for (int count : {1, 2})
            for (int kind = 0; kind < 4; ++kind) {
                page = Group(true);
                std::vector<Story> s{Threaded(1, 0, .5, count), Threaded(2, 30, .5, count), Threaded(3, 3000, kind == 1 ? .8 : .5, 1)};
                Item* lone = s[2].frames[0];
                if (kind == 0) lone->opacity = .5;
                if (kind == 2) lone->charStroke = false;
                if (kind == 3) on(shapeOf(), 1);
                const std::string pair = count == 1 ? "[2 1]" : "[2 2 1 1]";
                settles("two stories never corrected are joined at the first press, whatever a text elsewhere is like", s, (kind == 3 ? "3 x " : "3 ") + pair);
            }
        // Correct Selection groups loose stories that lie apart too, as many as can share a group.
        {
            page = Group(true);
            std::vector<Story> s{Threaded(1, 0, .5, 1), Threaded(2, 500, .5, 1), Threaded(3, 1000, .5, 1)};
            settles("loose texts that lie apart share a group", s, "[3 2 1]");
            page = Group(true);
            s = {Threaded(1, 0), Threaded(2, 500, .5, 1), Threaded(3, 1000, .5, 1), Threaded(4, 2000, .8)};
            settles("all but one of another stroke color", s, "[4 4] [3 2 1 1]");
            // Two loose texts to the left and the right of a group: the group they make covers it.
            page = Group(true);
            s = {Threaded(1, 500)};
            Press(s, true);
            s.push_back(Threaded(2, 0, .5, 1));
            s.push_back(Threaded(3, 1000, .5, 1));
            settles("a group that another covers only once that is made is joined at the same press", s, "[3 2 1 1]");
            page = Group(true);
            s = {Threaded(1, 0), Threaded(2, 500)};
            for (const Story& each : s) Press({each}, true);
            s.push_back(Threaded(3, 1000));
            settles("groups that lie apart are left so", s, "[3 3] [2 2] [1 1]");
        }
        // A frame threaded on to one of two overlapping groups, but far from both.
        {
            auto s = two();
            MoveTo(s[1], 30);
            s[0].frames.push_back(Threaded(1, 3000, .5, 1).frames[0]);
            settles("a further frame of a story comes along", s, "[1 2 2 1 1]");
        }
        // Nor does a group that has to stay, or a story of which a frame was not selected.
        {
            page = Group(true);
            std::vector<Story> s{Threaded(1, 0), Threaded(2, 500), Threaded(3, 1000)};
            Press(s, true);
            MoveTo(s[1], 30);
            MoveTo(s[2], 60);
            Item* g = s[0].frames[0]->parent;
            g->opacity = .5;
            Press(s);
            Check(s[0].frames[0]->parent == g && Together(s[1], s[2]), "a group with an opacity stays, and the two others are joined");
            s = two();
            MoveTo(s[1], 30);
            Story part = Threaded(3, 40);
            Press({s[0], s[1], Story{{part.frames[1]}}});
            Check(Together(s[0], s[1]) && part.frames[1]->parent == page, "part of a story does not keep two others apart");
            // A loose text corrected by itself has StrokeMaster's own stroke and fills, which do not count.
            s = two();
            MoveTo(s[1], 30);
            Story corrected = Threaded(3, 40, .5, 1);
            Press({corrected}, true);
            Check(FirstStroke(corrected.frames[0]) && Holes(corrected.frames[0]) == (holes ? 1 : 0), "a text in one frame is corrected by itself");
            Press({s[0], s[1], corrected});
            Check(Together(s[0], corrected) && Together(s[0], s[1]) && !corrected.frames[0]->style, "and still joins the group it overlaps");
        }
        // Locked and hidden art. A locked frame would be left behind, or without its stroke.
        for (bool automatic : {false, true}) {
            kept("a group with a locked frame is not taken apart", [](Item* g, Item*) { g->children[1]->attributes |= kArtLocked; }, automatic);
            kept("nor is a locked group", [](Item*, Item* g) { g->attributes |= kArtLocked; }, automatic);
            kept("nor a hidden one, whose letters would show", [](Item* g, Item*) { g->attributes |= kArtHidden; }, automatic);
        }
        for (ai::int32 attribute : {kArtLocked, kArtHidden}) {
            auto s = two();
            Item *g0 = s[0].frames[0]->parent, *g1 = s[1].frames[0]->parent;
            g0->attributes |= attribute;
            sw.textStory = false;
            SwitchChanged();
            Check(s[0].frames[0]->parent == g0 && !g0->disposed && Stroked(s[0].frames[0]) && g1->disposed,
                  "a locked or hidden group stays when its switch is turned off, and another goes");
            sw.textStory = true;
        }
        {
            auto s = two();
            MoveTo(s[1], 30);
            Hide(s[0].frames[0], true);
            Press(s);
            Check(Tree() == "[2 2] 1 1" && Painted(s[0]) == "1 1" && (s[0].frames[0]->attributes & kArtHidden),
                  "a story with a hidden frame is not joined, and its group, which would draw that frame's stroke, goes");
            Hide(s[0].frames[0], false);
            Press(s);
            Check(Together(s[0], s[1]) && Painted(s[0]) == "1 1" && Painted(s[1]) == "1 1", "once the frame shows again, it is");
        }
        // A story whose last frame is empty: whether Illustrator refuses to change its characters is not known.
        for (bool refuses : {false, true}) {
            refuseBlank = refuses;
            for (bool grouped : {false, true}) {
                auto s = two();
                if (!grouped) { page = Group(true); s = {Threaded(1, 0), Threaded(2, 30)}; }
                s[0].frames[1]->blank = true;
                MoveTo(s[1], 30);
                settles("a story with an empty frame is joined", s, "[2 2 1 1]");
                sw.textStories = false;
                SwitchChanged();
                Check(Tree() == "[2 2] [1 1]", "and gets a group of its own when the switch is turned off");
                sw.textStories = true;
            }
            refuseBlank = false;
        }
        // Text as the mask of a clipping group: the group would lose it.
        const auto bare = [](Item* i) { return !i->style || (!FirstStroke(i) && Tips(i).empty() && !Holes(i)); };   // nothing of StrokeMaster's in its appearance
        for (int count : {1, 2}) {
            page = Group(true);
            Item *layer = page, *clip = Put(page, Group(false));
            page = clip;
            std::vector<Story> s{Threaded(1, 0)};
            page = layer;
            Press(s, true);
            page = clip;
            s.push_back(Threaded(2, 30, .5, count));   // on top, as a mask is
            page = layer;
            Item *mask = clip->children[0], *g = s[0].frames[0]->parent;
            mask->attributes |= kArtIsClipMask;
            for (int press = 0; press < 2; ++press) {
                Press(s);
                Check(mask->parent == clip && clip->children[0] == mask && s[0].frames[0]->parent == g, "a stroked text that is a clipping group's mask stays where it is");
                Check(mask->charStroke && bare(mask), "and its characters keep their stroke, since none in its appearance would show");
            }
        }
        // One that a version before 1.2.2 corrected, or that was made a mask since: the button gives the stroke
        // back, or the timer, which sees the text moved into the clipping group.
        for (bool pressed : {false, true}) {
            page = Group(true);
            Tick();
            const std::vector<Story> s{Threaded(1, 0, .5, 1)};
            Item* f = s[0].frames[0];
            Edited(f);
            const auto pass = [&] { Edited(f); if (pressed) Press(s); else Tick(); };
            pass();
            Check(!f->charStroke && FirstStroke(f), "text that is no mask has its stroke in its appearance");
            f->attributes |= kArtIsClipMask;
            for (int again = 0; again < 2; ++again) {
                pass();
                Check(f->charStroke && bare(f), "a mask that had it there gets it back on its characters");
            }
            f->attributes &= ~kArtIsClipMask;
            pass();
            Check(!f->charStroke && FirstStroke(f), "and no longer a mask, it is corrected as before");
        }
        // The same of one frame of a threaded text, which had its stroke from its group, or on itself since a shape lies between the two.
        for (bool pressed : {false, true})
            for (bool grouped : {false, true}) {
                page = Group(true);
                Tick();
                Story s = Flowing(1, 0, 20, {10, 10});
                if (!grouped) { Item* x = Path({{0, 0}, {9, 0}, {9, 9}}, StrokeOverFill(StrokeField(1, 4))); x->parent = page; page->children.insert(page->children.begin() + 1, x); }
                Tick();
                Check(Tree() == (grouped ? "[1 1]" : "1 x 1") && Painted(s) == "1 1" && !Letters(Extent(s.frames[1]))[0].stroke, "a threaded text is corrected");
                Item *clip = Put(page, Group(false)), *f = s.frames[1];
                art.ReorderArt(Handle(f), kPlaceInsideOnBottom, Handle(clip));
                f->attributes |= kArtIsClipMask;
                for (int again = 0; again < 2; ++again) {
                    if (pressed) Press({s}); else Tick();
                    Check(f->parent == clip && bare(f) && Painted(s) == "1 1" && Letters(Extent(f))[0].stroke, "a frame of it that is made a mask gets its stroke back on its characters");
                    Edited(f);
                }
            }
        // Illustrator refuses one change of the characters, or of an appearance, each in turn, while two
        // groups are joined or taken apart: no text loses its stroke.
        for (bool panel : {false, true})   // strokes from the Appearance panel
            for (bool apart : {false, true})
                for (int* refuse : {&refuseChars, &refuseStyle})
                    for (int change = 1, hit = 1; hit; ++change) {
                        page = Group(true);
                        std::vector<Story> s{Threaded(1, 0), Threaded(2, 500)};
                        if (panel)
                            for (const Story& each : s)
                                for (Item* f : each.frames) { f->charStroke = false; f->style->fields = {StrokeField(7, 4)}; f->style->contents = 1; }
                        sw.appearanceStrokes = panel;
                        Press(s, true);
                        MoveTo(s[1], 30);
                        sw.textStory = !apart;
                        *refuse = change;
                        Press(s);
                        hit = *refuse == 0;
                        *refuse = 0;
                        const auto stroked = [&] { return std::all_of(s.begin(), s.end(), [](const Story& x) { return Stroked(x.frames[0]) && Stroked(x.frames[1]); }); };
                        Check(stroked(), "a refused change costs no text its stroke");
                        Press(s);
                        Check(stroked() && Tree() == (apart ? "2 2 1 1" : "[2 2 1 1]"), "and the next press does what it could not");
                        sw.textStory = true;
                        sw.appearanceStrokes = was.appearanceStrokes;
                    }
        // Illustrator refuses one of the moves of a join, each in turn.
        for (int move = 1, hit = 1; hit; ++move) {
            auto s = two();
            MoveTo(s[1], 30);
            const std::vector<Item*> before{s[1].frames[1], s[1].frames[0], s[0].frames[1], s[0].frames[0]};
            refuseMove = move;
            const CorrectStats c = Press(s);
            hit = refuseMove == 0;
            refuseMove = 0;
            std::vector<Item*> after;
            bool stroked = true, empty = false;
            const auto walk = [&](const auto& self, Item* i) -> void {
                for (Item* k : i->children) {
                    if (k->type == kTextFrameArt) after.push_back(k);
                    if (k->type == kTextFrameArt && !k->charStroke && !(k->style && FirstStroke(k)) && !(i->style && FirstStroke(i))) stroked = false;
                    empty = empty || (k->type == kGroupArt && k->children.empty());
                    self(self, k);
                }
            };
            walk(walk, page);
            Check(after == before && stroked && !empty, "a refused move costs no frame, no stroke, and no order");
            if (move <= 4) Check(!std::strcmp(c.gate, "corrected-partial") && c.refused > 0, "and the answer says so when it was one out of a group");
        }
        if (holes) {
            auto s = two(.8);   // another stroke color
            MoveTo(s[1], 30);
            Item *g0 = s[0].frames[0]->parent, *g1 = s[1].frames[0]->parent;
            Press(s);
            Check(s[0].frames[0]->parent == g0 && s[1].frames[0]->parent == g1, "different strokes keep their groups while Close holes is on");
        }
        sw = was;
    }
    // Text that flows out of a corrected frame or group into a further frame of its story, with the timer as Illustrator
    // runs it. A stroke route switches off the strokes of all characters it covers, the overset ones too.
    for (int route : {0, 1, 2, 3}) {   // 0: the default switches; 1: with Close holes; 2: with Across other text objects; 3: without its limits
        auto& sw = Switches();
        const ai_settings::Settings was = sw;
        sw.closeHoles = route == 1;
        sw.textStories = route == 2;
        sw.textMiter = route != 3;
        const auto start = [] { page = Group(true); Tick(); };
        const auto is = [&](const Story& s, const char* painted, const char* tree, const char* what) {
            const bool right = Painted(s) == painted && (!*tree || Tree() == tree);   // no tree: whichever group there is
            if (!right) std::cerr << Painted(s) << " in " << Tree() << ", not " << painted << " in " << tree << ", switches " << route << '\n';
            Check(right, what);
        };
        const auto same = [&](const Story& s, const char* painted, const char* tree, const char* what) {   // and every later pass leaves it so
            is(s, painted, tree, what);
            Tick();
            is(s, painted, tree, what);
            Press({s});
            Tick();
            is(s, painted, tree, what);
        };
        {   // 1: one frame with overset text, corrected by itself
            start();
            Story s = Flowing(1, 0, 60, {20});
            Tick();
            is(s, "1", "1", "a text in one frame is corrected by itself");
            Check(!s.frames[0]->words->text[59].stroke, "its overset text without a stroke of its own, too");
            Further(s, 20);
            Check(Painted(s) == "1 0", "so a second frame shows it with its fill only");
            Tick();
            same(s, "1 1", "[1 1]", "until the timer gives the text its stroke back and groups the two");
        }
        for (bool pressed : {false, true}) {   // 2: a story group of two frames, by the timer and by the button
            start();
            Story s = Flowing(1, 0, 60, {10, 10});
            Tick();
            is(s, "1 1", "[1 1]", "a threaded text gets a group");
            Item* f = Further(s, 10);
            if (pressed) Press({s}); else Tick();
            is(s, "1 1 1", "[1 1 1]", "a frame threaded on joins it, its text with a stroke");
            Check(f->words->text[59].stroke == false && FirstStroke(f->parent), "which is the group's");
            Further(s, 100);
            Tick();
            same(s, "1 1 1 1", "[1 1 1 1]", "so does the next one");
        }
        if (route == 2) {   // 3: two joined stories, a frame more for one of them
            start();
            std::vector<Story> s{Flowing(1, 0, 60, {10, 10}), Flowing(2, 30, 60, {10, 10})};
            Tick();
            Press(s);
            is(s[0], "1 1", "[2 2 1 1]", "two stories are joined");
            Further(s[1], 40);
            Tick();
            same(s[1], "1 1 1", "[2 2 2 1 1]", "a frame threaded on to one of them joins the group, its text with a stroke");
            is(s[0], "1 1", "[2 2 2 1 1]", "and costs the other story nothing");
        }
        // 4: the new frame cannot come along. It keeps a stroke of its own and is corrected by itself.
        for (int why = 0; why < 5; ++why)
            for (bool pressed : {false, true}) {
                page = Group(true);
                Item *top = page, *one = Put(top, Group(true)), *other = Put(top, Group(true));
                Tick();
                page = one;
                Story s = Flowing(1, 0, 60, {10, 10});
                page = top;
                Tick();
                Item* g = s.frames[0]->parent;
                page = why == 2 ? other : one;
                Item* f = Further(s, 100);
                page = top;
                if (why == 0) f->opacity = .5;
                if (why == 1) { Item* x = Path({{0, 0}, {9, 0}, {9, 9}}, StrokeOverFill(StrokeField(1, 4))); x->parent = one; one->children.insert(one->children.begin() + 1, x); }
                if (why == 3) f->style->post.push_back(new Effect{"Adobe Drop Shadow", new Dict});
                if (why == 4) g->opacity = .5;
                if (pressed) Press({s}); else Tick();
                for (int again = 0; again < 3; ++again) {
                    if (Painted(s) != "1 1 1") std::cerr << Painted(s) << " in " << Tree() << ", reason " << why << '\n';
                    Check(Painted(s) == "1 1 1" && f->parent != g && s.frames[0]->parent == g && !g->disposed,
                          "a new frame that cannot share the group has its stroke, and the group stays");
                    if (again) Press({s}); else Tick();
                }
            }
        // Locked and hidden frames are left as they are until they are neither; released ones altogether.
        for (int kind = 0; kind < 3; ++kind) {
            start();
            Story s = Flowing(1, 0, 60, {10, 10});
            Tick();
            Item* f = Further(s, 100);
            if (kind == 2) MarkReleased(art, dict, Handle(f)); else f->attributes |= kind ? kArtHidden : kArtLocked;
            Tick();
            SwitchChanged();
            is(s, "1 1 0", "1 [1 1]", "a locked, hidden, or released frame gets no stroke");
            f->attributes &= ~(kArtLocked | kArtHidden);
            Edited(f);
            Tick();
            is(s, kind == 2 ? "1 1 0" : "1 1 1", kind == 2 ? "1 [1 1]" : "[1 1 1]", "but once it is neither locked nor hidden");
        }
        // One frame of a story group is hidden, and shows again. What the group draws goes through effects, which would draw
        // the hidden frame's letters too, so the frames are without the group meanwhile.
        for (bool pressed : {false, true})
            for (int kind = 0; kind < 5; ++kind) {   // a threaded text; three frames; two texts joined; two threaded ones; a group at 50%
                if ((kind == 2 || kind == 3) && route != 2) continue;
                start();
                std::vector<Story> s{Flowing(1, 0, 60, kind == 1 ? std::vector<int>{10, 10, 100} : kind == 2 ? std::vector<int>{100} : std::vector<int>{10, 100})};
                if (kind == 2 || kind == 3) s.push_back(Flowing(2, 30, 60, kind == 2 ? std::vector<int>{100} : std::vector<int>{10, 100}));
                const auto pass = [&] { if (pressed) Press(s); else Tick(); };
                Tick();
                Press(s);
                Tick();
                Item *f = s[0].frames.back(), *g = f->parent;
                Check(g != page && Together(s[0], s.back()), "the frames are in one group");
                if (kind == 4) { g->opacity = .5; Edited(g); Tick(); }
                const std::string tree = Tree();
                std::string loose = tree;
                loose.erase(std::remove_if(loose.begin(), loose.end(), [](char c) { return c == '[' || c == ']'; }), loose.end());
                for (int turn = 0; turn < 2; ++turn) {
                    Hide(f, true);
                    for (int again = 0; again < 3; ++again) {
                        pass();
                        std::string all;
                        for (const Story& each : s) all += Painted(each) + ' ';
                        const std::string now = Tree(), want = kind == 4 ? tree : kind == 3 ? "[2 2] 1 1" : loose;
                        const bool right = now == want && all.find_first_not_of("1 ") == std::string::npos && (f->attributes & kArtHidden) &&
                                           (f->parent == page || (kind == 4 && !FirstStroke(g) && Tips(g).empty() && !Holes(g)));
                        if (!right) std::cerr << all << "in " << now << ", not in " << want << ", kind " << kind << ", switches " << route << '\n';
                        Check(right, "a hidden frame is in no group that draws strokes, and no letter has lost its own");
                        for (const Story& each : s)
                            for (Item* x : each.frames) Check(x == f || !Letters(Extent(x))[0].stroke, "the others are corrected without it");
                    }
                    Hide(f, false);
                    pass();
                    pass();
                    for (const Story& each : s) Check(Painted(each) == (each.frames.size() == 1 ? "1" : each.frames.size() == 2 ? "1 1" : "1 1 1"), "shown again, every letter has one stroke");
                    if (kind < 2) Check(Tree() == tree, "in the group again");
                    if (kind == 4) Check(f->parent->parent == g && Together(s[0], s[0]) && g->opacity == .5, "in a group inside the one with the opacity");
                    if (kind == 4) break;
                    if (kind > 1) { Press(s); Check(Together(s[0], s[1]), "and joined by the button"); }
                }
            }
        // Hidden where the timer did not see it, as in an older document: at the next edit of the text, a changed switch, or an opening.
        // And both frames hidden, one after the other: the group would draw them all the same.
        for (int how = 0; how < 4; ++how) {
            start();
            Story s = Flowing(1, 0, 60, {10, 100});
            Tick();
            is(s, "1 1", "[1 1]", "a threaded text gets a group");
            s.frames[1]->attributes |= kArtHidden;
            if (how == 0) { Edited(s.frames[0]); Tick(); }
            if (how == 1 || how == 2) SwitchChanged(how == 2);
            if (how == 3) { s.frames[0]->attributes |= kArtHidden; Edited(s.frames[0]); Tick(); }
            is(s, "1 1", "1 1", "a group that already holds a hidden frame goes at the next pass");
        }
        // A frame that no group can take, threaded on to a text of two stroke colors: the timer has done with it at once.
        {
            start();
            Story s = Flowing(1, 0, 60, {15, 5});
            for (size_t i = 0; i < 60; ++i) {
                if (i / 5 % 2) s.frames[0]->words->text[i].line.color.c.g.gray = static_cast<AIReal>(.8);
                if (i % 3) s.frames[0]->words->text[i].fill.color.c.g.gray = static_cast<AIReal>(.7);
            }
            Tick();
            Further(s, 100)->opacity = .5;
            Tick();
            const size_t was = edits;
            Tick();
            Tick();
            Check(edits == was, "what a pass of the timer changed is no edit for the next");
        }
        // The first edit of a group just made, whose stroke is taken off by hand.
        {
            start();
            Story s = Flowing(1, 0, 60, {10, 100});
            Tick();
            Tick();
            Item* g = s.frames[0]->parent;
            g->style = Copy(g->style);
            auto& own = g->style->fields;
            own.erase(std::remove_if(own.begin(), own.end(), [](const Field* k) { return !k->isFill; }), own.end());
            Edited(g);
            Tick();
            Check(Released(art, dict, Handle(g)) && ReadRouteRecord(art, dict, Handle(g)) == kRouteNone, "the timer sees that, and leaves the group alone from then on");
        }
        // Text taken out of its group: ungrouped, moved out, copied, or made a clipping mask. What the group drew stays behind.
        for (bool pressed : {false, true})
            for (int kind = 0; kind < 5; ++kind) {   // a threaded text ungrouped; its frame moved out; two texts joined and ungrouped; one of them moved out; one made a mask
                if (kind > 1 && route != 2) continue;
                start();
                std::vector<Story> s{Flowing(1, 0, 60, kind < 2 ? std::vector<int>{10, 100} : std::vector<int>{100})};
                if (kind > 1) s.push_back(Flowing(2, 30, 60, {100}));
                Tick();
                Press(s);
                Tick();
                Item *f = s[0].frames.back(), *g = f->parent;
                Check(g != page && Together(s[0], s.back()), "the frames are in one group");
                if (kind == 0 || kind == 2) TakeApart(g);
                else if (kind < 4) art.ReorderArt(Handle(f), kPlaceAbove, Handle(g));
                else { art.ReorderArt(Handle(f), kPlaceInsideOnBottom, Handle(Put(page, Group(false)))); f->attributes |= kArtIsClipMask; }
                for (int again = 0; again < 2; ++again) {
                    if (pressed) Press(s); else Tick();
                    std::string all;
                    for (const Story& each : s) all += Painted(each) + ' ';
                    if (all.find_first_not_of("1 ") != std::string::npos) std::cerr << all << "in " << Tree() << ", kind " << kind << ", switches " << route << '\n';
                    Check(all.find_first_not_of("1 ") == std::string::npos, "text taken out of its group has its stroke");
                }
            }
        // A frame of a group copied and pasted: a story of its own, with what the plugin keeps with the frame.
        for (bool pressed : {false, true}) {
            start();
            Story s = Flowing(1, 0, 20, {10, 10});
            Tick();
            Item* copy = new Item(*s.frames[0]);
            copy->dict = new Dict(*s.frames[0]->dict);
            copy->story = 2;
            copy->room = 100;
            copy->words = new Words{Letters(Extent(s.frames[0])), {copy}};
            copy->parent = page;
            page->children.insert(page->children.begin(), copy);
            const Story pasted{{copy}};
            is(pasted, "0", "2 [1 1]", "a frame copied out of a group shows its fill only");
            Tick();
            if (pressed) Press({pasted}); else { Edited(copy); Tick(); }
            is(pasted, "1", "2 [1 1]", "until the button corrects it, or the timer once it is edited");
        }
        // The group's stroke taken off by hand, and then the group: its text stays without one.
        {
            start();
            Story s = Flowing(1, 0, 60, {10, 100});
            Tick();
            Tick();
            Item* g = s.frames[0]->parent;
            g->style = Copy(g->style);
            auto& own = g->style->fields;
            own.erase(std::remove_if(own.begin(), own.end(), [](const Field* k) { return !k->isFill; }), own.end());
            Edited(g);
            Tick();
            TakeApart(g);
            Tick();
            is(s, "0 0", "1 1", "a group's stroke taken off by hand does not come back");
        }
        // Text without its stroke flows back into a frame whose letters kept theirs, and what had a route is gone.
        for (bool pressed : {false, true}) {
            start();
            Story s = Flowing(1, 0, 60, {20, 20});
            s.frames[0]->opacity = .5;
            Tick();
            is(s, "1 1", "1 1", "a text in two frames that no group can take is corrected frame by frame");
            Check(Letters(Extent(s.frames[0]))[0].stroke && !Letters(Extent(s.frames[1]))[0].stroke, "in one of them on its letters");
            Deleted(s, s.frames[1]);
            if (pressed) Press({s}); else Tick();
            const auto letters = Letters(Extent(s.frames[0]));
            Check(letters.size() == 60 && std::all_of(letters.begin(), letters.end(), [](const Letter& l) { return l.stroke && !l.fillFirst; }), "all of it has its stroke again, behind its fill");
        }
        // 5: a story whose later part has no stroke by choice.
        for (int kind = 0; kind < 3; ++kind) {   // set to None; never stroked; and that while the rest has just the stroke it would have
            const auto bare = [&](Story& s, int from) {
                Letter black;
                NeverStroked(black);
                for (size_t i = 0; i < s.frames[0]->words->text.size(); ++i) {
                    Letter& l = s.frames[0]->words->text[i];
                    if (i < static_cast<size_t>(from)) { if (kind == 2) l.line = black.line; }
                    else if (kind == 0) NoStroke(l); else NeverStroked(l);
                }
            };
            start();
            Story s = Flowing(1, 0, 60, {20, 20});
            bare(s, 20);
            Tick();
            // Without the limits of live text, one fill above all frames does it, and a group can take them.
            const std::string apart = route == 3 ? "" : "1 1", more = route == 3 ? "" : "1 1 1";
            is(s, "1 0", apart.c_str(), "of a story whose second frame has no stroke, the first is corrected by itself");
            Further(s, 100);
            same(s, "1 0 0", more.c_str(), "a further frame leaves the rest without one");
            Resize(s.frames[0], 10);   // the last ten letters with a stroke go to the second frame
            Tick();
            is(s, "1 01 0", more.c_str(), "letters that flow into the second frame bring their stroke");
            const auto letters = Letters(Extent(s.frames[1]));
            Check(letters.size() == 20 && letters[0].stroke && letters[9].stroke && !letters[10].stroke && !letters[19].stroke, "and only they have one");
            Resize(s.frames[0], 20);
            Tick();
            is(s, "1 0 0", more.c_str(), "and give it up when they flow back");
            start();
            s = Flowing(1, 0, 60, {10});
            bare(s, 20);
            Tick();
            Further(s, 100);
            Tick();
            is(s, "1 01", apart.c_str(), "a text whose overset part is only half stroked keeps both halves as they are");
        }
        // 6: a stroke taken off by hand in the new frame after its correction.
        for (int kind = 0; kind < 3; ++kind) {   // a frame with a route of its own; one whose letters keep their strokes; one word there
            start();
            Story s = Flowing(1, 0, 60, {10, 10});
            Tick();
            Item* f = Further(s, 100);
            if (kind == 0) s.frames[0]->parent->opacity = .5; else f->opacity = .5;
            Tick();
            is(s, "1 1 1", "1 [1 1]", "a new frame is corrected by itself");
            const Span in = Extent(f);
            // 0: the stroke is the frame's own, and its characters stay as the route left them.
            if (kind) for (int i = in.from; i < (kind == 2 ? in.from + 5 : in.to); ++i) NoStroke(f->words->text[static_cast<size_t>(i)]);
            else { auto& own = f->style->fields; own.erase(std::remove_if(own.begin(), own.end(), [](const Field* k) { return !k->isFill; }), own.end()); }
            Edited(f);
            Tick();
            same(s, kind == 2 ? "1 1 01" : "1 1 0", "1 [1 1]", "its stroke taken off by hand stays off");
            Further(s, 100);
            f->room = 20;
            Edited(f);
            Tick();
            // Letters set to None stay without a stroke in the next frame. Those of a frame that lost its own cannot be told there
            // from what flowed out of the group.
            is(s, kind == 0 ? "1 1 0 1" : kind == 1 ? "1 1 0 0" : "1 1 01 1", "1 1 [1 1]", "and the next frame shows what its letters say");
        }
        // 7: text that flows back, because a frame grows or the new frame is deleted, and out again.
        for (bool joins : {false, true})
            for (int count : {1, 2}) {
                start();
                Story s = Flowing(1, 0, 60, count == 1 ? std::vector<int>{10} : std::vector<int>{10, 10});
                Tick();
                Item *f = Further(s, 100), *last = s.frames[static_cast<size_t>(count) - 1];
                if (!joins) f->opacity = .5;
                Tick();
                const std::string all = count == 1 ? "1 1" : "1 1 1", tree = Tree();
                is(s, all.c_str(), joins ? (count == 1 ? "[1 1]" : "[1 1 1]") : (count == 1 ? "1 1" : "1 [1 1]"), "a further frame has its stroke");
                for (int room : {30, 5, 25, 15}) {
                    Resize(last, room);
                    Tick();
                    is(s, all.c_str(), tree.c_str(), "however much text flows between the frames");
                }
                Deleted(s, f);
                Tick();
                is(s, count == 1 ? "1" : "1 1", !joins && count == 1 ? "1" : count == 1 ? "[1]" : "[1 1]", "text of a deleted frame has one stroke, not two");
                Resize(last, 100);
                Tick();
                is(s, count == 1 ? "1" : "1 1", !joins && count == 1 ? "1" : count == 1 ? "[1]" : "[1 1]", "also once it shows");
                Resize(last, 10);
                Further(s, 100);
                Tick();
                is(s, all.c_str(), count == 1 ? "[1 1]" : "[1 1 1]", "and in a frame threaded on again");
            }
        // 8: routes that leave the characters their strokes. The story has two stroke colors, and one fill or two.
        for (bool fills : {false, true})
            for (bool pressed : {false, true}) {
                start();
                Story s = Flowing(1, 0, 60, {10, 10});
                auto& letters = s.frames[0]->words->text;
                for (size_t i = 0; i < letters.size(); ++i) {
                    if (i / 5 % 2) letters[i].line.color.c.g.gray = static_cast<AIReal>(.8);
                    if (fills && i / 5 % 2) letters[i].fill.color.c.g.gray = static_cast<AIReal>(.6);
                }
                Tick();
                is(s, "1 1", "", "a story of two stroke colors keeps them on its characters");
                Further(s, 100);
                if (pressed) Press({s}); else Tick();
                same(s, "1 1 1", "", "and so they are in a further frame");
                for (Item* f : s.frames) Check(f->parent != page ? FillAboveCharacters(suites, Handle(f->parent)) : !Letters(Extent(f))[0].fillFirst || FillAboveCharacters(suites, Handle(f)),
                                               "which is corrected as the others are");
            }
        // 9: strokes from the Appearance panel, which no text takes along.
        for (bool panel : {false, true}) {
            start();
            sw.appearanceStrokes = panel;
            Tick();
            Story s = Flowing(1, 0, 60, {10, 10});
            for (Letter& l : s.frames[0]->words->text) { l.stroke = false; l.line = StrokeField(1, 10)->stroke; }
            for (Item* f : s.frames) { f->style->fields = {StrokeField(7, 4)}; f->style->contents = 1; }
            Tick();
            is(s, "1 1", panel ? "[1 1]" : "1 1", "strokes from the Appearance panel are corrected if the switch for them is on");
            Further(s, 100);
            Tick();
            same(s, "1 1 0", panel ? "1 [1 1]" : "1 1 1", "a further frame has none, and gets none");
            sw.appearanceStrokes = was.appearanceStrokes;
        }
        // 10: a document of version 1.2.0, or of a build before this one, in which the text of a further frame has already
        // lost its stroke, found so when the document opens (with or without the switch for that) or by the button.
        for (bool pressedThere : {false, true})
            for (int how = 0; how < 4; ++how) {
                // The button of 1.2.0 took the group apart, corrected its frames one by one, and marked the further one.
                sw.textStory = !pressedThere;
                start();
                Story s = Flowing(1, 0, 60, {10, 10});
                Tick();
                sw.textStory = true;
                Item* f = Further(s, 100);
                if (pressedThere) Mark(art, dict, Handle(f), FixRecord{});
                is(s, "1 1 0", pressedThere ? "1 1 1" : "1 [1 1]", "text without its stroke in an earlier version's document");
                const std::vector<Item*> saved = page->children;
                page = Group(true);
                for (Item* i : saved) Put(page, i);
                if (how == 0) SwitchChanged(true);
                else {
                    Tick();
                    is(s, "1 1 0", pressedThere ? "1 1 1" : "1 [1 1]", "opening it changes nothing without the switch for that");
                    if (how == 1) Press({s});
                    if (how == 2) { Edited(s.frames[2]); Tick(); }
                    if (how == 3) { sw.closeHoles = !sw.closeHoles; Tick(); }
                }
                same(s, "1 1 1", "[1 1 1]", "it gets the stroke back");
                sw.closeHoles = route == 1;
            }
        // 12: every switch off and on again.
        for (bool half : {false, true})
            for (bool ai_settings::Settings::* key : {&ai_settings::Settings::enabled, &ai_settings::Settings::textBehind, &ai_settings::Settings::textStory, &ai_settings::Settings::textStories,
                     &ai_settings::Settings::appearanceStrokes, &ai_settings::Settings::textMiter, &ai_settings::Settings::glyphTips, &ai_settings::Settings::flatTips,
                     &ai_settings::Settings::closeHoles, &ai_settings::Settings::followEdits, &ai_settings::Settings::openDocuments}) {
                start();
                Story s = Flowing(1, 0, 60, {10, 10});
                Tick();
                Item* f = Further(s, 100);
                if (half) f->opacity = .5;
                Tick();
                for (int turn = 0; turn < 4; ++turn) {
                    sw.*key = !(sw.*key);
                    Tick();
                    is(s, "1 1 1", "", "a switch off and on again leaves every letter one stroke");
                    const auto all = s.frames[0]->words->text;
                    if (key == &ai_settings::Settings::enabled || key == &ai_settings::Settings::followEdits) continue;   // off, edits are not followed
                    Tick();   // the timer runs on between the switch and the first edit after it, which is followed like any other
                    for (int room : {5, 20}) {
                        Resize(s.frames[1], room);
                        Tick();
                        is(s, "1 1 1", "", "also when text flows right after that");
                    }
                    if (!sw.textBehind) Check(std::all_of(all.begin(), all.end(), [](const Letter& l) { return l.stroke && l.fillFirst; }), "and Strokes behind off puts them all back on the characters");
                }
            }
        // 13: letters without a stroke that have flowed into a frame under a stroke route get none of their own when the route is taken off,
        // and no other letter of the story takes one from them.
        for (int how = 0; how < 3; ++how)       // Strokes behind off; the frame made a clipping mask; the last frame deleted, so that the others are grouped anew
            for (int kind = 0; kind < 3; ++kind) {   // set to None; never stroked; and that while the rest has the stroke's color, but another weight
                start();
                Story s = Flowing(1, 0, 60, how == 2 ? std::vector<int>{10, 15, 25} : std::vector<int>{20, 100});
                auto& letters = s.frames[0]->words->text;
                const size_t stroked = how == 2 ? 30 : 20;
                for (size_t i = 0; i < 60; ++i) {
                    if (i < stroked) { if (kind == 2) { NeverStroked(letters[i]); letters[i].stroke = true; letters[i].line.width = 7; } }
                    else if (kind) NeverStroked(letters[i]); else NoStroke(letters[i]);
                }
                if (how == 2) s.frames[0]->opacity = .5;
                Tick();
                Tick();
                if (how < 2) { Resize(s.frames[0], 25); Tick(); }   // five letters without a stroke come into the first frame
                if (how == 0) sw.textBehind = false;
                if (how == 1) { art.ReorderArt(Handle(s.frames[0]), kPlaceInsideOnBottom, Handle(Put(page, Group(false)))); s.frames[0]->attributes |= kArtIsClipMask; Edited(s.frames[0]); }
                if (how == 2) Deleted(s, s.frames[2]);
                Tick();
                Tick();
                Edited(s.frames[1]);
                Tick();
                Tick();
                int lost = 0, got = 0;
                for (size_t i = 0; i < 60; ++i) (i < stroked ? lost : got) += letters[i].stroke != (i < stroked);
                if (how == 2) lost = 0;   // under a route, or not: which one is for the route to say
                if (lost || got) std::cerr << lost << " lost, " << got << " got one, way " << how << ", kind " << kind << ", switches " << route << '\n';
                Check(!lost && !got, "a route taken off gives a stroke back only to the letters that had it");
                sw.textBehind = true;
            }
        {   // But letters that came from a frame with a stroke of another color get theirs back.
            start();
            Story s = Flowing(1, 0, 60, {5, 15, 40});
            auto& letters = s.frames[0]->words->text;
            for (size_t i = 0; i < 60; ++i) {
                if (i >= 5) letters[i].line.color.c.g.gray = static_cast<AIReal>(.8);
                if (i % 3) letters[i].fill.color.c.g.gray = static_cast<AIReal>(.7);
            }
            Tick();
            Tick();
            Check(!letters[5].stroke, "each frame under a stroke of its own");
            is(s, "1 1 1", "", "a story of two stroke colors, one in the first frame");
            Resize(s.frames[0], 10);
            Tick();
            Tick();
            is(s, "1 1 1", "", "and letters of the other color that flow into it");
        }
        // 14: the stroke of a group that counts as changed by hand already, taken off or recolored, and then the group.
        for (bool recolored : {false, true}) {
            start();
            Story s = Flowing(1, 0, 60, {10, 100});
            Tick();
            Tick();
            Item* g = s.frames[0]->parent;
            StrokeByHand(g, [](AIStrokeStyle& k) { k.miterLimit = 9; });
            Tick();
            Check(Released(art, dict, Handle(g)) && FirstStroke(g), "a group whose miter limit was set by hand is left alone");
            if (recolored) StrokeByHand(g, [](AIStrokeStyle& k) { k.color.c.g.gray = static_cast<AIReal>(.1); }); else StrokeOffByHand(g);
            Tick();
            TakeApart(g);
            Tick();
            same(s, "0 0", "1 1", "its stroke, changed or taken off after that, does not come back either");
        }
        // And what the plugin drew beneath it: the fills of the glyph tips, and Close holes'. They cover the whole outline, so left as
        // they were, they show the old stroke in full.
        for (int what = 0; what < 3; ++what)        // one frame; the group of two; a threaded frame that no group can take
            for (int limit = 0; limit < 3; ++limit)   // 1: counted as changed by hand already, for its miter limit; 2: that changed with it
                for (int how = 0; how < 4; ++how) {   // taken off; recolored; made thinner, twice; dashed
                    start();
                    const bool whole = what == 1;
                    Story s = Flowing(1, 0, 60, what ? std::vector<int>{10, 100} : std::vector<int>{100});
                    if (what == 2) s.frames[1]->opacity = .5;
                    Tick();
                    Tick();
                    Item* i = whole ? s.frames[0]->parent : s.frames[0];
                    Check(Tips(i).size() == (route == 3 ? 0u : 2u) && Holes(i) == (route == 1 ? 1 : 0), "a corrected text has its fills beneath its stroke");
                    if (limit) StrokeByHand(i, [](AIStrokeStyle& k) { k.miterLimit = 9; });
                    if (limit == 1) Tick();
                    const auto fits = [&](size_t tips, int holes) {
                        const Field* k = i->style ? FirstStroke(i) : nullptr;
                        const auto ours = i->style ? Tips(i) : std::vector<Field*>{};
                        bool all = ours.size() == tips && (i->style ? Holes(i) : 0) == holes;
                        for (const Field* f : ours) all = all && k && f->fill.color.c.g.gray == k->stroke.color.c.g.gray && Near(Param(f, "ofst")->real, k->stroke.width / 2);
                        for (const Field* f : i->style ? i->style->fields : std::vector<Field*>{})
                            if (const Value* reach = Param(f, kCloseHolesReach)) all = all && k && f->fill.color.c.g.gray == k->stroke.color.c.g.gray && Near(reach->real, k->stroke.width / 2);
                        return all;
                    };
                    if (how == 0) StrokeOffByHand(i);
                    if (how == 1) StrokeByHand(i, [](AIStrokeStyle& k) { k.color.c.g.gray = static_cast<AIReal>(.1); });
                    if (how == 2) StrokeByHand(i, [](AIStrokeStyle& k) { k.width = 5; });
                    if (how == 3) StrokeByHand(i, [](AIStrokeStyle& k) { k.dash.length = 1; k.dash.array[0] = 3; });
                    const size_t tips = route == 3 || how == 0 || how == 3 ? 0 : 2;
                    const int holes = route == 1 && how ? 1 : 0;
                    Tick();
                    Check(fits(tips, holes), "a stroke changed or taken off by hand leaves none of the old one beneath it");
                    if (how == 2) { StrokeByHand(i, [](AIStrokeStyle& k) { k.width = 2; }); Tick(); Check(fits(tips, holes), "also when it is changed again"); }
                    const size_t rest = edits;
                    Tick();
                    Tick();
                    Check(edits == rest, "and the timer comes to rest");
                    Press({s});
                    Tick();
                    Check(fits(tips, holes), "nor does Correct Selection bring it back");
                    is(s, how ? (what ? "1 1" : "1") : (whole ? "0 0" : what ? "0 1" : "0"), whole ? "[1 1]" : what ? "1 1" : "1", "with the stroke as it was left");
                }
        // A second stroke beneath the letters. The fills lie above both, so they are the upper one's: a wider one's hid the other.
        for (bool whole : {false, true})
            for (double width : {14, 3})
                for (bool above : {false, true})        // beneath the plugin's stroke, or between it and the letters
                    for (bool limit : {false, true}) {  // counted as changed by hand already
                        start();
                        Story s = Flowing(1, 0, 60, whole ? std::vector<int>{10, 100} : std::vector<int>{100});
                        Tick();
                        Tick();
                        Item* i = whole ? s.frames[0]->parent : s.frames[0];
                        const auto fits = [&](const char* what) {
                            const Field* k = FirstStroke(i);
                            const auto ours = Tips(i);
                            bool all = k && ours.size() == (route == 3 ? 0u : 2u) && Holes(i) == (route == 1 ? 1 : 0);
                            for (const Field* f : ours) all = all && f->fill.color.c.g.gray == k->stroke.color.c.g.gray && Near(Param(f, "ofst")->real, k->stroke.width / 2);
                            Check(all, what);
                        };
                        if (limit) { StrokeByHand(i, [](AIStrokeStyle& k) { k.miterLimit = 9; }); Tick(); }
                        i->style = Copy(i->style);
                        Field* second = StrokeField(width, 4);
                        second->stroke.color.c.g.gray = static_cast<AIReal>(.8);
                        i->style->fields.insert(above ? i->style->fields.begin() + i->style->contents : i->style->fields.end(), second);
                        Edited(i);
                        Tick();
                        fits("the fills beneath the letters cover no stroke but the upper one");
                        StrokeByHand(i, [&](AIStrokeStyle& k) { if (k.color.c.g.gray == second->stroke.color.c.g.gray) k.color.c.g.gray = 1; else k.color.c.g.gray = static_cast<AIReal>(.1); });
                        Tick();
                        fits("also when both are recolored");
                        i->style = Copy(i->style);
                        i->style->fields.erase(std::find_if(i->style->fields.begin(), i->style->fields.end(), [](const Field* f) { return !f->isFill; }));
                        Edited(i);
                        Tick();
                        fits("and go to the other one when that is taken off");
                        const size_t rest = edits;
                        Tick();
                        Tick();
                        Check(edits == rest, "and the timer comes to rest");
                        Press({s});
                        Tick();
                        fits("also with Correct Selection");
                    }
        {   // The same, when the text has both before it is corrected.
            start();
            Story s = Flowing(1, 0, 60, {100});
            Item* i = s.frames[0];
            Field* second = StrokeField(14, 4);
            second->stroke.color.c.g.gray = static_cast<AIReal>(.8);
            i->style->fields.push_back(second);
            Field* thin = StrokeField(3, 4);
            i->style->fields.insert(i->style->fields.begin(), thin);
            Tick();
            Tick();
            for (const Field* f : Tips(i)) Check(Near(Param(f, "ofst")->real, 1.5), "text with several strokes from the start keeps them all in sight");
            Check(Tips(i).size() == (route == 3 ? 0u : 2u), "with the fills of the upper one");
        }
        // Fills on text that is left alone stay of the kind and the miter limit they are, whatever the switches say since.
        for (bool whole : {false, true})
            for (bool flat : {false, true}) {
                start();
                Story s = Flowing(1, 0, 60, whole ? std::vector<int>{10, 100} : std::vector<int>{100});
                Tick();
                Tick();
                Item* i = whole ? s.frames[0]->parent : s.frames[0];
                StrokeByHand(i, [](AIStrokeStyle& k) { k.miterLimit = 9; });
                Tick();
                const auto kinds = [&] { std::string o; for (const Field* f : Tips(i)) o += std::to_string(Param(f, kTipFillKey)->integer) + " to " + std::to_string(std::lround(Param(f, "mlim")->real)) + ", "; return o; };
                const std::string had = kinds();
                Check(had == (route == 3 ? "" : "1 to 2, 2 to 4, "), "a text left alone keeps the fills it has");
                (flat ? sw.flatTips : sw.glyphTips) = flat;
                Tick();
                Edited(i);
                Tick();
                Check(kinds() == had, "also when a switch for them is changed");
                StrokeByHand(i, [](AIStrokeStyle& k) { k.width = 5; });
                Tick();
                Check(kinds() == had && TipsReach(i, route == 3 ? 0 : 2, 2.5), "and when they follow the stroke after that");
                sw.glyphTips = was.glyphTips;
                sw.flatTips = was.flatTips;
            }
        // 15: a stroke that a character or paragraph style gives, which is not set on the characters themselves.
        for (int how = 0; how < 4; ++how) {   // a frame threaded on, or the group ungrouped; and the switch off and on again
            start();
            Story s = Flowing(1, 0, 60, how % 2 ? std::vector<int>{10, 100} : std::vector<int>{10});
            for (Letter& l : s.frames[0]->words->text) l.styled = true;
            Tick();
            Tick();
            if (how % 2) TakeApart(s.frames[0]->parent); else Further(s, 100);
            Tick();
            same(s, "1 1", "[1 1]", "comes back like any other");
            if (how < 2) continue;
            sw.textBehind = false;
            Tick();
            Check(std::all_of(s.frames[0]->words->text.begin(), s.frames[0]->words->text.end(), [](const Letter& l) { return l.stroke; }), "and goes back to the letters when its switch is turned off");
            sw.textBehind = true;
        }
        for (bool whole : {false, true}) {   // the fills keep their miter limit, which is the text's own without Trim glyph tips
            sw.glyphTips = false;
            start();
            Story s = Flowing(1, 0, 60, whole ? std::vector<int>{10, 100} : std::vector<int>{100});
            Tick();
            Tick();
            Item* i = whole ? s.frames[0]->parent : s.frames[0];
            StrokeByHand(i, [](AIStrokeStyle& k) { k.miterLimit = 9; k.width = 5; });
            Tick();
            const auto tips = Tips(i);
            Check(tips.size() == (route == 3 ? 0u : 1u) && (tips.empty() || (Near(Param(tips[0], "mlim")->real, 4) && Near(Param(tips[0], "ofst")->real, 2.5))), "a fill that follows its stroke keeps its miter limit");
            sw.glyphTips = true;
        }
        // 16: a text whose miter limit was set by hand, made a clipping mask afterward; with another stroke in its appearance, too.
        for (bool more : {false, true}) {
            start();
            Story s = Flowing(1, 0, 60, {100});
            Tick();
            Tick();
            StrokeByHand(s.frames[0], [](AIStrokeStyle& k) { k.miterLimit = 9; });
            Tick();
            Check(Released(art, dict, Handle(s.frames[0])) == sw.textMiter, "a text whose miter limit was set by hand is left alone");
            if (more) { s.frames[0]->style = Copy(s.frames[0]->style); s.frames[0]->style->fields.push_back(StrokeField(3, 4)); }
            art.ReorderArt(Handle(s.frames[0]), kPlaceInsideOnBottom, Handle(Put(page, Group(false))));
            s.frames[0]->attributes |= kArtIsClipMask;
            Edited(s.frames[0]);
            Tick();
            const Item* f = s.frames[0];
            Check(Letters(Extent(s.frames[0]))[0].stroke && (more || Painted(f) == "1") && Released(art, dict, Handle(s.frames[0])) == sw.textMiter, "but as a mask it has its stroke where it shows");
            Check(!f->style || (Tips(f).empty() && !Holes(f)), "and nothing of the plugin's where it does not");
        }
        // And as Illustrator makes one (Object > Clipping Mask > Make): it takes the fill and the stroke off the characters itself.
        {
            start();
            Story s = Flowing(1, 0, 60, {100});
            Tick();
            Tick();
            for (Letter& l : s.frames[0]->words->text) { NeverStroked(l); l.line.miterLimit = 10; }
            art.ReorderArt(Handle(s.frames[0]), kPlaceInsideOnBottom, Handle(Put(page, Group(false))));
            s.frames[0]->attributes |= kArtIsClipMask;
            Edited(s.frames[0]);
            Tick();
            is(s, "0", "[1]", "a text made a mask is left without a stroke, and gets no other one");
            const Item* f = s.frames[0];
            Check((!f->style || (Tips(f).empty() && !Holes(f))) && !Released(art, dict, Handle(s.frames[0])), "nor keeps the fills of its glyph tips, which would show as letters in the stroke's color");
            for (Letter& l : s.frames[0]->words->text) { l.stroke = true; l.line.width = 7; }
            Edited(s.frames[0]);
            for (bool pressed : {false, true}) {
                if (pressed) Press({s}); else Tick();
                Check(Letters(Extent(s.frames[0]))[0].stroke && Painted(s) == "1", "one that it is given then stays on its characters");
            }
        }
        // 17: the text of a frame that no group can take flows back when it is deleted, with miter limits that no other frame had.
        for (int why = 0; why < 2; ++why) {
            start();
            Story s = Flowing(1, 0, 60, {15});
            Tick();
            Tick();
            Item* f = Further(s, 100);
            if (why) f->style->post.push_back(new Effect{"Adobe Drop Shadow", new Dict}); else f->opacity = .5;
            Tick();
            Tick();
            Deleted(s, f);
            Tick();
            Tick();
            Check(Painted(s) == "1" && !Released(art, dict, Handle(s.frames[0])), "which are not taken for limits set by hand");
        }
        // How many letters have a stroke of their own, or show one, though they should not, and how many that should show none.
        const auto wrong = [](const Story& s, size_t from) {
            int lost = 0, got = 0;
            for (const Item* f : s.frames) {
                const Span in = Extent(const_cast<Item*>(f));
                int under = 0;
                for (const Item* i : {f, static_cast<const Item*>(f->parent)})
                    if (i->style) for (const Field* k : i->style->fields) under += !k->isFill && k->stroke.color.kind != kNoneColor;
                for (int i = in.from; i < in.to; ++i) {
                    const bool own = f->words->text[static_cast<size_t>(i)].stroke;
                    if (static_cast<size_t>(i) >= from) got += own; else lost += own + under != 1;
                }
            }
            return std::to_string(lost) + " " + std::to_string(got);
        };
        const auto none = [&](const Story& s, size_t from, const char* what) {
            const std::string found = wrong(s, from);
            if (found != "0 0") std::cerr << found << " lost and got, " << Painted(s) << " in " << Tree() << ", switches " << route << '\n';
            Check(found == "0 0", what);
        };
        const auto masked = [](Item* f) { art.ReorderArt(Handle(f), kPlaceInsideOnBottom, Handle(Put(page, Group(false)))); f->attributes |= kArtIsClipMask; Edited(f); };
        const auto defaults = [](Letter& l) { NeverStroked(l); l.stroke = true; };
        // 18: the corrected frame ends up with nothing but text without a stroke, and then its correction goes.
        for (int how = 0; how < 2; ++how)           // Strokes behind off and on; the frame made a clipping mask
            for (int kind = 0; kind < 3; ++kind) {   // set to None by a script; never stroked; never stroked beside the default stroke
                start();
                Story s = Flowing(1, 0, 60, {10, 20, 100});
                auto& letters = s.frames[0]->words->text;
                for (size_t i = 0; i < 60; ++i) if (i >= 10) { if (kind) NeverStroked(letters[i]); else NoStroke(letters[i]); } else if (kind == 2) defaults(letters[i]);
                Tick();
                Tick();
                none(s, 10, "a stroked heading over text without a stroke");
                letters.erase(letters.begin(), letters.begin() + 10);
                for (Item* f : s.frames) Edited(f);
                Tick();
                if (how) masked(s.frames[0]);
                else { sw.textBehind = false; Tick(); Tick(); sw.textBehind = true; }
                Tick();
                Edited(s.frames[1]);
                Tick();
                Press({s});
                Tick();
                none(s, 0, "the heading cut, no letter of the rest gets a stroke, whatever becomes of the correction");
            }
        // 19: the default stroke, black and 1 pt, which leaves nothing on its characters but the weight they are given.
        for (bool bare : {false, true})              // beside text that never had one
            for (int how = 0; how < 4; ++how) {      // a frame threaded on; the group ungrouped, or the frame moved into the other text; a mask; the switch
                start();
                Story s = Flowing(1, 0, 60, {20, 100});
                auto& letters = s.frames[0]->words->text;
                const size_t from = bare ? 20 : 60;
                for (size_t i = 0; i < 60; ++i) if (i < from) defaults(letters[i]); else NeverStroked(letters[i]);
                Tick();
                Tick();
                none(s, from, "text with the default stroke is corrected");
                if (route == 0) Check(!letters[0].stroke && Near(letters[0].line.width, 1.01) && FirstStroke(bare ? s.frames[0] : s.frames[0]->parent)->stroke.width == 1,
                                      "its characters keep a weight of 1.01 pt, and the stroke is still 1 pt wide");
                Resize(s.frames[0], bare ? 10 : 25);
                Tick();
                if (how == 0) { Resize(s.frames[1], 20); Further(s, 100); }
                if (how == 1 && s.frames[0]->parent != page) TakeApart(s.frames[0]->parent);
                if (how == 2) masked(s.frames[0]);
                if (how == 3) sw.textBehind = false;
                Tick();
                Tick();
                none(s, from, "wherever it flows, it has its stroke, and the other text none");
                Resize(s.frames[0], 30);
                Tick();
                none(s, from, "also when that text flows to it");
                sw.textBehind = !sw.textBehind;
                Tick();
                Tick();
                none(s, from, "and when the correction is taken off or made again");
                if (!sw.textBehind) for (size_t i = 0; i < from; ++i) Check(letters[i].stroke && letters[i].line.width == 1, "with the weight it had");
                sw.textBehind = true;
            }
        // 20: the same corrected by an earlier version, which left no weight on the characters: the frames that it covers get all back.
        {
            start();
            Story s = Flowing(1, 0, 60, {20, 100});
            for (Letter& l : s.frames[0]->words->text) defaults(l);
            Tick();
            for (Letter& l : s.frames[0]->words->text) l.line.width = 1;
            for (Item* i : {s.frames[0], s.frames[0]->parent}) if (i->dict) i->dict->v.erase(kOffWeighed);
            NoStroke(s.frames[0]->words->text[59]);
            sw.textBehind = false;
            Tick();
            none(s, 59, "the default stroke that an earlier version switched off is given back with its correction, but not to None");
            sw.textBehind = true;
        }
        {   // And stroked again by hand, in another color: the route takes that stroke at 1 pt, not at the weight it had while it was off.
            start();
            Story s = Flowing(1, 0, 60, {100});
            for (Letter& l : s.frames[0]->words->text) defaults(l);
            Tick();
            for (Letter& l : s.frames[0]->words->text) { l.stroke = true; l.line.color.c.rgb.red = 1; }
            Edited(s.frames[0]);
            Tick();
            is(s, "1", "1", "a corrected text stroked again has the new stroke once");
            Check(FirstStroke(s.frames[0])->stroke.color.c.rgb.red == 1 && FirstStroke(s.frames[0])->stroke.width == 1, "and that is 1 pt wide");
            Check(!Released(art, dict, Handle(s.frames[0])), "which is not taken for a change of what the plugin drew, with Close holes on either");
            if (route == 1) Check(Holes(s.frames[0]) == 1 && s.frames[0]->style->fields.back()->isFill, "whose fill stays beneath the new stroke");
            sw.textBehind = false;
            Tick();
            Check(s.frames[0]->words->text[59].stroke && s.frames[0]->words->text[59].line.width == 1, "also back on its characters");
            sw.textBehind = true;
        }
        // 21: strokes that styles give. One of another color and the same weight is left as it was, and the timer comes to rest;
        // None in a panel beside a style's stroke stays None; the default stroke from a style is told from none.
        // Nor is the style's stroke with a weight of 1 pt set on the text itself taken for None in a panel, which reads alike.
        for (int kind = 0; kind < 4; ++kind) {
            start();
            Story s = Flowing(1, 0, 60, kind == 1 ? std::vector<int>{20, 10} : std::vector<int>{20});
            auto& letters = s.frames[0]->words->text;
            for (size_t i = 0; i < 60; ++i) {
                if (kind == 2) defaults(letters[i]);
                letters[i].styled = true;
                if (kind == 3) { letters[i].weighed = true; letters[i].line.width = 1; }
                if (kind == 0 && i >= 20) { letters[i].stroke = false; letters[i].line.color.c.g.gray = static_cast<AIReal>(.8); }
                if (kind == 1 && i >= 20) { letters[i].stroke = false; letters[i].weighed = true; letters[i].line.width = 1; }
            }
            Tick();
            Tick();
            Further(s, 100);
            Tick();
            none(s, kind >= 2 ? 60 : 20, "a style's stroke is given back when the story shows it, and only then");
            const size_t rest = edits;
            Tick();
            Tick();
            Check(edits == rest, "and the timer comes to rest");
            Edited(s.frames[1]);
            Tick();
            Tick();
            none(s, kind >= 2 ? 60 : 20, "also after another edit");
            if (kind != 1 && kind != 3) continue;
            Resize(s.frames[0], 30);
            Tick();
            sw.textBehind = false;
            Tick();
            Tick();
            Check(letters[0].stroke, "given back to the letters that had it");
            none(s, kind == 3 ? 60 : 20, "and when it has flowed into a frame whose correction is taken off");
            if (kind == 3) Check(std::all_of(letters.begin(), letters.end(), [](const Letter& l) { return l.line.width == 1 && l.weighed; }), "with the weight it had");
            sw.textBehind = true;
        }
        {   // The stroke that is no other's, tried in a frame whose strokes are painted before the fills: the order is as it was, too.
            start();
            Story s = Flowing(1, 0, 60, {20, 100});
            auto& letters = s.frames[0]->words->text;
            for (size_t i = 0; i < 60; ++i) {
                letters[i].styled = true;
                if (i >= 20) { letters[i].stroke = false; letters[i].line.color.c.g.gray = static_cast<AIReal>(.8); }
            }
            const RouteSuites rs{&basic, art, styles, parser, text, ranges, features, atePaint, dict};
            FixRecord rec;
            Mark(art, dict, Handle(s.frames[0]), rec);
            WriteRouteRecord(rs, Handle(s.frames[1]), kRouteFillFirst, "");
            const size_t edited = edits;
            Check(SettleFlow(rs, {Handle(s.frames[1])}).empty() && edits > edited && std::all_of(letters.begin() + 20, letters.end(), [](const Letter& l) { return !l.stroke && l.fillFirst; }),
                  "a style's stroke that was tried leaves the characters as they were");
        }
        // 22: a file holds the colors and weights of characters with five decimals (1 mm as 2.83465 pt, read in 30.8.3 and
        // 31.0.1), those of appearances in full. Dashes are taken to be held as weights are; nobody has read them.
        const auto saved = [](Story& s) {
            const auto five = [](auto& v) { v = static_cast<std::decay_t<decltype(v)>>(std::round(v * 1e5) / 1e5); };
            for (Letter& l : s.frames[0]->words->text) { five(l.line.color.c.g.gray); five(l.line.width); for (auto& d : l.line.dash.array) five(d); five(l.line.dash.offset); }
            const std::vector<Item*> all = page->children;
            page = Group(true);
            for (Item* i : all) Put(page, i);
            Tick();
        };
        const auto millimeters = [](Story& s, bool dashed) {
            for (Letter& l : s.frames[0]->words->text) { l.line.width = static_cast<AIReal>(72 / 25.4); if (dashed) { l.line.dash.length = 1; l.line.dash.array[0] = l.line.dash.offset = l.line.width; } }
        };
        for (bool dashed : {false, true}) {
            start();
            Story s = Flowing(1, 0, 60, {10, 20});
            millimeters(s, dashed);
            Tick();
            Tick();
            saved(s);
            Further(s, 100);
            Tick();
            is(s, "1 1 1", "[1 1 1]", "a stroke of 1 mm is the same after saving: a further frame joins the group");
            start();
            s = Flowing(1, 0, 60, {10, 100});
            millimeters(s, dashed);
            Tick();
            Tick();
            saved(s);
            for (int i = 5; i < 9; ++i) s.frames[0]->words->text[static_cast<size_t>(i)].stroke = true;
            Edited(s.frames[0]);
            Tick();
            is(s, "1 1", "[1 1]", "and letters that bring it into a corrected frame do not have it twice");
        }
        for (bool grouped : {false, true}) {
            start();
            Story s = Flowing(1, 0, 60, grouped ? std::vector<int>{10, 100} : std::vector<int>{10}, 30 / 255.);
            Tick();
            Tick();
            saved(s);
            if (grouped) TakeApart(s.frames[0]->parent); else Further(s, 100);
            Tick();
            same(s, "1 1", "[1 1]", "which is no other stroke");
        }
        // 23: runs that reach past the end of their frame.
        {
            longRuns = true;
            start();
            Story s = Flowing(1, 0, 60, {10, 20});
            Tick();
            Item* f = Further(s, 100);
            f->opacity = .5;
            Tick();
            same(s, "1 1 1", "1 [1 1]", "do not take the stroke of the next one");
            Resize(s.frames[1], 5);
            Tick();
            same(s, "1 1 1", "1 [1 1]", "or give it one");
            const RouteSuites rs{&basic, art, styles, parser, text, ranges, features, atePaint, dict};
            const Span in = Extent(s.frames[0]);
            bool within = false;
            const bool read = EachRun(rs, Handle(s.frames[0]), [&](TextRangeRef run, const AIPathStyle&, bool) { within = As<Span*>(run)->from == in.from && As<Span*>(run)->to == in.to; });
            Check(read && within, "and a run that is read ends with its frame");
            longRuns = false;
        }
        // 24: Illustrator refuses one change while a route is taken off, each in turn: the correction stays as it was.
        for (bool plain : {false, true})
            for (int* refuse : {&refuseChars, &refuseStyle})
                for (int change = 1, hit = 1; hit; ++change) {
                    start();
                    Story s = Flowing(1, 0, 60, {10, 100});
                    for (size_t i = 0; i < 60; ++i) { Letter& l = s.frames[0]->words->text[i]; if (plain) defaults(l); if (i % 3) l.fill.color.c.g.gray = static_cast<AIReal>(.7); }
                    Tick();
                    Tick();
                    Item* g = s.frames[0]->parent;
                    Check(g != page && FirstStroke(g), "a group with the stroke of its text");
                    const RouteSuites rs{&basic, art, styles, parser, text, ranges, features, atePaint, dict};
                    bool removed = false;
                    *refuse = change;
                    const ASErr e = Unroute(rs, Handle(g), removed);
                    hit = *refuse == 0;
                    *refuse = 0;
                    Check(!e == !hit && removed == !hit, "a refusal is an error");
                    is(s, "1 1", "[1 1]", "and leaves every letter one stroke");
                    if (hit) Check(!s.frames[0]->words->text[59].stroke && FirstStroke(g) && ReadRouteRecord(art, dict, Handle(g)) == kRouteStroke, "the group's, as before");
                    if (hit && plain) Check(Near(s.frames[0]->words->text[0].line.width, 1.01), "and the mark of the default stroke");
                }
        // Or while it is made: no letter is left without its stroke, or switched off without the mark of the default stroke.
        for (bool grouped : {false, true})
            for (int change = 1, hit = 1; hit; ++change) {
                start();
                Story s = Flowing(1, 0, 60, grouped ? std::vector<int>{10, 100} : std::vector<int>{100});
                auto& letters = s.frames[0]->words->text;
                for (size_t i = 0; i < 60; ++i) { defaults(letters[i]); if (i % 3) letters[i].fill.color.c.g.gray = static_cast<AIReal>(.7); }
                refuseChars = change;
                Tick();
                hit = refuseChars == 0;
                refuseChars = 0;
                for (bool again : {false, true}) {
                    if (again) { Edited(s.frames[0]); Tick(); Press({s}); Tick(); }
                    none(s, 60, "a refusal while a correction is made costs no letter its stroke");
                    Check(std::all_of(letters.begin(), letters.end(), [](const Letter& l) { return Near(l.line.width, l.stroke ? 1 : 1.01); }), "nor the default stroke its mark");
                }
            }
        // 25: the stroke of a text taken off by hand, and Strokes behind switched off before the timer saw that: it stays off.
        for (bool whole : {false, true}) {
            start();
            Story s = Flowing(1, 0, 60, whole ? std::vector<int>{10, 100} : std::vector<int>{10});
            Tick();
            Tick();
            StrokeOffByHand(whole ? s.frames[0]->parent : s.frames[0]);
            const RouteSuites rs{&basic, art, styles, parser, text, ranges, features, atePaint, dict};
            bool removed = false;
            Unroute(rs, Handle(whole ? s.frames[0]->parent : s.frames[0]), removed);
            Check(!removed && Flagged(rs, Handle(s.frames[0]), kHandStroke), "a stroke that is gone when its route is taken off counts as taken off by hand");
            is(s, whole ? "0 0" : "0", "", "and stays off");
        }
        sw = was;
    }
    // Documents opened, closed, reverted, and switched between. Each holds two threaded stories that overlap: as they are when
    // nothing corrected them, each in a group of its own once an edit was followed, in one group once the document was corrected
    // as it opened.
    {
        auto& sw = Switches();
        const ai_settings::Settings was = sw;
        std::vector<Story> s;
        const File two = [&] { s = {Flowing(1, 0, 30, {10, 100}), Flowing(2, 30, 30, {10, 100})}; };
        const File corrected = [&] { two(); Press(s); };
        const char *const plain = "2 2 1 1", *const apart = "[2 2] [1 1]", *const joined = "[2 2 1 1]";
        const auto is = [&](const char* tree, const char* what) {
            if (Tree() != tree) std::cerr << Tree() << ", not " << tree << '\n';
            Check(Tree() == tree, what);
        };
        // The timer runs on: nothing is changed, and no undo step is made.
        const auto untouched = [&](const char* tree, const char* what) {
            const size_t before = edits;
            const int steps = undoSteps;
            Pulse(3);
            is(tree, what);
            Check(edits == before && undoSteps == steps, what);
        };
        const auto edited = [&](const char* tree, const char* what) { Edited(s[0].frames[0]); Edited(s[1].frames[0]); Pulse(2); is(tree, what); };
        const auto begin = [&](bool openDocuments, bool withList = true, bool withNotifiers = true) {
            if (globals) Stop();
            sw = ai_settings::Settings{};
            sw.textStories = true;
            sw.openDocuments = openDocuments;
            Start(withList, withNotifiers);
        };
        for (bool all : {false, true}) {   // Also documents as they open
            const char* const left = all ? joined : plain;
            const auto now = [&](const char* what) { if (all) { Pulse(2); is(joined, what); } untouched(left, what); };
            for (bool list : {true, false}) {
                begin(all, list);
                Check(std::count(wanted.begin(), wanted.end(), kAIDocumentClosedNotifier) == 1, "the plugin asks to be told of closed documents");
                Open(two);
                now("a document opened");
                for (int how = 0; how < 4; ++how) {
                    // 0: the document before was edited; 1: and corrected; 2: only opened; 3: closed before any tick.
                    if (how < 2) { edited(all ? joined : apart, "an edit is followed"); if (how == 1) { Press(s); Pulse(2); is(joined, "Correct Selection"); } }
                    for (bool pause : {true, false}) {   // the timer runs with no document open, or everything is between two ticks
                        Close();
                        if (pause) { Pulse(2); Check(!Started().refix.docCount && !Started().refix.document, "nothing is kept of a closed document, also when none is left open"); }
                        Open(two);
                        if (how == 3) { Close(); Open(two); }
                        now("a document opened with the handle of a closed one is new");
                        Close();
                        if (pause) Pulse(1);
                        Open(corrected);
                        if (all) Pulse(2);
                        untouched(joined, "one with corrected text, too");
                        Close();
                        Open(two);
                        now("and so is the next");
                    }
                    edited(all ? joined : apart, "whose edits are followed");
                }
                // File > Revert.
                for (int how = 0; how < 4; ++how) {
                    if (how == 1) Edited(s[0].frames[0]);        // edited since the last tick; 3: with another handle
                    if (how == 2) edited(all ? joined : apart, "an edit is followed");
                    Revert(two, how != 3);
                    now("a document is new after Revert");
                }
                edited(all ? joined : apart, "and its edits are followed");
                RevertCalledOff();
                untouched(all ? joined : apart, "a Revert that is called off is no opening");
                const auto runs = Started().refix.runs;
                Edited(s[0].frames[0]);
                RevertCalledOff();
                Pulse(2);
                Check(Started().refix.runs == runs + 1, "and an edit just before it is followed");
            }
            // Several documents: opened at once, and each is looked at when it is active for the first time.
            begin(all);
            std::vector<std::pair<Item*, std::vector<Story>>> each;
            const auto keep = [&] { each.push_back({page, s}); };
            const auto turn = [&](size_t i) { each[i].second.swap(s); s = each[i].second; Activate(each[i].first); };
            for (int i = 0; i < 3; ++i) { Open(two); keep(); }
            for (size_t i : {2, 0, 1}) { s = each[i].second; Activate(each[i].first); now("a document opened together with others"); }
            // A group taken apart while automatic correction is off stays so: to come back to a document is no opening.
            sw.followEdits = false;
            Pulse();
            for (size_t i : {0, 1, 2}) { Activate(each[i].first); while (page->children[0]->type == kGroupArt) TakeApart(page->children[0]); }
            sw.followEdits = true;
            for (size_t i : {1, 2, 0, 1, 0, 2}) { Activate(each[i].first); untouched(plain, "a document that one comes back to is not opened"); }
            // One that is closed and one that is opened with its handle change nothing about the others.
            Activate(each[1].first);
            Close();
            Open(two);
            now("a new one with the handle of one of several");
            for (size_t i : {0, 2, 0}) { Activate(each[i].first); untouched(plain, "beside which the others stay as they were"); }
            // Opened and closed while automatic correction is paused.
            for (int off = 0; off < 3; ++off) {
                auto& refix = Started();
                const auto paused = [&](bool on) { if (off == 0) sw.followEdits = !on; else if (off == 1) sw.enabled = !on; else refix.refixPaused = on; };
                Close();
                Open(two);
                now("a document before a pause");
                for (bool ticks : {true, false}) {
                    paused(true);
                    Pulse(ticks);
                    Close();
                    Pulse(ticks);
                    Open(two);
                    Pulse(ticks);
                    Edited(s[0].frames[0]);
                    Pulse(ticks);
                    paused(false);
                    now("a document opened in a pause of the correction");
                }
                paused(true);
                Pulse();
                Edited(s[0].frames[0]);
                paused(false);
                untouched(left, "an edit made in a pause is not followed");
            }
        }
        // Seventy documents: none that is still open is ever new again.
        begin(true);
        {
            std::vector<Item*> pages;
            for (int i = 0; i < 70; ++i) { Open(two); Pulse(2); is(joined, "every document is corrected as it opens"); pages.push_back(page); }
            sw.followEdits = false;
            Pulse();
            for (Item* p : pages) { Activate(p); TakeApart(page->children[0]); }
            sw.followEdits = true;
            for (Item* p : pages) { Activate(p); untouched(plain, "and only then, however many are open"); }
        }
        // A switch changed while another document is active reaches a corrected document when it is active again, but never one that
        // was opened since, by the handle of the one before.
        for (bool reopened : {false, true}) {
            begin(false);
            Open(corrected);
            Pulse(2);
            Item* const first = page;
            Open(two);
            Pulse(2);
            if (reopened) { Activate(first); Pulse(2); Close(); }
            sw.closeHoles = true;
            Pulse(2);
            const auto holes = [] { return std::any_of(page->children.begin(), page->children.end(), [](const Item* i) { return Holes(i) > 0; }); };
            if (reopened) {
                Open([&] { sw.closeHoles = false; corrected(); sw.closeHoles = true; });   // a file corrected without it
                Check(!holes(), "a file without that correction");
            } else Activate(first);
            const size_t before = edits;
            Pulse(3);
            if (reopened) Check(edits == before, "a switch changed before a document was opened changes nothing in it");
            else Check(holes(), "a switch changed in another document follows");
        }
        // The same with nothing open while the switch was changed, and as the only document.
        for (bool ticks : {true, false}) {
            begin(false);
            Open(corrected);
            Pulse(2);
            Close();
            Pulse(ticks);
            sw.glyphTips = false;
            Pulse(ticks);
            Open(corrected);
            untouched(joined, "nor when nothing was open meanwhile");
        }
        // Back in a document of corrected text. The first edit there is followed, and so is one made before the document was left,
        // before a tick or while its text had the focus. The time stamp stands still while documents are only looked at (seen on
        // 2026-12-26), and to look at them changes nothing.
        for (bool all : {false, true}) for (bool list : {true, false}) for (int way = 0; way < 4; ++way) {
            begin(all, list);
            Open(corrected);
            const std::vector<Story> mine = s;
            Item* const first = page;
            Pulse(2);
            Open(corrected);
            Item* const second = page;
            Pulse(2);
            const auto look = [&] {
                if (way == 3) { noDocument = true; Pulse(); noDocument = false; }   // the document that was active stays so
                else for (Item* p : {second, first}) { Activate(p); Pulse(way); }   // 0: there and back between two ticks
            };
            Activate(first);
            Pulse(2);
            for (Item* p : {second, first, second, first}) { Activate(p); untouched(joined, "corrected text that is only looked at"); }
            const auto out = [&](size_t i) { art.ReorderArt(Handle(mine[i].frames[1]), kPlaceAbove, Handle(page->children[0])); Edited(mine[i].frames[1]); };
            const auto regrouped = [&](const char* what) {
                Check(mine[0].frames[1]->parent == mine[0].frames[0]->parent && mine[1].frames[1]->parent == mine[1].frames[0]->parent && Stroked(mine[0].frames[1]) && Stroked(mine[1].frames[1]), what);
                untouched(Tree().c_str(), what);
            };
            look();
            out(1);
            Pulse(2);
            regrouped("the first edit after coming back to a document is followed");
            out(0);
            look();
            Pulse(2);
            regrouped("an edit just before a document was left is followed when it is active again");
            typingNow = true;
            Pulse(2);
            out(1);
            Pulse(2);
            typingNow = false;
            look();
            Pulse(2);
            regrouped("and so is one made while text had the focus");
            look();
            typingNow = true;
            Pulse();
            out(0);
            Pulse(2);
            typingNow = false;
            Pulse(2);
            regrouped("and one made while text had it from the moment of coming back");
        }
        // That first look waits while text has the focus. A document opened meanwhile is not the one that one came back to: what is
        // in it is seen for the first time.
        for (bool list : {true, false}) {
            begin(false, list);
            Open(corrected);
            Item* const first = page;
            Pulse(2);
            Open(corrected);
            Pulse(2);
            Activate(first);
            typingNow = true;
            Pulse();
            Open(corrected);
            typingNow = false;
            untouched(joined, "a document opened before the first look at another is not taken for that one");
        }
        // One look at a document that one comes back to is enough, an empty one included.
        for (const File& file : {corrected, File([] {})}) {
            begin(false);
            Open(file);
            Item* const first = page;
            Pulse(2);
            Open(file);
            Item* const second = page;
            Pulse(2);
            for (Item* p : {first, second, first}) { Activate(p); Pulse(2); }
            const auto scans = Started().refix.scans;
            Pulse(5);
            Check(Started().refix.scans == scans, "a tick with nothing to do does not look at the art");
            s = {Flowing(3, 3000, 30, {10, 100}), Flowing(4, 3030, 30, {10, 100})};   // corrected text pasted: its art is new
            Press(s);
            untouched(first->children.size() == 1 ? "[4 4 3 3]" : "[4 4 3 3] [2 2 1 1]", "corrected text pasted after coming back is taken as it is");
        }
        // Only Closed tells that a document was closed.
        begin(true);
        Open(corrected);
        Pulse(2);
        TakeApart(page->children[0]);
        Pulse(2);
        {
            const std::string before = Tree();
            wanted.push_back(kAIDocumentSavedNotifier);
            Tell(kAIDocumentSavedNotifier, opened[0].handle);
            untouched(before.c_str(), "another notifier forgets no document");
        }
        // Without the document list, or without notifiers, documents with handles of their own are told apart as before.
        for (bool list : {true, false}) {
            begin(true, list, false);
            Open(two, false);
            Pulse(2);
            is(joined, "without notifiers, a document is corrected as it opens");
            Item* const first = page;
            Open(two, false);
            Pulse(2);
            is(joined, "and the next");
            Activate(first);
            untouched(joined, "and one comes back to the first");
            Close();
            Pulse(2);
            Open(two, false);
            Pulse(2);
            is(joined, "and a later one, after one was closed");
        }
        Stop();
        page = Group(true);
        sw = was;
    }
    std::cout << "appearance: " << checks << " checks passed\n";
}
namespace ise { namespace topology {
// The linker needs the topology core's symbol; nothing here reaches it.
Result process(Request const&) noexcept { Result r{}; r.status = Status::Refused; return r; }
}}
