#!/usr/bin/env python3
"""Names declared in each library's src/*.h (classes, structs, enum classes, ch32rv_*() functions, extern
objects) that its README.md does not mention, and src/*.h headers the README does not name.

docs/public-api.ja.md makes a library's public API what its README names; this lists the rest for review.
  python3 tools/docs/api_inventory.py   (from the repository root)
"""
import re,pathlib,sys
root=pathlib.Path('libraries')
tot=0
for lib in sorted(root.iterdir()):
    src=lib/'src'
    if not src.is_dir(): continue
    readme=(lib/'README.md').read_text() if (lib/'README.md').exists() else ''
    rja=(lib/'README.ja.md').read_text() if (lib/'README.ja.md').exists() else ''
    names=set()
    for h in sorted(src.glob('*.h')):
        t=h.read_text(errors='ignore')
        t=re.sub(r'/\*.*?\*/','',t,flags=re.S); t=re.sub(r'//.*','',t)
        for m in re.finditer(r'^\s*(?:class|struct)\s+(\w+)\s*(?:final\s*)?[:{]',t,re.M): names.add(m.group(1))
        for m in re.finditer(r'^\s*enum\s+class\s+(\w+)',t,re.M): names.add(m.group(1))
        for m in re.finditer(r'^(?:extern\s+"C"\s+)?(?:static\s+inline\s+|inline\s+)?[\w:<>*&\s]+?\b(ch32rv_\w+)\s*\(',t,re.M): names.add(m.group(1))
        for m in re.finditer(r'^\s*extern\s+[\w:<>]+\s+(\w+)\s*;',t,re.M): names.add(m.group(1))
    miss=sorted(n for n in names if n not in readme and not n.startswith('_') and 'Internal' not in n and 'Detail' not in n)
    missja=sorted(n for n in names if n in readme and n not in rja)
    hdrs=[h.name for h in src.glob('*.h') if h.name not in readme]
    if miss or missja or hdrs:
        tot+=len(miss)
        print(f'## {lib.name}: {len(names)} names')
        if hdrs: print('  headers not in README:',hdrs)
        if miss: print('  not in README:',miss)
        if missja: print('  in README but not README.ja:',missja)
print('total missing',tot)
