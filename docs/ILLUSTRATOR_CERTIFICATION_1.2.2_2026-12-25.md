# Certification of Illustrator 1.2.2, 2026-12-25

The two Illustrator plugins of version 1.2.2 (build label *region-prep-52*), run by script in Illustrator 2026 (30.8.3, plugin `fc70f423`) and Illustrator 2027 (31.0.1, plugin `ef6c1179`), on a hidden desktop with synthetic documents. Nobody looked at them by hand in either program. The [runner](ILLUSTRATOR_TEXT_ROUTE_2026-10-30.md#certification-runner) has grown to 33 jobs since it was described.

**This record is about *region-prep-52*, which was not released.** The faults [found on the way](#found-on-the-way) are corrected in *region-prep-53* and in the builds that follow it, *region-prep-55* and *region-prep-56*, all version 1.2.2. The released build, still labeled *region-prep-56*, was [certified on December 26, 2026](#the-released-build-2026-12-26).

## Result

- **Both years agree.** Every measured value is the same in Illustrator 2026 and 2027, and the 171 exported PDFs of the jobs other than the census render alike at 300 dpi.
- **Against the last baseline, 51 lines differ, all of them explained below.** That baseline, *region-prep-43*, is older than the glyph-tip fills. The new one is [*illustrator-certification-baseline-prep52.json*](../tests/audit/results/illustrator-certification-baseline-prep52.json), from the run in Illustrator 2026; the run in 2027 passes against it without a failed line.
- **The alignment commands measure as before.** *ai-native-align.jsx* gives the same answers and the same areas in both years as in the last run on 30.8.2.
- **Three faults of the tip fills were found on the way.** They are listed under [Found on the way](#found-on-the-way). An unchanged number in the baseline does not mean that they are gone.

## The lines that differ

"Seen" says how each cause was established. The older pictures are those of *region-prep-44*, which passed against the old baseline.

| Lines | Change | Cause | Seen |
| --- | --- | --- | --- |
| 28: *story-\*-rgb*, *-cmyk*, and *-spot* (gate, damage, recolor, damage after the fix) | corrected across frames → refused and left as drawn | Mixed strokes across frames are no longer grouped while *No miter spikes in live text* or *Close holes* is on, because the group's fill would cover the tip fills ([what to know](WHAT_TO_KNOW.md#illustrator)). 1.2.0 does the same. | The refusal reads `story.mixed-stroke-fields` in 1.2.0 and in 1.2.2. With that switch off, all the old values come back ([record](../tests/audit/results/illustrator-certification-prep52-text-miter-off.json)). *Correct Selection* still corrects each frame by itself and leaves 54.7 pt² of 1,824.9 |
| 1: *refix* A, damage | 0 → 1,826 pt² | the same | the same; the other four cases do not change |
| 1: *story-kerber-rgb*, halo after the fix | 492 → 1,338 pt² | Closed paths of two points no longer keep a letter from being corrected: the font's splatter has many | 1.2.0 lowers the limit of 5 letters and measures 491; 1.2.2 lowers 16. The pictures show the spikes of the other letters gone |
| 8: halo of the other stories and of *correct-split4* | up by 36 to 151 pt² | Tip fills lie under the stroke, so its antialiased edge is drawn twice | No pixel differs by more than 48 levels of 255, but for specks of 1 pt² in all, at most |
| 2: *panel* rows, *switches* tooltips | 19 → 20, 18 → 19 | the *Flat tips* switch | the list of switches in the panel's source |
| 2: *switches* glyph tips, *p32* order of the fields | one or two more fills | the tip fills themselves | the style's fields as read back |
| 2: census 25, rotated by 10° | escaping up by 1.4 to 1.7 pt² | the doubled edge | no pixel differs by more than 48 levels |
| 7: census 12 and 13, *Round Corners* effect | escaping up by 4 to 23 pt², stray by 3 pt² | the tip fills do not follow the effect | the first fault below |

Kerberos Fang and Great Vibes also look different where no line fails: their tips are rounded, and the hollow rings that MuPDF draws around tiny contours are filled.

In the first run in 2027, the census drew the unfilled open squares of row 28 with a thin black line, before the plugin had touched them. Two further runs in fresh processes gave the result of 2026, so the baseline comparison uses a repeated census.

## Found on the way

These come from comparing the pictures. The census has no measure for the second and the third.

1. **The *Round Corners* effect loses its shape on letters, compound paths, and grouped shapes.** The tip fills are offset from the corners as they were before the effect, so squarer corners in the stroke's color show behind the rounded ones. 1.2.0 does the same, and does it on a lone shape too, which 1.2.2 leaves alone.
2. **An open contour of a letter or a compound path gets a line along its open side,** where Illustrator draws no stroke. Open filled paths in a group get small round ends. 1.2.0 does the same.
3. **Census 29, open contours that carry an Outside stroke, is drawn twice as wide outside as before.** Illustrator draws such a stroke centered, but since 1.2.2 the tip fills reach out by its whole width. This one is new. Only the census has produced it, in every run and in both years: in four smaller documents Illustrator dropped the alignment of an open contour, and the width was right.

The test plan of the version, run the same day with the same build, found one more:

4. **Threaded stories that overlap could not be joined once each had a group of its own.** *Correct Selection* and the *Across other text objects* switch left the groups apart, and the upper story's strokes covered the lower story's letters. Since *region-prep-52*, automatic correction gives every threaded story its own group, so every such pair was affected; in 1.2.0, only stories corrected one by one were.

*region-prep-53* corrects all four: there are no tip fills on open contours or under the *Round Corners* effect, and overlapping stories are joined, [with exceptions](WHAT_TO_KNOW.md#illustrator) such as a group or a text that was given an opacity of its own. Its automated suites, which run against an imitation of Illustrator, check each correction, and all four were seen to work in Illustrator 2026 and 2027 later the same day. The round found further faults, which *region-prep-55* was to correct. In Illustrator, its main correction did nothing: text that flows into a further frame still lost its stroke, because Illustrator reports no color for a stroke that is switched off, and the imitation did. *region-prep-56* reads that stroke from what is set on the characters, and the imitation reports it as Illustrator does ([release notes](RELEASE_1.2.2.md)). The baseline above keeps the raised values of census 12 and 13, and the comparison only reports rises, so the certification of the released build looks at these rows itself.

## The released build, 2026-12-26

The two released plugins (Illustrator 2026 `05cbe3b5`, Illustrator 2027 `4c597a82`) went through the same certification in Illustrator 2026 (30.8.3, build 30.8.3.7) and Illustrator 2027 (31.0.1, build 31.0.1.8), by script, on hidden desktops, with synthetic documents.

- **Both years pass and agree.** The comparison with the baseline above has two failed lines, explained next. The alignment commands give the same answers and areas as before. Between the years, no measured value differs, and neither do the 171 pages outside the census.
- **Two numbers of the census rise, and have to.** In row 12, the holes grow from 5.17 to 6.81 pt², and those of its text from 3.22 to 5.05. These are the numbers of *region-prep-43*: the wrong tip fills under the *Round Corners* effect had covered these gaps.
- **The faults above are gone.** Rows 12 and 13 (*Round Corners* effect) and 27 to 30 (open contours) look as they did before the tip fills. The other 65 rows look as in the run above.
- **Two jobs look different on purpose.** In *story-kerber-mixfill* and *story-kerber-uniform*, some tips reach further, by 127 pt² in all, and only to where Illustrator itself draws them: the tip fills of a story's group have the text's own miter limit from the first correction on.
- **One job had to be repeated.** The first census in Illustrator 2026 drew the unfilled open squares of row 28 with a thin black line before the plugin had touched them, as it had once in 2027 ([above](#the-lines-that-differ)).
- **How it ran.** The 25 jobs with stories shared one Illustrator per year instead of starting one each, with the same scripts and arguments, and the two years ran side by side. Jobs that ran both ways gave the same values and pages.
- **Illustrator itself died ten times during the whole round,** 3 times in 2026 and 7 times in 2027, and stood still once in 2026, mostly in jobs that make and close many documents within one script. No certification job was among them, and every job passed on a later try. With the builds before, it died no less often, and it dies that way without any plugin, too.

## Not covered

- How the corrections look on screen while someone works. The exports are PDF, PNG, and JPEG.
- The corrections of version 1.2.2 one by one: they have a test plan of their own, which the released build passed in both versions ([release notes](RELEASE_1.2.2.md)).
- Illustrator versions other than 30.8.3 and 31.0.1, and macOS.
