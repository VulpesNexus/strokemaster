"""Measure the slanted-frame test (tools/jsx/build-slanted-frames.jsx), without Adobe.

usage: measure_slanted_frames.py FOLDER --gs GSWIN64C --work ASCII_DIR [--label TEXT] [--output RECORD.json]

FOLDER holds one InDesign run: the exports with StrokeMaster at its defaults (on/) and off (off/), and the
lower letters, the upper letters, and the borders each exported alone (lower/, upper/, borders/). MuPDF
renders the PDFs, Ghostscript the EPS and PostScript, all at 600 dpi like InDesign's own PNG.

For each letter of the lower frame:
  lost_off, lost_on  its pixels that are not in its own color with the plugin off and on, among those that no
                     upper letter and no border covers, two pixels clear of any edge
  strips             (C) whether it lies on the four strips that a rectangle of the lower frame's size would
                     count as its border: a slanted border through a letter clear of them was missed up to 1.2.1
For each cell:
  changed            pixels that differ by more than 64 levels between on and off, where the difference is at
                     least three pixels wide; thinner ones are edges, which InDesign draws as text and the
                     plugin as paths
A cell passes when a letter loses pixels with the plugin off and, as expected, either none does with it on
('whole') or nothing changed ('as InDesign').
"""
import argparse
import hashlib
import json
import sys
from pathlib import Path

import numpy
import pymupdf
from PIL import Image
from scipy import ndimage

DPI = 600
K = DPI / 72
FAR = 64            # levels from the letters' color that count as another color
BORDER = 2          # the borders' weight, pt
OUTPUTS = ('hqp.pdf', 'background.pdf', 'x4.pdf', 'x1a.pdf', 'png600.png', 'eps.eps', 'pshigh.ps')


class Renders:
    def __init__(self, gs, work):
        self.gs, self.work = gs, Path(work)

    def __call__(self, path):
        if path.suffix == '.pdf':
            with pymupdf.open(path) as doc:
                pix = doc[0].get_pixmap(dpi=DPI, colorspace=pymupdf.csRGB, alpha=False)
                return numpy.frombuffer(pix.samples, numpy.uint8).reshape(pix.height, pix.width, 3).astype(numpy.int16)
        if path.suffix in ('.eps', '.ps'):
            import record_routew_print as printing
            path = printing.render(self.gs, self.work, path, path.parent.name + '-' + path.stem, DPI, path.suffix == '.eps')
        return numpy.asarray(Image.open(path).convert('RGB')).astype(numpy.int16)


def inked(image):
    return image.min(axis=2) < 128


def box(bounds, shape):
    y0, x0, y1, x1 = bounds
    return slice(max(0, int(y0 * K)), min(shape[0], int(y1 * K))), slice(max(0, int(x0 * K)), min(shape[1], int(x1 * K)))


def on_strips(ink, frame):
    """Whether a letter's ink (y0, x0, y1, x1, in points) meets a rectangle's border strips."""
    y0, x0, y1, x1 = frame
    w = BORDER
    strips = ((y0 - w, x0 - w, y0 + w, x1 + w), (y1 - w, x0 - w, y1 + w, x1 + w), (y0 - w, x0 - w, y1 + w, x0 + w), (y0 - w, x1 - w, y1 + w, x1 + w))
    return any(ink[0] <= s[2] and s[0] <= ink[2] and ink[1] <= s[3] and s[1] <= ink[3] for s in strips)


def measure(folder, render, label):
    manifest = json.loads((folder / 'slanted-frames.json').read_text(encoding='utf-8'))
    record = {'schema': 1, 'label': label, 'host': manifest['app'], 'dpi': DPI, 'outputs': {}, 'cells': []}
    rows = {}
    for cell in manifest['cells']:
        rows[cell['key']] = {'key': cell['key'], 'what': cell['what'], 'expect': cell['expect'], 'build_error': cell.get('buildError'), 'outputs': {}}
    masks = {}
    for name in OUTPUTS:
        kind = 'png600.png' if name.endswith('.png') else 'hqp.pdf'
        if kind not in masks:
            masks[kind] = {part: inked(render(folder / part / kind)) for part in ('lower', 'upper', 'borders')}
        on, off = render(folder / 'on' / name), render(folder / 'off' / name)
        height, width = (min(v) for v in zip(on.shape[:2], off.shape[:2], masks[kind]['lower'].shape))
        on, off = on[:height, :width], off[:height, :width]
        lower, upper, borders = (masks[kind][part][:height, :width] for part in ('lower', 'upper', 'borders'))
        free = ndimage.binary_erosion(lower, iterations=2) & ~ndimage.binary_dilation(upper | borders, iterations=2)
        difference = numpy.abs(on - off).max(axis=2) > FAR
        # The letters' color in this output, from the upper letters, which nothing covers.
        color = numpy.median(off[ndimage.binary_erosion(upper, iterations=2) & ~ndimage.binary_dilation(borders, iterations=2)], axis=0)
        record['outputs'][name] = {'sha256': {s: hashlib.sha256((folder / s / name).read_bytes()).hexdigest() for s in ('on', 'off')}}
        for cell in manifest['cells']:
            if cell.get('buildError'):
                continue
            letters = []
            for letter in cell['lower']:
                at = box((letter['baseline'] - 24, letter['x0'], letter['baseline'] + 14, letter['x1']), (height, width))
                ink = lower[at]
                far = [numpy.abs(image[at] - color).max(axis=2) > FAR for image in (off, on)]
                ys, xs = numpy.nonzero(ink)
                bounds = [(at[0].start + ys.min()) / K, (at[1].start + xs.min()) / K, (at[0].start + ys.max()) / K, (at[1].start + xs.max()) / K]
                row = {'letter': letter['c'], 'pixels': int(ink.sum()), 'lost_off': int((far[0] & free[at]).sum()), 'lost_on': int((far[1] & free[at]).sum())}
                if cell['key'].startswith('C') and cell['key'] != 'C5':
                    row['strips'] = bool(on_strips(bounds, cell['border']))
                letters.append(row)
            at = box(cell['bounds'], (height, width))
            changed = int(ndimage.binary_opening(difference[at], numpy.ones((3, 3))).sum())
            held = not any(r['lost_on'] for r in letters) if cell['expect'] == 'whole' else changed == 0
            rows[cell['key']]['outputs'][name] = {'pass': held and any(r['lost_off'] for r in letters), 'changed': changed, 'letters': letters}
    for row in rows.values():
        row['verdict'] = 'NOT BUILT' if row['build_error'] else 'PASS' if all(o['pass'] for o in row['outputs'].values()) else 'FAILED'
        record['cells'].append(row)
    return record


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('folder', type=Path)
    parser.add_argument('--gs', required=True)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--label', default='')
    parser.add_argument('--output', type=Path)
    args = parser.parse_args(argv)
    if not str(args.work).isascii():
        parser.error('--work must be an ASCII path')
    record = measure(args.folder, Renders(args.gs, args.work), args.label)
    if args.output:
        args.output.write_bytes((json.dumps(record, indent=1, ensure_ascii=False) + '\n').encode('utf-8'))
    for row in record['cells']:
        print(row['key'], row['verdict'], '(%s)' % row['expect'], row['what'])
        for name, out in row['outputs'].items():
            print('   %-15s changed %6d ' % (name, out['changed']), '  '.join('%s %d>%d%s' % (
                r['letter'], r['lost_off'], r['lost_on'], ' on a strip' if r.get('strips') else '') for r in out['letters']))
    return 0 if all(row['verdict'] == 'PASS' for row in record['cells']) else 1


if __name__ == '__main__':
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    sys.exit(main())
