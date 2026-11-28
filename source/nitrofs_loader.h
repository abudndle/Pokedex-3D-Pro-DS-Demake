#ifndef P3D_NITROFS_LOADER_H
#define P3D_NITROFS_LOADER_H

#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Unified asset loader supporting:
 * - NitroFS (compressed with LZ77 when NITROFS_STREAMING=1)
 * - FAT filesystem (SD card / CCI)
 * - Direct memory buffers (for preloaded assets)
 *
 * When NITROFS_STREAMING=1, NitroFS assets are stored LZ77-compressed
 * and decompressed on-demand into a provided buffer. */

/* Open modes */
#define P3D_NITROFS_MODE_READ  0
#define P3D_NITROFS_MODE_AUTO  1  /* Try NitroFS first, then FAT */

/* NitroFS loader handle */
typedef struct {
    FILE *file;
    uint8_t *decompress_buffer;
    size_t buffer_size;
    size_t decompressed_size;
    int is_compressed;
    int owns_buffer;
} P3DNitrofsFile;

/* Initialize the loader subsystem.
 * If use_fat is non-zero, initializes libfat for SD card access. */
int p3dNitrofsLoaderInit(int use_fat);

/* Open a file from NitroFS or FAT.
 * path_nitrofs: NitroFS path (e.g., "nitro:/preview/p001.ds3m")
 * path_fat: FAT path (e.g., "fat:/pokedex3d/preview/p001.ds3m") or NULL
 * mode: P3D_NITROFS_MODE_READ or P3D_NITROFS_MODE_AUTO
 * Returns 1 on success, 0 on failure. */
int p3dNitrofsOpen(P3DNitrofsFile *handle, const char *path_nitrofs,
                   const char *path_fat, int mode);

/* Read entire file into buffer (decompresses if needed).
 * Buffer must be large enough for decompressed data.
 * Returns bytes read on success, negative on error. */
int p3dNitrofsReadAll(P3DNitrofsFile *handle, void *buffer, size_t buffer_size);

/* Read exactly 'size' bytes from current position.
 * Returns bytes read on success, negative on error. */
int p3dNitrofsRead(P3DNitrofsFile *handle, void *buffer, size_t size);

/* Seek to position in decompressed stream.
 * Returns 0 on success, negative on error. */
int p3dNitrofsSeek(P3DNitrofsFile *handle, long offset, int whence);

/* Get decompressed file size (valid after open).
 * Returns size on success, negative on error. */
long p3dNitrofsSize(P3DNitrofsFile *handle);

/* Close file and release resources. */
void p3dNitrofsClose(P3DNitrofsFile *handle);

/* Check if a NitroFS path exists (without opening). */
int p3dNitrofsExists(const char *path_nitrofs);

/* Build FAT path from NitroFS path for streaming assets.
 * e.g., "nitro:/preview/p001.ds3m" -> "fat:/pokedex3d/preview/p001.ds3m"
 * Returns length of written path, or negative if buffer too small. */
int p3dNitrofsBuildFatPath(char *buffer, size_t buffer_size,
                           const char *nitrofs_path);

/* Decompress LZ77 data from NitroFS directly into destination.
 * Returns decompressed size on success, negative on error. */
int p3dNitrofsDecompressAsset(const char *nitrofs_path,
                              void *dst, size_t dst_capacity);

#ifdef __cplusplus
}
#endif

#endif /* P3D_NITROFS_LOADER_H */