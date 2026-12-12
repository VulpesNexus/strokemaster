# Route X on InDesign 2027 (22.0.1), 2026-12-12

Route X was certified on InDesign 21.6 ([recertification of 2026-10-03](ROUTE_X_21_6_RECERTIFICATION_2026-10-03.md)). This pass builds the same source against the InDesign 2027 SDK and repeats the certification sessions on InDesign 22.0.1.10.

## Verdict

**Route X `6182edb3` on 22.0.1: NOT CERTIFIED.** The corrections pass every measured check, but one criterion fails: documents saved with the plugin installed carry the plugin's name and ID, which they never did on 21.6.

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

The records are in *tests/audit/results/routex* (*N22.json*, *W22.json*, *C41.json*, *C41-state.json*).

## The mark in saved documents

On InDesign 22, a document whose text is composed while the engine plugin is loaded, and which is then saved, holds the plugin's ID prefix (`0x5A200`) and its file name (`INDESIGNSTROKEENGINE`) in what reads as the document's table of plugins. On 21.6 the same thirteen saved documents were clean.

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

What is not known: which registration InDesign 22 records (the global text adornments, the interfaces added to the document boss, or the model-plugin flag), and therefore whether the plugin can avoid it. The SDK's adornment and wax headers are identical in the 2026 and 2027 SDKs. Building a variant with only the fill-repaint adornment, and one without the document add-in, and repeating the six-document test with each, would tell.

## Other observations

- **A preference the tools could not restore.** During N22 the PDF export destination profile went from the working profile to sRGB, and no order of assignments reached the saved pair; the same pair was excused on 21.6 (*tools/jsx/ise-lib.jsx*). Session C41's own start and end snapshots agree.
- **Building.** *plugin/build-plugin.ps1* builds InDesign 2027 into *build\<variant>-ID22*; the SDK differences are in the [SDK map](INDESIGN_STROKE_SDK_MAP.md).
- **Running the tools on 22.** *tools/run-jsx.ps1 -Year 2027* (or `ISE_INDESIGN_YEAR`); the certification scripts need no other change.
