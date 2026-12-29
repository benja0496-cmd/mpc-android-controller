#!/bin/bash
# moteur WebAssembly, page et serveur aarch64 ; ./construire.sh pc fait aussi le serveur du PC pour les essais
set -e
cd "$(dirname "$0")"
(cd ../c && python3 langue.py); python3 web.py
python3 -m ziglang cc -target wasm32-wasi -O3 -msimd128 -w -mexec-model=reactor -s -o moteur.wasm moteur_web.c
python3 - <<'P'
import gzip,hashlib
o='static const struct{const char*ch,*ty,*et;const unsigned char*d;int n;}fic[]={\n';d=''
for i,(ch,f,t) in enumerate((('/','page.html','text/html; charset=utf-8'),('/moteur.wasm','moteur.wasm','application/wasm'),('/manifest.json','manifest.json','application/manifest+json'),('/icone.png','../res/drawable-xxhdpi/icone.png','image/png'))):
    b=open(f,'rb').read();z=gzip.compress(b,9,mtime=0);d+='static const unsigned char f%d[]={%s};\n'%(i,','.join(map(str,z)));o+=' {"%s","%s","\\"%s\\"",f%d,%d},\n'%(ch,t,hashlib.md5(b).hexdigest()[:16],i,len(z))
open('fichiers.h','w').write(d+o+'};\n')
P
python3 -m ziglang cc -target aarch64-linux-musl -Os -s -Wall -o serveur serveur.c
[ "$1" = pc ] && python3 -m ziglang cc -target x86_64-linux-musl -O1 -g -Wall -o serveur-pc serveur.c
ls -la moteur.wasm serveur
