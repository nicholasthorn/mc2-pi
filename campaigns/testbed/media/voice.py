#!/usr/bin/env python3
"""Speak the lines of lines.txt with Kokoro (kokoro-onnx, Apache-2.0, runs
on the CPU) into voice/<id>.wav, one voice per speaker as cast.txt says.

lines.txt: id | speaker | text      cast.txt: speaker | voice | speed
A voice is a Kokoro voice name (af_*, am_* US, bf_*, bm_* UK). A line's
wav can be replaced by a real recording; build_media.sh takes whatever is
in voice/.

Setup, once (WSL or Linux; about 340 MB):
    python3 -m venv ~/kokoro/venv && ~/kokoro/venv/bin/pip install kokoro-onnx soundfile
    curl -LO https://github.com/thewh1teagle/kokoro-onnx/releases/download/model-files-v1.0/kokoro-v1.0.onnx
    curl -LO https://github.com/thewh1teagle/kokoro-onnx/releases/download/model-files-v1.0/voices-v1.0.bin
    (both into ~/kokoro)

pron.txt (optional, next to lines.txt): word or phrase | how to say it
Kokoro has no word list: a name it says wrongly is respelt here ("Kaio |
Kye-oh"), for the voice only. lines.txt keeps the real spelling, which the
subtitles show. Whole words, any case; the longest entry wins.

Each sentence is spoken on its own and the sentences joined with a short
pause (--gap): Kokoro reading two sentences in one breath stresses words
oddly ("While we DO, Blucher...").

usage: ~/kokoro/venv/bin/python voice.py [--kokoro DIR] [--only ID ...] [--dir MEDIA_DIR] [--gap S]
  (--dir ../mc2-campaigns/thorin/media speaks another campaign's lines)
"""

import argparse
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def table(path, fields):
    rows = []
    with open(path, encoding='utf-8') as f:
        for n, line in enumerate(f, 1):
            line = line.strip()
            if not line or line.startswith('#'):
                continue
            parts = [p.strip() for p in line.split('|', fields - 1)]
            if len(parts) != fields:
                sys.exit('%s:%d: expected %d fields separated by |' % (path, n, fields))
            rows.append(parts)
    return rows


def read_cast(path):
    """speaker -> (voice, speed)"""
    cast = {}
    for name, voice, speed in table(path, 3):
        try:
            cast[name] = (voice, float(speed))
        except ValueError:
            sys.exit('%s: %s: speed %r is not a number' % (path, name, speed))
    return cast


def read_pron(path):
    """[(pattern, respelling)], longest entry first; none when there is no file"""
    if not os.path.isfile(path):
        return []
    rows = sorted(table(path, 2), key=lambda r: -len(r[0]))
    for word, say in rows:
        if not word or not say:
            sys.exit('%s: %r: a word and how to say it' % (path, word or say))
    return [(re.compile(r'(?<!\w)%s(?!\w)' % re.escape(word), re.I), say) for word, say in rows]


def respell(text, pron):
    """text as it is given to the voice: each entry's word replaced, once"""
    if not pron:
        return text
    # one pass over the original text, so a respelling is never respelt again
    spans = []
    for pattern, say in pron:
        for m in pattern.finditer(text):
            if all(m.end() <= a or m.start() >= b for a, b, _ in spans):
                spans.append((m.start(), m.end(), say))
    out, at = [], 0
    for a, b, say in sorted(spans):
        out += [text[at:a], say]
        at = b
    return ''.join(out) + text[at:]


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--kokoro', default=os.path.expanduser('~/kokoro'),
                    help='directory with kokoro-v1.0.onnx and voices-v1.0.bin')
    ap.add_argument('--only', nargs='*', help='line ids to speak (default: all)')
    ap.add_argument('--dir', default=HERE,
                    help='media directory with cast.txt and lines.txt (default: the testbed\'s); '
                         'the wavs go to its voice/')
    ap.add_argument('--gap', type=float, default=0.35,
                    help='seconds of silence between sentences (0: the whole line in one breath)')
    args = ap.parse_args()

    cast = read_cast(os.path.join(args.dir, 'cast.txt'))
    lines = table(os.path.join(args.dir, 'lines.txt'), 3)
    pron = read_pron(os.path.join(args.dir, 'pron.txt'))
    for lid, speaker, _ in lines:
        if speaker not in cast:
            sys.exit('lines.txt: %s: no %s in cast.txt' % (lid, speaker))
    unknown = set(args.only or ()) - {lid for lid, _, _ in lines}
    if unknown:
        sys.exit('--only: no line %s in lines.txt' % ', '.join(sorted(unknown)))

    import numpy
    import soundfile
    from kokoro_onnx import Kokoro
    kokoro = Kokoro(os.path.join(args.kokoro, 'kokoro-v1.0.onnx'), os.path.join(args.kokoro, 'voices-v1.0.bin'))
    out = os.path.join(args.dir, 'voice')
    os.makedirs(out, exist_ok=True)
    for lid, speaker, text in lines:
        if args.only and lid not in args.only:
            continue
        voice, speed = cast[speaker]
        # the b* voices are British: speak them with British phonemes
        lang = 'en-gb' if voice.startswith('b') else 'en-us'
        text = respell(text, pron)
        parts = re.split(r'(?<=[.!?])\s+', text) if args.gap > 0 else [text]
        parts = [p for p in parts if p] or [text]
        spoken = []
        for i, part in enumerate(parts):
            samples, rate = kokoro.create(part, voice=voice, speed=speed, lang=lang)
            if i:
                spoken.append(numpy.zeros(int(args.gap * rate), samples.dtype))
            spoken.append(samples)
        samples = numpy.concatenate(spoken)
        soundfile.write(os.path.join(out, lid + '.wav'), samples, rate, subtype='PCM_16')
        print('%-8s %-8s %-11s %.1fs' % (lid, speaker, voice, len(samples) / rate))


if __name__ == '__main__':
    main()
