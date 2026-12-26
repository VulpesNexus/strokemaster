// The test page of a Mac test build of StrokeMaster for Illustrator (packed as "1 Test page.jsx" by build-mac.sh). Run it with
// File > Scripts > Other Script: it opens a new document with five numbered samples, each of which Correct Selection changes
// visibly with the switches as they are at first. It needs nothing but Illustrator, and works in any language: no name of a
// swatch, a layer, or a document profile is used. Documents that are open already are left alone.
//   1  text in one frame                    4  points past the miter limit, and a spike at an inner corner
//   2  threaded text in two frames          5  overlapping contours with a dashed stroke
//   3  letters as outlines
// The captions are on a locked layer, so that Select > All takes the samples only. ASCII.
(function () {
    var W = 612, H = 792, LEFT = 40, RIGHT = 340;
    var testing = !!$.global.ISE_REGION_ARGS;   // set by the tests only: then the script returns what it did

    function color(r, g, b) { var c = new RGBColor(); c.red = r; c.green = g; c.blue = b; return c; }
    var FILL = color(30, 60, 160), STROKE = color(240, 150, 30), GRAY = color(80, 80, 80);

    // Myriad Pro comes with Illustrator. If it is missing, the page takes another font, and says so.
    var wanted = ['MyriadPro-Regular', 'Helvetica', 'ArialMT', 'TimesNewRomanPSMT'], font = null, i;
    for (i = 0; i < wanted.length && !font; i++) { try { font = app.textFonts.getByName(wanted[i]); } catch (none) {} }
    if (!font) font = app.textFonts[0];

    function page() {
        // add() can fail once many sizes were used (seen on 2026-10-15). The first document profile works then, whatever it is called.
        try { return app.documents.add(DocumentColorSpace.RGB, W, H); } catch (e) {
            var p = new DocumentPreset(); p.colorMode = DocumentColorSpace.RGB; p.width = W; p.height = H; p.units = RulerUnits.Points;
            return app.documents.addDocument(app.startupPresetsList[0], p);
        }
    }
    var doc = page();
    doc.artboards[0].artboardRect = [0, H, W, 0];
    var samples = doc.layers[0], captions = doc.layers.add();

    function caption(text, left, top, size) {
        var t = captions.textFrames.add(), a = null;
        t.contents = text;
        a = t.textRange.characterAttributes;
        a.textFont = font; a.size = size || 10; a.fillColor = GRAY; a.strokeColor = new NoColor();
        t.position = [left, top];
    }
    function letters(range, size, leading, weight) {
        var a = range.characterAttributes;
        a.textFont = font; a.size = size; a.autoLeading = false; a.leading = leading;
        a.fillColor = FILL; a.strokeColor = STROKE; a.strokeWeight = weight;
    }
    function paint(path, weight, limit, dashes) {
        path.closed = true;
        path.filled = true; path.fillColor = FILL;
        path.stroked = true; path.strokeColor = STROKE; path.strokeWidth = weight;
        path.strokeJoin = StrokeJoin.MITERENDJOIN; path.strokeMiterLimit = limit; path.strokeDashes = dashes || [];
    }

    caption('StrokeMaster for Illustrator on the Mac: test page', LEFT, H - 24, 15);
    if (font.name !== wanted[0]) caption('The font Myriad Pro is missing here. This page uses ' + font.name + ' instead, so it differs from the picture.', LEFT, H - 46);

    caption('1   At first, the strokes cover the letters. Corrected, they lie behind all letters.', LEFT, H - 64);
    var one = samples.textFrames.pointText([LEFT, H - 118]);
    one.contents = 'Wavy maze\rType here';
    letters(one.textRange, 52, 42, 8);
    one.name = 'Sample 1';

    caption('2   One text in two frames. At first, the lower line also covers the upper one. Corrected, all strokes lie behind all letters.', LEFT, H - 186);
    var two = samples.textFrames.areaText(samples.pathItems.rectangle(H - 204, LEFT, 330, 58));
    two.nextFrame = samples.textFrames.areaText(samples.pathItems.rectangle(H - 234, LEFT + 12, 330, 70));
    two.contents = 'Many waves move away';
    letters(two.story.textRange, 48, 36, 8);
    two.name = 'Sample 2';
    two.nextFrame.name = 'Sample 2, second frame';

    // A heavy stroke, because the plugin trims a corner only where an edge beside it is shorter than half of it. The plain letters lie on top.
    caption('3   Letters as outlines. At first, their sharp corners end in points. Corrected, the points are rounded off.', LEFT, H - 296);
    function outlines(weight) {
        var t = samples.textFrames.pointText([LEFT + 10, H - 398]);
        t.contents = 'K x k';
        letters(t.textRange, 84, 84, weight);
        if (!weight) t.textRange.characterAttributes.strokeColor = new NoColor();
        return t.createOutline();
    }
    outlines(20).name = 'Sample 3';
    outlines(0).name = 'Sample 3, letters on top';

    caption('4   At first, the points of the star are cut off, and a point\r     sticks out of the flag, on its left. Corrected, the star has\r     whole points, and the flag has none.', LEFT, H - 426);
    var star = samples.pathItems.star(LEFT + 100, H - 556, 56, 12.5, 5), x = LEFT + 50, y = H - 662, flag = samples.pathItems.add();
    paint(star, 9, 4);
    star.name = 'Sample 4';
    flag.setEntirePath([[x, y], [x + 140, y], [x + 140, y - 18], [x + 7, y - 32], [x + 140, y - 46], [x + 140, y - 64], [x, y - 64]]);
    paint(flag, 8, 10);
    flag.name = 'Sample 4, flag';

    caption('5   Two squares as one shape, with a dashed stroke. At\r     first, dashes run through the middle, too. Corrected,\r     they follow the outline only.', RIGHT, H - 426);
    var squares = samples.compoundPathItems.add(), side = 100, by = 50;
    x = RIGHT + 30; y = H - 492;
    squares.pathItems.add().setEntirePath([[x, y], [x + side, y], [x + side, y - side], [x, y - side]]);
    x += by; y -= by;
    squares.pathItems.add().setEntirePath([[x, y], [x + side, y], [x + side, y - side], [x, y - side]]);
    for (i = 0; i < 2; i++) { squares.pathItems[i].evenodd = false; paint(squares.pathItems[i], 8, 4, [16, 8]); }
    squares.name = 'Sample 5';

    captions.locked = true;
    doc.activeLayer = samples;
    doc.selection = null;
    app.redraw();
    return testing ? 'DONE|font ' + font.name : undefined;
})();
