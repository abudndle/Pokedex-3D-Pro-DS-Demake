#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp)
trap 'rm -f "$tmp"' EXIT HUP INT TERM
cc -std=c11 -O2 -Wall -Wextra -Werror -DC7_TEST_HOST -Isource \
 -c source/verified_vertex_stream.c -o "$tmp.vertex_stream.o"
cc -std=c11 -O2 -Wall -Wextra -Werror -DC7_TEST_HOST -Isource \
 -c source/verified_primitive_stream.c -o "$tmp.primitive_stream.o"
cc -std=c11 -O2 -Wall -Wextra -Werror -DC7_TEST_HOST -Isource \
 -c source/verified_primitive_bridge.c -o "$tmp.primitive_bridge.o"
cc -std=c11 -O2 -Wall -Wextra -Werror -DC7_TEST_HOST -Isource \
 -c source/verified_geometry_pair.c -o "$tmp.geometry_pair.o"
cc -std=c11 -O2 -Wall -Wextra -Werror -DC7_TEST_HOST -Isource \
 -c source/verified_primitive_draw.c -o "$tmp.primitive_draw.o"
cc -std=c11 -O2 -Wall -Wextra -Werror -DC7_TEST_HOST -Isource \
 -c source/nitrofs_loader.c -o "$tmp.nitrofs_loader.o"
cc -std=c11 -O2 -Wall -Wextra -Werror -DC7_TEST_HOST -Isource \
 -c source/lz77_decompress.c -o "$tmp.lz77_decompress.o"
cc -std=c11 -O2 -Wall -Wextra -Werror -Isource \
 "$tmp.vertex_stream.o" "$tmp.primitive_stream.o" "$tmp.primitive_bridge.o" \
 "$tmp.geometry_pair.o" "$tmp.primitive_draw.o" \
 "$tmp.nitrofs_loader.o" "$tmp.lz77_decompress.o" \
 tests/c179_private_geometry_draw_probe.c -o "$tmp"
"$tmp" "$@"
