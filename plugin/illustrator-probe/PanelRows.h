// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vixen420. With an Adobe SDK linking exception: see LICENSE-EXCEPTION.
// The switches as the interface names them: the panel's rows on Windows, the menu's items on macOS.
#pragma once
#include "IllustratorSettings.h"
#include <vector>

namespace sm_panel {

struct Row {
    const char* key;                         // settings key, or null for a heading
    const wchar_t* label;
    const wchar_t* tip;
    bool ai_settings::Settings::*field;      // null for a heading
    bool ai_settings::Settings::*parent;     // grayed when this is off
};

// The rows, InDesign's wording where the correction is the same.
inline const std::vector<Row>& Rows() {
    using S = ai_settings::Settings;
    static const std::vector<Row> rows = {
        {"enabled", L"StrokeMaster switch",
         L"When on, Correct Selection writes the corrections the switches below allow, and edits are followed as the switches "
         L"at the bottom say. When off, the button is disabled and nothing is followed.", &S::enabled, nullptr},
        // The sections by what each switch corrects, in both panels (chosen on 2026-10-31: Trim
        // glyph tips and No miter spikes were in different sections, and both apply to letters).
        {nullptr, L"Stacking", nullptr, nullptr, nullptr},
        {"text_behind", L"Strokes behind other letters' fills",
         L"When on, text strokes are drawn beneath the fills of the other letters in their frame, so a stroke no longer covers "
         L"the line above or the letters before it. When off, Illustrator's order.", &S::textBehind, &S::enabled},
        // Illustrator's own words, threaded text and text objects: "story" is InDesign's (and only
        // Illustrator's scripting's). The two rows say what InDesign's say in its words.
        {"text_story", L"Across threaded text frames",
         L"When on, strokes also stay beneath the fills across all the frames of threaded text (the frames are grouped; "
         L"artwork between them keeps its place). When off, within each frame only.", &S::textStory, &S::textBehind},
        {"text_stories", L"Across other text objects",
         L"When on, strokes also go beneath the fills of the other selected text objects they overlap, which also removes a "
         L"halo drawn on purpose over another one. When off, separate text objects keep Illustrator's stacking.",
         &S::textStories, &S::textStory},
        {"object_strokes", L"Strokes added through the Appearance panel",
         L"When on, a text object's own strokes, added in the Appearance panel, also go beneath its fills and characters, "
         L"and across threaded frames beneath every frame's letters. When off, they keep the place you give them.",
         &S::appearanceStrokes, &S::textBehind},
        {nullptr, L"Corners", nullptr, nullptr, nullptr},
        {"text_miter", L"No miter spikes in live text",
         L"When on, each letter of live text gets the miter limit that removes the miters at its inner corners that would "
         L"poke out through its thin parts, and keeps the others. When off, Illustrator's miters.", &S::textMiter, &S::enabled},
        // A switch of its own (chosen on 2026-10-31), as InDesign's.
        {"shape_miter", L"No miter spikes in shapes and outlines",
         L"When on, shapes and outlined text get the miter limit that removes the miters at their inner corners that would "
         L"poke out through their thin parts, and keeps the others. When off, Illustrator's miters.", &S::shapeMiter, &S::enabled},
        {"glyph_tips", L"Trim glyph tips",
         L"When on, sharp outer tips, such as the ends of letters, stop at the stroke's width instead of ending in a long miter: "
         L"rounded on live text, compound paths, and groups treated as outlined text; beveled on other shapes. "
         L"Flat tips overrides rounding. When off, whole miters within the limit.", &S::glyphTips, &S::enabled},
        {"flat_tips", L"Flat tips, as InDesign cuts them",
         L"When on, live text's tips are cut flat at the stroke's width by a StrokeMaster effect. Without StrokeMaster, a document "
         L"keeps them as they were last drawn but they no longer follow edits. When off, rounded tips, Illustrator's own.",
         &S::flatTips, &S::glyphTips},
        {"whole_points", L"Whole points past the miter limit",
         L"When on, a shape's own sharp point between two straight edges keeps its whole point past the miter limit. When off, "
         L"it is cut flat as Illustrator bevels it. Other corners past the limit stay beveled.", &S::wholePoints, &S::enabled},
        {"pattern_points", L"Also on dashed strokes",
         L"When on, dashed center strokes have their dashes aligned to corners, so a point is drawn whole. When off, a gap can "
         L"fall on it.", &S::patternPoints, &S::wholePoints},
        {"outside_dashes", L"Dashed outside strokes",
         L"When on, dashed outside strokes are redrawn so their points are whole too (at a small cost on some decorative "
         L"fonts). When off, Illustrator's own dashes.", &S::outsideDashes, &S::patternPoints},
        {nullptr, L"Contours", nullptr, nullptr, nullptr},
        {"overlaps", L"Overlapping contours get one outline",
         L"When on, outside and inside strokes, and dashed strokes, go around the filled shape only, not along contour edges "
         L"inside the letters (as Create Outlines leaves decorative fonts). When off, Illustrator strokes every contour.",
         &S::overlaps, &S::enabled},
        {"close_holes", L"Close holes inside the outline",
         L"When on, every hole a stroke's outline encloses, on text, shapes, and outlined text, is filled in the stroke's color: "
         L"a letter's counters, and the gaps that touching letters' strokes close off. When off, they show what lies beneath.",
         &S::closeHoles, &S::enabled},
        {nullptr, L"Edits", nullptr, nullptr, nullptr},
        // Automatic since region-prep-31, as InDesign corrects whatever it draws (chosen on
        // 2026-10-30); the settings key keeps its name.
        {"follow_edits", L"Correct automatically",
         L"When on, new and edited text and shapes are corrected as the switches above allow, threaded text across its frames, "
         L"in the undo step of the edit, and a switch changed applies at once to what the active document has corrected, as "
         L"an undo step of its own. When off, only Correct Selection corrects.",
         &S::followEdits, &S::enabled},
        // An opt-in (chosen on 2026-10-31): correcting on opening changes the document.
        {"open_documents", L"Also documents as they open",
         L"When on, a document follows the switches as it opens, as InDesign shows every document corrected: what is not "
         L"yet corrected is corrected, and what is follows the switches' current state; Illustrator then counts the "
         L"document as changed. When off, a document only opened is left as it is, and its art is corrected once edited.", &S::openDocuments, &S::followEdits},
    };
    return rows;
}

} // namespace sm_panel
