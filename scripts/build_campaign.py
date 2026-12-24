#!/usr/bin/env python3
"""Build a campaign: every mission spec it names, and its campaign file
(stage 5 of the campaign pipeline; missions by scripts/build_mission.py).

A campaign spec is a TOML file (campaigns/<campaign>/campaign.toml):

  [campaign]  id (the file is data/campaign/<id>.fit, listed in New
              Campaign next to the stock one), name, cbills (starting
              C-Bills), final_video
  [[group]]   missions (mission spec files, relative to the campaign spec),
              need (how many to complete; default all; fewer makes a
              choice, its missions optional), mandatory (in a choice,
              the mission spec files that must be played anyway, at
              most need of them), pre_video (full
              screen, before the group), video (mission selection's pane),
              operation (the operation screen; default the stock first
              one), tune

Groups are played in order. Each mission's purchase file is its own
(purchase_<id>), as build_mission.py writes it.

With --as-mod the campaign is a mod, the Vulkan remaster's campaign layout
(planning/future-features/MOD-FORMAT.md): its files go in
<out>/mods/<id>/ with a mod.json ("type": "campaign"), and the game plays it
with -mod <id>. [campaign] may then also give version (default "1.0.0") and
dependencies (ids of other mods in <out>/mods/ it needs, such as omnitech).

usage: scripts/build_campaign.py --campaign FILE --src-data DIR --catalogue maps.json
           --out DIR [--as-mod] [--autoplay] [--mod DIR ...]
--mod names a mod folder (mods/trains) whose data/objects/movobj_add.fit adds
vehicle types the missions may name; built --as-mod, the campaign must list
that mod in its dependencies.
"""

import argparse
import json
import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_mission as bm  # noqa: E402
import make_mod as mm  # noqa: E402
import validate_campaign as vc  # noqa: E402

SpecError = bm.SpecError


def render_campaign(c, groups):
    """The campaign .fit: groups is [(group spec, [mission ids])]."""
    out = ['FITini', '', '[Campaign]', '', 'l GroupCount = %d' % len(groups),
           'l CBills = %d' % c['cbills'], 'st CampaignName = %s' % bm._str(c['name']),
           'st FinalVideo = %s' % bm._str(c.get('final_video', '')), '']
    for g, (grp, ids) in enumerate(groups):
        out += ['[Group%d]' % g, '', 'l NumberToComplete = %d' % grp['need'], 'l MissionCount = %d' % len(ids),
                'st OperationFile = %s' % bm._str(grp.get('operation', 'MCL_CM_op1_1'))]
        if grp.get('pre_video'):
            out.append('st PreVideo = %s' % bm._str(grp['pre_video']))
        # Video must be there, even empty (LogisticsMissionInfo asserts)
        out += ['st Video = %s' % bm._str(grp.get('video', '')), 'l Tune = %d' % grp.get('tune', 22), '']
        for k, mid in enumerate(ids):
            mandatory = 'TRUE' if mid in grp['mandatory'] else 'FALSE'
            out += ['[Group%dMission%d]' % (g, k), '', 'st FileName = %s' % bm._str(mid),
                    'b Mandatory = %s' % mandatory,
                    'st PurchaseFile = %s' % bm._str('purchase_%s' % mid), 'b PlayLogistics = 1',
                    'b PlaySalvage = 1', 'b PlayPilotPromotion = 1', 'b PlayPurchasing = 1',
                    'b PlaySelection = 0', '']
    out += ['FITend', '']
    return '\n'.join(out)


def mod_manifest(c):
    """The mod.json of a campaign built as a mod (the remaster's "mc2-mod/1")."""
    if not mm.ID_RE.match(c['id']):
        raise SpecError('[campaign] id %r is not a mod id (lowercase letters, digits, ".", "_", "-")' % c['id'])
    deps = c.get('dependencies') or []
    if not isinstance(deps, list) or not all(isinstance(d, str) and mm.ID_RE.match(d) for d in deps):
        raise SpecError('[campaign] dependencies = ["mod-id", ...]')
    if c['id'] in deps:
        raise SpecError('[campaign] a campaign cannot depend on itself')
    return mm.mod_json(c['id'], c['name'], str(c.get('version', '1.0.0')), 'campaign',
                       dict.fromkeys(deps), c.get('description', ''))


def build(text, spec_dir, data, catalogue, units, autoplay=False):
    """({relative path: text} for the campaign and all its missions,
    [(mission id, map) in order])."""
    spec = bm.load_spec(text)
    c = spec.get('campaign') or {}
    for key in ('id', 'name'):
        if not c.get(key):
            raise SpecError('[campaign] needs %s' % key)
    bm._ident(c['id'], '[campaign] id')
    c['cbills'] = int(bm._number(c, 'cbills', 0, '[campaign]'))
    files, groups, seen = {}, [], {}
    for g, grp in enumerate(spec.get('group') or []):
        where = 'group %d' % g
        names = grp.get('missions') or []
        if not names:
            raise SpecError('%s has no missions' % where)
        ids, by_name = [], {}
        for name in names:
            path = os.path.join(spec_dir, name)
            if not os.path.isfile(path):
                raise SpecError('%s: no mission spec %s' % (where, name))
            with open(path) as f:
                try:
                    mfiles, model = bm.build(f.read(), data, catalogue, units, autoplay)
                except SpecError as e:
                    raise SpecError('%s: %s' % (name, e))
            mid = model['mission']['id']
            if mid in seen:
                raise SpecError('%s: mission %s is in the campaign twice (also %s)' % (where, mid, seen[mid]))
            seen[mid] = where
            files.update(mfiles)
            ids.append((mid, model['mission']['map']))
            by_name[name] = mid
        grp = dict(grp)
        grp['need'] = int(bm._number(grp, 'need', len(ids), where))
        if not 1 <= grp['need'] <= len(ids):
            raise SpecError('%s: need must be 1 to %d' % (where, len(ids)))
        # the engine needs every Mandatory mission done as well as
        # NumberToComplete (code/logisticsmissioninfo.cpp): a group that
        # needs them all marks them all; a choice marks only those named
        named = grp.get('mandatory') or []
        if not isinstance(named, list):
            raise SpecError('%s: mandatory = ["mission.toml", ...]' % where)
        named = list(dict.fromkeys(named))
        for name in named:
            if name not in by_name:
                raise SpecError('%s: mandatory %s is not one of its missions' % (where, name))
        if grp['need'] == len(ids):
            grp['mandatory'] = {mid for mid, _map in ids}
        else:
            if len(named) > grp['need']:
                raise SpecError('%s: %d mandatory missions but need = %d' % (where, len(named), grp['need']))
            grp['mandatory'] = {by_name[name] for name in named}
        groups.append((grp, ids))
    if not groups:
        raise SpecError('no [[group]]')
    files['data/campaign/%s.fit' % c['id']] = render_campaign(
        c, [(grp, [mid for mid, _map in ids]) for grp, ids in groups])
    return files, [pair for _grp, ids in groups for pair in ids]


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--campaign', required=True)
    ap.add_argument('--src-data', required=True)
    ap.add_argument('--catalogue', required=True, help='maps.json from scripts/map_catalogue.py')
    ap.add_argument('--out', required=True, help='game directory (or a staging one) to write into')
    ap.add_argument('--as-mod', action='store_true',
                    help='write the campaign as a mod, <out>/mods/<id>/ with a mod.json; played with -mod <id>')
    ap.add_argument('--autoplay', action='store_true', help='test only: the player units play the objectives')
    ap.add_argument('--mod', action='append', default=[], metavar='DIR',
                    help=bm.MOD_HELP + '; with --as-mod the campaign must list it in dependencies')
    args = ap.parse_args(argv)

    if not os.path.isfile(args.catalogue):
        print('build_campaign: no catalogue %s (scripts/map_catalogue.py makes it)' % args.catalogue,
              file=sys.stderr)
        return 2
    data = vc.DataTree([args.src_data])
    with open(args.catalogue) as f:
        catalogue = {e['name'].lower(): e for e in json.load(f)}
    with open(args.campaign) as f:
        text = f.read()
    mods = os.path.join(args.out, 'mods')
    manifest = None
    try:
        files, missions = build(text, os.path.dirname(os.path.abspath(args.campaign)), data, catalogue,
                                bm.all_units(data, args.mod), args.autoplay)
        cid = bm.load_spec(text)['campaign']['id']
        if args.as_mod:
            manifest = mod_manifest(bm.load_spec(text)['campaign'])
            # a mod's folder is its id: without the dependency the game
            # would start the campaign without the units it names
            unlisted = [m for m in (os.path.basename(os.path.normpath(d)) for d in args.mod)
                        if m not in manifest['dependencies']]
            if unlisted:
                raise SpecError('[campaign] dependencies must name the --mod it takes units from: %s'
                                % ', '.join(unlisted))
            missing = [d for d in manifest['dependencies'] if not os.path.isdir(os.path.join(mods, d))]
            if missing:
                raise SpecError('needs mods not in %s: %s' % (mods, ', '.join(missing)))
    except SpecError as e:
        print('build_campaign: %s: %s' % (args.campaign, e), file=sys.stderr)
        return 2
    # read as the game reads it: the campaign, the mods it needs, the game folder
    dest = os.path.join(mods, cid) if manifest else args.out
    dirs = ([dest] + [os.path.join(mods, d) for d in manifest['dependencies']] if manifest else []) + \
        [args.out, args.src_data]
    roots = [x for d in dirs for x in ('--root', d)]
    # each mission's .pak is its map's: all found before anything is
    # written, so a failure leaves no half-installed campaign
    paks = []
    for mid, mapname in missions:
        pak = data.path('missions/%s.pak' % mapname)
        if not pak:
            print('build_campaign: %s: no loose missions/%s.pak in %s' % (mid, mapname, args.src_data),
                  file=sys.stderr)
            return 2
        paks.append((pak, mid))
    for rel, body in files.items():
        path = os.path.join(dest, *rel.split('/'))
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'w', newline='\n') as f:
            f.write(body)
    for pak, mid in paks:
        shutil.copyfile(pak, os.path.join(dest, 'data', 'missions', '%s.pak' % mid))
    if manifest:
        mm.write_mod_json(dest, manifest)
    print('build_campaign: %s: %d missions, %d files into %s' % (cid, len(missions), len(files), dest))
    status = vc.main(roots + ['--campaign', os.path.join(dest, 'data', 'campaign', '%s.fit' % cid)])
    return status


if __name__ == '__main__':
    sys.exit(main())
