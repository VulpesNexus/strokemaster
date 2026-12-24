// Slanted shapes and frames among two overlapping frames of one story, exported with StrokeMaster
// at its defaults ('on') and off ('off').
//
// The upper frame's Outside stroke covers part of the lower frame's letters. StrokeMaster holds
// that stroke back from a letter, unless something painted after the letter and before the stroke
// may lie over the letter: the letter then keeps InDesign's order, and must look as with the
// plugin off.
//
//   A  an empty shape with a border, stacked between the two frames, or beneath or above both. Its
//      whole box counts, whatever its form.
//   B  the border is the upper frame's own. InDesign paints a text frame's border after its text,
//      so nothing lies in between.
//   C  the border is the lower frame's own, painted over its letters. A path of four straight
//      segments counts as four strips along the edges of its box, unless the frame is turned; any
//      other path counts as its whole box. A rectangle's border is therefore noticed where it
//      touches a letter, a slanted or open one through a letter is not, and an oval's or a turned
//      frame's counts for every letter in its box. A build for 1.2.2 counted slanted and open paths
//      as whole boxes, too; it was not released, because exports then lost the letters of C2 to C4
//      (docs/ROUTE_X_1.2.2_2026-12-25.md).
//
// Each cell's manifest entry says what is expected of the lower frame's letters: 'whole' (the
// stroke held back) or 'as InDesign'. tools/measure_slanted_frames.py compares the exports.
//
// Arguments: ISE_ARGS.out (folder), ISE_ARGS.settings (the switches' file); run it with
// run-id-examples.ps1 -Script build-slanted-frames.jsx. The document is saved as
// slanted-frames.indd and taken out of InDesign's Open Recent list again. Pure ASCII.
(function () {
    var lib = $.global.ISE_LIB;
    $.evalFile(new File(new File($.fileName).parent.fsName + '/cert-lib.jsx'));
    var cert = $.global.ISE_CERT;
    var COLS = 4, ROWS = 5, CW = 200, CH = 165, W = 2 * 10 + COLS * CW, H = 20 + ROWS * CH;
    var SIZE = 40, MIDDLE = 9;   // the letters' size, and half the height of a small letter

    return lib.run(function () {
        var out = lib.args.out, sf = new File(lib.args.settings);
        new Folder(out).create();
        var doc = lib.track(app.documents.add(false));
        var vp = doc.viewPreferences;
        vp.horizontalMeasurementUnits = MeasurementUnits.POINTS;
        vp.verticalMeasurementUnits = MeasurementUnits.POINTS;
        vp.rulerOrigin = RulerOrigin.PAGE_ORIGIN;
        doc.documentPreferences.facingPages = false;
        doc.documentPreferences.pageWidth = W;
        doc.documentPreferences.pageHeight = H;
        doc.zeroPoint = [0, 0];
        var page = doc.pages[0];
        page.marginPreferences.properties = { top: 0, left: 0, bottom: 0, right: 0 };
        var ink = lib.color(doc, 'SF ink', [90, 75, 15, 40]), amber = lib.color(doc, 'SF stroke', [0, 45, 100, 0]);
        var green = lib.color(doc, 'SF border', [85, 10, 100, 10]), none = doc.swatches.itemByName('None');
        var lowerIds = [], upperIds = [], shapeIds = [], labelIds = [], cells = [];

        // The story's two paragraphs, one in each frame.
        function fill(lower, upper, text) {
            lower.nextTextFrame = upper;
            lower.parentStory.contents = text;
            var t = lower.parentStory.texts[0];
            t.appliedFont = lib.FONT; t.pointSize = SIZE; t.leading = SIZE; t.hyphenation = false;
            t.fillColor = ink; t.strokeColor = amber; t.strokeWeight = 8;
            t.strokeAlignment = TextStrokeAlign.OUTSIDE_ALIGNMENT; t.endJoin = EndJoin.ROUND_END_JOIN;
            lower.parentStory.paragraphs[1].startParagraph = StartParagraph.NEXT_FRAME;
            doc.recompose();
        }
        function border(item) {
            item.fillColor = none; item.strokeColor = green; item.strokeWeight = 2;
            item.strokeAlignment = StrokeAlignment.CENTER_ALIGNMENT;
            return item;
        }
        function path(form) {
            var p = page.polygons.add();
            p.paths[0].entirePath = form.path;
            p.paths[0].pathType = form.open ? PathType.OPEN_PATH : PathType.CLOSED_PATH;
            p.textWrapPreferences.textWrapMode = TextWrapModes.NONE;
            return p;
        }
        // first: where the first baseline lies below the frame's top.
        function asText(f, first) {
            f.textFramePreferences.insetSpacing = 0;
            f.textFramePreferences.firstBaselineOffset = FirstBaseline.FIXED_HEIGHT;
            f.textFramePreferences.minimumFirstBaselineOffset = first;
            return f;
        }
        function frame(b, first) { return asText(page.textFrames.add({ geometricBounds: b }), first); }
        function frameOf(form, first) {
            var p = path(form), id = p.id;
            p.contentType = ContentType.TEXT_TYPE;
            var f = doc.textFrames.itemByID(id);
            if (!f.isValid) { throw new Error('the path did not become a text frame'); }
            return asText(f, first);
        }
        function letters(f) {
            var r = [], c = f.lines[0].characters;
            for (var i = 0; i < c.length; i++) {
                if (/\s/.test(String(c[i].contents))) { continue; }
                r.push({ c: String(c[i].contents), x0: c[i].horizontalOffset, x1: c[i].endHorizontalOffset, baseline: c[i].baseline });
            }
            return r;
        }
        function middle(f, letter) {
            var l = letters(f);
            for (var i = 0; i < l.length; i++) { if (l[i].c === letter) { return (l[i].x0 + l[i].x1) / 2; } }
            throw new Error('no letter ' + letter);
        }
        function cell(key, what, expect, build) {
            var k = cells.length, x = 10 + (k % COLS) * CW, y = 10 + Math.floor(k / COLS) * CH;
            var rec = { key: key, what: what, expect: expect };
            cells.push(rec);
            try {
                var r = build(x, y);
                doc.recompose();
                if (r.lower.lines.length !== 1 || r.upper.lines.length !== 1) { throw new Error('lines: ' + r.lower.lines.length + ' and ' + r.upper.lines.length); }
                rec.lower = r.letters || letters(r.lower); rec.upper = letters(r.upper);
                rec.border = (r.shape || r.bordered || { geometricBounds: null }).geometricBounds;
                lowerIds.push(r.lower.id); upperIds.push(r.upper.id);
                if (r.shape) { shapeIds.push(r.shape.id); }
            } catch (e) { rec.buildError = e.message; lib.L(key + ' BUILD FAILED: ' + e.message + ' line ' + e.line); }
            var tag = page.textFrames.add({ geometricBounds: [y + CH - 18, x, y + CH - 2, x + CW - 8] });
            tag.contents = key + '  ' + what;
            var t = tag.parentStory.texts[0];
            t.appliedFont = lib.FONT; t.pointSize = 7; t.leading = 7.5; t.strokeColor = none; t.fillColor = ink;
            labelIds.push(tag.id);
            rec.bounds = [y, x, y + CH - 20, x + CW - 4];
        }

        // Paths of four straight segments in a box 170 wide and 110 or 120 high at x, y. up and down:
        // the ends of the left side. For A: cross, how far below y that side meets the w, so that the
        // box surrounds all four letters, and at, where the letters begin in the cell.
        function closed(up, right, below, down, cross, at) { return { path: [up, right, below, down], up: up, down: down, cross: cross, at: at }; }
        function rectangle(x, y) { return closed([x, y], [x + 170, y], [x + 170, y + 110], [x, y + 110], 0, 14); }
        function trapezoid(x, y) { return closed([x + 130, y], [x + 170, y], [x + 170, y + 110], [x, y + 110], 26, 50); }
        function diamond(x, y) { return closed([x + 85, y - 10], [x + 170, y + 50], [x + 85, y + 110], [x, y + 50], 8, 14); }
        function openPath(x, y) {
            return { path: [[x, y + 110], [x + 130, y], [x + 170, y], [x + 170, y + 110], [x + 30, y + 110]], open: true,
                     up: [x + 130, y], down: [x, y + 110], cross: 26, at: 50 };
        }
        // An ellipse in the diamond's box: four curved segments.
        function oval(x, y) {
            var a = 85, b = 60, cx = x + a, cy = y + 50, k = 0.5523;
            return { path: [[[cx - a * k, cy - b], [cx, cy - b], [cx + a * k, cy - b]], [[cx + a, cy - b * k], [cx + a, cy], [cx + a, cy + b * k]],
                            [[cx + a * k, cy + b], [cx, cy + b], [cx - a * k, cy + b]], [[cx - a, cy + b * k], [cx - a, cy], [cx - a, cy - b * k]]],
                     side: function (h) { var t = (h - cy) / b; return cx - a * Math.sqrt(Math.max(0, 1 - t * t)); } };
        }
        // Where the left side is at a height.
        function sideX(form, y) { return form.side ? form.side(y) : form.up[0] + (form.down[0] - form.up[0]) * (y - form.up[1]) / (form.down[1] - form.up[1]); }

        // ---- A: the shape is moved so that its left side passes through the middle of the w, or, for
        // the rectangle, so that it surrounds the letters without touching one.
        function between(form, when) {
            return function (x, y) {
                var f = form ? form(0, 0) : null, at = f ? f.at : 14, shape = null;
                var lower = frame([y + 5, x + at, y + 49, x + 196], 40);
                function add() {
                    if (!f) { return; }
                    var my = lower.lines[0].baseline - MIDDLE, mx = middle(lower, 'w');
                    shape = border(path(f));
                    shape.move(undefined, form === rectangle ? [x + 7, y + 12] : [mx - sideX(f, f.cross), my - f.cross]);
                }
                lower.contents = 'ogwa';
                var t = lower.parentStory.texts[0];
                t.appliedFont = lib.FONT; t.pointSize = SIZE; t.leading = SIZE;
                doc.recompose();
                if (when !== 'above') { add(); }
                if (when === 'beneath') { shape.sendToBack(); }
                var upper = frame([y + 27, x + at - 4, y + 90, x + 196], 40);
                if (when === 'above') { add(); }
                fill(lower, upper, 'ogwa\rfjord');
                return { lower: lower, upper: upper, shape: shape };
            };
        }
        // ---- B: "wa" is moved to where the upper frame's left side passes through the middle of the w,
        // near the H, whose stroke reaches over it. An oval's line begins farther from its side, so the
        // letters stand 7 pt closer to it, and the side passes through the left part of the w.
        function upperBorder(form) {
            return function (x, y) {
                var lower = frame([y, x, y + 44, x + 100], 40), f = form(x + 12, y + 14), upper = border(frameOf(f, 40));
                fill(lower, upper, 'wa\rHjo');
                if (form === rectangle) { lower.parentStory.paragraphs[1].leftIndent = 5; doc.recompose(); }
                var base = upper.lines[0].baseline - 14, b = lower.geometricBounds;
                var dx = sideX(f, base - MIDDLE) - middle(lower, 'w') + (form === oval ? 7 : 0), dy = base - lower.lines[0].baseline;
                lower.geometricBounds = [b[0] + dy, b[1] + dx, b[2] + dy, b[3] + dx];
                return { lower: lower, upper: upper, bordered: upper };
            };
        }
        // ---- C: "wago" in a frame of its own form. With a first baseline offset of 0, InDesign sets the
        // baseline where the line fits between the slanted sides, so the letters stand above that
        // place and the left side passes through the w. The letters in a rectangle or an oval stay
        // clear of its border; a rectangle's can be raised onto its top edge. turn: degrees by which
        // the frame is turned, counterclockwise around its center.
        function lowerBorder(form, stroked, crossed, turn) {
            return function (x, y) {
                var f = form(x + 12, y + 14), square = form === rectangle, clear = square || form === oval;
                var lower = border(frameOf(f, square ? 28 : (clear ? 50 : 0)));
                if (!stroked) { lower.strokeColor = none; }
                var upper = frame([y + 30, x + 40, y + 120, x + 190], 40);
                fill(lower, upper, 'wago\rfjord');
                var line = lower.parentStory.paragraphs[0];
                if (square) { line.leftIndent = 40; if (crossed) { line.baselineShift = 28 - MIDDLE; } }
                doc.recompose();
                var own = letters(lower), w = own[0], side = sideX(f, w.baseline - MIDDLE);
                if (!clear && !(side > w.x0 + 3 && side < w.x1 - 3)) { throw new Error('the side misses the w: ' + side + ', ' + w.x0 + ' to ' + w.x1); }
                if (form === oval && side > w.x0 - 5) { throw new Error('the oval is not clear of the w: ' + side + ', ' + w.x0); }
                if (turn) { own = turned(lower, own, turn); w = own[0]; }
                // The upper frame's line: 22 pt below the letters, beginning 4 pt to their left.
                var top = w.baseline + 22 - 40;
                upper.geometricBounds = [top, w.x0 - 4, top + 60, w.x0 + 96];
                return { lower: lower, upper: upper, bordered: lower, letters: turn ? own : null };
            };
        }
        // Turns a frame around its center; returns where its letters, given for the upright frame, are then.
        function turned(f, own, degrees) {
            var b = f.geometricBounds, cx = (b[1] + b[3]) / 2, cy = (b[0] + b[2]) / 2, a = degrees * Math.PI / 180, r = [];
            f.transform(CoordinateSpaces.PASTEBOARD_COORDINATES, AnchorPoint.CENTER_ANCHOR,
                app.transformationMatrices.add({ counterclockwiseRotationAngle: degrees }));
            for (var i = 0; i < own.length; i++) {
                var dx = (own[i].x0 + own[i].x1) / 2 - cx, dy = own[i].baseline - MIDDLE - cy, half = (own[i].x1 - own[i].x0) / 2;
                var mx = cx + dx * Math.cos(a) + dy * Math.sin(a), my = cy - dx * Math.sin(a) + dy * Math.cos(a);
                r.push({ c: own[i].c, x0: mx - half, x1: mx + half, baseline: my + MIDDLE });
            }
            return r;
        }

        var WHOLE = 'whole', ORDER = 'as InDesign';
        cell('A0', 'nothing between the frames', WHOLE, between(null, 'between'));
        cell('A1', 'an empty rectangle between the frames, its border clear of the letters', ORDER, between(rectangle, 'between'));
        cell('A2', 'an empty diamond between the frames, one side through the w', ORDER, between(diamond, 'between'));
        cell('A3', 'an empty trapezoid between the frames, one side through the w', ORDER, between(trapezoid, 'between'));
        cell('A4', 'an open path of four straight segments between the frames', ORDER, between(openPath, 'between'));
        cell('A5', 'the diamond beneath both frames', WHOLE, between(diamond, 'beneath'));
        cell('A6', 'the diamond above both frames', WHOLE, between(diamond, 'above'));
        cell('B0', 'the upper frame is a rectangle, its border through the w', WHOLE, upperBorder(rectangle));
        cell('B1', 'the upper frame is a diamond, its border through the w', WHOLE, upperBorder(diamond));
        cell('C0', 'the lower frame is a rectangle, its border clear of the letters', WHOLE, lowerBorder(rectangle, true, false));
        cell('C1', 'the lower frame is a rectangle, its border through the letters', ORDER, lowerBorder(rectangle, true, true));
        cell('C2', 'the lower frame is a diamond, its border through the w', WHOLE, lowerBorder(diamond, true, false));
        cell('C3', 'the lower frame is a trapezoid, its border through the w', WHOLE, lowerBorder(trapezoid, true, false));
        cell('C4', 'the lower frame is an open path of four straight segments, its border through the w', WHOLE, lowerBorder(openPath, true, false));
        cell('C5', 'the lower frame is the diamond without a border', WHOLE, lowerBorder(diamond, false, false));
        cell('B2', 'the upper frame is an oval, its border through the w', WHOLE, upperBorder(oval));
        cell('C6', 'the lower frame is an oval, its border clear of the letters', ORDER, lowerBorder(oval, true, false));
        cell('C7', 'the lower frame is a rectangle turned by 3 degrees, its border clear of the letters', ORDER, lowerBorder(rectangle, true, false, 3));

        // Saved for a look by eye; the entry it takes in Open Recent goes at the end, when it is closed.
        var file = new File(out + '/slanted-frames.indd'), recent = app.generalPreferences.openRecentLength;
        if (recent < 30) { app.generalPreferences.openRecentLength = recent + 1; }
        doc.save(file);

        var had = sf.exists, old = '';
        if (had) { sf.encoding = 'UTF-8'; sf.open('r'); old = sf.read(); sf.close(); }
        function settings(text) {
            sf.encoding = 'UTF-8'; sf.lineFeed = 'Unix';
            sf.open('w'); sf.write('# slanted frames\n' + text); sf.close();
            $.sleep(1500);   // a new write time, which the engine compares at each spread
        }
        var outputs = [{ kind: 'pdf', preset: '[High Quality Print]', overrides: {}, file: 'hqp.pdf' },
                       { kind: 'pdf', preset: '[PDF/X-4:2008]', overrides: {}, file: 'x4.pdf' },
                       { kind: 'pdf', preset: '[PDF/X-1a:2001]', overrides: {}, file: 'x1a.pdf' },
                       { kind: 'png', ppi: 600, file: 'png600.png' },
                       { kind: 'eps', file: 'eps.eps' },
                       { kind: 'ps', flattener: '[High Resolution]', file: 'pshigh.ps' }];
        function write(folder, list, background) {
            var rec = { outputs: [] };
            cert.writeOutputs(doc, { outDir: out + '/' + folder, outputs: list }, rec);
            for (var i = 0; i < rec.outputs.length; i++) {
                if (rec.outputs[i].error || !(rec.outputs[i].bytes > 0)) { lib.L('ERROR ' + folder + '/' + rec.outputs[i].file + ': ' + rec.outputs[i].error); }
            }
            if (background) {
                doc.asynchronousExportFile(ExportFormat.PDF_TYPE, new File(out + '/' + folder + '/background.pdf'), false,
                    app.pdfExportPresets.itemByName('[High Quality Print]')).waitForTask();
            }
            lib.L(folder + ' exported');
        }
        function items(ids) { var r = []; for (var i = 0; i < ids.length; i++) { r.push(doc.pageItems.itemByID(ids[i]).getElements()[0]); } return r; }
        // A border hidden here turns white: with none, its frame's text would move by half its weight.
        function paint(ids, color, bordered) {
            var f = items(ids);
            for (var i = 0; i < f.length; i++) {
                f[i].texts[0].strokeColor = none; f[i].texts[0].fillColor = color;
                if (!bordered && f[i].strokeWeight > 0) { f[i].strokeColor = doc.swatches.itemByName('Paper'); }
            }
        }
        function hide(ids) { var f = items(ids); for (var i = 0; i < f.length; i++) { f[i].visible = false; } }
        var flat = [outputs[0], outputs[3]];
        try {
            settings(''); write('on', outputs, true);
            settings('enabled=0\n'); write('off', outputs, true);
            // What may be compared: the borders, the lower letters, and the upper letters, each alone.
            hide(labelIds);
            paint(lowerIds, none, true); paint(upperIds, none, true); write('borders', flat, false);
            hide(shapeIds);
            paint(upperIds, none, false); paint(lowerIds, ink, false); write('lower', flat, false);
            paint(lowerIds, none, false); paint(upperIds, ink, false); write('upper', flat, false);
        } finally {
            if (had) { sf.encoding = 'UTF-8'; sf.lineFeed = 'Unix'; sf.open('w'); sf.write(old); sf.close(); } else { sf.remove(); }
            doc.close(SaveOptions.NO);
            try { app.removeFileFromRecentFiles(file); } catch (e) { lib.L('not taken out of Open Recent: ' + e.message); }
            app.generalPreferences.openRecentLength = recent;
        }
        lib.writeText(out + '/slanted-frames.json', lib.toJSON({ app: app.version, page: [W, H], cells: cells }));
    });
})();
