#ifndef P3D_FSB_ENGINE_H
#define P3D_FSB_ENGINE_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* FSB format constants */
#define P3D_FSB_MAGIC            0x4f588000u  /* "OX" signature */
#define P3D_FSB_HEADER_SIZE      32
#define P3D_FSB_MAX_SIZE         (256 * 1024)
#define P3D_FSB_MIN_SIZE         128
#define P3D_FSB_LINKAGE_RECORD_SIZE 12
#define P3D_FSB_MAX_LINKAGES     1024
#define P3D_FSB_MAX_STRING_LEN   1024
#define P3D_FSB_MAX_STRINGS      1000

/* FSB section indices */
typedef enum {
    P3D_FSB_SECTION_COMPILED = 0,
    P3D_FSB_SECTION_LINKAGE  = 1,
    P3D_FSB_SECTION_STRINGS  = 2,
    P3D_FSB_SECTION_COUNT    = 3
} P3DFsbSection;

/* FSB parse result codes */
typedef enum {
    P3D_FSB_OK                    = 0,
    P3D_FSB_ERR_INVALID_HEADER    = -1,
    P3D_FSB_ERR_INVALID_MAGIC     = -2,
    P3D_FSB_ERR_INVALID_BOUNDS    = -3,
    P3D_FSB_ERR_TRUNCATED         = -4,
    P3D_FSB_ERR_UTF8              = -5,
    P3D_FSB_ERR_STRING_UNTERMINATED = -6,
    P3D_FSB_ERR_STRING_TOO_LONG   = -7,
    P3D_FSB_ERR_INVALID_STRING_COUNT = -8,
    P3D_FSB_ERR_INVALID_IDENTITY  = -9,
    P3D_FSB_ERR_LINKAGE_BOUNDS    = -10,
    P3D_FSB_ERR_LINKAGE_DUPLICATE = -11,
    P3D_FSB_ERR_LINKAGE_SITE_OOB  = -12,
    P3D_FSB_ERR_OOM               = -13,
    P3D_FSB_ERR_NOT_LOADED        = -14
} P3DFsbResult;

/* String entry from FSB string pool (C355 symbol catalog) */
typedef struct {
    uint32_t source_offset;     /* Offset from file start */
    const char *utf8;           /* Null-terminated UTF-8 string */
    uint8_t sha256[32];         /* SHA-256 of raw string bytes */
} P3DFsbString;

/* Opaque linkage record (C356 linkage table) */
typedef struct {
    uint32_t key_a;             /* Opaque 32-bit key A */
    uint32_t key_b;             /* Opaque 32-bit key B */
    uint32_t code_site_offset;  /* Offset into compiled bytecode (relative to 32) */
    uint32_t compiled_relative_offset; /* code_site_offset - 32 */
    uint32_t record_offset;     /* Offset of this record in file */
    uint8_t code_window_sha256[32]; /* SHA-256 of bytecode window around site */
    int semantic_function_resolved; /* Whether function semantics are known */
    int layout_coordinate_verified; /* Whether layout coords are verified */
} P3DFsbLinkage;

/* FSB script metadata */
typedef struct {
    char stem[64];              /* Script name without extension */
    char language[8];           /* "jp" or "en" */
    uint32_t source_bytes;      /* Total file size */
    uint8_t source_sha256[32];  /* SHA-256 of entire file */
} P3DFsbMetadata;

/* FSB section info */
typedef struct {
    uint32_t start;
    uint32_t end;
    uint8_t sha256[32];
} P3DFsbSectionInfo;

/* Parsed FSB script (owned by engine, freed with p3dFSBFree) */
typedef struct P3DFsbScript {
    P3DFsbMetadata metadata;
    P3DFsbSectionInfo sections[P3D_FSB_SECTION_COUNT];
    const uint8_t *compiled_bytecode;  /* Pointer into owned buffer */
    uint32_t compiled_size;
    P3DFsbString *strings;
    uint32_t string_count;
    P3DFsbLinkage *linkages;
    uint32_t linkage_count;
    uint8_t *owned_buffer;       /* Full file buffer (must be freed) */
    uint32_t owned_size;
} P3DFsbScript;

/* UI element types for script execution */
typedef enum {
    P3D_FSB_UI_SPRITE    = 0,
    P3D_FSB_UI_TEXT      = 1,
    P3D_FSB_UI_HITBOX    = 2,
    P3D_FSB_UI_CONTAINER = 3
} P3DFsbUIType;

/* UI element created from script execution */
typedef struct {
    P3DFsbUIType type;
    uint32_t id;                /* Unique element ID */
    int16_t x, y;               /* Position */
    int16_t width, height;      /* Dimensions */
    uint32_t atlas_texture_id;  /* P3C5 atlas sub-texture ID (for sprites) */
    uint32_t string_index;      /* String pool index (for text) */
    uint32_t color;             /* ARGB color */
    uint8_t visible;            /* Visibility flag */
    uint8_t touch_enabled;      /* Touch hitbox enabled */
    void *user_data;            /* Script-defined user data */
} P3DFsbUIElement;

/* Touch event for dispatch */
typedef struct {
    int16_t x, y;               /* Touch coordinates */
    uint8_t pressed;            /* 1=down, 0=up */
    uint8_t held;               /* Held state */
} P3DFsbTouchEvent;

/* Touch hitbox callback */
typedef void (*P3DFsbTouchCallback)(const P3DFsbUIElement *element,
                                    const P3DFsbTouchEvent *event,
                                    void *user_context);

/* FSB engine context */
typedef struct {
    P3DFsbScript **scripts;
    uint32_t script_count;
    uint32_t script_capacity;
    P3DFsbUIElement *ui_elements;
    uint32_t ui_element_count;
    uint32_t ui_element_capacity;
    P3DFsbTouchCallback touch_callback;
    void *touch_user_context;
    uint32_t next_element_id;
} P3DFsbEngine;

/* Initialize FSB engine */
int p3dFSBEngineInit(P3DFsbEngine *engine);

/* Free all resources in engine */
void p3dFSBEngineFree(P3DFsbEngine *engine);

/* Load and parse FSB file from NitroFS path */
int p3dFSBEngineLoadScript(P3DFsbEngine *engine,
                           const char *nitrofs_path,
                           const char *language);

/* Load and parse FSB file from memory buffer */
int p3dFSBEngineLoadScriptFromMemory(P3DFsbEngine *engine,
                                     const uint8_t *data,
                                     uint32_t size,
                                     const char *stem,
                                     const char *language);

/* Find script by stem name and language */
P3DFsbScript *p3dFSBEngineFindScript(P3DFsbEngine *engine,
                                     const char *stem,
                                     const char *language);

/* Execute script bytecode to build UI layout */
int p3dFSBEngineExecuteScript(P3DFsbEngine *engine,
                              P3DFsbScript *script);

/* Dispatch touch event to script-defined hitboxes */
int p3dFSBEngineDispatchTouch(P3DFsbEngine *engine,
                              const P3DFsbTouchEvent *event);

/* Set touch callback */
void p3dFSBEngineSetTouchCallback(P3DFsbEngine *engine,
                                  P3DFsbTouchCallback callback,
                                  void *user_context);

/* Get string by index from script */
const char *p3dFSBGetString(const P3DFsbScript *script, uint32_t index);

/* Get linkage by index from script */
const P3DFsbLinkage *p3dFSBGetLinkage(const P3DFsbScript *script, uint32_t index);

/* Find string by content (for C355 symbol lookup) */
int p3dFSBFindString(const P3DFsbScript *script, const char *target,
                     uint32_t *out_index);

/* Find linkage by opaque keys (for C356 linkage lookup) */
int p3dFSBFindLinkage(const P3DFsbScript *script,
                      uint32_t key_a, uint32_t key_b,
                      uint32_t *out_index);

/* Get compiled bytecode pointer and size */
const uint8_t *p3dFSBGetBytecode(const P3DFsbScript *script, uint32_t *out_size);

/* Verify JP/EN script pair linkage identity (C356) */
int p3dFSBVerifyLanguagePair(const P3DFsbScript *jp_script,
                             const P3DFsbScript *en_script);

/* Internal functions (exposed for testing) */
P3DFsbResult p3dFSBParseFromMemory(const uint8_t *data, uint32_t size,
                                   const char *stem, const char *language,
                                   P3DFsbScript **out_script);
void p3dFSBFreeScript(P3DFsbScript *script);
P3DFsbUIElement *p3dFSBEngineAllocElement(P3DFsbEngine *engine, P3DFsbUIType type);

/* Opcode definitions for script execution */
typedef enum {
    /* Sprite operations */
    P3D_FSB_OP_SPRITE_CREATE   = 0x01,
    P3D_FSB_OP_SPRITE_POSITION = 0x02,
    P3D_FSB_OP_SPRITE_SIZE     = 0x03,
    P3D_FSB_OP_SPRITE_ATLAS    = 0x04,
    P3D_FSB_OP_SPRITE_COLOR    = 0x05,
    P3D_FSB_OP_SPRITE_VISIBLE  = 0x06,

    /* Text operations */
    P3D_FSB_OP_TEXT_CREATE     = 0x10,
    P3D_FSB_OP_TEXT_POSITION   = 0x11,
    P3D_FSB_OP_TEXT_STRING     = 0x12,
    P3D_FSB_OP_TEXT_COLOR      = 0x13,
    P3D_FSB_OP_TEXT_VISIBLE    = 0x14,

    /* Hitbox operations */
    P3D_FSB_OP_HITBOX_CREATE   = 0x20,
    P3D_FSB_OP_HITBOX_POSITION = 0x21,
    P3D_FSB_OP_HITBOX_SIZE     = 0x22,
    P3D_FSB_OP_HITBOX_ENABLE   = 0x23,

    /* Container/Layout operations */
    P3D_FSB_OP_CONTAINER_CREATE = 0x30,
    P3D_FSB_OP_CONTAINER_ADD    = 0x31,

    /* Control flow */
    P3D_FSB_OP_JUMP            = 0x80,
    P3D_FSB_OP_JUMP_IF         = 0x81,
    P3D_FSB_OP_CALL            = 0x82,
    P3D_FSB_OP_RETURN          = 0x83,

    /* Data operations */
    P3D_FSB_OP_LOAD_CONST      = 0x90,
    P3D_FSB_OP_LOAD_STRING     = 0x91,
    P3D_FSB_OP_LOAD_LINKAGE    = 0x92,

    /* End marker */
    P3D_FSB_OP_END             = 0xFF
} P3DFsbOpcode;

/* Execute single opcode (for VM implementation) */
int p3dFSBExecuteOpcode(P3DFsbEngine *engine,
                        P3DFsbScript *script,
                        const uint8_t **pc,
                        uint32_t *stack,
                        uint32_t *sp);

#ifdef __cplusplus
}
#endif

#endif /* P3D_FSB_ENGINE_H */