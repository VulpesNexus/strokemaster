# StrokeMaster 1.2.3 (Illustrator)

StrokeMaster 1.2.3 for Adobe Illustrator on Windows x64, with one download per Illustrator version. It corrects three commands of the panel menu, *Align Selection Outside*, *Align Selection Inside*, and *Restore Alignment*, and how automatic correction treats what they have aligned; everything else is as in [1.2.2](https://github.com/VulpesNexus/strokemaster/releases/tag/v1.2.2). The InDesign plugin is not part of this release: [1.2.1](https://github.com/VulpesNexus/strokemaster/releases/tag/v1.2.1) stays the current version for InDesign 2026 and 2027, and the next one will carry a higher number than 1.2.3.

- **Illustrator 2026 ZIP:** tested on 30.8.3; includes the native plugin.
- **Illustrator 2027 ZIP:** tested on 31.0.1; includes the native plugin.
- **SHA256SUMS.txt:** checksums for both archives.

Take the archive for the Illustrator version in use; with both installed, each gets its own. The two editions are the same program, built against each year's SDK. Quit Illustrator before installing, follow INSTALL.txt inside the archive, and replace the older plugin.

**Fixed**

- *Restore Alignment* no longer leaves a thicker outline on text that was aligned before it was corrected, or, with *Close holes* on, on shapes with an open contour.
- On such text and on open paths, *Align Selection Inside* after *Outside* now draws the inside, and the other way around. Until now, nothing happened. On a shape with a hole, such as a ring, *Inside* after *Outside* no longer makes the stroke disappear. Where *Inside* cannot be drawn, such as on text with strokes of several colors, the item keeps its *Outside*.
- Aligned text stays aligned when a letter that still has its stroke is pasted into it, and when only one frame of its story was aligned. Until now, automatic correction switched the strokes of the aligned letters on again.
- *Align Selection Inside* leaves text alone that has a fill or a stroke added above its letters in the *Appearance* panel, such as a gradient. Until now, the inside stroke covered it.
- After *Restore Alignment*, a shape with an open contour stays with automatic correction. Until now, its next edit was no longer followed.

On text that is already corrected, nothing has changed for the alignment commands: they do little there, and *Inside* can still make the outline of threaded text disappear. [What to know](https://github.com/VulpesNexus/strokemaster/blob/v1.2.3/docs/WHAT_TO_KNOW.md#illustrator) now says what works instead.

**Known:** on text with two outlines, where the letters have a stroke and the text object has a wider one beneath them, the correction still hides the inner one, as in 1.2.2. The same page says what helps.

**Tested**

- The automated suites that need no Adobe program pass, among them the five Illustrator suites in both editions.
- The three commands: 129 comparisons in each Illustrator version, with test builds of the same source, none wrong. Fifteen show small remainders, listed in the [record](https://github.com/VulpesNexus/strokemaster/blob/v1.2.3/docs/ILLUSTRATOR_CERTIFICATION_1.2.3_2026-12-27.md); one of them is new, and smaller than what 1.2.2 left in the same place.
- Everything else: the certification and the other jobs of the last test round ran with 1.2.2 and with 1.2.3 and were compared, about 120,000 values and 669 pages in each Illustrator version. No page differs by a single pixel, except where the commands now do what they should. The record explains the few values that differ; none of them comes from a change in a correction.
- Illustrator itself crashed at times in jobs that close and open many documents by script, more often in 2027 than in 2026. In runs in turn, it did so with 1.2.2 about as often as with 1.2.3. Every job passed on a later try.
- The round ran by script on December 27, 2026, with the two released plugins and synthetic documents. Nobody worked with it by hand. What happens when Illustrator refuses a change is covered by the automated suites only.

These are unsigned native Windows plugins, not Marketplace installers. Other host versions and macOS are not certified.

See the [usage and limitations](https://github.com/VulpesNexus/strokemaster/blob/v1.2.3/docs/WHAT_TO_KNOW.md). GPL-3.0-or-later with Adobe SDK linking exceptions; licenses and corresponding-source links are included.
