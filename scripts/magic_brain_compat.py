#!/usr/bin/env python3
"""Make the stock warrior brains run on Magic's AI library (magic-brain-1.45).

The Magic Brain mod replaces data/missions/corebrain.abx, the ABL library
every warrior brain calls, with Magic's library 1.45. That library has no
coreAttackTactic, and its attack order is magicAttack, so the stock warrior
scripts in mission.fst stop the game when they compile against it. Magic's
FixABL tool rewrote the calls; the Vulkan remaster does the same when it
deploys the mod (scripts/deploy_payload.py, magic_brain_145, at c5bc87466).

This script does that for a mod folder here: it reads every warrior brain
(data/missions/warriors/*.abl, *.abi) from the game folder's mission.fst,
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


def magic_brain_145(source):
    """FixABL's 1.45 call migration, preserving bytes outside the changed calls.

    Ported from the remaster's scripts/deploy_payload.py (c5bc87466). The
    original FixABL redirects coreAttack and coreAttackTactic; the other
    core orders keep their stock arguments. Arguments are parsed rather than
    matched by spelling.
    """
    text = source.decode('latin1')
    edits = []
    for match in _CALL.finditer(text):
        # Commented-out examples must stay comments, including block comments.
        if match.group(1) is None:
            continue
        start = match.end()
        depth, args, arg_start = 1, [], start
        for pos in range(start, len(text)):
            ch = text[pos]
            if ch == '(':
                depth += 1
            elif ch == ')':
                depth -= 1
                if depth == 0:
                    args.append(text[arg_start:pos].strip())
                    break
            elif ch == ',' and depth == 1:
                args.append(text[arg_start:pos].strip())
                arg_start = pos + 1
        else:
            raise ValueError('unterminated ABL call')
        name = match.group(1).lower()
        if name in ('coreattack', 'coreattacktactic', 'magicattack'):
            edits.append((match.start(), pos + 1, 'magicAttack(' + args[0] + ')'))
    for start, end, replacement in reversed(edits):
        text = text[:start] + replacement + text[end:]
    return text.encode('latin1')


def stock_warriors(game):
    """(lower-case name, bytes) of every warrior brain in game/mission.fst."""
    path = os.path.join(game, 'mission.fst')
    with open(path, 'rb') as f:
        for name, offset, stored, size in fst_files(path):
            if name.startswith(WARRIOR_DIR) and name.endswith(('.abl', '.abi')):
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
