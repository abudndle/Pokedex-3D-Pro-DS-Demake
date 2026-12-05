#include "fsb_engine.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <stdlib.h>

/* Test fixture: synthetic FSB matching test_c355_fsb_ui_symbols.py fixture() */
static uint8_t test_fsb_fixture[] = {
    /* Header (32 bytes = 8 uint32) */
    0x20, 0x00, 0x00, 0x00,  /* start = 32 */
    0x50, 0x00, 0x00, 0x00,  /* compiled_end = 80 */
    0x5c, 0x00, 0x00, 0x00,  /* linkage_end = 92 */
    0x5c, 0x00, 0x00, 0x00,  /* strings_start = 92 */
    0x9e, 0x00, 0x00, 0x00,  /* file_end = 158 (92 + 66 string pool) */
    0x00, 0x80, 0x58, 0x4f,  /* signature = 0x4f588000 */
    0x00, 0x00, 0x00, 0x00,  /* r0 = 0 */
    0x00, 0x00, 0x00, 0x00,  /* r1 = 0 */
    /* Compiled bytecode (48 bytes = 0x11) */
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11,
    /* Linkage section (12 bytes = 1 record) */
    0x22, 0x22, 0x22, 0x22,  /* key_a = 0x22222222 */
    0x22, 0x22, 0x22, 0x22,  /* key_b = 0x22222222 */
    0x30, 0x00, 0x00, 0x00,  /* site = 48 (relative to file start) */
    /* String pool (52 bytes) */
    'p', 'a', 'g', 'e', '_', 't', 'i', 't', 'l', 'e', 0x00,  /* 11 bytes */
    'p', 'a', 'g', 'e', '_', 'm', 'e', 'n', 'u', 0x00,       /* 10 bytes */
    'p', 'a', 'g', 'e', '_', 'v', 'i', 'e', 'w', 'e', 'r', 0x00, /* 12 bytes */
    'T', 'o', 'u', 'c', 'h', 'L', 'i', 's', 't', 'M', 0x00,  /* 11 bytes */
    'B', 'U', 'T', 'T', 'O', 'N', '_', 'M', 0x00,             /* 9 bytes */
    's', 'o', 'u', 'r', 'c', 'e', '-', 'n', 'a', 'm', 'e', 0x00, /* 12 bytes */
    0x00  /* Extra null for double_nul test */
};

static uint8_t test_fsb_fixture_en[] = {
    /* Same header but different string pool for English */
    0x20, 0x00, 0x00, 0x00,  /* start = 32 */
    0x50, 0x00, 0x00, 0x00,  /* compiled_end = 80 */
    0x5c, 0x00, 0x00, 0x00,  /* linkage_end = 92 */
    0x5c, 0x00, 0x00, 0x00,  /* strings_start = 92 */
    0x9e, 0x00, 0x00, 0x00,  /* file_end = 158 */
    0x00, 0x80, 0x58, 0x4f,  /* signature = 0x4f588000 */
    0x00, 0x00, 0x00, 0x00,  /* r0 = 0 */
    0x00, 0x00, 0x00, 0x00,  /* r1 = 0 */
    /* Compiled bytecode (48 bytes) */
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11,
    /* Linkage section (12 bytes) */
    0x22, 0x22, 0x22, 0x22,
    0x22, 0x22, 0x22, 0x22,
    0x30, 0x00, 0x00, 0x00,
    /* String pool (English variants) */
    'p', 'a', 'g', 'e', '_', 't', 'i', 't', 'l', 'e', 0x00,
    'p', 'a', 'g', 'e', '_', 'm', 'e', 'n', 'u', 0x00,
    'p', 'a', 'g', 'e', '_', 'v', 'i', 'e', 'w', 'e', 'r', 0x00,
    'T', 'o', 'u', 'c', 'h', 'L', 'i', 's', 't', 'M', 0x00,
    'B', 'U', 'T', 'T', 'O', 'N', '_', 'M', 0x00,
    's', 'o', 'u', 'r', 'c', 'e', '-', 'n', 'a', 'm', 'e', 0x00,
    0x00
};

/* Test linkage fixture matching test_c356_fsb_linkage_sites.py synthetic_fsb() */
static uint8_t test_linkage_fsb[] = {
    /* Header */
    0x20, 0x00, 0x00, 0x00,  /* start = 32 */
    0xac, 0x00, 0x00, 0x00,  /* compiled_end = 172 (32 + 140) */
    0xd0, 0x00, 0x00, 0x00,  /* linkage_end = 208 (172 + 36) */
    0xd0, 0x00, 0x00, 0x00,  /* strings_start = 208 */
    0x03, 0x01, 0x00, 0x00,  /* file_end = 259 (208 + 51 string pool) */
    0x00, 0x80, 0x58, 0x4f,  /* signature */
    0x00, 0x00, 0x00, 0x00,  /* r0 */
    0x00, 0x00, 0x00, 0x00,  /* r1 */
    /* Bytecode (140 bytes = 0x12) */
    0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12,
    0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12,
    0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12,
    0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12,
    0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12,
    0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12,
    0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12,
    0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12,
    0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12,
    0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12,
    0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12,
    0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12,
    0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12,
    0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12,
    0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12,
    0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12,
    0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12,
    0x12, 0x12, 0x12, 0x12,
    /* Linkage records (3 * 12 bytes = 36) */
    0x78, 0x56, 0x34, 0x12,  /* key_a = 0x12345678 */
    0x01, 0xef, 0xcd, 0xab,  /* key_b = 0xabcdef01 */
    0x50, 0x00, 0x00, 0x00,  /* site = 80 (32 + 48) */
    0xab, 0x89, 0x67, 0x45,  /* key_a = 0x456789ab */
    0x00, 0x00, 0x00, 0x00,  /* key_b = 0 */
    0x74, 0x00, 0x00, 0x00,  /* site = 116 (32 + 84) */
    0x78, 0x56, 0x34, 0x12,  /* key_a = 0x12345678 (duplicate for test) */
    0x01, 0xef, 0xcd, 0xab,  /* key_b = 0xabcdef01 */
    0x8c, 0x00, 0x00, 0x00,  /* site = 140 (32 + 108) */
    /* Strings */
    'p', 'a', 'g', 'e', '_', 't', 'i', 't', 'l', 'e', 0x00,
    't', 'e', 's', 't', 0x00,
    's', 'a', 'm', 'p', 'l', 'e', 0x00,
    'T', 'I', 'T', 'L', 'E', '_', 'D', 0x00,
    'B', 'U', 'T', 'T', 'O', 'N', '_', 'M', 0x00,
    'p', 'a', 'g', 'e', '_', 'm', 'e', 'n', 'u', 0x00,
    0x00
};

void test_parse_fsb_basic() {
    printf("Testing basic FSB parsing...\n"); fflush(stdout);

    P3DFsbScript *script = NULL;
    P3DFsbResult result = p3dFSBParseFromMemory(test_fsb_fixture, sizeof(test_fsb_fixture),
                                                "page_title", "jp", &script);

    printf("  Result: %d, size: %zu\n", result, sizeof(test_fsb_fixture)); fflush(stdout);
    if (result != P3D_FSB_OK) {
        printf("  Parse failed with code %d\n", result); fflush(stdout);
    }
    assert(result == P3D_FSB_OK);
    assert(script != NULL);
    assert(strcmp(script->metadata.stem, "page_title") == 0);
    assert(strcmp(script->metadata.language, "jp") == 0);
    assert(script->metadata.source_bytes == sizeof(test_fsb_fixture));
    assert(script->compiled_size == 48);  /* 80 - 32 */
    assert(script->string_count == 6);
    assert(script->linkage_count == 1);  /* 12 bytes / 12 */

    /* Check first string */
    assert(strcmp(p3dFSBGetString(script, 0), "page_title") == 0);
    assert(strcmp(p3dFSBGetString(script, 1), "page_menu") == 0);
    assert(strcmp(p3dFSBGetString(script, 2), "page_viewer") == 0);
    assert(strcmp(p3dFSBGetString(script, 3), "TouchListM") == 0);
    assert(strcmp(p3dFSBGetString(script, 4), "BUTTON_M") == 0);
    assert(strcmp(p3dFSBGetString(script, 5), "source-name") == 0);

    /* Check linkage */
    const P3DFsbLinkage *link = p3dFSBGetLinkage(script, 0);
    assert(link != NULL);
    assert(link->key_a == 0x22222222);
    assert(link->key_b == 0x22222222);
    assert(link->code_site_offset == 48);
    assert(link->compiled_relative_offset == 16);  /* 48 - 32 */

    /* Check section hashes */
    assert(script->sections[P3D_FSB_SECTION_COMPILED].start == 32);
    assert(script->sections[P3D_FSB_SECTION_COMPILED].end == 80);
    assert(script->sections[P3D_FSB_SECTION_LINKAGE].start == 80);
    assert(script->sections[P3D_FSB_SECTION_LINKAGE].end == 92);
    assert(script->sections[P3D_FSB_SECTION_STRINGS].start == 92);
    assert(script->sections[P3D_FSB_SECTION_STRINGS].end == 158);

    p3dFSBFreeScript(script);
    printf("  PASSED\n");
}

void test_parse_fsb_english() {
    printf("Testing English FSB parsing...\n");

    P3DFsbScript *script = NULL;
    P3DFsbResult result = p3dFSBParseFromMemory(test_fsb_fixture_en, sizeof(test_fsb_fixture_en),
                                                "page_title", "en", &script);

    assert(result == P3D_FSB_OK);
    assert(script != NULL);
    assert(strcmp(script->metadata.language, "en") == 0);
    assert(script->string_count == 6);

    p3dFSBFreeScript(script);
    printf("  PASSED\n");
}

void test_linkage_parsing() {
    printf("Testing linkage table parsing...\n");

    P3DFsbScript *script = NULL;
    P3DFsbResult result = p3dFSBParseFromMemory(test_linkage_fsb, sizeof(test_linkage_fsb),
                                                "page_title", "jp", &script);

    assert(result == P3D_FSB_OK);
    assert(script != NULL);
    assert(script->linkage_count == 3);

    const P3DFsbLinkage *link0 = p3dFSBGetLinkage(script, 0);
    assert(link0->key_a == 0x12345678);
    assert(link0->key_b == 0xabcdef01);
    assert(link0->code_site_offset == 80);
    assert(link0->compiled_relative_offset == 48);  /* 80 - 32 */

    const P3DFsbLinkage *link1 = p3dFSBGetLinkage(script, 1);
    assert(link1->key_a == 0x456789ab);
    assert(link1->key_b == 0);
    assert(link1->code_site_offset == 116);
    assert(link1->compiled_relative_offset == 84);  /* 116 - 32 */

    const P3DFsbLinkage *link2 = p3dFSBGetLinkage(script, 2);
    assert(link2->key_a == 0x12345678);
    assert(link2->key_b == 0xabcdef01);
    assert(link2->code_site_offset == 140);
    assert(link2->compiled_relative_offset == 108);  /* 140 - 32 */

    p3dFSBFreeScript(script);
    printf("  PASSED\n");
}

void test_find_string() {
    printf("Testing string lookup...\n");

    P3DFsbScript *script = NULL;
    P3DFsbResult result = p3dFSBParseFromMemory(test_fsb_fixture, sizeof(test_fsb_fixture),
                                                "page_title", "jp", &script);

    assert(result == P3D_FSB_OK);

    uint32_t idx;
    assert(p3dFSBFindString(script, "page_title", &idx) == 1);
    assert(idx == 0);
    assert(p3dFSBFindString(script, "page_menu", &idx) == 1);
    assert(idx == 1);
    assert(p3dFSBFindString(script, "BUTTON_M", &idx) == 1);
    assert(idx == 4);
    assert(p3dFSBFindString(script, "nonexistent", &idx) == 0);

    p3dFSBFreeScript(script);
    printf("  PASSED\n");
}

void test_find_linkage() {
    printf("Testing linkage lookup...\n");

    P3DFsbScript *script = NULL;
    P3DFsbResult result = p3dFSBParseFromMemory(test_linkage_fsb, sizeof(test_linkage_fsb),
                                                "page_title", "jp", &script);

    assert(result == P3D_FSB_OK);

    uint32_t idx;
    assert(p3dFSBFindLinkage(script, 0x12345678, 0xabcdef01, &idx) == 1);
    assert(idx == 0);
    assert(p3dFSBFindLinkage(script, 0x456789ab, 0, &idx) == 1);
    assert(idx == 1);
    assert(p3dFSBFindLinkage(script, 0xdeadbeef, 0xcafebabe, &idx) == 0);

    p3dFSBFreeScript(script);
    printf("  PASSED\n");
}

void test_language_pair_verification() {
    printf("Testing JP/EN language pair verification...\n");

    P3DFsbScript *jp_script = NULL;
    P3DFsbScript *en_script = NULL;

    P3DFsbResult result = p3dFSBParseFromMemory(test_linkage_fsb, sizeof(test_linkage_fsb),
                                                "page_title", "jp", &jp_script);
    assert(result == P3D_FSB_OK);

    /* Create EN version with same linkages */
    uint8_t en_fsb[sizeof(test_linkage_fsb)];
    memcpy(en_fsb, test_linkage_fsb, sizeof(test_linkage_fsb));
    /* Modify stem in string pool to be English */
    en_fsb[208] = 'p'; en_fsb[209] = 'a'; en_fsb[210] = 'g'; en_fsb[211] = 'e'; en_fsb[212] = '_'; en_fsb[213] = 't'; en_fsb[214] = 'i'; en_fsb[215] = 't'; en_fsb[216] = 'l'; en_fsb[217] = 'e'; en_fsb[218] = 0;

    result = p3dFSBParseFromMemory(en_fsb, sizeof(en_fsb), "page_title", "en", &en_script);
    assert(result == P3D_FSB_OK);

    assert(p3dFSBVerifyLanguagePair(jp_script, en_script) == 1);

    p3dFSBFreeScript(jp_script);
    p3dFSBFreeScript(en_script);
    printf("  PASSED\n");
}

void test_engine_init_free() {
    printf("Testing engine init/free...\n");

    P3DFsbEngine engine;
    assert(p3dFSBEngineInit(&engine) == 1);
    assert(engine.script_capacity == 32);
    assert(engine.ui_element_capacity == 256);
    assert(engine.script_count == 0);
    assert(engine.ui_element_count == 0);

    p3dFSBEngineFree(&engine);
    assert(engine.scripts == NULL);
    assert(engine.ui_elements == NULL);
    printf("  PASSED\n");
}

void test_engine_load_script() {
    printf("Testing engine script loading...\n");

    P3DFsbEngine engine;
    assert(p3dFSBEngineInit(&engine) == 1);

    /* Load from memory (simulating NitroFS) */
    assert(p3dFSBEngineLoadScriptFromMemory(&engine, test_fsb_fixture, sizeof(test_fsb_fixture),
                                             "page_title", "jp") == 1);
    assert(engine.script_count == 1);

    P3DFsbScript *found = p3dFSBEngineFindScript(&engine, "page_title", "jp");
    assert(found != NULL);
    assert(found == engine.scripts[0]);

    /* Load English version */
    assert(p3dFSBEngineLoadScriptFromMemory(&engine, test_fsb_fixture_en, sizeof(test_fsb_fixture_en),
                                             "page_title", "en") == 1);
    assert(engine.script_count == 2);

    found = p3dFSBEngineFindScript(&engine, "page_title", "en");
    assert(found != NULL);

    /* Not found */
    assert(p3dFSBEngineFindScript(&engine, "nonexistent", "jp") == NULL);

    p3dFSBEngineFree(&engine);
    printf("  PASSED\n");
}

void test_opcode_execution() {
    printf("Testing opcode execution...\n");

    /* Create a simple script with bytecode */
    uint8_t bytecode[] = {
        P3D_FSB_OP_SPRITE_CREATE,
        P3D_FSB_OP_LOAD_CONST, 0x40, 0x00, 0x00, 0x00,  /* x = 64 */
        P3D_FSB_OP_LOAD_CONST, 0x30, 0x00, 0x00, 0x00,  /* y = 48 */
        P3D_FSB_OP_SPRITE_POSITION,
        P3D_FSB_OP_LOAD_CONST, 0x20, 0x00, 0x00, 0x00,  /* w = 32 */
        P3D_FSB_OP_LOAD_CONST, 0x20, 0x00, 0x00, 0x00,  /* h = 32 */
        P3D_FSB_OP_SPRITE_SIZE,
        P3D_FSB_OP_LOAD_CONST, 0x05, 0x00, 0x00, 0x00,  /* atlas_id = 5 */
        P3D_FSB_OP_SPRITE_ATLAS,
        P3D_FSB_OP_END
    };

    /* Build minimal FSB with this bytecode */
    /* String pool: 5 strings = ~40 bytes */
    size_t string_pool_size = 40;
    size_t fsb_size = P3D_FSB_HEADER_SIZE + sizeof(bytecode) + 12 + string_pool_size;
    uint8_t *fsb = (uint8_t *)malloc(fsb_size);
    memset(fsb, 0, fsb_size);

    /* Header */
    uint32_t compiled_end = 32 + sizeof(bytecode);
    uint32_t linkage_end = compiled_end + 12;
    uint32_t strings_start = linkage_end;
    uint32_t file_end = strings_start + string_pool_size;

    fsb[0] = 0x20; fsb[1] = 0x00; fsb[2] = 0x00; fsb[3] = 0x00;  /* start */
    fsb[4] = compiled_end & 0xFF; fsb[5] = (compiled_end >> 8) & 0xFF; fsb[6] = 0; fsb[7] = 0;
    fsb[8] = linkage_end & 0xFF; fsb[9] = (linkage_end >> 8) & 0xFF; fsb[10] = 0; fsb[11] = 0;
    fsb[12] = strings_start & 0xFF; fsb[13] = (strings_start >> 8) & 0xFF; fsb[14] = 0; fsb[15] = 0;
    fsb[16] = file_end & 0xFF; fsb[17] = (file_end >> 8) & 0xFF; fsb[18] = 0; fsb[19] = 0;
    fsb[20] = 0x00; fsb[21] = 0x80; fsb[22] = 0x58; fsb[23] = 0x4f;  /* magic */
    fsb[24] = 0; fsb[25] = 0; fsb[26] = 0; fsb[27] = 0;
    fsb[28] = 0; fsb[29] = 0; fsb[30] = 0; fsb[31] = 0;

    /* Bytecode */
    memcpy(fsb + 32, bytecode, sizeof(bytecode));

    /* Linkage (1 valid record) */
    /* key_a = 0x11111111 */
    fsb[compiled_end] = 0x11; fsb[compiled_end + 1] = 0x11; fsb[compiled_end + 2] = 0x11; fsb[compiled_end + 3] = 0x11;
    /* key_b = 0x22222222 */
    fsb[compiled_end + 4] = 0x22; fsb[compiled_end + 5] = 0x22; fsb[compiled_end + 6] = 0x22; fsb[compiled_end + 7] = 0x22;
    /* site = 40 (within bytecode range 32-48) */
    fsb[compiled_end + 8] = 0x28; fsb[compiled_end + 9] = 0x00; fsb[compiled_end + 10] = 0x00; fsb[compiled_end + 11] = 0x00;

    /* Strings (need at least 5 for validation) */
    char *str_ptr = (char *)(fsb + strings_start);
    strcpy(str_ptr, "test_script"); str_ptr += 12;
    strcpy(str_ptr, "sprite"); str_ptr += 7;
    strcpy(str_ptr, "position"); str_ptr += 9;
    strcpy(str_ptr, "size"); str_ptr += 5;
    strcpy(str_ptr, "atlas"); str_ptr += 6;
    *str_ptr = 0;

    P3DFsbEngine engine;
    assert(p3dFSBEngineInit(&engine) == 1);

    assert(p3dFSBEngineLoadScriptFromMemory(&engine, fsb, fsb_size, "test_script", "jp") == 1);
    P3DFsbScript *script = p3dFSBEngineFindScript(&engine, "test_script", "jp");
    assert(script != NULL);

    assert(p3dFSBEngineExecuteScript(&engine, script) == 1);

    /* Check UI element was created */
    assert(engine.ui_element_count == 1);
    P3DFsbUIElement *elem = &engine.ui_elements[0];
    assert(elem->type == P3D_FSB_UI_SPRITE);
    assert(elem->x == 64);
    assert(elem->y == 48);
    assert(elem->width == 32);
    assert(elem->height == 32);
    assert(elem->atlas_texture_id == 5);
    assert(elem->visible == 1);

    p3dFSBEngineFree(&engine);
    free(fsb);
    printf("  PASSED\n");
}

static void touch_test_callback(const P3DFsbUIElement *e, const P3DFsbTouchEvent *ev, void *ctx) {
    int *called = (int *)ctx;
    *called = 1;
    (void)e; (void)ev;
}

void test_touch_dispatch() {
    printf("Testing touch event dispatch...\n");

    P3DFsbEngine engine;
    assert(p3dFSBEngineInit(&engine) == 1);

    /* Create a hitbox element manually */
    P3DFsbUIElement *elem = p3dFSBEngineAllocElement(&engine, P3D_FSB_UI_HITBOX);
    assert(elem != NULL);
    elem->x = 100; elem->y = 100;
    elem->width = 50; elem->height = 30;
    elem->touch_enabled = 1;
    elem->visible = 1;

    engine.touch_callback = touch_test_callback;

    /* Touch inside hitbox */
    P3DFsbTouchEvent event = {120, 110, 1, 0};
    int ctx = 0;
    engine.touch_user_context = &ctx;
    assert(p3dFSBEngineDispatchTouch(&engine, &event) == 1);
    assert(ctx == 1);

    /* Touch outside hitbox */
    ctx = 0;
    event.x = 200; event.y = 200;
    assert(p3dFSBEngineDispatchTouch(&engine, &event) == 0);
    assert(ctx == 0);

    /* Touch when disabled */
    elem->touch_enabled = 0;
    ctx = 0;
    event.x = 120; event.y = 110;
    assert(p3dFSBEngineDispatchTouch(&engine, &event) == 0);
    assert(ctx == 0);

    p3dFSBEngineFree(&engine);
    printf("  PASSED\n");
}

void test_error_cases() {
    printf("Testing error cases...\n");

    P3DFsbScript *script = NULL;

    /* Too small */
    uint8_t tiny[10] = {0};
    assert(p3dFSBParseFromMemory(tiny, 10, "test", "jp", &script) == P3D_FSB_ERR_TRUNCATED);

    /* Invalid magic */
    uint8_t bad_magic[32] = {0};
    bad_magic[0] = 0x20; bad_magic[4] = 0x50; bad_magic[8] = 0x5c; bad_magic[12] = 0x5c;
    bad_magic[16] = 0x7c; bad_magic[20] = 0xFF; bad_magic[21] = 0xFF; bad_magic[22] = 0xFF; bad_magic[23] = 0xFF;
    assert(p3dFSBParseFromMemory(bad_magic, 32, "test", "jp", &script) == P3D_FSB_ERR_INVALID_MAGIC);

    /* Invalid bounds (compiled_end <= start) */
    uint8_t bad_bounds[32] = {0};
    bad_bounds[0] = 0x20; bad_bounds[4] = 0x10;  /* compiled_end = 16 < start = 32 */
    bad_bounds[8] = 0x5c; bad_bounds[12] = 0x5c; bad_bounds[16] = 0x7c;
    bad_bounds[20] = 0x00; bad_bounds[21] = 0x80; bad_bounds[22] = 0x58; bad_bounds[23] = 0x4f;
    assert(p3dFSBParseFromMemory(bad_bounds, 32, "test", "jp", &script) == P3D_FSB_ERR_INVALID_BOUNDS);

    /* Invalid identity (first string doesn't match stem) */
    uint8_t bad_identity[sizeof(test_fsb_fixture)];
    memcpy(bad_identity, test_fsb_fixture, sizeof(test_fsb_fixture));
    bad_identity[92] = 'w'; bad_identity[93] = 'r'; bad_identity[94] = 'o'; bad_identity[95] = 'n'; bad_identity[96] = 'g'; bad_identity[97] = 0;
    assert(p3dFSBParseFromMemory(bad_identity, sizeof(bad_identity), "page_title", "jp", &script) == P3D_FSB_ERR_INVALID_IDENTITY);

    printf("  PASSED\n");
}

int main() {
    printf("Running FSB Engine Tests\n");
    printf("========================\n\n");

    test_parse_fsb_basic();
    test_parse_fsb_english();
    test_linkage_parsing();
    test_find_string();
    test_find_linkage();
    test_language_pair_verification();
    test_engine_init_free();
    test_engine_load_script();
    test_opcode_execution();
    test_touch_dispatch();
    test_error_cases();

    printf("\n========================\n");
    printf("All tests PASSED!\n");
    return 0;
}