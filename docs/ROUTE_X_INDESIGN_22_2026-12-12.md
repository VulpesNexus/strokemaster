# Route X on InDesign 2027 (22.0.1), 2026-12-12

Route X was certified on InDesign 21.6 ([recertification of 2026-10-03](ROUTE_X_21_6_RECERTIFICATION_2026-10-03.md)). This pass builds the same source against the InDesign 2027 SDK and repeats the certification sessions on InDesign 22.0.1.10.

## Verdict

**Route X 1.2.1 (`91bbf28f` on 22.0.1, `6d56b9b1` on 21.6.1): CERTIFIED** on both hosts, with the fix below ([the certification](#certification-of-121)). What follows first is the pass that found the fault.

**Route X `6182edb3` on 22.0.1: NOT CERTIFIED.** The corrections pass every measured check, but one criterion fails: documents saved with the plugin installed carry the plugin's name and ID. The cause is in the plugin, not in InDesign 22, and the released 1.2.0 build does the same on InDesign 2026 (see [the cause](#the-cause)).

| Check | Result |
| --- | --- |
| Cross-frame census, against same-day native (N22) and route W (W22) | 22 of 22 pass ([*cross_frame_census_22.0.json*](../tests/audit/results/cross_frame_census_22.0.json)) |
| Extension census | 8 of 8 built cases pass; XE2 untested, as on 21.6 ([*cross_frame_extension_census_22.0.json*](../tests/audit/results/cross_frame_extension_census_22.0.json)) |
| Measured lines against C32 on 21.6 | 108 of 109 identical; the other is a reference count against the 21.5.1 exports of session A1, not a damage figure |
| PNG outputs against C32 | 4 of 7 byte-identical; the scope, cross-frame, and extension pages differ in 1, 4, and 2 pixels of 33 to 66 million, by at most 16 of 255 |
| Jobs, logs, and empty outputs | 0 failed, 0 empty, in N22, W22, and C41 |
| Quit and workspace | InDesign quit with no documents open in 3 to 6 s; the guard restored with nothing pending |
| Saved documents carry no plugin state | **Fails**: 8 of 13 marked ([*C41-state.json*](../tests/audit/results/routex/C41-state.json)) |

## The sessions

All three ran in InDesign 22.0.1.10 processes the driver launched on a hidden desktop, with the default switches (a settings file that does not exist) and the hash of each loaded module read from the process.

| Session | Plugin loaded | Jobs |
| --- | --- | --- |
| N22, native control | research build `68d55297`, control file `mode=native` | 15 |
| W22, route W baseline | the same process, control file `mode=routew` | 15 |
| C41, candidate | engine `6182edb3`, panel `8765200a`, fresh process | 43, the edit battery, 6 edit exports, 6 background exports, 5 suites, 1 background suite export |

C40, the first candidate session, is void: its edit battery failed with `User canceled this action`, because InDesign 22 opens the 21.x corpus as converted documents and a bare `save()` then asks for a file name. *tools/jsx/cert-edit.jsx* now saves a converted document over its working copy, and C41 repeated the session in a fresh process.

The records are in *tests/audit/results/routex* (*N22.json*, *W22.json*, *C41.json*, *C41-state.json*, and for 1.2.1 *C42.json*, *C42-state.json*, *C43.json*, *C43-state.json*).

## The mark in saved documents

A document whose text is composed while the engine plugin is loaded, and which is then saved, holds the plugin's ID prefix (`0x5A200`) and its file name (`INDESIGNSTROKEENGINE`) in what reads as the document's table of plugins. The thirteen documents saved by the 21.6 sessions were clean, but the last of those sessions (C33, 2026-10-31) predates the change that causes it.

Measured on 2026-12-12 with six small documents per launch, each launch a fresh process:

| Document | Plugin loaded | Without the plugin |
| --- | --- | --- |
| New, empty | clean | clean |
| New, with a rectangle | clean | clean |
| New, with stroked text | **marked** | clean |
| Corpus document saved as a copy, no edit | clean | clean |
| Corpus document with one text edit | **marked** | clean |
| Corpus document with a rectangle added | clean | clean |

- **It does not depend on the switches.** The same two documents are marked with `enabled=0`, with every text correction off, and with only the stroke-behind correction on. So the cause is the plugin being registered with the text engine, not anything it draws.
- **It is the plugin.** Without it, InDesign 22 marks none of the six.
- **No warning on opening.** A marked document opened in InDesign 22 without the plugin, with alerts allowed, opened with no dialog.
- **The mark stays.** Saved again without the plugin, with or without a further edit, the document still carries it.

## The cause

The stroke-behind adornment answers `kTrue` to `IGlobalTextAdornment::GetHasInkBounds` (*plugin/source/IseStrokeBehindAdornment.cpp*). InDesign then records that adornment's class (`kIseStrokeBehindAdornmentBoss`, `0x5A201`) with the composed text, and with it the plugin, in the saved document. Isolated on 2026-12-12 with the six-document test, one engine build per launch of InDesign 22.0.1:

| Engine build | Stroked-text and text-edit documents |
| --- | --- |
| Fill-repaint adornment only (*Release-ID22*) | clean |
| Route W: three adornments, no document add-in, not a model plugin (*Release-RouteW-ID22*) | **marked** |
| Route X candidate `6182edb3` | **marked** |
| Route X candidate with `GetHasInkBounds` returning `kFalse`, nothing else changed | clean |

So it is neither the document add-in, nor the observers, nor the model-plugin flag, and it is not new in InDesign 22. The answer was added on 2026-11-02 with the screen-refresh fix (`cfad900`: cross-frame holes can extend beyond the run's own stroke bounds on screen), after the last session that scanned saved documents, and it shipped in 1.2.0. The same test on InDesign 21.6.1 with the released 1.2.0 engine (`54891ef8`) and panel marks the same two documents.

## The fix

`GetHasInkBounds` answers `kFalse` again, and *tests/scripts/test_no_adornment_ink_bounds.ps1* fails if any adornment in *plugin/source* answers otherwise. The plugin version becomes 1.2.1. With that engine and the panel installed in InDesign 22.0.1, the six-document test saves six clean documents.

What the screen loses was tried by hand on 2026-12-12, since the ink bounds were added for the screen and no session here looks at it. Closed holes across frames were compared on screen between InDesign 2026 with 1.2.0 (ink bounds reported) and InDesign 2027 with the changed build (none reported): in the cross-frame corpus document and in a document made for the test, with scrolling, zooming, and the switch turned on and off, both draw the same. The document saved by hand during that test is clean.

## Certification of 1.2.1

The candidate session was repeated on 2026-12-12 with the 1.2.1 builds, each in a fresh process the driver launched on a hidden desktop, with the default switches.

| | C42, InDesign 22.0.1.10 | C43, InDesign 21.6.1.79 |
| --- | --- | --- |
| Plugin loaded | engine `91bbf28f`, panel `d5c6f14d` | engine `6d56b9b1`, panel `7043f2bd` |
| Jobs | 43, the edit battery, 6, 6, 5, and 1; 0 failed | the same; 0 failed |
| Measured lines | all 109 identical to C41 | all 109 identical to C42; 108 identical to C32, the other being the same reference count as above |
| PNG outputs | all 7 byte-identical to C41 | all 7 byte-identical to C42 |
| Cross-frame census | 22 of 22 pass, against N22 and W22 ([*cross_frame_census_22.0.json*](../tests/audit/results/cross_frame_census_22.0.json)) | 22 of 22 pass, against the 21.6.0.57 controls N3 and W3 ([*cross_frame_census_21.6.1.json*](../tests/audit/results/cross_frame_census_21.6.1.json)) |
| Extension census | 8 of 8 built cases pass, XE2 untested ([*cross_frame_extension_census_22.0.json*](../tests/audit/results/cross_frame_extension_census_22.0.json)) | 8 of 8 built cases pass, XE2 untested, against N4 and W4 ([*cross_frame_extension_census_21.6.1.json*](../tests/audit/results/cross_frame_extension_census_21.6.1.json)) |
| Saved documents carry no plugin state | **13 of 13 clean** ([*C42-state.json*](../tests/audit/results/routex/C42-state.json)) | **13 of 13 clean** ([*C43-state.json*](../tests/audit/results/routex/C43-state.json)) |
| Quit and workspace | quit with no documents open in 3 s; guard restored | quit with no documents open in 6 s; guard restored |

Two things follow from the pair. Reporting no ink bounds changes nothing in any measured output: C42 equals C41 line for line and byte for byte. And the three PNG pages that differ from C32 by 1, 4, and 2 pixels do not differ because of InDesign 22: the 1.2.1 build gives the same bytes on 21.6.1 as on 22.0.1, so the difference lies between C32's source and host (21.6.0.57) and today's.

Limits: no 21.6.1 native or route W control was run, so C43 is judged against the 21.6.0.57 controls and against C32 and C42. The two census files for 22.0 now hold the C42 results; the C41 results are in the history of this repository. During C43 the PDF export destination profile went from the working profile to sRGB, the same unrestorable pair as in N22.

## Other observations

- **A preference the tools could not restore.** During N22 the PDF export destination profile went from the working profile to sRGB, and no order of assignments reached the saved pair; the same pair was excused on 21.6 (*tools/jsx/ise-lib.jsx*). Session C41's own start and end snapshots agree.
- **Building.** *plugin/build-plugin.ps1* builds InDesign 2027 into *build\<variant>-ID22*; the SDK differences are in the [SDK map](INDESIGN_STROKE_SDK_MAP.md).
- **Running the tools on 22.** *tools/run-jsx.ps1 -Year 2027* (or `ISE_INDESIGN_YEAR`); the certification scripts need no other change. The *run-id-\*.ps1* runners and *cert-redraw.ps1* take the same setting since 2026-12-24.
