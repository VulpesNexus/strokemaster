# Certification of Illustrator 1.2.3, 2026-12-27

The two released Illustrator plugins of version 1.2.3 (build label *region-prep-57*), run by script in Illustrator 2026 (30.8.3, plugin `5cb56f83`) and Illustrator 2027 (31.0.1, plugin `2bc444db`), on hidden desktops with synthetic documents. Nobody looked at them by hand in either program.

Version 1.2.3 changes the commands *Align Selection Outside*, *Align Selection Inside*, and *Restore Alignment*, and how automatic correction treats what they have aligned. So the question was twofold: do the commands do what they should, and is everything else as in [1.2.2](ILLUSTRATOR_CERTIFICATION_1.2.2_2026-12-25.md)?

## The commands

Test builds of the same source, without the new version number, went through a page of paths, rings, compound paths with open contours, single and threaded text, text with strokes of several colors, and dashed art. Each of the three commands was chosen alone and after the others, before and after a correction, with *Close holes* on, with edits and *Undo* in between, and on a file that 1.2.2 had aligned and saved. What no script reaches in the *Appearance* panel (an opacity, a hidden row, a dragged row, a fill of the text's own) was set by a test build with one more command.

- **129 comparisons in each year, the same result in both, none wrong.** Each compares what the plugin reads back and the exported page. 114 are as they should be.
- **The other 15 are small remainders.** Fourteen are as in 1.2.2:
  - After *Restore Alignment*, two shapes with an open contour keep the miter limit of the correction (79.5 pt² on this page), and so does text with strokes of two colors (5.8 pt²), until *Correct Selection*.
  - In a story group, *Restore Alignment* leaves the rows in another order; nothing of it shows.
  - *Inside* after *Outside* gives a shape with an open contour another miter limit than *Inside* chosen at once; nothing of it shows on this page.
  - Text with two outlines shows only the outer one once it is corrected. [What to know](WHAT_TO_KNOW.md#illustrator) says how to get both.
- **One remainder is new, and smaller than before.** A shape corrected with *Close holes* on, then set *Outside* and restored, shows the hole that *Close holes* had closed until the next *Correct Selection* (420 pt²). In 1.2.2, its outline stayed too thick there instead (3,596 pt²).

The released files themselves went through the alignment run of the certification, and through a shorter page with the faults corrected here: every check passes in both years.

## Everything else

The jobs of the [last round](ILLUSTRATOR_CERTIFICATION_1.2.2_2026-12-25.md#the-released-build-2026-12-26) ran with the released 1.2.2 and with 1.2.3: the certification, text that flows into another frame or leaves its group, edits by hand, *Undo*, every switch turned off and on, several documents, joined stories, and small cases such as hidden parts, masks, layers, and single characters. The certification of 1.2.2 is the one of December 26; everything else ran on the same day with both versions. Every value read back and every exported page was compared.

| | Illustrator 2026 | Illustrator 2027 |
| --- | --- | --- |
| Jobs | 93 | 93 |
| Values read back | 118,183 | 121,165 |
| Values that differ | 21 | 21 |
| Pages | 669 | 669 |
| Pages that differ | 3 | 3 |

All other pages are the same to the last pixel. The differences are the same in both years:

- **Six values and the three pages** belong to the page with the corrected commands and change as they should.
- **One value** is the order of rows that the plugin notes after *Restore Alignment*. The 24 pages of that job are the same.
- **Fourteen values** are Illustrator's default white and black, in Gray instead of RGB, read before anything is corrected. They come from the order in which the jobs ran: in the same order, 1.2.2 gives the same values in both years.

The round's own checks pass, too:

| | Illustrator 2026 | Illustrator 2027 |
| --- | --- | --- |
| Text that flows, edits by hand, *Undo* | 234 of 234 | 255 of 255 |
| Several stories and documents, small cases | 336 of 336 | 361 of 362 |
| Certification and alignment run | 75 of 75 | 75 of 75 |
| The commands | 17 of 17 | 17 of 17 |

The one check that fails in 2027 asks whether Illustrator crashed only at places already known (see below).

## Illustrator's own crashes

While the round ran with 1.2.3, Illustrator 2026 crashed 5 times in 98 runs of jobs and Illustrator 2027 crashed 18 times in 111, always while a script closed one document and made or opened the next. With 1.2.2, most of whose runs were in the morning of the same day, it was never in 59 and twice in 61. Every job has a complete result from a later try.

Because of that difference, both versions then ran in turn, in the same jobs and hours. In 2027, Illustrator crashed in 12 of 20 runs with the code of 1.2.2 (the released file in 4 of 10, the same with a few empty bytes added in 2 of 2, and a new build of the same source in 6 of 8), and in 11 of 16 with 1.2.3. In 2026, it crashed in 3 of 3 with either. So nothing points to the new version, though such numbers cannot rule out a small difference. Why the afternoon was so much worse than the morning is not known. In the crash records that were read, no call of the plugin was open; one crash was at a place not seen before.

## Not covered

- Work by hand, and how the corrections look on screen while someone works.
- What happens when Illustrator refuses a change: only the automated suites cover it.
- Bevel joins on threaded text whose group is given an alignment.
- Documents saved by 1.2.0: those of the last round are no longer at hand, so its five jobs that open them did not run again.
- Illustrator versions other than 30.8.3 and 31.0.1, and macOS.
