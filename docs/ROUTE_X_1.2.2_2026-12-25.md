# Route X 1.2.2 on InDesign 2026 and 2027, 2026-12-25

**This build was not released: the InDesign plugin stays at 1.2.1.** The change it was built for (`4f774c2`) was taken back the same day, because it makes the only layouts it affects worse. These are text frames with a border that are themselves a diamond, a trapezoid, or an open path of four straight segments. This build's exports cover the letters of such a frame with the stroke of the next overlapping frame, as InDesign alone does. The published 1.2.1 keeps those letters whole, on screen and in all seven exports, in both programs (cells C2 to C4). *tests/native-repaint/FrameBorderTests.cpp* now guards the rule of 1.2.1 and says what a better correction would be. Below the next table, this page describes the build as it was tested that day.

![Cell C2 exported by InDesign alone, with 1.2.1, and with this build](images/slanted-frame-border.png)

The test has since been given three more cells (B2, C6, and C7). With 1.2.1 it gives the same figures in both programs ([*slanted_frames_21.6.1_6d56b9b1.json*](../tests/audit/results/slanted_frames_21.6.1_6d56b9b1.json), [*slanted_frames_22.0.1_91bbf28f.json*](../tests/audit/results/slanted_frames_22.0.1_91bbf28f.json)):

| Cells, with 1.2.1 | The earlier frame's letters on screen | In the exports |
| --- | --- | --- |
| A0, C0, C5 | whole | whole |
| A1, A2 | as with the plugin off | as with the plugin off |
| A3, A4 | not pictured | as with the plugin off |
| A5, A6 | not pictured | whole |
| B1, C2 to C4: the frame with the border has four straight, slanted sides | whole | whole |
| **B0**: the later frame is a rectangle, its border through the *w* | **the *w* as with the plugin off**, the *a* whole | both whole |
| **B2**: the later frame is an oval, its border through the *w* | **the *a* as with the plugin off**; no stroke reaches the *w* | whole |
| **C1**: the earlier frame is a rectangle, its border through the letters | **whole** | as with the plugin off |
| **C6, C7**: the earlier frame is an oval, or a rectangle turned by 3 degrees, its border clear of the letters | **whole** | as with the plugin off |

## The build as tested

The InDesign plugin of version 1.2.2, built from `a5954a3`, tried in both programs before its planned release: the certification session of [1.2.1](ROUTE_X_INDESIGN_22_2026-12-12.md#certification-of-121) repeated, a test of the one change in drawing since 1.2.1, the host test of the [review of 2026-11-01](REVIEW_2026-11-01.md), and every InDesign tool that takes the year of the program.

## Verdict

**Route X 1.2.2 (`25c076c3` on 21.6.1, `0882c0d0` on 22.0.1): CERTIFIED** on both hosts. No measured value of the certification differs from 1.2.1, and the change does in every output what it is meant to do, in both programs alike. On screen, overlapping frames with a border of their own differ from the exports, as rectangles already did in 1.2.1 ([the screen](#the-screen)).

## Certification

One session per host, each in a fresh process on a hidden desktop, with the default switches (a settings file that does not exist) and the jobs of C42 and C43.

| | C44, InDesign 21.6.1.79 | C45, InDesign 22.0.1.10 |
| --- | --- | --- |
| Plugin loaded | engine `25c076c3`, panel `1bb74a7c` | engine `0882c0d0`, panel `965b182a` |
| Jobs | 43, the edit battery, 6, 6, 5, and 1; 0 failed | the same; 0 failed |
| Measured lines | all 109 identical to C43 (1.2.1 on the same host) | all 109 identical to C42 (1.2.1 on the same host) |
| PNG outputs | all 7 byte-identical to C43 | all 7 byte-identical to C42 and C44 |
| Cross-frame census | 22 of 22 pass, against the 21.6.0.57 controls N3 and W3 ([*cross_frame_census_21.6.1_25c076c3.json*](../tests/audit/results/cross_frame_census_21.6.1_25c076c3.json)) | 22 of 22 pass, against N22 and W22 ([*cross_frame_census_22.0.1_0882c0d0.json*](../tests/audit/results/cross_frame_census_22.0.1_0882c0d0.json)) |
| Extension census | 8 of 8 built cases pass, XE2 untested, against N4 and W4 ([*cross_frame_extension_census_21.6.1_25c076c3.json*](../tests/audit/results/cross_frame_extension_census_21.6.1_25c076c3.json)) | 8 of 8 built cases pass, XE2 untested, against N22 and W22 ([*cross_frame_extension_census_22.0.1_0882c0d0.json*](../tests/audit/results/cross_frame_extension_census_22.0.1_0882c0d0.json)) |
| Saved documents carry no plugin state | 13 of 13 clean ([*C44-state.json*](../tests/audit/results/routex/C44-state.json)) | 13 of 13 clean ([*C45-state.json*](../tests/audit/results/routex/C45-state.json)) |
| Preferences, first against last snapshot | unchanged | unchanged |
| Quit and workspace | quit with no documents open in 10 s; guard restored | quit with no documents open in 26 s; guard restored |

No line differs, so there is none to explain. The comparison also went beyond the 109 lines:

- Every value in the two records ([*C44.json*](../tests/audit/results/routex/C44.json), [*C45.json*](../tests/audit/results/routex/C45.json)) equals that of the 1.2.1 session on the same host, except what differs in every export: hashes, byte counts, times, and the random tags of embedded fonts.
- The 102 PDFs of each session render at 300 dpi as those of the 1.2.1 session. The only exceptions are reference pages of the transparency fixture that have no stroke at all (four in C44, two in C45), where up to 24 pixels differ by one level of 255.
- The PNGs of the five saved suites are byte-identical to those of 1.2.1.

The *About StrokeMaster* window, opened by its menu command in each program, reads 1.2.2.

## The change since 1.2.1

Where a later frame's stroke reaches over a letter of an earlier frame of the same text, the plugin holds it back from the letter, unless something painted after the letter may lie over it: that letter keeps InDesign's order. The earlier frame's own border is such a thing, because InDesign paints it over the frame's text. A rectangle's border counts as four strips along its edges, any other path's as its whole box. Up to 1.2.1, every path of four straight segments was taken for a rectangle, so a slanted border through a letter went unnoticed. Now only a closed path with level and upright sides is one (`4f774c2`).

*tools/jsx/build-slanted-frames.jsx* builds one document of 15 cells and exports it with StrokeMaster at its defaults and off, each to PDF with three presets, to PDF in the background, and to PNG, EPS, and PostScript. *tools/measure_slanted_frames.py* compares the two. All 15 cells pass in all seven outputs, with the same figures in both programs ([*slanted_frames_21.6.1_25c076c3.json*](../tests/audit/results/slanted_frames_21.6.1_25c076c3.json), [*slanted_frames_22.0.1_0882c0d0.json*](../tests/audit/results/slanted_frames_22.0.1_0882c0d0.json)).

| Cells | What lies there | The earlier frame's letters |
| --- | --- | --- |
| A0 | nothing between the two frames | whole |
| A1 to A4 | an empty rectangle, diamond, trapezoid, or open path with a border, between the two frames | as with the plugin off |
| A5, A6 | the diamond beneath or above both frames | whole |
| B0, B1 | the later frame is a rectangle or a diamond with a border through a letter | whole: the border is painted after that frame's text and lies above everything |
| C0 | the earlier frame is a rectangle, its border clear of the letters | whole |
| C1 | the earlier frame is a rectangle, its border through the letters | as with the plugin off |
| **C2 to C4** | **the earlier frame is a diamond, a trapezoid, or an open path of four segments, its border through a letter** | **as with the plugin off** |
| C5 | the earlier frame is the diamond without a border | whole |

*Whole* means that no pixel of the letters is lost, where the later stroke covers up to 5,900 pixels of a letter with the plugin off. *As with the plugin off* means that nothing in the cell differs by more than the edge of a stroke.

- **The change is C2 to C4.** No letter there lies on the strips that a rectangle would count (`strips` in the records). 1.2.1 would therefore have held the stroke back from all four letters, as in C0, and shown the border across a letter that the later stroke covers in InDesign. This was read from its source, because 1.2.1 was no longer installed; the table at the top has since confirmed it.
- **A separate shape between two frames is not affected.** Its whole box counted before as well, whatever its form. A1 shows it: the rectangle's border touches no letter, and still all four keep InDesign's order. The code that sees to it is the same as in 1.2.1.
- **Rectangles behave as in 1.2.1.** The certification's cells with rectangles between the frames or bordered frames (XB3, XB5, XE6, and XE8) are pixel-identical to the exports of 1.2.1, PNG and PDF.
- **The cost:** a letter within a slanted frame's box keeps InDesign's order even where the border does not cross it, as it already did in an ellipse.

## The screen

The same document was opened in a window of each program, with StrokeMaster off and at its defaults, and 11 of the 15 cells were pictured one by one with *PrintWindow* (High Quality Display, GPU performance off, 326% and 333%). Marks around each cell show that the picture holds the page and which cell it is; another stroke color changed the picture, and the first color brought back the same pixels. Each picture was measured letter by letter against the PDF of the same state at the same scale. Both programs give the same result.

| Cells | On screen | In the exports |
| --- | --- | --- |
| A0, C0, C5 | whole | whole |
| A1, A2 | as with the plugin off | as with the plugin off |
| **B0**, the later frame a rectangle with its border through the *w* | **the *w* as with the plugin off**, the *a* whole | both whole |
| **B1**, the later frame a diamond with a border | **the *a* as with the plugin off**; no stroke reaches the *w* | whole |
| **C1 to C4**, the border on the earlier frame | **whole**, with pieces of the border across them | as with the plugin off |

- **The cause:** for a window, the plugin reads the order of the layout's items instead of following the paint (`ScreenOrder` in *plugin/source/IseCrossFrame.cpp*). It notes a frame's border when it reaches the frame, before the frame's text, but InDesign paints the border after that text. The earlier frame's border is therefore never found above its letters, and the later frame's border is, although it is painted last.
- **Old for rectangles, new for slanted and open frames:** the screen code is the same as in 1.2.1, and the change leaves rectangles (B0, C1) as they were. 1.2.1 took the frames of B1 and of C2 to C4 for rectangles whose border touches no letter, so by its source its screen and its exports agreed there, with whole letters.
- **The smallest correction** is in `ScreenOrder::ExecuteCallback`: note each border only once the walk has left its frame, and leave out the borders of the frames that hold the text being drawn. Exports do not use this code. The correction is not in 1.2.2.

## The review's host test

*tools/run-id-review.ps1* ran in both programs with the engines above, and its eight PDFs render identically in the two at 300 dpi.

- **Glyph tips:** with *No miter spikes in live text* and *Trim glyph tips* off, InDesign's miters; with *Trim glyph tips* alone, trimmed tips and the spikes kept; at the defaults, neither.
- **Across threaded text frames:** on, the first line's letters stay whole in Times New Roman, Minion Pro, and Bahnschrift; off, the next frame's stroke covers their lower parts.
- **Background export** equals the foreground export pixel for pixel, the half-transparent triangle's whole point included.
- **Close holes** fills the counters of the hollow word and leaves its stems open.

Against the run stored on 2026-11-01, the export with InDesign's own miters is identical. The others differ in two places, both from rules added the day after and released with 1.2.0: Eagle Lake's *v* keeps its pointed foot, since its nearly straight sides count as straight, and *Close holes* fills the gaps that two frames' strokes enclose together. Besides, a line one pixel wide along the triangle's edges differs by at most 37 levels with *Close holes* on.

## The tools with a year

The InDesign runners take *-Year* since 2026-12-24. Each was run in both programs (*run-id-review.ps1*, *run-id-examples.ps1*, *run-id-tips.ps1*, *run-id-probe.ps1*, and *cert-redraw.ps1*): only the InDesign of that year started, the engine loaded was that year's build, and the workspace guard had nothing pending afterward.

- **Found and corrected:** *cert-redraw.ps1* stopped in 2027. It did not hand its year on to *run-jsx.ps1*, and InDesign 2027 opens the test document, saved by an older version, without the path by which the export looks for it. *tests/scripts/test_host_runners.ps1* now checks that every runner hands its year on.
- **The redraw stress then passes in both:** 60 calls into a window that is still drawing, and four copies saved in the middle. All saved copies and the two exports from the window equal the census pixel for pixel ([*C44-redraw.json*](../tests/audit/results/routex/C44-redraw.json), [*C45-redraw.json*](../tests/audit/results/routex/C45-redraw.json)). One call returned an error, the same one as in the [first run of this test](ROUTE_W_CERTIFICATION_2026-09-25.md#8-interactive-redraw-persistence).
- **Trim glyph tips** on four display fonts exports identically in the two programs.

## One hang at quit

After one test in InDesign 2026, the program did not end when it was told to quit. Its preferences were saved, its first thread waited in Adobe's usage logging (*dunamis-ingest.dll*), and none of its 125 threads was in a StrokeMaster module. It was closed by force. It happened once in more than twenty sessions.

## Limits

- **Screen and exports differ** for overlapping frames with a border ([above](#the-screen)).
- Not pictured on screen: A3 to A6, and any cell with GPU performance on.
- No 21.6.1 native or route W control was run, as for C43.
- A frame pasted into a bordered shape was not tried. The shape's border follows the same rule as the frame's own.
