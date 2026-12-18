#!/usr/bin/env python3
"""Names declared in each library's src/*.h (classes, structs, enum classes, ch32rv_*() functions, extern
objects) that its README.md does not mention, and src/*.h headers the README does not name.

docs/reference/public-api.ja.md makes a library's public API what its README names (and its own table); this lists the rest
for review. Not counted: names the table names, a class's private / protected members, a detail namespace's.
  python3 tools/docs/api_inventory.py               (from the repository root)
  python3 tools/docs/api_inventory.py --signatures  (also: which of those appear in a function's declaration - a type a
                                                      sketch needs the name of to use a public function - and which not)
"""
import re,pathlib,sys
root=pathlib.Path('libraries')
SIGS='--signatures' in sys.argv
TABLE=pathlib.Path('docs/reference/public-api.ja.md').read_text()
PREFIXES=re.findall(r'`(\w+_)\*',TABLE)      # ch32rv_hsem_*() and the like

def in_table(n):
    return n in TABLE or any(n.startswith(p) for p in PREFIXES)

def hidden(text, pos):
    """A declaration at pos inside a private / protected section, or in a detail namespace."""
    before=text[:pos]
    acc=list(re.finditer(r'^\s*(public|private|protected)\s*:|^\s*(class|struct)\s+\w+[^;]*\{',before,re.M))
    if acc and acc[-1].group(1) in ('private','protected'):
        # the section ends at the class's close: count braces since the specifier
        tail=before[acc[-1].end():]
        if tail.count('{')>=tail.count('}'):
            return True
    for m in re.finditer(r'namespace\s+(\w*[Dd]etail\w*)\s*\{',before):
        tail=before[m.end():]
        if tail.count('{')>=tail.count('}'):
            return True
    return False
tot=0
sig_tot=0
for lib in sorted(root.iterdir()):
    src=lib/'src'
    if not src.is_dir(): continue
    readme=(lib/'README.md').read_text() if (lib/'README.md').exists() else ''
    rja=(lib/'README.ja.md').read_text() if (lib/'README.ja.md').exists() else ''
    names=set()
    for h in sorted(src.glob('*.h')):
        t=h.read_text(errors='ignore')
        t=re.sub(r'/\*.*?\*/','',t,flags=re.S); t=re.sub(r'//.*','',t)
        for m in re.finditer(r'^\s*(?:class|struct)\s+(\w+)\s*(?:final\s*)?[:{]',t,re.M):
            if not hidden(t, m.start()): names.add(m.group(1))
        for m in re.finditer(r'^\s*enum\s+class\s+(\w+)',t,re.M): names.add(m.group(1))
        for m in re.finditer(r'^(?:extern\s+"C"\s+)?(?:static\s+inline\s+|inline\s+)?[\w:<>*&\s]+?\b(ch32rv_\w+)\s*\(',t,re.M):
            if not re.match(r'\s*(return|if|while|else)\b',m.group(0)): names.add(m.group(1))   # a call, not a declaration
        for m in re.finditer(r'^\s*extern\s+[\w:<>]+\s+(\w+)\s*;',t,re.M): names.add(m.group(1))
    miss=sorted(n for n in names if n not in readme and not in_table(n) and not n.startswith('_') and 'Internal' not in n and 'Detail' not in n)
    # A name the English README writes as code and the Japanese one does not (a plain English word such as
    # "Lines" starting a sentence is not the struct).
    code=' '.join(re.findall(r'`[^`]*`',readme))
    missja=sorted(n for n in names if re.search(r'\b'+re.escape(n)+r'\b',code) and n not in rja)
    hdrs=[h.name for h in src.glob('*.h') if h.name not in readme]
    if miss or missja or hdrs:
        tot+=len(miss)
        print(f'## {lib.name}: {len(names)} names')
        if hdrs: print('  headers not in README:',hdrs)
        if miss and SIGS:
            text='\n'.join(re.sub(r'//.*','',re.sub(r'/\*.*?\*/','',h.read_text(errors='ignore'),flags=re.S))
                          for h in sorted(src.glob('*.h')))
            lines=[l for l in text.splitlines() if '(' in l and not l.lstrip().startswith('#')]
            insig=[n for n in miss if any(re.search(r'\b'+re.escape(n)+r'\b',l) for l in lines)]
            other=[n for n in miss if n not in insig]
            sig_tot+=len(insig)
            if insig: print('  not in README, in a declaration with arguments:',insig)
            if other: print('  not in README, in none:',other)
        elif miss: print('  not in README:',miss)
        if missja: print('  in README but not README.ja:',missja)
print('total missing',tot)
if SIGS: print('of them in a declaration',sig_tot)
