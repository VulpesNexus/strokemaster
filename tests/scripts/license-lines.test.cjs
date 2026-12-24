const assert = require('node:assert/strict');
const test = require('node:test');
const fs = require('node:fs');
const path = require('node:path');

const plugin = path.join(__dirname, '..', '..', 'plugin');
// build_region_registration.py records this file's hash: it keeps its bytes.
const pinned = new Set(['Probe.cpp']);

test('every source file of the plugins names its license in its first lines', () => {
    const missing = [];
    for (const folder of ['source', 'ui', 'illustrator-probe']) {
        for (const name of fs.readdirSync(path.join(plugin, folder))) {
            if (!/\.(cpp|h|fr|rc)$/.test(name) || pinned.has(name)) continue;
            const head = fs.readFileSync(path.join(plugin, folder, name), 'utf8').split('\n').slice(0, 3).join('\n');
            if (!head.includes('SPDX-License-Identifier: GPL-3.0-or-later')) missing.push(folder + '/' + name);
        }
    }
    assert.deepEqual(missing, []);
});
