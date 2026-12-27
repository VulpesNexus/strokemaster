# StrokeMaster

Fix stroke overlaps, miter spikes, and enclosed gaps in Adobe Illustrator and InDesign. Choose which corrections to apply, keep text editable where supported, and compare the result with each correction switched on or off.

## Download

Four separate Windows x64 downloads, one per program and year:

| Plugin | Version | Download | Tested host |
| --- | --- | --- | --- |
| Illustrator 2026 | 1.2.3 | [StrokeMaster-1.2.3-Illustrator-2026-Windows-x64.zip](https://github.com/VulpesNexus/strokemaster/releases/download/v1.2.3/StrokeMaster-1.2.3-Illustrator-2026-Windows-x64.zip) | Illustrator 2026, 30.8.3 |
| Illustrator 2027 | 1.2.3 | [StrokeMaster-1.2.3-Illustrator-2027-Windows-x64.zip](https://github.com/VulpesNexus/strokemaster/releases/download/v1.2.3/StrokeMaster-1.2.3-Illustrator-2027-Windows-x64.zip) | Illustrator 2027, 31.0.1 |
| InDesign 2026, including its panel | 1.2.1 | [StrokeMaster-1.2.1-InDesign-2026-Windows-x64.zip](https://github.com/VulpesNexus/strokemaster/releases/download/v1.2.1/StrokeMaster-1.2.1-InDesign-2026-Windows-x64.zip) | InDesign 2026, 21.6.1 |
| InDesign 2027, including its panel | 1.2.1 | [StrokeMaster-1.2.1-InDesign-2027-Windows-x64.zip](https://github.com/VulpesNexus/strokemaster/releases/download/v1.2.1/StrokeMaster-1.2.1-InDesign-2027-Windows-x64.zip) | InDesign 2027, 22.0.1 |

Take the archive that names your program and its year; with both years installed, each gets its own. The two editions of a plugin are the same program, built against each year's SDK. The Illustrator archives are in [release 1.2.3](https://github.com/VulpesNexus/strokemaster/releases/tag/v1.2.3), which updates that plugin only; the InDesign archives are in [release 1.2.1](https://github.com/VulpesNexus/strokemaster/releases/tag/v1.2.1).

**Fixed in the Illustrator plugin 1.2.3:** with 1.2.2, *Restore Alignment* could leave a thicker outline on text that was aligned before it was corrected, and *Align Selection Inside* after *Outside* did nothing on such text and made the stroke of a ring disappear ([all changes](docs/RELEASE_1.2.3.md)).

**Fixed in the Illustrator plugin 1.2.2:** 1.2.0 could add wrong fills to outlined text: square corners behind a Round or Bevel join, a band of color outside an Inside stroke, and an opaque fill beneath a semi-transparent stroke. Text that flowed from a corrected frame into another one lost its stroke, and a document that was only opened could be corrected. Documents corrected with 1.2.0 are repaired at the next edit or with *Correct Selection* ([all changes](docs/RELEASE_1.2.2.md)).

**Fixed in the InDesign plugin 1.2.1:** with 1.2.0, a document whose text was composed while the plugin was installed kept the plugin's name and ID when saved. Such a document opens without the plugin and without a warning, and nothing else in it changed; it keeps that record. Documents saved with 1.2.1 carry none ([results](docs/ROUTE_X_INDESIGN_22_2026-12-12.md#certification-of-121)). macOS and other host versions are not currently supported by these downloads. Each archive includes installation instructions and licenses; each release includes checksums.

## What it does

- Places supported text strokes beneath letter fills so overlapping lines and frames remain readable.
- Removes unwanted miter spikes while preserving supported exterior points.
- Trims glyph tips and closes enclosed gaps beneath supported strokes.
- Offers switches for individual corrections, with [illustrated examples](docs/FEATURES.md).

The two hosts have different capabilities. Read [what to know](docs/WHAT_TO_KNOW.md) for the supported cases and limitations.

## Install

Quit the host before installing or updating, back up an older plugin, and keep only one installed copy.

**Illustrator 2026 or 2027:** take the archive made for your version, and copy *StrokeMasterRegionProbe.aip* into *%ProgramFiles%\Adobe\Adobe Illustrator 2026\Plug-ins* (or *Adobe Illustrator 2027\Plug-ins*) with administrator permission. Alternatively, use *%LOCALAPPDATA%\Adobe Illustrator Plug-ins\30* for Illustrator 2026, or *%LOCALAPPDATA%\Adobe Illustrator Plug-ins\31* for Illustrator 2027, and select that shared folder under *Edit > Preferences > Plug-ins & Scratch Disks > Additional Plug-ins Folder*. That single preference is shared by all additional plugins, and each Illustrator version keeps its own; do not point it at a StrokeMaster-only folder. Restart Illustrator. Duplicate copies can prevent the additional folder from loading.

**InDesign 2026 or 2027:** take the archive made for your version, and copy both folders from its *Plug-Ins* folder into *%ProgramFiles%\Adobe\Adobe InDesign 2026\Plug-Ins* (or *Adobe InDesign 2027\Plug-Ins*) with administrator permission. Keep each parenthesized resources folder alongside its *.pln* file. Restart InDesign, then open *Window > StrokeMaster*. To build the InDesign plugin yourself, see the [usage guide](docs/USING_STROKEMASTER.md#the-plugin).

These are native plugins, not Creative Cloud Marketplace installers. For updates and removal, follow *INSTALL.txt* in the relevant archive.

## Use

Start with a copy of your document and enable the corrections you need. Hover over the controls for explanations. InDesign's panel supports Tab and Shift+Tab after clicking a control, Space to activate it, and Escape to return keyboard focus.

**Illustrator changes document appearances.** Automatic correction can modify artwork as you edit it; use *Correct Selection* for explicit control. Saved live effects retain their last result without the plugin but stop following edits. Some mixed-stroke text groups are intentionally left separate, and their shared cavities remain open.

**InDesign changes viewing and exports, not the document's contents.** Corrections require the plugin on the viewing machine. Send a PDF exported with StrokeMaster when a recipient does not have it installed. Panel settings apply to all open documents.

For workflows and optional InDesign scripts, see the [usage guide](docs/USING_STROKEMASTER.md). The release notes for [1.2.3](docs/RELEASE_1.2.3.md) and [1.2.2](docs/RELEASE_1.2.2.md) (Illustrator), [1.2.1](docs/RELEASE_1.2.1.md) (InDesign), and [1.2.0](docs/RELEASE_1.2.0.md) cover the fixes and remaining limitations, including the development InDesign prefix.

## Documentation and feedback

- [What to know before use](docs/WHAT_TO_KNOW.md)
- [What each switch fixes](docs/FEATURES.md)
- [Usage guide](docs/USING_STROKEMASTER.md)
- [Technical background, build routes, and verification](docs/TECHNICAL_BACKGROUND.md)
- [All documents, with the research and certification records](docs/README.md)
- [Report an issue](https://github.com/VulpesNexus/strokemaster/issues) — include the host version, relevant switches, and a minimal example you can share.

## License

[GPL-3.0-or-later](LICENSE), with an [Adobe SDK linking exception](LICENSE-EXCEPTION). Copyright © 2026 [Vixen420](https://github.com/VulpesNexus).
