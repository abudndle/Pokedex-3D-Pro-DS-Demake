/* Stream original-ROM-derived low-poly mesh samples from NitroFS/FAT.
 * Each DS3M contains ONLY source triangle coordinates normalized for DS;
 * no procedural replacements or unverified textures are included here.
 * Supports LZ77-compressed NitroFS assets (NITROFS_STREAMING=1) and FAT streaming.
 * On-demand model loading with reference counting (max 2 resident: current + next). */
#include <nds.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <limits.h>
#include <string.h>
#include "preview_stream.h"
#include "model_uv.h"
#include "preview_chunk_stream.h"
#include "nitrofs_loader.h"
#include "memory_tracker.h"

#define C7_MAX_PREVIEW_TRIANGLES 600
#define C7_MAX_RESIDENT_MODELS 2

/* Per-model data structure */
typedef struct {
    uint16_t model_id;
    int ref_count;
    int loaded;
    int triangle_count;
    int original_triangle_count;
    int has_face_colors;
    int chunked;
    int drawing_chunk;
    int16_t xyz[C7_MAX_PREVIEW_TRIANGLES * 9];
    unsigned char face_rgb[C7_MAX_PREVIEW_TRIANGLES * 3];
    P3DUvMap uv;
    P3DChunkStream chunk_stream;
} PreviewModel;

/* Model cache: LRU eviction, max 2 resident */
static PreviewModel s_models[C7_MAX_RESIDENT_MODELS];
static int s_model_count = 0;
static uint16_t s_active_model = 0xFFFF;
static int s_fs_available = 0;
static int s_prefer_source_chunks = 0;
static int s_use_fat_fallback = 0;
static unsigned s_access_tick = 1;

/* Find model index by ID, or -1 if not found */
static int find_model(uint16_t model_id) {
    for (int i = 0; i < s_model_count; i++) {
        if (s_models[i].model_id == model_id) return i;
    }
    return -1;
}

/* Find LRU model with ref_count == 0 for eviction, or -1 if none */
static int find_evictable(void) {
    int lru_idx = -1;
    for (int i = 0; i < s_model_count; i++) {
        if (s_models[i].ref_count == 0) {
            /* Use model_id as LRU proxy (lower = older) */
            if (lru_idx == -1 || s_models[i].model_id < s_models[lru_idx].model_id) {
                lru_idx = i;
            }
        }
    }
    return lru_idx;
}

/* Evict model at index, freeing all resources */
static void evict_model(int idx) {
    if (idx < 0 || idx >= s_model_count) return;
    PreviewModel *m = &s_models[idx];
    if (m->chunked) {
        p3dChunkClose(&m->chunk_stream);
    }
    memset(&m->uv, 0, sizeof(m->uv));
    if (m->model_id == s_active_model) {
        s_active_model = 0xFFFF;
    }
    /* Shift remaining models down */
    for (int i = idx; i < s_model_count - 1; i++) {
        s_models[i] = s_models[i + 1];
    }
    s_model_count--;
}

/* Ensure cache has space for a new model (evict if needed) */
static int ensure_space(void) {
    if (s_model_count < C7_MAX_RESIDENT_MODELS) return 1;
    int evict_idx = find_evictable();
    if (evict_idx >= 0) {
        evict_model(evict_idx);
        return 1;
    }
    return 0; /* Cache full, no evictable models */
}

/* Add or get model slot */
static PreviewModel *get_or_create_model(uint16_t model_id) {
    int idx = find_model(model_id);
    if (idx >= 0) {
        return &s_models[idx];
    }
    if (!ensure_space()) return NULL;
    idx = s_model_count++;
    PreviewModel *m = &s_models[idx];
    memset(m, 0, sizeof(*m));
    m->model_id = model_id;
    m->ref_count = 0;
    m->loaded = 0;
    m->chunked = 0;
    m->drawing_chunk = 0;
    return m;
}

/* Clear model data (free resources) */
static void clear_model(PreviewModel *m) {
    m->loaded = 0;
    m->triangle_count = 0;
    m->original_triangle_count = 0;
    m->has_face_colors = 0;
    memset(&m->uv, 0, sizeof(m->uv));
    if (m->chunked) {
        p3dChunkClose(&m->chunk_stream);
        m->chunked = 0;
    }
    m->drawing_chunk = 0;
}

static uint16_t get16(const unsigned char *p) {
    return (uint16_t)((unsigned int)p[0] | ((unsigned int)p[1] << 8));
}
static uint32_t get32(const unsigned char *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* Build NitroFS path for preview assets */
static void build_nitrofs_path(char *buf, size_t bufsz, const char *subdir,
                               unsigned model, const char *ext) {
#ifdef C7_TEST_HOST
    snprintf(buf, bufsz, "nitrofs/%s/p%03u.%s", subdir, model, ext);
#else
    snprintf(buf, bufsz, "nitro:/%s/p%03u.%s", subdir, model, ext);
#endif
}

/* Build FAT path for preview assets (SD card / CCI streaming) */
static void build_fat_path(char *buf, size_t bufsz, const char *subdir,
                           unsigned model, const char *ext) {
    snprintf(buf, bufsz, "fat:/pokedex3d/%s/p%03u.%s", subdir, model, ext);
}

int previewStreamInit(void) {
#ifdef C7_TEST_HOST
    s_fs_available = 1;
#else
    /* main() owns NitroFS mounting; never initialize the filesystem twice.
     * Initialize FAT for streaming fallback. */
    s_fs_available = p3dNitrofsLoaderInit(1); /* Enable FAT */
#endif
    s_use_fat_fallback = 1;
    s_model_count = 0;
    s_active_model = 0xFFFF;
    s_access_tick = 1;
    memset(s_models, 0, sizeof(s_models));
    return s_fs_available;
}

/* Enable/disable FAT fallback for streaming */
void previewStreamUseFatFallback(int enabled) {
    s_use_fat_fallback = enabled ? 1 : 0;
}

/* Only an explicit user setting prefers private chunked source geometry.
 * Missing/corrupt P3CS falls back to the known legacy preview. */
void previewStreamPreferChunks(int enabled) { s_prefer_source_chunks = enabled ? 1 : 0; }
int previewStreamPrefersChunks(void) { return s_prefer_source_chunks; }

static int load_chunked(PreviewModel *m) {
    P3DNitrofsFile handle;
    char chunk_path[80];

    build_nitrofs_path(chunk_path, sizeof(chunk_path), "preview", m->model_id, "p3cs");
    char fat_path[128];
    build_fat_path(fat_path, sizeof(fat_path), "preview", m->model_id, "p3cs");

    if (!p3dNitrofsOpen(&handle, chunk_path,
                        s_use_fat_fallback ? fat_path : NULL,
                        P3D_NITROFS_MODE_AUTO)) {
        return 0;
    }

    /* p3dChunkOpen expects a FILE* path - we need to adapt.
     * For now, read the entire chunked file into memory if compressed. */
    if (handle.is_compressed) {
        /* Get decompressed size */
        long decomp_size = p3dNitrofsSize(&handle);
        if (decomp_size <= 0) {
            p3dNitrofsClose(&handle);
            return 0;
        }

        /* Allocate temporary buffer for decompressed chunked data */
        uint8_t *decomp_data = (uint8_t *)p3dMalloc(decomp_size);
        if (!decomp_data) {
            p3dNitrofsClose(&handle);
            return 0;
        }

        int result = p3dNitrofsReadAll(&handle, decomp_data, decomp_size);
        p3dNitrofsClose(&handle);

        if (result != decomp_size) {
            p3dFree(decomp_data);
            return 0;
        }

        /* Write to temporary file for p3dChunkOpen */
        char tmp_path[64];
        snprintf(tmp_path, sizeof(tmp_path), "/tmp/p%03u.p3cs", m->model_id);
        FILE *tmp = fopen(tmp_path, "wb");
        if (!tmp) {
            p3dFree(decomp_data);
            return 0;
        }
        fwrite(decomp_data, 1, decomp_size, tmp);
        fclose(tmp);
        p3dFree(decomp_data);

        if (!p3dChunkOpen(&m->chunk_stream, tmp_path, m->model_id)) {
            remove(tmp_path);
            return 0;
        }
        remove(tmp_path);
    } else {
        /* Uncompressed - use directly */
        if (!p3dChunkOpen(&m->chunk_stream, chunk_path, m->model_id)) {
            p3dNitrofsClose(&handle);
            return 0;
        }
        p3dNitrofsClose(&handle);
    }

    m->chunked = 1;
    m->triangle_count = (int)m->chunk_stream.total_triangles;
    m->original_triangle_count = (int)m->chunk_stream.original_triangles;
    m->loaded = 1;
    return 1;
}

static int load_legacy(PreviewModel *m) {
    unsigned char head[16];
    char path[80];
    P3DNitrofsFile handle;
    FILE *f;
    unsigned int tri_count, j, version;

    build_nitrofs_path(path, sizeof(path), "preview", m->model_id, "ds3m");
    char fat_path[128];
    build_fat_path(fat_path, sizeof(fat_path), "preview", m->model_id, "ds3m");

    if (!p3dNitrofsOpen(&handle, path,
                        s_use_fat_fallback ? fat_path : NULL,
                        P3D_NITROFS_MODE_AUTO)) {
        return 0;
    }
    f = handle.file;

    if (handle.is_compressed) {
        /* Decompress entire file to memory buffer */
        long decomp_size = p3dNitrofsSize(&handle);
        if (decomp_size <= 0 || decomp_size > C7_MAX_PREVIEW_TRIANGLES * 9 * 2 + 16) {
            p3dNitrofsClose(&handle);
            return 0;
        }

        uint8_t *decomp_data = (uint8_t *)p3dMalloc(decomp_size);
        if (!decomp_data) {
            p3dNitrofsClose(&handle);
            return 0;
        }

        int result = p3dNitrofsReadAll(&handle, decomp_data, decomp_size);
        p3dNitrofsClose(&handle);

        if (result != decomp_size) {
            p3dFree(decomp_data);
            return 0;
        }

        /* Parse from memory buffer */
        if ((size_t)decomp_size < sizeof(head)) {
            p3dFree(decomp_data);
            return 0;
        }
        memcpy(head, decomp_data, sizeof(head));
        version = get16(head + 4);
        if (memcmp(head, "DS3M", 4) != 0 || (version != 1 && version != 2)) {
            p3dFree(decomp_data);
            return 0;
        }
        tri_count = get16(head + 6);
        if (tri_count < 1 || tri_count > C7_MAX_PREVIEW_TRIANGLES) {
            p3dFree(decomp_data);
            return 0;
        }
        if (get32(head + 8) != 0 || get32(head + 12) < tri_count ||
            get32(head + 12) > (uint32_t)INT_MAX) {
            p3dFree(decomp_data);
            return 0;
        }

        size_t xyz_offset = sizeof(head);
        if (xyz_offset + tri_count * 9 * 2 > (size_t)decomp_size) {
            p3dFree(decomp_data);
            return 0;
        }
        memcpy(m->xyz, decomp_data + xyz_offset, tri_count * 9 * 2);

        if (version == 2) {
            size_t rgb_offset = xyz_offset + tri_count * 9 * 2;
            if (rgb_offset + tri_count * 3 > (size_t)decomp_size) {
                p3dFree(decomp_data);
                return 0;
            }
            memcpy(m->face_rgb, decomp_data + rgb_offset, tri_count * 3);
        }

        p3dFree(decomp_data);
    } else {
        /* Uncompressed - read directly from FILE* */
        if (fread(head, 1, sizeof(head), f) != sizeof(head)) goto invalid_legacy;
        version = get16(head + 4);
        if (memcmp(head, "DS3M", 4) != 0 || (version != 1 && version != 2)) goto invalid_legacy;
        tri_count = get16(head + 6);
        if (tri_count < 1 || tri_count > C7_MAX_PREVIEW_TRIANGLES) goto invalid_legacy;
        if (get32(head + 8) != 0 || get32(head + 12) < tri_count ||
            get32(head + 12) > (uint32_t)INT_MAX) goto invalid_legacy;
        if (fread(m->xyz, sizeof(m->xyz[0]), tri_count * 9, f) != (size_t)tri_count * 9) goto invalid_legacy;
        if (version == 2 && fread(m->face_rgb, 3, tri_count, f) != (size_t)tri_count) goto invalid_legacy;
        if (fgetc(f) != EOF || ferror(f)) goto invalid_legacy;
        p3dNitrofsClose(&handle);
    }

    m->triangle_count = (int)tri_count;
    m->original_triangle_count = (int)get32(head + 12);
    m->has_face_colors = (version == 2);
    m->loaded = 1;

    /* Optional private UV companion: never invent texture coordinates. */
    build_nitrofs_path(path, sizeof(path), "preview", m->model_id, "p3uv");
    build_fat_path(fat_path, sizeof(fat_path), "preview", m->model_id, "p3uv");

    P3DNitrofsFile uv_handle;
    if (p3dNitrofsOpen(&uv_handle, path,
                       s_use_fat_fallback ? fat_path : NULL,
                       P3D_NITROFS_MODE_AUTO)) {
        if (uv_handle.is_compressed) {
            long uv_size = p3dNitrofsSize(&uv_handle);
            if (uv_size > 0) {
                uint8_t *uv_data = (uint8_t *)p3dMalloc(uv_size);
                if (uv_data) {
                    p3dNitrofsReadAll(&uv_handle, uv_data, uv_size);
                    /* p3dUvLoad expects a file path, so write temp file */
                    char tmp_uv[64];
                    snprintf(tmp_uv, sizeof(tmp_uv), "/tmp/p%03d.p3uv", m->model_id);
                    FILE *tmp = fopen(tmp_uv, "wb");
                    if (tmp) {
                        fwrite(uv_data, 1, uv_size, tmp);
                        fclose(tmp);
                        p3dUvLoad(&m->uv, tmp_uv, tri_count);
                        remove(tmp_uv);
                    }
                    p3dFree(uv_data);
                }
            }
        } else {
            p3dUvLoad(&m->uv, path, tri_count);
        }
        p3dNitrofsClose(&uv_handle);
    }

    /* Native Nintendo DS ARM9 runs little-endian, matching DS3M data. */
    for (j = 0; j < (unsigned int)(m->triangle_count * 9); j++) {
        (void)m->xyz[j];
    }
    return 1;

invalid_legacy:
    p3dNitrofsClose(&handle);
    return 0;
}

/* --- New Multi-Model API --- */

int p3dPreviewStreamLoadModel(uint16_t model_id) {
    if (!s_fs_available || model_id >= 738) return 0;

    PreviewModel *m = get_or_create_model(model_id);
    if (!m) return 0;

    if (m->loaded) {
        m->ref_count++;
        return 1;
    }

    clear_model(m);

    int success = 0;
    if (s_prefer_source_chunks) {
        success = load_chunked(m);
    }
    if (!success) {
        success = load_legacy(m);
    }
    if (!success && !s_prefer_source_chunks) {
        success = load_chunked(m);
    }

    if (success) {
        m->ref_count = 1;
        return 1;
    }

    /* Failed to load - remove from cache if it was newly added */
    if (m->ref_count == 0) {
        int idx = find_model(model_id);
        if (idx >= 0 && idx == s_model_count - 1) {
            s_model_count--;
        }
    }
    return 0;
}

int p3dPreviewStreamUnloadModel(uint16_t model_id) {
    int idx = find_model(model_id);
    if (idx < 0) return 0;

    PreviewModel *m = &s_models[idx];
    if (m->ref_count == 0) return 0; /* Already unloaded */

    m->ref_count--;
    if (m->ref_count == 0) {
        /* Model can be evicted later; keep in cache for potential reload */
        clear_model(m);
    }
    return 1;
}

int p3dPreviewStreamSetActive(uint16_t model_id) {
    int idx = find_model(model_id);
    if (idx < 0) return 0;
    if (!s_models[idx].loaded) return 0;
    s_active_model = model_id;
    return 1;
}

uint16_t p3dPreviewStreamGetActive(void) {
    return s_active_model;
}

/* Helper: get active model or NULL */
static PreviewModel *get_active_model(void) {
    if (s_active_model == 0xFFFF) return NULL;
    int idx = find_model(s_active_model);
    if (idx < 0) return NULL;
    return &s_models[idx];
}

/* Active model query functions */
int p3dPreviewStreamActiveHasModel(void) {
    PreviewModel *m = get_active_model();
    return m ? m->loaded : 0;
}

int p3dPreviewStreamActiveHasUv(void) {
    PreviewModel *m = get_active_model();
    return m ? (m->loaded && !m->chunked && m->uv.ready) : 0;
}

int p3dPreviewStreamActiveUvRangeUnit(int first_triangle, int triangle_count) {
    PreviewModel *m = get_active_model();
    if (!m || !m->loaded || m->chunked || !m->uv.ready ||
        first_triangle < 0 || triangle_count <= 0 ||
        first_triangle > m->triangle_count ||
        triangle_count > m->triangle_count - first_triangle) return 0;
    for (int i = first_triangle * 6; i < (first_triangle + triangle_count) * 6; i++) {
        if (m->uv.uv[i] < 0 || m->uv.uv[i] > 4096) return 0;
    }
    return 1;
}

int p3dPreviewStreamActiveIsChunked(void) {
    PreviewModel *m = get_active_model();
    return m ? (m->loaded && m->chunked) : 0;
}

int p3dPreviewStreamActiveTriangleCount(void) {
    PreviewModel *m = get_active_model();
    return m ? m->triangle_count : 0;
}

int p3dPreviewStreamActiveOriginalTriangleCount(void) {
    PreviewModel *m = get_active_model();
    return m ? m->original_triangle_count : 0;
}

/* Active model draw functions */
void p3dPreviewStreamActiveDrawRange(int first_triangle, int triangle_count,
                                      int texture_width, int texture_height) {
    PreviewModel *m = get_active_model();
    if (!m || !m->loaded) return;
    if (m->chunked && !m->drawing_chunk) return;
    if (first_triangle < 0 || triangle_count < 1 ||
        first_triangle > m->triangle_count ||
        triangle_count > m->triangle_count - first_triangle) return;

    int textured = texture_width > 0 && texture_height > 0 &&
                   p3dPreviewStreamActiveUvRangeUnit(first_triangle, triangle_count);
    int i;
    glColor3b(textured ? 255 : 192, textured ? 255 : 224, textured ? 255 : 232);
    glBegin(GL_TRIANGLES);
    for (i = first_triangle * 9; i < (first_triangle + triangle_count) * 9; i += 9) {
        if (m->has_face_colors && !textured) {
            int c = (i / 9) * 3;
            glColor3b(m->face_rgb[c], m->face_rgb[c + 1], m->face_rgb[c + 2]);
        }
        if (m->uv.ready) glTexCoord2t16((t16)(textured ? (int)m->uv.uv[(i/9)*6] * texture_width / 256 : m->uv.uv[(i/9)*6]),
                                         (t16)(textured ? (int)m->uv.uv[(i/9)*6+1] * texture_height / 256 : m->uv.uv[(i/9)*6+1]));
        glVertex3v16((v16)m->xyz[i], (v16)m->xyz[i+1], (v16)m->xyz[i+2]);
        if (m->uv.ready) glTexCoord2t16((t16)(textured ? (int)m->uv.uv[(i/9)*6+2] * texture_width / 256 : m->uv.uv[(i/9)*6+2]),
                                         (t16)(textured ? (int)m->uv.uv[(i/9)*6+3] * texture_height / 256 : m->uv.uv[(i/9)*6+3]));
        glVertex3v16((v16)m->xyz[i+3], (v16)m->xyz[i+4], (v16)m->xyz[i+5]);
        if (m->uv.ready) glTexCoord2t16((t16)(textured ? (int)m->uv.uv[(i/9)*6+4] * texture_width / 256 : m->uv.uv[(i/9)*6+4]),
                                         (t16)(textured ? (int)m->uv.uv[(i/9)*6+5] * texture_height / 256 : m->uv.uv[(i/9)*6+5]));
        glVertex3v16((v16)m->xyz[i+6], (v16)m->xyz[i+7], (v16)m->xyz[i+8]);
    }
    glEnd();
}

void p3dPreviewStreamActiveDrawMode(int texture_width, int texture_height) {
    PreviewModel *m = get_active_model();
    if (!m || !m->loaded) return;
    if (m->chunked) {
        /* Original texture samplers are still experimental; this chunk path
         * deliberately ignores requested texture dimensions. */
        p3dPreviewStreamActiveDraw();
    } else {
        p3dPreviewStreamActiveDrawRange(0, m->triangle_count, texture_width, texture_height);
    }
}

void p3dPreviewStreamActiveDraw(void) {
    PreviewModel *m = get_active_model();
    if (!m || !m->loaded) return;
    if (!m->chunked) {
        p3dPreviewStreamActiveDrawRange(0, m->triangle_count, 0, 0);
        return;
    }
    /* Reuse the existing static 600-triangle vertex/UV/color buffers.
     * A full 1800-triangle source model is never resident in RAM. */
    const int total = m->triangle_count;
    for (unsigned i = 0; i < m->chunk_stream.chunk_count; i++) {
        if (!p3dChunkRead(&m->chunk_stream, i, m->xyz, m->uv.uv, m->face_rgb)) {
            /* Earlier chunks may already be in the GL queue. Leave the
             * validated legacy preview for the next draw. */
            (void)m->chunk_stream.model_id;
            clear_model(m);
            (void)load_legacy(m);
            return;
        }
        m->uv.ready = 1;
        m->uv.triangles = m->chunk_stream.chunks[i].triangles;
        m->has_face_colors = 1;
        m->triangle_count = (int)m->chunk_stream.chunks[i].triangles;
        m->drawing_chunk = 1;
        p3dPreviewStreamActiveDrawRange(0, m->triangle_count, 0, 0);
        m->drawing_chunk = 0;
    }
    m->triangle_count = total;
}

/* Legacy API compatibility layer */
int previewStreamLoad(int resource_index) {
    /* Unload previous active model */
    if (s_active_model != 0xFFFF) {
        p3dPreviewStreamUnloadModel(s_active_model);
    }
    /* Load new model */
    if (!p3dPreviewStreamLoadModel((uint16_t)resource_index)) return 0;
    /* Set as active */
    return p3dPreviewStreamSetActive((uint16_t)resource_index);
}

int previewStreamHasModel(void) { return p3dPreviewStreamActiveHasModel(); }
int previewStreamHasUv(void) { return p3dPreviewStreamActiveHasUv(); }
int previewStreamUvRangeUnit(int first_triangle, int triangle_count) {
    return p3dPreviewStreamActiveUvRangeUnit(first_triangle, triangle_count);
}
int previewStreamIsChunked(void) { return p3dPreviewStreamActiveIsChunked(); }
int previewStreamTriangleCount(void) { return p3dPreviewStreamActiveTriangleCount(); }
int previewStreamOriginalTriangleCount(void) { return p3dPreviewStreamActiveOriginalTriangleCount(); }
void previewStreamDrawRange(int first_triangle, int triangle_count, int texture_width, int texture_height) {
    p3dPreviewStreamActiveDrawRange(first_triangle, triangle_count, texture_width, texture_height);
}
void previewStreamDrawMode(int texture_width, int texture_height) {
    p3dPreviewStreamActiveDrawMode(texture_width, texture_height);
}
void previewStreamDraw(void) { p3dPreviewStreamActiveDraw(); }

int p3dPreviewStreamResidentCount(void) {
    return s_model_count;
}

void p3dPreviewStreamShutdown(void) {
    for (int i = 0; i < s_model_count; i++) {
        PreviewModel *m = &s_models[i];
        if (m->chunked) {
            p3dChunkClose(&m->chunk_stream);
        }
        memset(&m->uv, 0, sizeof(m->uv));
    }
    s_model_count = 0;
    s_active_model = 0xFFFF;
    s_access_tick = 1;
    memset(s_models, 0, sizeof(s_models));
}