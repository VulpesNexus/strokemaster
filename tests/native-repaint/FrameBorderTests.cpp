// Which part of a page a frame's own border counts for: FramePaintBoxes of
// plugin/source/IseCrossFrame.cpp, the plugin's own code, with stand-ins below for the few SDK
// types it uses. run.py copies the function's text into build/native-refusal/FramePaintBoxes.inc.
//
// In exports, a letter that a border may cover keeps InDesign's order, under the stroke of a later
// overlapping frame; any other letter stays whole. A path of four straight segments counts as four
// strips along the edges of its box, whatever the direction of its sides, so a slanted or open
// frame's letters stay whole. That is meant. Counting such a path as its whole box (4f774c2,
// reverted before a release) left all its letters to InDesign's order, and exports lost them:
// docs/images/slanted-frame-border.png shows cell C2 of tools/jsx/build-slanted-frames.jsx.
// A better correction would count the border's real strips, along the slanted sides, instead of the
// whole box: then only the letters that the border crosses keep InDesign's order, as in a rectangle.
#include "../../plugin/source/IseCrossFrameCore.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace ise_cross_frame;

// ---- The stand-ins: a page item is its path, its border, and how far it is turned.
typedef int int32;
typedef double PMReal;
typedef int ErrorCode;
const ErrorCode kSuccess = 0;
const std::nullptr_t nil = nullptr;
struct UID { int id; bool operator==(UID o) const { return id == o.id; } };
const UID kInvalidUID = {0}, kNoneSwatch = {1}, kGreenSwatch = {2};
struct PMPoint { double x, y; PMReal X() const { return x; } PMReal Y() const { return y; } };
struct PMRect { double l, t, r, b; PMReal Left() const { return l; } PMReal Top() const { return t; } PMReal Right() const { return r; } PMReal Bottom() const { return b; } };
struct PMMatrix { double m[6]; PMReal operator[](int i) const { return m[i]; } };
struct PMPathPoint { PMPoint at; PMPoint GetAnchorPoint() const { return at; } };
typedef std::vector<PMPathPoint> PMPathPointList;
enum SegmentKind { kLine, kBezier };
struct IDataBase {};
struct IPMUnknown {
    std::vector<PMPoint> path;
    bool closed = true, curved = false, turned = false;
    double weight = 2;
};
inline double ToDouble(PMReal v) { return v; }
inline int UseDefaultIID() { return 0; }
inline IDataBase* GetDataBase(IPMUnknown*) { static IDataBase db; return &db; }
inline PMMatrix InnerToPasteboardMatrix(IPMUnknown* item) { const double s = item->turned ? 0.05 : 0; return {{1, s, -s, 1, 0, 0}}; }
struct IGraphicStyleDescriptor { IPMUnknown* item; };
struct IGeometry {
    IPMUnknown* item;
    PMRect Bounds(double grow) const
    {
        PMRect r = {1e9, 1e9, -1e9, -1e9};
        for (const PMPoint& p : item->path) { r.l = std::min(r.l, p.x - grow); r.t = std::min(r.t, p.y - grow); r.r = std::max(r.r, p.x + grow); r.b = std::max(r.b, p.y + grow); }
        return r;
    }
    PMRect GetPathBoundingBox(const PMMatrix&) const { return Bounds(0); }
    PMRect GetStrokeBoundingBox(const PMMatrix&) const { return Bounds(item->weight / 2); }
};
struct IPathGeometry {
    IPMUnknown* item;
    int32 GetNumPaths() const { return 1; }
    int32 GetNumSegments(int32) const { return static_cast<int32>(item->path.size()) - (item->closed ? 0 : 1); }
    bool IsPathClosed(int32) const { return item->closed; }
    SegmentKind GetNthSegment(int32, int32 n, PMPathPointList& out) const
    {
        out = {{item->path[n]}, {item->path[(n + 1) % item->path.size()]}};
        return item->curved ? kBezier : kLine;
    }
};
template <class T> class InterfacePtr {
public:
    InterfacePtr(IPMUnknown* item, int) : fAt{item} {}
    const T* operator->() const { return &fAt; }
    bool operator==(std::nullptr_t) const { return fAt.item == nullptr; }
    bool operator!=(std::nullptr_t) const { return fAt.item != nullptr; }
    IPMUnknown* Item() const { return fAt.item; }
private:
    T fAt;
};
struct IGraphicAttributeUtils {
    template <class S> ErrorCode GetStrokeRenderingUID(UID& out, const S& style) const { out = style.Item()->weight > 0 ? kGreenSwatch : kNoneSwatch; return kSuccess; }
    template <class S> ErrorCode GetFillRenderingUID(UID& out, const S&) const { out = kNoneSwatch; return kSuccess; }
    template <class S> void GetStrokeWeight(PMReal& out, const S& style) const { out = style.Item()->weight; }
};
struct ISwatchUtils { UID GetNoneSwatchUID(IDataBase*) const { return kNoneSwatch; } };
template <class T> struct Utils { T util; const T* operator->() const { return &util; } };

#include "FramePaintBoxes.inc"

// ---- The checks.
static int checks = 0;
static void Check(bool condition, const std::string& message)
{
    ++checks;
    if (!condition) throw std::runtime_error(message);
}
static Box B(double x0, double y0, double x1, double y1) { Box b; b.Add(x0, y0); b.Add(x1, y1); return b; }

// How many of the letters a frame's border counts for.
static int Counted(IPMUnknown frame, const std::vector<Box>& letters)
{
    const std::vector<Box> border = FramePaintBoxes(&frame, true);
    return static_cast<int>(std::count_if(letters.begin(), letters.end(), [&](const Box& l) {
        return std::any_of(border.begin(), border.end(), [&](const Box& b) { return b.Meets(l); }); }));
}
static IPMUnknown Frame(std::vector<PMPoint> path, bool closed = true)
{
    IPMUnknown f; f.path = std::move(path); f.closed = closed; return f;
}

int main()
{
    try {
        // The frames and the letters "wago" of the host test's cells, in points.
        const IPMUnknown rectangle = Frame({{222, 354}, {392, 354}, {392, 464}, {222, 464}});
        const std::vector<Box> inside = {B(263.4, 365.52, 290.64, 383.4), B(289.92, 365.04, 307.68, 383.4), B(307.32, 365.04, 326.4, 393.24), B(325.68, 365.04, 345.12, 386.28)};
        std::vector<Box> onTheEdge;
        for (const Box& l : inside) onTheEdge.push_back(B(l.x0, l.y0 - 19, l.x1, l.y1 - 19));
        Check(Counted(rectangle, inside) == 0, "C0: a rectangle's border does not count for the letters inside it");
        Check(Counted(rectangle, onTheEdge) == 4, "C1: a rectangle's border counts for the letters it touches");

        const std::string meant = ": exports would lose letters that stay whole (docs/images/slanted-frame-border.png)";
        const IPMUnknown diamond = Frame({{707, 344}, {792, 404}, {707, 464}, {622, 404}});
        Check(Counted(diamond, {B(664.32, 357.6, 691.68, 375.36), B(690.96, 357, 708.72, 375.48), B(708.36, 357, 726.84, 385.32), B(726.72, 357, 746.04, 378)}) == 0,
              "C2, a diamond, no longer counts as four strips along its box" + meant);
        const std::vector<Box> right = {B(107.4, 540.6, 134.64, 558.36), B(133.92, 540, 151.68, 558.48), B(151.32, 540, 170.4, 568.32), B(169.68, 540, 189.12, 561.24)};
        Check(Counted(Frame({{152, 519}, {192, 519}, {192, 629}, {22, 629}}), right) == 0, "C3, a trapezoid, no longer counts as four strips along its box" + meant);
        Check(Counted(Frame({{22, 629}, {152, 519}, {192, 519}, {192, 629}, {52, 629}}, false), right) == 0,
              "C4, an open path of four straight segments, no longer counts as four strips along its box" + meant);

        IPMUnknown borderless = diamond; borderless.weight = 0;
        Check(FramePaintBoxes(&borderless, true).empty(), "C5: a frame without a border counts for nothing");
        // Any other path, and a turned frame, count as the whole box.
        IPMUnknown oval = rectangle; oval.curved = true;
        IPMUnknown turned = rectangle; turned.turned = true;
        Check(Counted(oval, inside) == 4, "C6: an oval's border counts for every letter in its box");
        Check(Counted(turned, inside) == 4, "C7: a turned rectangle's border counts for every letter in its box");
        Check(Counted(Frame({{222, 354}, {307, 340}, {392, 354}, {392, 464}, {222, 464}}), inside) == 4, "a path of five sides counts as its whole box");
        std::cout << checks << " frame border checks passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAILED: " << e.what() << "\n";
        return 1;
    }
}
