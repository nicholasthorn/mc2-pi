#!/usr/bin/env python3
"""Check a campaign's economy: what each mission's lance costs and weighs,
against the C-Bills the player can have and the drop weight.

Prices are the game's own (LogisticsVariant::getCost): a mech's chassis
C-Bills (objects/<mech>.csv, row 11 column 5) plus the cost of every
component its variant carries (rows 26 to 96 of the variant's 97-row block,
column 5; the cost is compbas.csv's RP column). The cash before a mission
is the starting C-Bills plus the rewards of every mission before it: the
primaries only (the least a winning player has) and every objective (the
most). Salvage and selling mechs are left out.

For each mission: the lance its spec fields (the player units), its cost
and tons, and the cheapest three mechs on sale that fit the drop weight.
Problems (exit status 1): the first mission's lance costs more than the
starting cash (with purchasing on, the first mission starts with no
mechs), or any mission's lance is over its drop weight.

usage: scripts/economy.py --campaign campaigns/<c>/campaign.toml --src-data DIR
"""

import argparse
import itertools
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_mission as bm  # noqa: E402
import validate_campaign as vc  # noqa: E402

VARIANT_ROWS = 97


class EconomyError(Exception):
    pass


def _rows(text):
    return [line.split(',') for line in text.replace('\r', '').split('\n')]


def _int(rows, row, col):
    """1-based, as CSVFile reads them; None when missing or not a number."""
    try:
        return int(float(rows[row - 1][col - 1].strip().strip('"')))
    except (IndexError, ValueError):
        return None


def component_costs(data):
    text = data.read('objects/compbas.csv')
    if text is None:
        raise EconomyError('no objects/compbas.csv')
    costs = {}
    for row in _rows(text)[1:]:
        if len(row) > 9 and row[0].strip().isdigit():
            try:
                costs[int(row[0])] = int(float(row[9]))
            except ValueError:
                costs[int(row[0])] = 0
    return costs


def mech(data, name, variant, costs):
    """{'tons', 'cost', 'variant'} of a mech's variant."""
    text = data.read('objects/%s.csv' % name.lower())
    if text is None:
        raise EconomyError('no objects/%s.csv' % name.lower())
    rows = _rows(text)
    base = variant * VARIANT_ROWS
    try:
        vname = rows[22 + base][1].strip()
    except IndexError:
        vname = ''
    if not vname:
        raise EconomyError('%s has no variant %d' % (name, variant))
    cost = _int(rows, 11, 5) or 0
    for r in range(26, VARIANT_ROWS):
        cid = _int(rows, base + r, 5)
        if cid is not None and cid != 0xff:
            cost += costs.get(cid, 0)
    return {'tons': _int(rows, 3, 5) or 0, 'cost': cost, 'variant': vname}


def report(cbills, missions, data):
    """(rows, problems): missions are dicts with id, drop_weight, lance
    [(mech, variant)], sale [mech], rewards (primaries, all)."""
    costs = component_costs(data)
    rows, problems = [], []
    low = high = cbills
    for k, m in enumerate(missions):
        lance = [mech(data, name, v, costs) for name, v in m['lance']]
        cost, tons = sum(x['cost'] for x in lance), sum(x['tons'] for x in lance)
        sale = {name: mech(data, name, 0, costs) for name in m['sale']}
        best = None
        for combo in itertools.combinations_with_replacement(sorted(sale), 3):
            if sum(sale[c]['tons'] for c in combo) <= m['drop_weight']:
                price = sum(sale[c]['cost'] for c in combo)
                if best is None or price < best[1]:
                    best = (combo, price)
        rows.append({'id': m['id'], 'cash': (low, high), 'lance_cost': cost, 'lance_tons': tons,
                     'drop_weight': m['drop_weight'], 'cheapest3': best[0] if best else None,
                     'cheapest3_cost': best[1] if best else None})
        if k == 0 and cost > cbills:
            problems.append('%s: the lance costs %d C-Bills, the campaign starts with %d' % (m['id'], cost, cbills))
        if tons > m['drop_weight']:
            problems.append('%s: the lance is %d t, over the drop weight of %d t' % (m['id'], tons, m['drop_weight']))
        low += m['rewards'][0]
        high += m['rewards'][1]
    return rows, problems


def missions_of(campaign_path):
    spec = bm.load_spec(open(campaign_path, encoding='utf-8').read())
    base = os.path.dirname(os.path.abspath(campaign_path))
    out = []
    for grp in spec.get('group') or []:
        for name in grp.get('missions') or []:
            ms = bm.load_spec(open(os.path.join(base, name), encoding='utf-8').read())
            m = ms.get('mission') or {}
            objs = ms.get('objective') or []
            out.append({'id': m.get('id', name), 'drop_weight': int(m.get('drop_weight', 190)),
                        'lance': [(u['unit'], int(u.get('variant', 0))) for u in ms.get('unit') or []
                                  if u.get('side') == 'player'],
                        'sale': (ms.get('purchase') or {}).get('mechs') or [],
                        'rewards': (sum(int(o.get('reward', 0)) for o in objs if not o.get('secondary')),
                                    sum(int(o.get('reward', 0)) for o in objs))})
    return int((spec.get('campaign') or {}).get('cbills', 0)), out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--campaign', required=True)
    ap.add_argument('--src-data', required=True)
    args = ap.parse_args(argv)
    try:
        cbills, missions = missions_of(args.campaign)
        rows, problems = report(cbills, missions, vc.DataTree([args.src_data]))
    except (EconomyError, bm.SpecError) as e:
        print('economy: %s' % e, file=sys.stderr)
        return 2
    except OSError as e:
        print('economy: %s: %s' % (e.filename, e.strerror), file=sys.stderr)
        return 2
    print('%-6s %21s %15s %10s  %s' % ('id', 'cash (min..max)', 'lance', 'drop', 'cheapest 3 on sale'))
    for r in rows:
        cheap = ('%s %d' % ('+'.join(r['cheapest3']), r['cheapest3_cost'])) if r['cheapest3'] else 'none fits'
        print('%-6s %10d..%-10d %7d %3d t %6d t  %s' % (r['id'], r['cash'][0], r['cash'][1], r['lance_cost'],
                                                     r['lance_tons'], r['drop_weight'], cheap))
    for p in problems:
        print('PROBLEM: %s' % p)
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main())
