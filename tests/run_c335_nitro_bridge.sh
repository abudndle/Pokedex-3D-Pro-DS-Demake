#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT HUP INT TERM

# First compilation: synthetic test without Nitro Engine
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/nitro_source_bridge.c -o "$tmp/nitro_source_bridge.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/nitrofs_loader.c -o "$tmp/nitrofs_loader.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/lz77_decompress.c -o "$tmp/lz77_decompress.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -Isource \
    "$tmp/nitro_source_bridge.o" "$tmp/nitrofs_loader.o" "$tmp/lz77_decompress.o" \
    tests/c335_nitro_source_bridge.c -o "$tmp/c335"
"$tmp/c335"

# Second compilation: with Nitro Engine stub
# Create synthetic asset files for nitrofs_loader in test host mode
mkdir -p "$tmp/nitro:/models/nitro"
python3 - "$tmp/nitro:/models/nitro" <<'PY'
import struct
import sys
from pathlib import Path
root = Path(sys.argv[1])
vx = bytes([0x50,0x33,0x56,0x58,0x19,0,0,1])
ix = bytes([0x50,0x33,0x49,0x58,0x19,0,0,1])
dl = struct.pack("<4I", 2, 0x41, 0, 0)
def crc32(data):
    crc = 0xffffffff
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ (0xedb88320 if (crc & 1) else 0)
    return (~crc) & 0xffffffff
manifest = bytearray(36)
manifest[0:4] = b"P3NE"
manifest[4] = 1
manifest[5] = 0
manifest[6:8] = struct.pack("<H", 25)
crc_vx = crc32(vx)
crc_ix = crc32(ix)
crc_mesh = crc32(dl)
manifest[8:12] = struct.pack("<I", crc_vx)
manifest[12:16] = struct.pack("<I", crc_ix)
manifest[16:20] = struct.pack("<I", len(dl))
manifest[20:24] = struct.pack("<I", crc_mesh)
manifest[24:28] = struct.pack("<I", 0)
manifest[28:32] = struct.pack("<I", 0)
manifest[32:36] = struct.pack("<I", crc32(manifest[:32]))
(root / "p025.p3ne").write_bytes(manifest)
(root / "p025.dl").write_bytes(dl)
dsa = bytearray(68)
dsa[0:4] = struct.pack("<I", 1)
dsa[4:8] = struct.pack("<I", 2)
dsa[8:12] = struct.pack("<I", 1)
joint_dl = struct.pack("<4I", 3, 0x00411440, 30, 0)
manifest2 = bytearray(36)
manifest2[0:4] = b"P3NE"
manifest2[4] = 1
manifest2[5] = 1
manifest2[6:8] = struct.pack("<H", 25)
crc_joint = crc32(joint_dl)
crc_dsa = crc32(dsa)
manifest2[8:12] = struct.pack("<I", crc_vx)
manifest2[12:16] = struct.pack("<I", crc_ix)
manifest2[16:20] = struct.pack("<I", len(joint_dl))
manifest2[20:24] = struct.pack("<I", crc_joint)
manifest2[24:28] = struct.pack("<I", len(dsa))
manifest2[28:32] = struct.pack("<I", crc_dsa)
manifest2[32:36] = struct.pack("<I", crc32(manifest2[:32]))
(root / "p025_anim.p3ne").write_bytes(manifest2)
(root / "p025.dsm").write_bytes(joint_dl)
(root / "p025.dsa").write_bytes(dsa)
PY

cc -std=c11 -Wall -Wextra -Werror -O2 -DP3D_USE_NITRO_ENGINE -DC7_TEST_HOST \
    -Dfopen=test_fopen -Itests/nitro_engine_stub -Isource \
    -c source/nitro_source_bridge.c -o "$tmp/adapter.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DP3D_USE_NITRO_ENGINE -DC7_TEST_HOST \
    -Dfopen=test_fopen -Itests/nitro_engine_stub -Isource \
    -c source/nitrofs_loader.c -o "$tmp/nitrofs_loader2.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DP3D_USE_NITRO_ENGINE -DC7_TEST_HOST \
    -Dfopen=test_fopen -Itests/nitro_engine_stub -Isource \
    -c source/lz77_decompress.c -o "$tmp/lz77_decompress2.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DP3D_USE_NITRO_ENGINE \
    -Itests/nitro_engine_stub -Isource tests/c335_nitro_source_bridge.c \
    "$tmp/adapter.o" "$tmp/nitrofs_loader2.o" "$tmp/lz77_decompress2.o" -o "$tmp/c335-adapter"
(cd "$tmp" && ./c335-adapter)