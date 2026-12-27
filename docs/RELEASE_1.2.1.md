# StrokeMaster 1.2.1 (InDesign)

Two Windows x64 downloads are available in [one release](https://github.com/VulpesNexus/strokemaster/releases/tag/v1.2.1), one per InDesign version, because an InDesign plugin loads only in the version it was built for:

- **InDesign 2026:** *StrokeMaster-1.2.1-InDesign-2026-Windows-x64.zip*, tested on InDesign 21.6.1.
- **InDesign 2027:** *StrokeMaster-1.2.1-InDesign-2027-Windows-x64.zip*, tested on InDesign 22.0.1. This is the first download for InDesign 2027.

Each includes the engine and the StrokeMaster panel. The Illustrator plugin is not part of this release; its current version is [1.2.3](RELEASE_1.2.3.md).

## What changed

With 1.2.0, a document whose text was composed while the plugin was installed kept the plugin's name and ID when saved. The document opened without the plugin and without a warning, and nothing else in it changed, but a plugin that says it leaves documents alone should leave nothing in them. The cause was one answer the plugin gave InDesign about its drawing bounds; 1.2.1 no longer gives it, and documents saved with 1.2.1 carry no trace of the plugin. A document already saved with 1.2.0 keeps the record it has.

Nothing else changes: on the certification corpus, every measured output of 1.2.1 equals that of the build before the fix, and closed holes across frames draw the same on screen in a hand comparison. The [results](ROUTE_X_INDESIGN_22_2026-12-12.md) cover the fault, its cause, and the certification of 1.2.1 on both InDesign versions.

## Installing

Quit InDesign and follow *INSTALL.txt* inside the archive for the InDesign version in use. Replace both plugin folders of 1.2.0, keeping only one installed copy. The archives include licenses, corresponding-source links, and manifests; *SHA256SUMS.txt* verifies the downloads. The packaged binaries are the certified builds, byte for byte. Adobe SDK files, debug symbols, private fixtures, and test logs are excluded.

Read [what to know](WHAT_TO_KNOW.md) before use. These are unsigned native packages, not Marketplace installers. The InDesign prefix remains the unassigned development value `0x5A200`; this release does not establish Adobe allocation or eliminate conflicts with another plugin using that prefix. macOS and other InDesign versions are not certified.
