# StrokeMaster 1.2.2

StrokeMaster 1.2.2 for Adobe Illustrator and InDesign on Windows x64, with one download per program and year.

- **Illustrator 2026 ZIP:** tested on @TESTED-ILLUSTRATOR-2026@; includes the native plugin.
- **Illustrator 2027 ZIP:** tested on @TESTED-ILLUSTRATOR-2027@; includes the native plugin. This is the first download made for Illustrator 2027.
- **InDesign 2026 ZIP:** tested on @TESTED-INDESIGN-2026@; includes the engine and StrokeMaster panel.
- **InDesign 2027 ZIP:** tested on @TESTED-INDESIGN-2027@; includes the engine and StrokeMaster panel.
- **SHA256SUMS.txt:** checksums for the four archives.

Take the archive that names the program and year in use; with both years installed, each gets its own. The two editions of a plugin are the same program, built against each year's SDK. Quit the program before installing, follow INSTALL.txt inside the archive, and replace the older plugin. InDesign needs both plugin folders, including their resources.

**Fixed in the Illustrator plugin**

- Text and outlined shapes whose stroke has a Round or Bevel join no longer get square corners behind it.
- An Inside stroke on outlined text no longer gets a band of color outside the letters.
- A stroke with its own opacity or blending mode no longer gets an opaque fill beneath it, except from *Close holes* on outlined letters kept in a group.
- The alignment commands and *Dashed outside strokes* work on objects that StrokeMaster has already corrected.
- Shapes that only share a layer are no longer treated as the letters of one word.
- *Flat tips* works on threaded text.
- Closed paths of two points are corrected, and no longer keep the rest of a letter from being corrected.
- Turning off *Strokes added through the Appearance panel* puts the strokes back.
- Automatic correction no longer groups threaded stories that lie apart. Stories that overlap are grouped with *Correct Selection* or a changed switch.
- A stroke added in the *Appearance* panel gets a miter limit that suits its alignment.

**Changed in the Illustrator plugin:** on outlined text with an Outside stroke, *Trim glyph tips* now rounds the tips at the stroke's full width.

Documents corrected with 1.2.0 are repaired the next time the art is edited with *Correct automatically* on, or with *Correct Selection*.

**Fixed in the InDesign plugin:** a text frame that is itself a diamond or another slanted or open four-sided shape, with a border, is no longer taken for a rectangle. Exports could leave out the stroke of a later overlapping frame over a letter that the border crosses.

**Known limit of the InDesign plugin:** where frames of one text overlap and one of them has a border, the screen can differ from the export. A letter that the border touches can be whole on screen and covered by the later frame's stroke in the export, or the reverse, so judge such a layout in the export. Rectangular frames already did this in earlier versions; the slanted and open frames of the fix above now do it too.

**Tested**

- The automated suites that need no Adobe program pass, among them the five Illustrator suites in both editions.
- Illustrator 2026: @RESULT-ILLUSTRATOR-2026@
- Illustrator 2027: @RESULT-ILLUSTRATOR-2027@
- InDesign 2026: @RESULT-INDESIGN-2026@
- InDesign 2027: @RESULT-INDESIGN-2027@

These are unsigned native Windows plugins, not Marketplace installers. InDesign retains the unassigned development prefix 0x5A200, which can conflict with another plugin using that identifier. Other host versions and macOS are not certified.

See the [usage and limitations](https://github.com/VulpesNexus/strokemaster/blob/v1.2.2/docs/WHAT_TO_KNOW.md). GPL-3.0-or-later with Adobe SDK linking exceptions; licenses and corresponding-source links are included.
