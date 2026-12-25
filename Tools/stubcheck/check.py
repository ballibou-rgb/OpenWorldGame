#!/usr/bin/env python3
"""Schneller C++-Check ohne Unreal Engine, gegen nachgebaute Header (UE.h). Braucht nur clang++.

Findet Tippfehler und falsche Aufrufe im eigenen Code. Ersetzt keinen echten Build: Was in UE.h steht,
ist nur unsere Annahme ueber die Engine. Fehlt dort etwas, UE.h nach dem echten Engine-Header ergaenzen.
"""
import re,os,sys,subprocess,glob,tempfile
from concurrent.futures import ThreadPoolExecutor
HERE=os.path.dirname(os.path.abspath(__file__))
root=os.path.join(HERE,'..','..','Source')
S=tempfile.mkdtemp(prefix='owg-stubcheck-')
own={os.path.basename(f) for f in glob.glob(root+'/**/*.h',recursive=True)}
os.makedirs(S+'/src',exist_ok=True)
for f in glob.glob(root+'/**/*.h',recursive=True)+glob.glob(root+'/**/*.cpp',recursive=True):
    s=open(f).read()
    s=re.sub(r'#include "([^"]+)"',lambda m:m[0] if m[1] in own else '#include "UE.h"' ,s)
    out=[];cls=None;rpc=False
    for l in s.split('\n'):
        m=re.match(r'(class|struct) (?:\w+_API )?(\w+)(?: : public (\w+))?$',l)
        if m: cls=m
        if 'GENERATED_BODY()' in l:
            sup=f'typedef {cls[3]} Super; ' if cls[3] else ''
            l='public: '+sup+('static UScriptStruct* StaticStruct();' if cls[1]=='struct' else 'static UClass* StaticClass(); private:')
        if re.search(r'UFUNCTION\((Server|Client|NetMulticast)',l): rpc=True
        elif rpc and l.strip():
            l=l+' '+re.sub(r'(\w+)\(',r'\1_Implementation(',l.strip(),count=1); rpc=False
        out.append(l)
    open(S+'/src/'+os.path.basename(f),'w').write('\n'.join(out))
def check(f):
    return f,subprocess.run(['clang++','-std=c++20','-fsyntax-only',*FLAGS,'-I',HERE,f],capture_output=True,text=True)
FLAGS=['-Wall', '-Woverloaded-virtual', '-Werror=overloaded-virtual', '-Wextra', '-Wshadow', '-Wno-unused-parameter', '-Wno-undefined-internal', '-Wno-undefined-inline', '-Wno-unused-value', '-Wno-reorder-ctor', '-Wno-mismatched-tags', '-Wno-undefined-var-template', '-Wno-null-dereference']
bad=0
with ThreadPoolExecutor(os.cpu_count()) as pool:
    for f,r in pool.map(check,sorted(glob.glob(S+'/src/*.cpp'))):
        if r.returncode or r.stderr:
            bad+=bool(r.returncode); print(os.path.basename(f),'FEHLER' if r.returncode else 'Warnung'); print(r.stderr[:3500])
print('Alles in Ordnung' if not bad else f'{bad} Dateien mit Fehlern')
sys.exit(bool(bad))
