#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp="$(mktemp -d)"
# trap 'rm -rf "$tmp"' EXIT HUP INT TERM
echo "Temp dir: $tmp" >&2
python3 - "$tmp" <<'PY'
from pathlib import Path
import struct
import sys
import zlib

root=Path(sys.argv[1])
# P3MT candidate, all triangle ranges contiguous and in-bounds.
ranges=[(0,1,10,2),(1,2,10,2),(3,1,12,7)]
(root/"test.p3mt").write_bytes(
    struct.pack("<4sHH",b"P3MT",1,len(ranges))+
    b"".join(struct.pack("<4H",*r) for r in ranges))
# Third texture 8 is valid but NOT referenced by the C5 source material.
entries=[(2,8,8,1),(7,16,8,1),(8,8,8,1)]
(root/"test.p3tx").write_bytes(
    struct.pack("<4sHH",b"P3TX",1,len(entries))+
    b"".join(struct.pack("<4H",*entry) for entry in entries))
# P3MR sidecar: mesh 25, four source triangles. C5 original primary draw
# material 10 uses slots 2/7 for three faces; material 12 uses slot 7.
source=[(0,3,10,2,7,0x0c02),(3,1,12,7,65535,0x0c02)]
body=b"".join(struct.pack("<6H",*r) for r in source)
header=struct.pack("<4s4HI",b"P3MR",1,25,4,len(source),zlib.crc32(body))
good=header+body
(root/"good.p3mr").write_bytes(good)
bad=bytearray(good);bad[-1]^=1
(root/"badcrc.p3mr").write_bytes(bad)
(root/"short.p3mr").write_bytes(good[:-1])
print("Python done", file=sys.stderr)
PY

echo "After Python:" >&2
ls -la "$tmp"/ >&2

cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/model_materials.c -o "$tmp/model_materials.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/model_textures.c -o "$tmp/model_textures.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/model_material_texture.c -o "$tmp/model_material_texture.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/source_material_map.c -o "$tmp/source_material_map.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/source_material_texture_match.c -o "$tmp/source_material_texture_match.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/source_shader_caps.c -o "$tmp/source_shader_caps.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/verified_primitive_uv_bridge.c -o "$tmp/verified_primitive_uv_bridge.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/verified_geometry_pair.c -o "$tmp/verified_geometry_pair.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/verified_primitive_bridge.c -o "$tmp/verified_primitive_bridge.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/verified_vertex_uv.c -o "$tmp/verified_vertex_uv.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/verified_vertex_stream.c -o "$tmp/verified_vertex_stream.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/verified_primitive_stream.c -o "$tmp/verified_primitive_stream.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/verified_material_uv_draw.c -o "$tmp/verified_material_uv_draw.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/source_color_ranges.c -o "$tmp/source_color_ranges.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/source_material_words.c -o "$tmp/source_material_words.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/nitrofs_loader.c -o "$tmp/nitrofs_loader.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource \
    -c source/lz77_decompress.c -o "$tmp/lz77_decompress.o"
cc -std=c11 -Wall -Wextra -Werror -O2 -Isource \
    "$tmp/model_materials.o" "$tmp/model_textures.o" "$tmp/model_material_texture.o" \
    "$tmp/source_material_map.o" "$tmp/source_material_texture_match.o" \
    "$tmp/source_shader_caps.o" "$tmp/verified_primitive_uv_bridge.o" \
    "$tmp/verified_geometry_pair.o" "$tmp/verified_primitive_bridge.o" \
    "$tmp/verified_vertex_uv.o" "$tmp/verified_vertex_stream.o" \
    "$tmp/verified_primitive_stream.o" "$tmp/verified_material_uv_draw.o" \
    "$tmp/source_color_ranges.o" "$tmp/source_material_words.o" \
    "$tmp/nitrofs_loader.o" "$tmp/lz77_decompress.o" \
    tests/test_c109_original_material_refs.c -o "$tmp/c109"

echo "After compile:" >&2
ls -la "$tmp"/ >&2

"$tmp/c109" "$tmp/test.p3mt" "$tmp/test.p3tx" "$tmp/good.p3mr" "$tmp/badcrc.p3mr" "$tmp/short.p3mr"
echo "Exit code: $?" >&2