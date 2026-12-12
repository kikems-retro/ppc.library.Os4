#!/bin/sh
# Comprobación de tipos de los fuentes OS4 con un gcc PPC genérico:
# se preprocesa con los includes del SDK y se mete el Self en cada
# llamada IXxx->Func(...) (lo que hace el gcc de OS4 por su cuenta).
SDK=${SDK:-/path/to/AmigaOS4-SDK}
I="-nostdinc -I$SDK/base/Include/include_h -I$SDK/newlib/newlib/include -isystem $(powerpc-linux-gnu-gcc -print-file-name=include)"
for f in "$@"; do
  powerpc-linux-gnu-gcc -E -D__amigaos4__ -U__linux__ -Ulinux -U__unix__ $I -msdata=none "$f" > /tmp/pp.i || continue
  python3 - <<'PY'
import re
s=open('/tmp/pp.i').read()
s=re.sub(r'\b(I[A-Z]\w*)->(\w+)\(\s*\)', r'\1->\2(\1)', s)
s=re.sub(r'\b(I[A-Z]\w*)->(\w+)\((?!\1\))', r'\1->\2(\1, ', s)
open('/tmp/pp2.c','w').write(s)
PY
  echo "== $f"
  powerpc-linux-gnu-gcc -fsyntax-only -Wall -Wno-attributes -Wno-deprecated-declarations -Wno-unused-function -msdata=none -x c /tmp/pp2.c 2>&1 | grep -E "error|warning" | sed 's|/tmp/pp2.c|'"$f"'(pp)|' | head -15
done
