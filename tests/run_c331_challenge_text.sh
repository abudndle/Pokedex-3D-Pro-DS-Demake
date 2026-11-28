#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
python3 - "$tmp" <<'PYFIXTURE'
from pathlib import Path
import struct,sys
root=Path(sys.argv[1])
for variant in ('valid','missing_names','missing_descriptions','blank_names','blank_clues','control_text'):
    with (root/(variant+'.p3dx')).open('wb') as f:
        f.write(struct.pack('<4sHH',b'P3DX',1,649))
        for i in range(649):
            name=b'' if variant=='missing_names' else ('Synthetic %03d'%i).encode()
            clue=b'' if variant=='missing_descriptions' else b'S'*180
            if variant=='blank_names': name=b' \t\x1b\x7f'
            if variant=='blank_clues': clue=b' \n\x1b\x7f'
            if variant=='control_text':
                name=b'Name\x1b'+('%03d'%i).encode()+b'\x7f'
                clue=b'Source\tclue\nwith\x7fcontrols'
            f.write(name.ljust(32,b'\0')+clue.ljust(192,b'\0')+b'\0'*32)
PYFIXTURE
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/challenge.c -o "$tmp/challenge.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/challenge_text.c -o "$tmp/challenge_text.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/dex_text.c -o "$tmp/dex_text.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/nitrofs_loader.c -o "$tmp/nitrofs_loader.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/lz77_decompress.c -o "$tmp/lz77_decompress.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -Isource \
    "$tmp/challenge.o" "$tmp/challenge_text.o" "$tmp/dex_text.o" \
    "$tmp/nitrofs_loader.o" "$tmp/lz77_decompress.o" \
    tests/test_c331_challenge_text.c -o "$tmp/test"
"$tmp/test" "$tmp/valid.p3dx" "$tmp/missing_names.p3dx" "$tmp/missing_descriptions.p3dx" "$tmp/blank_names.p3dx" "$tmp/blank_clues.p3dx" "$tmp/control_text.p3dx"