/* Unified NitroFS/FAT asset loader with LZ77 streaming support. */
#include "nitrofs_loader.h"
#include "lz77_decompress.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "memory_tracker.h"

#ifndef C7_TEST_HOST
#include <nds.h>
#ifdef P3D_HAVE_FAT
#include <fat.h>
#endif
#endif

#ifndef C7_TEST_HOST
static int s_fat_initialized = 0;
#else
static int s_fat_initialized = 0;
#endif
static int s_nitrofs_available = 0;

int p3dNitrofsLoaderInit(int use_fat) {
#ifdef C7_TEST_HOST
    /* Host test: always available, no FAT */
    (void)use_fat;
    (void)s_fat_initialized;
    s_nitrofs_available = 1;
    return 1;
#else
    /* NitroFS is mounted by BlocksDS crt0 before main() */
    s_nitrofs_available = 1;

    if (use_fat) {
#ifdef P3D_HAVE_FAT
        if (!s_fat_initialized) {
            s_fat_initialized = fatInitDefault() ? 1 : 0;
        }
        return s_nitrofs_available || s_fat_initialized;
#else
        return s_nitrofs_available;
#endif
    }
    return s_nitrofs_available;
#endif
}

static int is_lz77_compressed(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    uint8_t header[8];
    int result = 0;
    if (fread(header, 1, sizeof(header), f) == sizeof(header)) {
        if (header[0] == 0x10 && header[1] == 0x00 &&
            header[2] == 0x00 && header[3] == 0x00) {
            result = 1;
        }
    }
    fclose(f);
    return result;
}

int p3dNitrofsOpen(P3DNitrofsFile *handle, const char *path_nitrofs,
                   const char *path_fat, int mode) {
    if (!handle) return 0;
    memset(handle, 0, sizeof(*handle));

    char fat_path[256];
    int try_nitrofs = (mode != P3D_NITROFS_MODE_READ) || 1; /* Always try NitroFS first */
    int try_fat = (mode == P3D_NITROFS_MODE_AUTO) && path_fat;

#ifdef C7_TEST_HOST
    /* Host test: use standard file I/O with nitrofs/ prefix paths */
    (void)try_fat; (void)path_fat; (void)fat_path;
    if (try_nitrofs && path_nitrofs) {
        handle->file = fopen(path_nitrofs, "rb");
        if (handle->file) {
            handle->is_compressed = is_lz77_compressed(path_nitrofs);
            return 1;
        }
    }
    return 0;
#else
    /* Try NitroFS first */
    if (try_nitrofs && path_nitrofs) {
        handle->file = fopen(path_nitrofs, "rb");
        if (handle->file) {
            handle->is_compressed = is_lz77_compressed(path_nitrofs);
            return 1;
        }
    }

    /* Try FAT */
    if (try_fat && path_fat) {
#ifdef P3D_HAVE_FAT
        if (!s_fat_initialized) fatInitDefault();
        handle->file = fopen(path_fat, "rb");
        if (handle->file) {
            handle->is_compressed = is_lz77_compressed(path_fat);
            return 1;
        }
#endif
    }

    /* Try building FAT path from NitroFS path */
    if (try_fat && path_nitrofs && !path_fat) {
        if (p3dNitrofsBuildFatPath(fat_path, sizeof(fat_path), path_nitrofs) > 0) {
#ifdef P3D_HAVE_FAT
            if (!s_fat_initialized) fatInitDefault();
            handle->file = fopen(fat_path, "rb");
            if (handle->file) {
                handle->is_compressed = is_lz77_compressed(fat_path);
                return 1;
            }
#endif
        }
    }

    return 0;
#endif
}

int p3dNitrofsReadAll(P3DNitrofsFile *handle, void *buffer, size_t buffer_size) {
    if (!handle || !handle->file || !buffer) return -1;

    if (handle->is_compressed) {
        /* Read entire compressed file */
        fseek(handle->file, 0, SEEK_END);
        long comp_size = ftell(handle->file);
        fseek(handle->file, 0, SEEK_SET);

        if (comp_size <= 0 || comp_size > 1024 * 1024) return -2; /* Sanity check */

        uint8_t *comp_data = (uint8_t *)p3dMalloc(comp_size);
        if (!comp_data) return -3;

        size_t read = fread(comp_data, 1, comp_size, handle->file);
        if (read != (size_t)comp_size) {
            p3dFree(comp_data);
            return -4;
        }

        int result = p3dLz77Decompress(comp_data, comp_size, (uint8_t *)buffer, buffer_size);
        p3dFree(comp_data);

        if (result < 0) return result;
        handle->decompressed_size = result;
        return result;
    } else {
        /* Uncompressed - read directly */
        fseek(handle->file, 0, SEEK_END);
        long size = ftell(handle->file);
        fseek(handle->file, 0, SEEK_SET);

        if (size < 0 || (size_t)size > buffer_size) return -5;

        size_t read = fread(buffer, 1, size, handle->file);
        handle->decompressed_size = read;
        return (read == (size_t)size) ? (int)read : -6;
    }
}

int p3dNitrofsRead(P3DNitrofsFile *handle, void *buffer, size_t size) {
    if (!handle || !handle->file || !buffer) return -1;

    if (handle->is_compressed) {
        /* For compressed files, we need to decompress the whole thing first.
         * This is a simplification - true streaming would need a more complex implementation. */
        if (!handle->decompress_buffer) {
            fseek(handle->file, 0, SEEK_END);
            long comp_size = ftell(handle->file);
            fseek(handle->file, 0, SEEK_SET);

            uint8_t *comp_data = (uint8_t *)p3dMalloc(comp_size);
            if (!comp_data) return -2;

            fread(comp_data, 1, comp_size, handle->file);

            /* Validate and get decompressed size */
            int decomp_size = p3dLz77ValidateHeader(comp_data, comp_size);
            p3dFree(comp_data);
            if (decomp_size < 0) return -3;

            handle->decompress_buffer = (uint8_t *)p3dMalloc(decomp_size);
            if (!handle->decompress_buffer) return -4;
            handle->buffer_size = decomp_size;
            handle->owns_buffer = 1;

            /* Decompress */
            comp_data = (uint8_t *)p3dMalloc(comp_size);
            fread(comp_data, 1, comp_size, handle->file);
            int result = p3dLz77Decompress(comp_data, comp_size,
                                           handle->decompress_buffer, decomp_size);
            p3dFree(comp_data);
            if (result < 0) return result;
            handle->decompressed_size = result;
        }

        /* Copy from decompressed buffer */
        size_t remaining = handle->decompressed_size - ftell(handle->file);
        if (size > remaining) size = remaining;
        memcpy(buffer, handle->decompress_buffer + ftell(handle->file), size);
        return (int)size;
    } else {
        return (int)fread(buffer, 1, size, handle->file);
    }
}

int p3dNitrofsSeek(P3DNitrofsFile *handle, long offset, int whence) {
    if (!handle || !handle->file) return -1;

    if (handle->is_compressed && handle->decompress_buffer) {
        long pos;
        switch (whence) {
            case SEEK_SET: pos = offset; break;
            case SEEK_CUR: pos = ftell(handle->file) + offset; break;
            case SEEK_END: pos = handle->decompressed_size + offset; break;
            default: return -1;
        }
        if (pos < 0 || pos > (long)handle->decompressed_size) return -1;
        /* fseek on the FILE* won't work for decompressed position,
         * but we track it separately. For simplicity, we don't support
         * seeking in compressed mode in this minimal implementation. */
        return -1;
    }

    return fseek(handle->file, offset, whence);
}

long p3dNitrofsSize(P3DNitrofsFile *handle) {
    if (!handle) return -1;
    if (handle->is_compressed) return (long)handle->decompressed_size;

    if (handle->file) {
        long pos = ftell(handle->file);
        fseek(handle->file, 0, SEEK_END);
        long size = ftell(handle->file);
        fseek(handle->file, pos, SEEK_SET);
        return size;
    }
    return -1;
}

void p3dNitrofsClose(P3DNitrofsFile *handle) {
    if (!handle) return;
    if (handle->file) {
        fclose(handle->file);
        handle->file = NULL;
    }
    if (handle->owns_buffer && handle->decompress_buffer) {
        p3dFree(handle->decompress_buffer);
        handle->decompress_buffer = NULL;
        handle->owns_buffer = 0;
    }
    handle->decompressed_size = 0;
}

int p3dNitrofsExists(const char *path_nitrofs) {
    if (!path_nitrofs) return 0;
    FILE *f = fopen(path_nitrofs, "rb");
    if (f) {
        fclose(f);
        return 1;
    }
    return 0;
}

int p3dNitrofsBuildFatPath(char *buffer, size_t buffer_size,
                           const char *nitrofs_path) {
    if (!buffer || !nitrofs_path || buffer_size < 16) return -1;

    /* Convert "nitro:/preview/p001.ds3m" -> "fat:/pokedex3d/preview/p001.ds3m" */
    const char *prefix = "nitro:/";
    if (strncmp(nitrofs_path, prefix, 7) != 0) return -1;

    const char *rel = nitrofs_path + 7;
    int n = snprintf(buffer, buffer_size, "fat:/pokedex3d/%s", rel);
    return (n > 0 && (size_t)n < buffer_size) ? n : -1;
}

int p3dNitrofsDecompressAsset(const char *nitrofs_path,
                              void *dst, size_t dst_capacity) {
    if (!nitrofs_path || !dst) return -1;

    FILE *f = fopen(nitrofs_path, "rb");
    if (!f) return -2;

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (size <= 0 || size > 1024 * 1024) {
        fclose(f);
        return -3;
    }

    uint8_t *comp_data = (uint8_t *)p3dMalloc(size);
    if (!comp_data) {
        fclose(f);
        return -4;
    }

    size_t read = fread(comp_data, 1, size, f);
    fclose(f);

    if (read != (size_t)size) {
        p3dFree(comp_data);
        return -5;
    }

    int result = p3dLz77Decompress(comp_data, size, (uint8_t *)dst, dst_capacity);
    p3dFree(comp_data);
    return result;
}