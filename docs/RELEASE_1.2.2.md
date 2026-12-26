# StrokeMaster 1.2.2 (Illustrator)

StrokeMaster 1.2.2 for Adobe Illustrator on Windows x64, with one download per Illustrator version. The InDesign plugin is not part of this release: [1.2.1](https://github.com/VulpesNexus/strokemaster/releases/tag/v1.2.1) stays the current version for InDesign 2026 and 2027, and the next one will carry a higher number than 1.2.2.

- **Illustrator 2026 ZIP:** tested on @TESTED-ILLUSTRATOR-2026@; includes the native plugin.
- **Illustrator 2027 ZIP:** tested on @TESTED-ILLUSTRATOR-2027@; includes the native plugin. This is the first download made for Illustrator 2027.
- **SHA256SUMS.txt:** checksums for both archives.

Take the archive for the Illustrator version in use; with both installed, each gets its own. The two editions are the same program, built against each year's SDK. Quit Illustrator before installing, follow INSTALL.txt inside the archive, and replace the older plugin.

**Fixed**

- Text and outlined shapes whose stroke has a Round or Bevel join no longer get square corners behind it.
- An Inside stroke on outlined text no longer gets a band of color outside the letters.
- Art with the *Round Corners* effect no longer gets squarer corners in the stroke's color behind the rounded ones.
- Outlined text and shapes with an open contour no longer get a line or small round ends along its open side.
- A stroke with its own opacity or blending mode no longer gets an opaque fill beneath it, except from *Close holes* on outlined letters kept in a group.
- The alignment commands and *Dashed outside strokes* work on objects that StrokeMaster has already corrected.
- Shapes that only share a layer are no longer treated as the letters of one word.
- Closed paths of two points are corrected, and no longer keep the rest of a letter from being corrected.
- Turning off *Strokes added through the Appearance panel* puts the strokes back.
- Automatic correction no longer groups threaded stories that lie apart. With *Across other text objects* on, *Correct Selection* or a changed switch joins the stories that overlap, whatever order they are stacked in and also when each already has a group of its own, but leaves out any group or text that is locked or was given an opacity, an effect, or paint of its own, any text that is a clipping mask, and any group that is hidden or has an opacity mask.
- One text object that cannot be grouped no longer keeps all the others selected with it from being grouped. As before, *Correct Selection* also groups selected text that lies apart and has no group yet. More than 64 frames, which 1.2.0 left ungrouped, now go into several groups.
- A story's group is no longer taken apart for a new frame that cannot share it.
- Text that flows out of a corrected frame or group into another frame of its story keeps its stroke. Until now, a frame threaded on to a corrected text with more text than its frames could hold showed that text with its fill only, and nothing gave the stroke back. Text that has already lost its stroke gets it back the next time the story is edited with *Correct automatically* on, or with *Correct Selection*, as long as a frame of the story still shows that stroke and it is not a black one of 1 pt. A stroke that was changed after the correction, in the *Appearance* panel for one, does not come along.
- Threaded text whose group is ungrouped by hand, or that is taken out of its group, keeps its stroke, too, with the same exception.
- In a group that carries the stroke itself, *Correct Selection* no longer makes a hidden line or letter show in the stroke's color. A group that StrokeMaster made for text is taken apart while one of its frames is hidden, unless a frame in it is locked.
- A stroke that comes from a character or paragraph style is no longer lost when the correction is taken off, for example with the *Strokes behind other letters' fills* switch.
- Text without a stroke that has flowed into a corrected frame no longer gets one when the correction is taken off.
- When the stroke of corrected live text is changed or taken off by hand, the fills beneath it follow. Until now, the old stroke could stay on the page through them, above all when the stroke was on the group of threaded text.
- With several strokes beneath corrected live text, the upper one stays in sight. Until now, *Correct Selection* could cover it with fills in the color of a wider one below.
- A stroke set on text that is a clipping mask stays on its characters, where Illustrator shows it. The few cases in which a stroke is lost are listed in the limitations linked below.
- The first edit of corrected art after a changed switch, or of a group just made, is followed like any other, and a corrected text that is given another stroke is followed with *Close holes* on, too.
- With *Flat tips* on, the first correction of threaded text gives the tips the same miter limit as the next.
- A stroke added in the *Appearance* panel gets a miter limit that suits its alignment.
- Opening a document, or going back to its saved version with *File > Revert*, no longer corrects it when *Also documents as they open* is off, and always corrects it when that switch and *Correct automatically* are on. Until now, StrokeMaster could take such a document for the one closed just before.
- With several documents open, the first edit of corrected art after coming back to a document, and the last one just before leaving it, are followed like any other. Until now, text moved out of its group then could stay without its stroke.

**Changed:** on outlined text with an Outside stroke, *Trim glyph tips* now rounds the tips at the stroke's full width.

Documents corrected with 1.2.0 are repaired the next time the art is edited with *Correct automatically* on, or with *Correct Selection*.

**Tested**

- The automated suites that need no Adobe program pass, among them the five Illustrator suites in both editions.
- Illustrator 2026: @RESULT-ILLUSTRATOR-2026@
- Illustrator 2027: @RESULT-ILLUSTRATOR-2027@
- The corrections for the *Round Corners* effect, for open contours, and for joining the groups of stories were checked by script in Illustrator 2026 and 2027 with an earlier build of 1.2.2. The later corrections were checked by script with *region-prep-56*, by what the plugin reads back after each step and by the exported pages. With an earlier build that differs from the last only in how it tells documents apart and in what it does on coming back to one, in Illustrator 2026 and 2027: text that flows into another frame, strokes from styles, a stroke of a group taken off, recolored, made thinner, or dashed by hand, black strokes of 1 pt in RGB and CMYK documents, a stroke of 1 mm after saving, and text without a stroke. In both, changes to the stroke of a single text, and a second stroke beneath the letters, were made by a test build of the same source with one more command, because no script reaches them. In Illustrator 2026 only: text taken out of its group, hidden parts of a group, clipping masks, changes by hand with *Close holes* on, flat tips, the first edit after a changed switch, one undo, vertical and right-to-left text, text on a path, and a story across two artboards. With the last build, in Illustrator 2026 and 2027: documents opened, closed, opened again, and switched between, with *Also documents as they open* off and on, text moved out of its group just after coming back to a document and just before leaving it, and once more text that flows into another frame, changes by hand, and overlapping stories. *File > Revert* was called by a test build of the same source. With earlier builds of *region-prep-56*: text taken out of its group, hidden parts, and clipping masks in Illustrator 2027, and every switch turned off and on and documents made with 1.2.0 in Illustrator 2026. Nobody worked with it by hand. What happens when Illustrator refuses a change while a text is being corrected is covered by the automated suites only. Also not checked in Illustrator: recoloring with *Recolor Artwork*, a frame of a group made a clipping mask, and strokes in colors that are no whole 8-bit values.
- *Close holes*, which is off by default, still shows its fill beside the stroke on art with that effect or with open contours.

These are unsigned native Windows plugins, not Marketplace installers. Other host versions and macOS are not certified.

See the [usage and limitations](https://github.com/VulpesNexus/strokemaster/blob/v1.2.2/docs/WHAT_TO_KNOW.md). GPL-3.0-or-later with Adobe SDK linking exceptions; licenses and corresponding-source links are included.
