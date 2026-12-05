#!/usr/bin/env python3
"""Checks every factory preset of the table-driven SHAMAN APE plug-ins: ids exist, values inside the parameter range,
choice indices valid, no duplicate preset names. Run from the Suite folder:  python3 tools/validate_presets.py"""
import re, sys, os

def split_args(s):
    out, depth, cur, q = [], 0, '', False
    for ch in s:
        if ch == '"': q = not q
        if not q:
            if ch in '({[': depth += 1
            if ch in ')}]': depth -= 1
            if ch == ',' and depth == 0: out.append(cur.strip()); cur = ''; continue
        cur += ch
    out.append(cur.strip()); return out

def num(x):
    x = x.strip().rstrip('f')
    return float(x)

def parse_defs(src):
    defs = {}
    i = src.index('makeDefs()'); body = src[i:src.index('\n}\n', i)]
    for m in re.finditer(r'pt::(fl|it|bo|ch)\((.*)\)\s*[,;)]', body):
        kind, args = m.group(1), m.group(2)
        a = split_args(args)
        # first arg may be a variable such as kStep[i]
        pid = a[0].strip('"')
        if kind == 'fl': defs[pid] = ('fl', num(a[2]), num(a[3]))
        elif kind == 'it': defs[pid] = ('it', num(a[2]), num(a[3]))
        elif kind == 'bo': defs[pid] = ('bo', 0, 1)
        else:
            inner = a[2].strip()
            n = len(split_args(inner[1:inner.rindex('}')])) if inner.startswith('{') else 0
            defs[pid] = ('ch', 0, max(0, n - 1))
    return defs

def main():
    bad = 0
    for d in sorted(os.listdir('.')):
        p = os.path.join(d, 'Source', 'Plugin.cpp')
        if not (d.startswith('Psy') and os.path.exists(p)): continue
        src = open(p).read()
        if 'makeDefs()' not in src or 'makePresets()' not in src: continue
        defs = parse_defs(src)
        if 'kStep[i]' in src:                      # PsyGate: 16 step params s1..s16
            for k in range(1, 17): defs['s%d' % k] = ('fl', 0, 1)
        if d == 'PsyGate':                          # pattern strings: 16 characters of X x .
            for pat in re.findall(r'pat\("([^"]*)"', src):
                if len(pat) > 16 or set(pat) - set('Xx.'): print(f'PsyGate: bad pattern string "{pat}"'); bad += 1
        i = src.index('std::vector<pt::Preset> makePresets()'); body = src[i:src.index('\n}\n', i)]
        names = re.findall(r'^\s*\{ "([^"]+)",', body, re.M)
        dup = {n for n in names if names.count(n) > 1}
        n_ok = 0
        for m in re.finditer(r'\{ "([A-Za-z0-9]+)", (-?[0-9.]+)f? \}', body):
            pid, val = m.group(1), float(m.group(2))
            if pid not in defs:
                print(f'{d}: unknown parameter id "{pid}"'); bad += 1; continue
            kind, lo, hi = defs[pid]
            if not (lo - 1e-6 <= val <= hi + 1e-6):
                print(f'{d}: {pid} = {val} outside {lo}..{hi}'); bad += 1
            elif kind in ('ch', 'it') and abs(val - round(val)) > 1e-6:
                print(f'{d}: {pid} = {val} must be a whole number'); bad += 1
            else: n_ok += 1
        if dup: print(f'{d}: duplicate preset names {dup}'); bad += 1
        print(f'{d}: {len(names)} presets, {n_ok} values checked, {len(defs)} parameters known')
    print('PRESETS OK' if not bad else f'PRESETS: {bad} problem(s)')
    return 1 if bad else 0
sys.exit(main())
