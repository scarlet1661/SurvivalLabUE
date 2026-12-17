"""Bake the survey from cabin.py into the game, without shipping a loose file.

python Tools/Cabin/bake_layout.py Saved/Partner/Cabin02/layout.json [--check]
"""
import argparse
from pathlib import Path
import json
from math import isfinite


def vector(values, size=3):
    if len(values) != size or not all(map(isfinite, values)):
        raise ValueError(values)
    return '{' + ', '.join(format(v, '.7g') for v in values) + '}'


def bake(data):
    if data['units'] != 'cm' or data['ticket'] != 'SL-CAB-01':
        raise ValueError('Expected Cabin06 centimeter export')
    door = data['door']
    out = ['// Generated from the Blender survey by Tools/Cabin/bake_layout.py',
           '#pragma once', '#include "CoreMinimal.h"', '', 'namespace Cabin06', '{',
           'inline const FVector Spawn' + vector(data['player']['spawn']) + ';',
           'inline const FVector Slide' + vector(door['open']) + ';',
           'inline constexpr float Duration = %.3ff;' % door['seconds'],
           'struct FBlock { const TCHAR* Name; FVector At, Half; };',
           'inline const FBlock Blocks[] = {']
    for b in data['colliders']:
        out.append('    {TEXT("%s"), %s, %s},' % (b['name'], vector(b['center']), vector(b['half'])))
    b = door['collider']
    out += ['};', 'inline const FBlock Door{TEXT("MainDoor"), %s, %s};' %
            (vector(b['center']), vector(b['half'])),
            'enum class ELight { Point, Rect, Spot };',
            'struct FLight { ELight Kind; FVector At, Direction; FLinearColor Color; float Lumens, Radius, Cone; FVector2D Size; };',
            'inline const FLight Lights[] = {']
    for l in data['lights']:
        out.append('    {ELight::%s, %s, %s, %s, %g, %g, %g, %s},' %
                   (l['kind'].title(), vector(l['at']), vector(l.get('direction', [0, 0, -1])),
                    '{' + ', '.join(f'{c:.6f}f' for c in l['color']) + '}', l['lumens'], l['radius'], l.get('cone', 0), vector(l.get('size', [0, 0]), 2)))
    out += ['};', 'struct FSite { const TCHAR* Id; FVector At; FRotator Rotation; FVector Stand; };']
    ids = set()
    for group in ('interact', 'inspect', 'sound', 'prop', 'weapon_long', 'weapon_short', 'gear_hang', 'gear_shelf', 'display'):
        out.append('inline const FSite %s[] = {' % group.title().replace('_', ''))
        for a in data['anchors']:
            if a['kind'] != group:
                continue
            if a['id'] in ids:
                raise ValueError(a['id'])
            ids.add(a['id'])
            out.append('    {TEXT("%s"), %s, %s, %s},' %
                       (a['id'], vector(a['at']), vector(a['rotator']), vector(a.get('stand', [0, 0, 0]))))
        out.append('};')
    if len(ids) != len(data['anchors']):
        raise ValueError('unknown anchor type')
    out += ['static_assert(UE_ARRAY_COUNT(WeaponLong) == 10 && UE_ARRAY_COUNT(Interact) == 9);', '}', '']
    return '\n'.join(out)


if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('layout', type=Path)
    p.add_argument('--check', action='store_true')
    opt = p.parse_args()
    code = bake(json.loads(opt.layout.read_text(encoding='utf8')))
    target = Path(__file__).resolve().parents[2] / 'Source/SurvivalLab/FogCabinLayout.h'
    if opt.check:
        if target.read_text(encoding='utf8') != code:
            raise SystemExit('Cabin layout out of date')
    else:
        target.write_text(code, encoding='utf8', newline='\n')
    print('Cabin survey OK', target.name)
