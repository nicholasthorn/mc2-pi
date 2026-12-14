#!/usr/bin/env python3
"""Make the stock warrior brains run on Magic's AI library (magic-brain-1.45).

The Magic Brain mod replaces data/missions/corebrain.abx, the ABL library
every warrior brain calls, with Magic's library 1.45. That library has no
coreAttackTactic, and its attack order is magicAttack, so the stock warrior
scripts in mission.fst stop the game when they compile against it. Magic's
FixABL tool rewrote the calls; the Vulkan remaster does the same when it
deploys the mod (scripts/deploy_payload.py, magic_brain_145, at c5bc87466).

This script does that for a mod folder here: it reads every warrior brain
(data/missions/warriors/*.abl, *.abi) named in the game folder's mission.fst
(a loose copy in the game folder, where there is one, as the game would),
rewrites coreAttack, coreAttackTactic and magicAttack calls to
magicAttack(<target>), and writes the result into the mod folder, where the
mod layer loads it ahead of the archive (MOD-FORMAT.md). Everything else in
a brain is left byte for byte, comments and strings included. Unchanged
brains are written too, so a stale copy from an older run never loads.

usage: magic_brain_compat.py --game DIR --mod DIR [--dry-run]

  --game     a stock game folder (its mission.fst holds the stock brains)
  --mod      the Magic Brain mod folder, e.g. DIR/mods/magic-brain-1.45
  --dry-run  list what would be written, write nothing

The brains come from the player's own game data and stay local, like the
mod itself.
"""

import argparse
import os
import re
import sys

from mc2x_import import Mc2xImportError, fst_data, fst_files

WARRIOR_DIR = 'data/missions/warriors/'

_CALL = re.compile(
    r'//[^\r\n]*|/\*.*?\*/|"[^"\r\n]*"|\b(coreAttackTactic|coreAttack|magicAttack|coreGuard|corePatrolDelayed'
    r'|corePatrol|coreEscort|coreWait)\s*\(', re.I | re.S)


def _skip(text, pos):
    """End of the string or comment starting at pos, or pos if none starts there."""
    if text.startswith('//', pos):
        end = text.find('\n', pos)
        return len(text) if end < 0 else end
    if text.startswith('/*', pos):
        end = text.find('*/', pos + 2)
        return len(text) if end < 0 else end + 2
    if text[pos] == '"':
        end = text.find('"', pos + 1)
        return len(text) if end < 0 else end + 1
    return pos


def _arguments(text, start):
    """(argument texts, index of the closing bracket) of the call opened at start - 1."""
    depth, args, arg_start, pos = 1, [], start, start
    while pos < len(text):
        skipped = _skip(text, pos)
        if skipped != pos:
            pos = skipped
            continue
        ch = text[pos]
        if ch == '(':
            depth += 1
        elif ch == ')':
            depth -= 1
            if depth == 0:
                args.append(text[arg_start:pos].strip())
                return args, pos
        elif ch == ',' and depth == 1:
            args.append(text[arg_start:pos].strip())
            arg_start = pos + 1
        pos += 1
    raise ValueError('unterminated ABL call')


def _migrate(text):
    out, copied = [], 0
    for match in _CALL.finditer(text):
        # Commented-out examples must stay comments, including block comments;
        # a call inside one already rewritten was rewritten with it.
        if match.group(1) is None or match.start() < copied:
            continue
        args, end = _arguments(text, match.end())
        if match.group(1).lower() in ('coreattack', 'coreattacktactic', 'magicattack'):
            out.append(text[copied:match.start()])
            out.append('magicAttack(' + _migrate(args[0]) + ')')
            copied = end + 1
    out.append(text[copied:])
    return ''.join(out)


def magic_brain_145(source):
    """FixABL's 1.45 call migration, preserving bytes outside the changed calls.

    Ported from the remaster's scripts/deploy_payload.py (c5bc87466). The
    original FixABL redirects coreAttack and coreAttackTactic; the other
    core orders keep their stock arguments. Arguments are parsed rather than
    matched by spelling (ours also skips strings and comments inside them,
    and rewrites a call nested in the target argument).
    """
    return _migrate(source.decode('latin1')).encode('latin1')


def stock_warriors(game):
    """(lower-case name, bytes) of every warrior brain in game/mission.fst.

    A loose copy in the game folder is what the game loads ahead of the
    archive, so it is the one converted; otherwise the mod's copy would hide it.
    """
    path = os.path.join(game, 'mission.fst')
    with open(path, 'rb') as f:
        for name, offset, stored, size in fst_files(path):
            if not name.startswith(WARRIOR_DIR) or not name.endswith(('.abl', '.abi')):
                continue
            if '..' in name.split('/'):
                raise ValueError('%s: archive name leaves the warriors folder' % name)
            loose = os.path.join(game, *name.split('/'))
            if os.path.isfile(loose):
                with open(loose, 'rb') as g:
                    yield name, g.read()
            else:
                yield name, fst_data(f, offset, stored, size)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--game', required=True)
    ap.add_argument('--mod', required=True)
    ap.add_argument('--dry-run', action='store_true')
    args = ap.parse_args(argv)

    library = os.path.join(args.mod, 'data', 'missions', 'corebrain.abx')
    if not os.path.isfile(os.path.join(args.mod, 'mod.json')) or not os.path.isfile(library):
        print('%s: not the Magic Brain mod (needs mod.json and data/missions/corebrain.abx)' % args.mod,
              file=sys.stderr)
        return 1
    if not os.path.isfile(os.path.join(args.game, 'mission.fst')):
        print('%s: no mission.fst, so no stock brains to convert' % args.game, file=sys.stderr)
        return 1

    written = changed = 0
    try:
        for name, data in stock_warriors(args.game):
            fixed = magic_brain_145(data)
            written += 1
            changed += fixed != data
            if args.dry_run:
                continue
            dest = os.path.join(args.mod, *name.split('/'))
            os.makedirs(os.path.dirname(dest), exist_ok=True)
            with open(dest, 'wb') as f:
                f.write(fixed)
    except (Mc2xImportError, ValueError) as e:
        print('error: %s' % e, file=sys.stderr)
        return 1
    print('%s %d warrior brains (%d rewritten) into %s'
          % ('would write' if args.dry_run else 'wrote', written, changed, args.mod))
    return 0


if __name__ == '__main__':
    sys.exit(main())
