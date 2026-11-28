#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
python3 - "$tmp/dex.bin" <<'PY'
import struct,sys
with open(sys.argv[1],'wb') as f:
    f.write(b'P3DX'+bytes((1,0))+struct.pack('<H',649))
    for i in range(649):
        name=({0:'Bulbasaur',1:'Ivysaur',2:'Venusaur',3:'Charmander'}.get(i,'Other')).encode()
        f.write(name.ljust(32,b'\0') + b'\0'*224)
PY
cc -std=c11 -Wall -Wextra -Werror -O2 -DC7_TEST_HOST -Isource source/dex_search.c source/dex_text.c source/records.c source/feature_menu.c source/dsi_features.c source/nitrofs_loader.c source/lz77_decompress.c tests/test_dex_search_smoke.c -o "$tmp/dex_test"
"$tmp/dex_test" "$tmp/dex.bin"

cc -std=c11 -Wall -Wextra -Werror -O2 -Isource \
    source/feature_menu.c source/dsi_features.c \
    tests/test_feature_menu_bounds.c -o "$tmp/menu_test"
"$tmp/menu_test"

cc -std=c11 -Wall -Wextra -Werror -O2 -Isource \
    source/bookmark_edit.c tests/c362_bookmark_edit.c -o "$tmp/bookmark_test"
"$tmp/bookmark_test"

cc -std=c11 -Wall -Wextra -Werror -O2 -Isource \
    source/bookmark_edit.c source/bookmark_navigation.c \
    tests/c363_bookmark_navigation.c -o "$tmp/bookmark_navigation_test"
"$tmp/bookmark_navigation_test"

cc -std=c11 -Wall -Wextra -Werror -O2 -Isource \
    source/bookmark_edit.c source/bookmark_store.c \
    tests/c364_bookmark_store.c -o "$tmp/bookmark_store_test"
"$tmp/bookmark_store_test" "$tmp/bookmarks"

cc -std=c11 -Wall -Wextra -Werror -O2 -Isource \
    source/bookmark_edit.c source/bookmark_navigation.c source/bookmark_settings.c \
    source/feature_menu.c source/dsi_features.c \
    tests/c365_bookmark_settings.c -o "$tmp/bookmark_settings_test"
"$tmp/bookmark_settings_test"

cc -std=c11 -Wall -Wextra -Werror -O2 -Isource \
    source/bookmark_edit.c source/bookmark_navigation.c source/bookmark_settings.c \
    source/bookmark_store.c source/bookmark_session.c \
    source/feature_menu.c source/dsi_features.c \
    tests/c366_bookmark_session.c -o "$tmp/bookmark_session_test"
"$tmp/bookmark_session_test" "$tmp/session_bookmarks"

python3 tests/c387_native_bookmark_wiring.py
