#!/usr/bin/env python3
"""Turn a whole-folder mod install into a mod folder, mods/<id>/.

A mod such as MechCommander Omnitech has so far run here as a game folder of
its own: a stock game folder with the mod's files copied over it. This
script takes such a folder and the stock folder it was made from, and writes
only what differs into a mod folder with a mod.json in the remaster's
"mc2-mod/1" schema (planning/future-features/MOD-FORMAT.md). The mod folder
then goes in mods/ of a stock game folder and runs with -mod <id>.

usage: make_mod.py --base DIR --installed DIR --out DIR --id ID
                   [--name NAME] [--version V] [--type T] [--description D]
                   [--force] [--dry-run]

  --base       the stock game folder the install was made from
  --installed  the whole-folder install of the mod
  --out        the mod folder to write (mods/<id>, or anywhere to copy later)
  --id         the mod's id: lowercase letters, digits, '.', '_', '-'

A file is taken when the base folder lacks it or has different bytes. Never
taken: the engine (mc2, mc2.exe, resource libraries, shaders/, assets/), the
player's files (options.cfg, system.cfg, data/savegame/, logs), mods/, and
the install's Windows programs and shortcuts (*.exe, *.bat, *.url).
Mod data is not redistributable as a rule: keep the result local.
"""

import argparse
import filecmp
import json
import os
import re
import shutil
import sys

ID_RE = re.compile(r'^[a-z0-9][a-z0-9._-]*$')

# Never part of a mod: the engine, the player's own files, other mods. Paths
# are compared lowercased with '/' separators.
SKIP_FILES = {
    'mc2', 'mc2.exe', 'mc2-asan', 'libmc2res_64.so', 'mc2res_64.dll', 'mc2res.so',
    'options.cfg', 'system.cfg', 'mod.json', 'sniff.dat', 'mc2.log', 'mc2.log.1',
}
SKIP_DIRS = ('shaders/', 'assets/', 'mods/', 'data/savegame/')
SKIP_SUFFIXES = ('.log', '.pdb', '.csv.bench', '.exe', '.bat', '.url')


def skipped(rel):
    low = rel.replace('\\', '/').lower()
    if low in SKIP_FILES:
        return True
    if any(low.startswith(d) for d in SKIP_DIRS):
        return True
    return low.endswith(SKIP_SUFFIXES)


def differing_files(base, installed):
    """Relative paths ('/' separated) of the installed files to take."""
    out = []
    for root, dirs, files in os.walk(installed):
        dirs.sort()
        for name in sorted(files):
            full = os.path.join(root, name)
            if os.path.islink(full) or not os.path.isfile(full):
                continue
            rel = os.path.relpath(full, installed).replace(os.sep, '/')
            if skipped(rel):
                continue
            other = os.path.join(base, rel)
            if os.path.isfile(other) and filecmp.cmp(full, other, shallow=False):
                continue
            out.append(rel)
    return sorted(out)


def mod_json(mod_id, name, version, mod_type, dependencies=(), description=''):
    """A mod.json in the remaster's "mc2-mod/1" schema (MOD-FORMAT.md)."""
    return {
        'schema': 'mc2-mod/1',
        'id': mod_id,
        'name': name,
        'version': version,
        'type': mod_type,
        'dependencies': list(dependencies),
        'description': description,
    }


def write_mod_json(folder, m):
    with open(os.path.join(folder, 'mod.json'), 'w', newline='\n') as f:
        json.dump(m, f, indent=2)
        f.write('\n')


def manifest(args):
    return mod_json(args.id, args.name or args.id, args.version, args.type, (), args.description)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--base', required=True)
    ap.add_argument('--installed', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--id', required=True)
    ap.add_argument('--name', default='')
    ap.add_argument('--version', default='1.0.0')
    ap.add_argument('--type', default='campaign', choices=['assets', 'campaign', 'dependency'])
    ap.add_argument('--description', default='')
    ap.add_argument('--force', action='store_true', help='replace an existing --out folder')
    ap.add_argument('--dry-run', action='store_true', help='list the files, write nothing')
    args = ap.parse_args(argv)

    if not ID_RE.match(args.id):
        ap.error('--id %r: lowercase letters, digits, ".", "_" and "-", not first "." "_" or "-"' % args.id)
    for d in (args.base, args.installed):
        if not os.path.isdir(d):
            ap.error('%s is not a folder' % d)
    if os.path.realpath(args.base) == os.path.realpath(args.installed):
        ap.error('--base and --installed are the same folder')

    files = differing_files(args.base, args.installed)
    total = sum(os.path.getsize(os.path.join(args.installed, f)) for f in files)
    print('%d files, %.1f MB differ from %s' % (len(files), total / 1e6, args.base))
    if args.dry_run:
        for f in files:
            print('  ' + f)
        return 0

    if os.path.exists(args.out):
        if not args.force:
            print('%s exists: --force to replace it' % args.out, file=sys.stderr)
            return 1
        shutil.rmtree(args.out)
    for rel in files:
        dest = os.path.join(args.out, *rel.split('/'))
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        shutil.copy2(os.path.join(args.installed, *rel.split('/')), dest)
    os.makedirs(args.out, exist_ok=True)
    write_mod_json(args.out, manifest(args))
    print('wrote %s' % args.out)
    return 0


if __name__ == '__main__':
    sys.exit(main())
