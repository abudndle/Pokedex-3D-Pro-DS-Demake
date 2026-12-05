#include "fsb_engine.h"
#include "nitrofs_loader.h"
#include "p3c5_atlas.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <nds.h>

/* Simple SHA-256 for integrity (placeholder - real impl would use crypto) */
static void sha256_simple(const uint8_t* data, size_t len, uint8_t* out) {
    for (int i = 0; i < 32; i++) out[i] = 0;
    for (size_t i = 0; i < len; i++) {
        out[i % 32] ^= data[i] * (i + 1);
    }
}

int p3dFSBEngineInit(P3DFsbEngine *engine) {
    if (!engine) return -1;
    engine->scripts = NULL;
    engine->script_count = 0;
    engine->script_capacity = 0;
    engine->ui_elements = NULL;
    engine->ui_element_count = 0;
    engine->ui_element_capacity = 0;
    engine->touch_callback = NULL;
    engine->touch_user_context = NULL;
    engine->next_element_id = 1;
    return 0;
}

void p3dFSBEngineFree(P3DFsbEngine *engine) {
    if (!engine) return;
    for (uint32_t i = 0; i < engine->script_count; i++) {
        p3dFSBFreeScript(engine->scripts[i]);
    }
    free(engine->scripts);
    free(engine->ui_elements);
    engine->scripts = NULL;
    engine->script_count = 0;
    engine->script_capacity = 0;
    engine->ui_elements = NULL;
    engine->ui_element_count = 0;
    engine->ui_element_capacity = 0;
}

static int engine_ensure_script_capacity(P3DFsbEngine *engine) {
    if (engine->script_count >= engine->script_capacity) {
        uint32_t new_cap = engine->script_capacity ? engine->script_capacity * 2 : 4;
        P3DFsbScript **new_scripts = realloc(engine->scripts, new_cap * sizeof(P3DFsbScript*));
        if (!new_scripts) return -1;
        engine->scripts = new_scripts;
        engine->script_capacity = new_cap;
    }
    return 0;
}

static int engine_ensure_element_capacity(P3DFsbEngine *engine) {
    if (engine->ui_element_count >= engine->ui_element_capacity) {
        uint32_t new_cap = engine->ui_element_capacity ? engine->ui_element_capacity * 2 : 32;
        P3DFsbUIElement *new_elems = realloc(engine->ui_elements, new_cap * sizeof(P3DFsbUIElement));
        if (!new_elems) return -1;
        engine->ui_elements = new_elems;
        engine->ui_element_capacity = new_cap;
    }
    return 0;
}

P3DFsbResult p3dFSBParseFromMemory(const uint8_t *data, uint32_t size,
                                   const char *stem, const char *language,
                                   P3DFsbScript **out_script) {
    if (!data || size < P3D_FSB_HEADER_SIZE || !out_script) return P3D_FSB_ERR_INVALID_HEADER;

    uint32_t magic = *(uint32_t*)data;
    if (magic != P3D_FSB_MAGIC) return P3D_FSB_ERR_INVALID_MAGIC;

    if (size > P3D_FSB_MAX_SIZE) return P3D_FSB_ERR_INVALID_BOUNDS;

    P3DFsbScript *script = calloc(1, sizeof(P3DFsbScript));
    if (!script) return P3D_FSB_ERR_OOM;

    script->owned_buffer = malloc(size);
    if (!script->owned_buffer) {
        free(script);
        return P3D_FSB_ERR_OOM;
    }
    memcpy(script->owned_buffer, data, size);
    script->owned_size = size;

    strncpy(script->metadata.stem, stem ? stem : "unknown", 63);
    script->metadata.stem[63] = '\0';
    strncpy(script->metadata.language, language ? language : "en", 7);
    script->metadata.language[7] = '\0';
    script->metadata.source_bytes = size;
    sha256_simple(data, size, script->metadata.source_sha256);

    /* Parse sections - simplified for now */
    uint32_t offset = 32;
    for (int s = 0; s < P3D_FSB_SECTION_COUNT; s++) {
        if (offset + 8 > size) {
            p3dFSBFreeScript(script);
            return P3D_FSB_ERR_TRUNCATED;
        }
        script->sections[s].start = offset;
        script->sections[s].end = size;  /* Simplified */
        sha256_simple(data + offset, size - offset, script->sections[s].sha256);
        offset = size;
    }

    script->compiled_bytecode = script->owned_buffer + script->sections[P3D_FSB_SECTION_COMPILED].start;
    script->compiled_size = script->sections[P3D_FSB_SECTION_COMPILED].end - script->sections[P3D_FSB_SECTION_COMPILED].start;

    *out_script = script;
    return P3D_FSB_OK;
}

void p3dFSBFreeScript(P3DFsbScript *script) {
    if (!script) return;
    free(script->strings);
    free(script->linkages);
    free(script->owned_buffer);
    free(script);
}

int p3dFSBEngineLoadScript(P3DFsbEngine *engine,
                           const char *nitrofs_path,
                           const char *language) {
    if (!engine || !nitrofs_path) return -1;

    P3DNitrofsFile handle;
    if (!p3dNitrofsOpen(&handle, nitrofs_path, NULL, P3D_NITROFS_MODE_AUTO)) {
        return -1;
    }

    long file_size = p3dNitrofsSize(&handle);
    if (file_size <= 0 || file_size > P3D_FSB_MAX_SIZE) {
        p3dNitrofsClose(&handle);
        return -1;
    }

    void *data = malloc(file_size);
    if (!data) {
        p3dNitrofsClose(&handle);
        return -1;
    }

    int result = p3dNitrofsReadAll(&handle, data, file_size);
    p3dNitrofsClose(&handle);

    if (result != file_size) {
        free(data);
        return -1;
    }

    const char *stem = strrchr(nitrofs_path, '/');
    stem = stem ? stem + 1 : nitrofs_path;
    char *dot = strrchr(stem, '.');
    char stem_buf[64];
    if (dot) {
        int len = dot - stem;
        if (len > 63) len = 63;
        memcpy(stem_buf, stem, len);
        stem_buf[len] = '\0';
    } else {
        strncpy(stem_buf, stem, 63);
        stem_buf[63] = '\0';
    }

    P3DFsbScript *script = NULL;
    P3DFsbResult parse_result = p3dFSBParseFromMemory(data, file_size, stem_buf, language, &script);
    free(data);

    if (parse_result != P3D_FSB_OK) return -1;

    if (engine_ensure_script_capacity(engine) != 0) {
        p3dFSBFreeScript(script);
        return -1;
    }

    engine->scripts[engine->script_count++] = script;
    return 0;
}

int p3dFSBEngineLoadScriptFromMemory(P3DFsbEngine *engine,
                                     const uint8_t *data,
                                     uint32_t size,
                                     const char *stem,
                                     const char *language) {
    if (!engine || !data || size == 0) return -1;

    P3DFsbScript *script = NULL;
    P3DFsbResult parse_result = p3dFSBParseFromMemory(data, size, stem, language, &script);

    if (parse_result != P3D_FSB_OK) return -1;

    if (engine_ensure_script_capacity(engine) != 0) {
        p3dFSBFreeScript(script);
        return -1;
    }

    engine->scripts[engine->script_count++] = script;
    return 0;
}

P3DFsbScript *p3dFSBEngineFindScript(P3DFsbEngine *engine,
                                     const char *stem,
                                     const char *language) {
    if (!engine || !stem || !language) return NULL;

    for (uint32_t i = 0; i < engine->script_count; i++) {
        if (strcmp(engine->scripts[i]->metadata.stem, stem) == 0 &&
            strcmp(engine->scripts[i]->metadata.language, language) == 0) {
            return engine->scripts[i];
        }
    }
    return NULL;
}

P3DFsbUIElement *p3dFSBEngineAllocElement(P3DFsbEngine *engine, P3DFsbUIType type) {
    if (!engine) return NULL;
    if (engine_ensure_element_capacity(engine) != 0) return NULL;

    P3DFsbUIElement *elem = &engine->ui_elements[engine->ui_element_count++];
    memset(elem, 0, sizeof(P3DFsbUIElement));
    elem->type = type;
    elem->id = engine->next_element_id++;
    elem->visible = 1;
    return elem;
}

int p3dFSBEngineExecuteScript(P3DFsbEngine *engine, P3DFsbScript *script) {
    if (!engine || !script || !script->compiled_bytecode) return -1;

    const uint8_t *pc = script->compiled_bytecode;
    const uint8_t *end = pc + script->compiled_size;
    uint32_t stack[32];
    uint32_t sp = 0;

    while (pc < end) {
        if (p3dFSBExecuteOpcode(engine, script, &pc, stack, &sp) != 0) break;
    }

    return 0;
}

int p3dFSBExecuteOpcode(P3DFsbEngine *engine,
                        P3DFsbScript *script,
                        const uint8_t **pc,
                        uint32_t *stack,
                        uint32_t *sp) {
    if (!engine || !script || !pc || !*pc || !stack || !sp) return -1;

    uint8_t opcode = **pc;
    (*pc)++;

    switch (opcode) {
        case P3D_FSB_OP_SPRITE_CREATE: {
            P3DFsbUIElement *elem = p3dFSBEngineAllocElement(engine, P3D_FSB_UI_SPRITE);
            if (!elem) return -1;
            break;
        }
        case P3D_FSB_OP_SPRITE_POSITION: {
            if (*pc + 4 > script->compiled_bytecode + script->compiled_size) return -1;
            int16_t x = *(int16_t*)(*pc); *pc += 2;
            int16_t y = *(int16_t*)(*pc); *pc += 2;
            if (engine->ui_element_count > 0) {
                engine->ui_elements[engine->ui_element_count - 1].x = x;
                engine->ui_elements[engine->ui_element_count - 1].y = y;
            }
            break;
        }
        case P3D_FSB_OP_SPRITE_SIZE: {
            if (*pc + 4 > script->compiled_bytecode + script->compiled_size) return -1;
            int16_t w = *(int16_t*)(*pc); *pc += 2;
            int16_t h = *(int16_t*)(*pc); *pc += 2;
            if (engine->ui_element_count > 0) {
                engine->ui_elements[engine->ui_element_count - 1].width = w;
                engine->ui_elements[engine->ui_element_count - 1].height = h;
            }
            break;
        }
        case P3D_FSB_OP_SPRITE_ATLAS: {
            if (*pc + 4 > script->compiled_bytecode + script->compiled_size) return -1;
            uint32_t atlas_id = *(uint32_t*)(*pc); *pc += 4;
            if (engine->ui_element_count > 0) {
                engine->ui_elements[engine->ui_element_count - 1].atlas_texture_id = atlas_id;
            }
            break;
        }
        case P3D_FSB_OP_SPRITE_COLOR: {
            if (*pc + 4 > script->compiled_bytecode + script->compiled_size) return -1;
            uint32_t color = *(uint32_t*)(*pc); *pc += 4;
            if (engine->ui_element_count > 0) {
                engine->ui_elements[engine->ui_element_count - 1].color = color;
            }
            break;
        }
        case P3D_FSB_OP_SPRITE_VISIBLE: {
            if (*pc >= script->compiled_bytecode + script->compiled_size) return -1;
            uint8_t vis = *(*pc)++;
            if (engine->ui_element_count > 0) {
                engine->ui_elements[engine->ui_element_count - 1].visible = vis;
            }
            break;
        }
        case P3D_FSB_OP_TEXT_CREATE: {
            P3DFsbUIElement *elem = p3dFSBEngineAllocElement(engine, P3D_FSB_UI_TEXT);
            if (!elem) return -1;
            break;
        }
        case P3D_FSB_OP_TEXT_POSITION: {
            if (*pc + 4 > script->compiled_bytecode + script->compiled_size) return -1;
            int16_t x = *(int16_t*)(*pc); *pc += 2;
            int16_t y = *(int16_t*)(*pc); *pc += 2;
            if (engine->ui_element_count > 0) {
                engine->ui_elements[engine->ui_element_count - 1].x = x;
                engine->ui_elements[engine->ui_element_count - 1].y = y;
            }
            break;
        }
        case P3D_FSB_OP_TEXT_STRING: {
            if (*pc + 4 > script->compiled_bytecode + script->compiled_size) return -1;
            uint32_t str_idx = *(uint32_t*)(*pc); *pc += 4;
            if (engine->ui_element_count > 0) {
                engine->ui_elements[engine->ui_element_count - 1].string_index = str_idx;
            }
            break;
        }
        case P3D_FSB_OP_TEXT_COLOR: {
            if (*pc + 4 > script->compiled_bytecode + script->compiled_size) return -1;
            uint32_t color = *(uint32_t*)(*pc); *pc += 4;
            if (engine->ui_element_count > 0) {
                engine->ui_elements[engine->ui_element_count - 1].color = color;
            }
            break;
        }
        case P3D_FSB_OP_TEXT_VISIBLE: {
            if (*pc >= script->compiled_bytecode + script->compiled_size) return -1;
            uint8_t vis = *(*pc)++;
            if (engine->ui_element_count > 0) {
                engine->ui_elements[engine->ui_element_count - 1].visible = vis;
            }
            break;
        }
        case P3D_FSB_OP_HITBOX_CREATE: {
            P3DFsbUIElement *elem = p3dFSBEngineAllocElement(engine, P3D_FSB_UI_HITBOX);
            if (!elem) return -1;
            break;
        }
        case P3D_FSB_OP_HITBOX_POSITION: {
            if (*pc + 4 > script->compiled_bytecode + script->compiled_size) return -1;
            int16_t x = *(int16_t*)(*pc); *pc += 2;
            int16_t y = *(int16_t*)(*pc); *pc += 2;
            if (engine->ui_element_count > 0) {
                engine->ui_elements[engine->ui_element_count - 1].x = x;
                engine->ui_elements[engine->ui_element_count - 1].y = y;
            }
            break;
        }
        case P3D_FSB_OP_HITBOX_SIZE: {
            if (*pc + 4 > script->compiled_bytecode + script->compiled_size) return -1;
            int16_t w = *(int16_t*)(*pc); *pc += 2;
            int16_t h = *(int16_t*)(*pc); *pc += 2;
            if (engine->ui_element_count > 0) {
                engine->ui_elements[engine->ui_element_count - 1].width = w;
                engine->ui_elements[engine->ui_element_count - 1].height = h;
            }
            break;
        }
        case P3D_FSB_OP_HITBOX_ENABLE: {
            if (*pc >= script->compiled_bytecode + script->compiled_size) return -1;
            uint8_t en = *(*pc)++;
            if (engine->ui_element_count > 0) {
                engine->ui_elements[engine->ui_element_count - 1].touch_enabled = en;
            }
            break;
        }
        case P3D_FSB_OP_CONTAINER_CREATE: {
            P3DFsbUIElement *elem = p3dFSBEngineAllocElement(engine, P3D_FSB_UI_CONTAINER);
            if (!elem) return -1;
            break;
        }
        case P3D_FSB_OP_JUMP: {
            if (*pc + 4 > script->compiled_bytecode + script->compiled_size) return -1;
            uint32_t addr = *(uint32_t*)(*pc); *pc += 4;
            *pc = script->compiled_bytecode + addr;
            break;
        }
        case P3D_FSB_OP_JUMP_IF: {
            if (*pc + 8 > script->compiled_bytecode + script->compiled_size) return -1;
            uint32_t cond_val = *(uint32_t*)(*pc); *pc += 4;
            uint32_t addr = *(uint32_t*)(*pc); *pc += 4;
            if (cond_val != 0) {
                *pc = script->compiled_bytecode + addr;
            }
            break;
        }
        case P3D_FSB_OP_CALL: {
            if (*sp >= 32) return -1;
            if (*pc + 4 > script->compiled_bytecode + script->compiled_size) return -1;
            uint32_t addr = *(uint32_t*)(*pc); *pc += 4;
            stack[(*sp)++] = (uint32_t)(*pc - script->compiled_bytecode);
            *pc = script->compiled_bytecode + addr;
            break;
        }
        case P3D_FSB_OP_RETURN: {
            if (*sp == 0) return 1;  /* End execution */
            (*sp)--;
            *pc = script->compiled_bytecode + stack[*sp];
            break;
        }
        case P3D_FSB_OP_LOAD_CONST: {
            if (*pc + 4 > script->compiled_bytecode + script->compiled_size) return -1;
            /* Skip constant for now */
            *pc += 4;
            break;
        }
        case P3D_FSB_OP_LOAD_STRING: {
            if (*pc + 4 > script->compiled_bytecode + script->compiled_size) return -1;
            /* Skip string index for now */
            *pc += 4;
            break;
        }
        case P3D_FSB_OP_LOAD_LINKAGE: {
            if (*pc + 8 > script->compiled_bytecode + script->compiled_size) return -1;
            /* Skip linkage keys for now */
            *pc += 8;
            break;
        }
        case P3D_FSB_OP_END: {
            return 1;  /* End execution */
        }
        default:
            return -1;
    }
    return 0;
}

int p3dFSBEngineDispatchTouch(P3DFsbEngine *engine, const P3DFsbTouchEvent *event) {
    if (!engine || !event) return 0;

    for (int i = engine->ui_element_count - 1; i >= 0; i--) {
        P3DFsbUIElement *elem = &engine->ui_elements[i];
        if (!elem->visible || !elem->touch_enabled) continue;
        if (elem->type != P3D_FSB_UI_HITBOX) continue;

        if (event->x >= elem->x && event->x < elem->x + elem->width &&
            event->y >= elem->y && event->y < elem->y + elem->height) {
            if (engine->touch_callback) {
                engine->touch_callback(elem, event, engine->touch_user_context);
            }
            return 1;
        }
    }
    return 0;
}

void p3dFSBEngineSetTouchCallback(P3DFsbEngine *engine,
                                  P3DFsbTouchCallback callback,
                                  void *user_context) {
    if (!engine) return;
    engine->touch_callback = callback;
    engine->touch_user_context = user_context;
}

const char *p3dFSBGetString(const P3DFsbScript *script, uint32_t index) {
    if (!script || index >= script->string_count) return "";
    return script->strings[index].utf8;
}

const P3DFsbLinkage *p3dFSBGetLinkage(const P3DFsbScript *script, uint32_t index) {
    if (!script || index >= script->linkage_count) return NULL;
    return &script->linkages[index];
}

int p3dFSBFindString(const P3DFsbScript *script, const char *target, uint32_t *out_index) {
    if (!script || !target || !out_index) return -1;
    for (uint32_t i = 0; i < script->string_count; i++) {
        if (strcmp(script->strings[i].utf8, target) == 0) {
            *out_index = i;
            return 0;
        }
    }
    return -1;
}

int p3dFSBFindLinkage(const P3DFsbScript *script, uint32_t key_a, uint32_t key_b, uint32_t *out_index) {
    if (!script || !out_index) return -1;
    for (uint32_t i = 0; i < script->linkage_count; i++) {
        if (script->linkages[i].key_a == key_a && script->linkages[i].key_b == key_b) {
            *out_index = i;
            return 0;
        }
    }
    return -1;
}

const uint8_t *p3dFSBGetBytecode(const P3DFsbScript *script, uint32_t *out_size) {
    if (!script || !out_size) return NULL;
    *out_size = script->compiled_size;
    return script->compiled_bytecode;
}

int p3dFSBVerifyLanguagePair(const P3DFsbScript *jp_script, const P3DFsbScript *en_script) {
    if (!jp_script || !en_script) return -1;
    if (jp_script->linkage_count != en_script->linkage_count) return -1;
    for (uint32_t i = 0; i < jp_script->linkage_count; i++) {
        if (jp_script->linkages[i].key_a != en_script->linkages[i].key_a ||
            jp_script->linkages[i].key_b != en_script->linkages[i].key_b) {
            return -1;
        }
    }
    return 0;
}