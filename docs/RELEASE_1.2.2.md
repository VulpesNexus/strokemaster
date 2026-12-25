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
- A stroke added in the *Appearance* panel gets a miter limit that suits its alignment.

**Changed:** on outlined text with an Outside stroke, *Trim glyph tips* now rounds the tips at the stroke's full width.

Documents corrected with 1.2.0 are repaired the next time the art is edited with *Correct automatically* on, or with *Correct Selection*.

**Tested**

- The automated suites that need no Adobe program pass, among them the five Illustrator suites in both editions.
- Illustrator 2026: @RESULT-ILLUSTRATOR-2026@
- Illustrator 2027: @RESULT-ILLUSTRATOR-2027@
- The corrections for the *Round Corners* effect, for open contours, and for joining and keeping the groups of stories were made after the last test round in Illustrator, and have been checked by the automated suites only. *Close holes*, which is off by default, has not been tried on art with that effect or with open contours.

These are unsigned native Windows plugins, not Marketplace installers. Other host versions and macOS are not certified.

See the [usage and limitations](https://github.com/VulpesNexus/strokemaster/blob/v1.2.2/docs/WHAT_TO_KNOW.md). GPL-3.0-or-later with Adobe SDK linking exceptions; licenses and corresponding-source links are included.
