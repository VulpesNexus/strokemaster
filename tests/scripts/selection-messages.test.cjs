// The messages of the Illustrator scripts run by hand agree with their counts. No Adobe.
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const root = path.resolve(__dirname, '../../tools/jsx');
const read = name => fs.readFileSync(path.join(root, name), 'utf8').replace(/\r\n/g, '\n');

// Runs a script as its host test does (it returns its message), every count in the plugin's answer n.
function run(name, n, args = {}) {
    const block = keys => Object.fromEntries(keys.map(key => [key, n]));
    const answers = {
        'native-align': {align: {...block(['restored', 'native', 'profiled', 'doubled', 'typeOutside', 'offset', 'refused']), reasons: 'x'}},
        'native-route': {appearance: block(['styled', 'fillFirst'])},
        'native-fix': {nativeFix: block(['charLimits', 'pathLimits', 'reordered', 'pathfinder', 'dashes', 'dashRefused'])}
    };
    return vm.runInNewContext(read(name), {
        $: {global: {ISE_REGION_ARGS: args}},
        app: {documents: [{}], activeDocument: {selection: [{}]}, sendScriptMessage: (plugin, command) => JSON.stringify(answers[command])}
    });
}

test('align selection: restored, aligned, and refused items', () => {
    const name = 'strokemaster-align-selection.jsx';
    assert.match(run(name, 0, {align: 'restore'}), /: 0 items put back as they were\.$/);
    assert.match(run(name, 1, {align: 'restore'}), /: 1 item put back as it was\.\n1 left as it was \(x\)\.$/);
    assert.match(run(name, 2, {align: 'restore'}), /: 2 items put back as they were\.\n2 left as they were \(x\)\.$/);
    assert.match(run(name, 1, {align: 'outside'}), /1 open path one-sided, 1 compound path doubled beneath the fill, 1 type object stroked/);
    assert.match(run(name, 2, {align: 'outside'}), /2 open paths one-sided, 2 compound paths doubled beneath the fill, 2 type objects stroked/);
});

test('outside dashes: rewritten strokes, limits, and refusals', () => {
    const name = 'strokemaster-outside-dashes.jsx';
    assert.match(run(name, 0), /: 0 dashed Outside strokes rewritten .*; 0 miter limits set\.$/);
    assert.match(run(name, 1), /: 1 dashed Outside stroke rewritten .*; 1 miter limit set\.\n1 left as it was \(x\)\.$/);
    assert.match(run(name, 2), /: 2 dashed Outside strokes rewritten .*; 2 miter limits set\.\n2 left as they were \(x\)\.$/);
});

test('fix selection: every line', () => {
    const name = 'strokemaster-fix-selection.jsx';
    assert.match(run(name, 0), /0 text frames given .*\n0 character miter limits and 0 path miter limits set;/);
    assert.equal(run(name, 1).split('\n').slice(1).join('\n'),
        '1 text frame given an object-level stroke-behind, 1 a per-character one;\n' +
        '1 character miter limit and 1 path miter limit set;\n' +
        '1 Outside fill moved above the stroke, 1 Inside path united by Pathfinder Add;\n' +
        '1 dashed stroke aligned to corners.\n' +
        '1 dashed Inside or Outside stroke left as it is: Illustrator aligns dashes on Center strokes only.');
    assert.match(run(name, 2), /2 Outside fills moved above the stroke, 2 Inside paths united .*\n2 dashed strokes aligned .*\n2 dashed Inside or Outside strokes left as they are: /);
});

test('fix story: the summary sentence', () => {
    // The script needs a whole story to get there, so its summary is evaluated on its own.
    const source = read('strokemaster-fix-story.jsx');
    const count = /function count\(.*\n/.exec(source)[0];
    const sentence = /return finish\(summary, ([\s\S]*?)\);\n/.exec(source)[1];
    const say = (runs, visible, hidden, alone, skipped) => vm.runInNewContext(count + '(' + sentence + ')',
        {done: Array(runs), visible, hidden: Array(hidden), alone: Array(alone), skipped});
    assert.equal(say(1, 1, 1, 1, 0), 'StrokeMaster: 1 run of adjacent frames corrected; the visible item between them keeps its place; ' +
        '1 invisible item moved below the story; 1 frame alone between artwork corrected within itself.');
    assert.equal(say(2, 2, 2, 3, 1), 'StrokeMaster: 2 runs of adjacent frames corrected; the 2 visible items between them keep their place; ' +
        '2 invisible items moved below the story; 2 frames alone between artwork corrected within themselves; 1 refused.');
    assert.equal(say(2, 0, 0, 0, 0), 'StrokeMaster: 2 runs of adjacent frames corrected.');
});

test('no message of the entry-point scripts uses a parenthetical plural', () => {
    for (const name of fs.readdirSync(root).filter(file => /^(strokemaster|ise-split).*\.jsx$/.test(file))) {
        assert.doesNotMatch(read(name), /[a-z]\(s\)[ .,]/, name);
    }
});
