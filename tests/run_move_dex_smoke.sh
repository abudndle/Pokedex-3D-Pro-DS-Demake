#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
python3 - "$tmp/moves.p3dm" <<'PY'
import struct,sys
rows=[]
for i in range(559):
    name=b'Pound' if i==0 else (b'Punch' if i==1 else b'Move')
    desc=b'Fixture only';effect=b'No original assets'
    rows.append(struct.pack('<HHH',len(name),len(desc),len(effect))+name+desc+effect)
base=8+4*560;offsets=[base]
for r in rows:offsets.append(offsets[-1]+len(r))
with open(sys.argv[1],'wb') as f:
    f.write(b'P3DM'+struct.pack('<HH',1,559))
    f.write(struct.pack('<560I',*offsets))
    for r in rows:f.write(r)
PY
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/move_dex.c -o "$tmp/move_dex.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/nitrofs_loader.c -o "$tmp/nitrofs_loader.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/lz77_decompress.c -o "$tmp/lz77_decompress.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -Isource \
    "$tmp/move_dex.o" "$tmp/nitrofs_loader.o" "$tmp/lz77_decompress.o" \
    tests/test_move_dex_smoke.c -o "$tmp/test"
"$tmp/test" "$tmp/moves.p3dm"