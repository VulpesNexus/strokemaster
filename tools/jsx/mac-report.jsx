// The report of a Mac test build of StrokeMaster for Illustrator (packed as "2 Report.jsx" by build-mac.sh). Run it with
// File > Scripts > Other Script. It asks Illustrator and the plugin for their versions, the system, the processor, the switches,
// and the counters, writes them to "StrokeMaster report.txt" on the desktop, and says where it is. It changes nothing, and asks for
// no name of a document, a folder, a font, or a person. ASCII.
(function () {
    var PLUGIN = 'StrokeMasterRegionProbe', NAME = 'StrokeMaster report.txt';
    var testing = $.global.ISE_REGION_ARGS;   // set by the tests only: then the file goes to outDir, and nothing is shown
    var lines = ['StrokeMaster for Illustrator on the Mac: report', ''], i;

    function ask(selector, input) { try { return String(app.sendScriptMessage(PLUGIN, selector, input || '')); } catch (none) { return ''; } }
    // The value of a key in an answer of the plugin (JSON, which ExtendScript does not read by itself).
    function value(json, key) {
        var m = new RegExp('"' + key + '":("[^"]*"|[^,{}\\[\\]]+)').exec(json);
        if (!m) return 'unknown';
        return m[1].charAt(0) === '"' ? m[1].substring(1, m[1].length - 1) : m[1];
    }
    // A block of counters, without the quotation marks.
    function block(json, key) {
        var m = new RegExp('"' + key + '":\\{([^{}]*)\\}').exec(json);
        return m ? m[1].replace(/"/g, '').replace(/:/g, ' ').replace(/,/g, ', ') : 'unknown';
    }

    var ui = ask('ui-status'), status = ask('status'), items = ui.split('{"item":').slice(1), answered = !!(ui || status);
    var now = new Date(), two = function (n) { return (n < 10 ? '0' : '') + n; };
    lines.push('Date: ' + now.getFullYear() + '-' + two(now.getMonth() + 1) + '-' + two(now.getDate()));
    lines.push('Illustrator: ' + app.version + ', ' + app.locale);
    lines.push('System: ' + $.os);
    lines.push('Processor: ' + (ui ? value(ui, 'processor') : 'unknown, since the plugin does not answer'));
    lines.push('Plugin: ' + (answered ? 'answers' : 'DOES NOT ANSWER'));
    if (answered) {
        lines.push('Test build: ' + value(ui, 'version') + ' (' + value(status || ui, 'build') + ')');
        lines.push('Menu: ' + (items.length ? items.length - 1 + ' entries under ' + value(items[0], 'text') : 'NOT THERE'));
        lines.push('Switches could be saved: ' + value(ui, 'saved').replace('true', 'yes').replace('false', 'NO'));
        lines.push('', 'Switches, as the menu shows them:');
        for (i = 0; i < items.length; i++) {
            if (!/^"(menu|correct|align-|restore|about)/.test(items[i]))
                lines.push((value(items[i], 'checked') === 'true' ? '  [x] ' : '  [ ] ') + value(items[i], 'text') + (value(items[i], 'enabled') === 'true' ? '' : ' (grayed out)'));
        }
        // The plugin counts anew each time that Illustrator starts. "Last correction" is that of Correct Selection, or of Correct automatically
        // where it corrected threaded text.
        lines.push('', 'Counters since Illustrator was started:');
        lines.push('  Correct Selection: chosen ' + value(ui, 'pressed') + ' times');
        lines.push('  last correction: ' + block(ui, 'correct'));
        var blocks = ['refix', 'nativeFix', 'align', 'appearance', 'closeHoles'];
        for (i = 0; i < blocks.length; i++) lines.push('  ' + blocks[i] + ': ' + block(status, blocks[i]));
    }

    function save(file) {
        file.encoding = 'UTF-8'; file.lineFeed = 'Unix';
        if (!file.open('w')) return false;
        var ok = file.write(lines.join('\n') + '\n');
        return file.close() && ok;
    }
    var file = new File((testing ? testing.outDir : Folder.desktop.fsName) + '/' + NAME), done = save(file);
    if (testing) return done ? 'DONE|' + (answered ? 'answered' : 'no answer') : 'FAIL|not written';
    if (done) alert('The report is on your desktop, in the file "' + NAME + '".\n\nPlease look through it before you send it.');
    else {
        // macOS asks whether Illustrator may use the desktop; when it may not, any other place that is chosen by hand will do.
        file = File.saveDialog('The report could not be put on the desktop. Where should it go?');
        alert(file && save(file) ? 'The report is where you chose.' : 'The report could not be written.');
    }
})();
