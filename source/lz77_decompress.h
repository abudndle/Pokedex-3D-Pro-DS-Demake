#ifndef P3D_LZ77_DECOMPRESS_H
#define P3D_LZ77_DECOMPRESS_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* LZ77 decompression for Nintendo DS format (type 0x10).
 * Window size: 4096 bytes (0x1000).
 * Input format: 4-byte header (0x10, 0x00, 0x00, 0x00) + 4-byte decompressed size (LE) + compressed data.
 * Returns decompressed size on success, negative error code on failure. */
int p3dLz77Decompress(const uint8_t *src, size_t src_size,
                      uint8_t *dst, size_t dst_capacity);

/* Streaming decompression for large files.
 * Callbacks allow reading/writing in chunks to avoid full buffer allocation.
 * Returns decompressed size on success, negative error code on failure. */
typedef int (*P3DLz77ReadFn)(void *opaque, uint8_t *buf, size_t len);
typedef int (*P3DLz77WriteFn)(void *opaque, const uint8_t *buf, size_t len);

int p3dLz77DecompressStream(P3DLz77ReadFn read_fn, void *read_opaque,
                            P3DLz77WriteFn write_fn, void *write_opaque,
                            size_t *out_decompressed_size);

/* Validate LZ77 header without decompressing.
 * Returns decompressed size on success, negative on invalid header. */
int p3dLz77ValidateHeader(const uint8_t *src, size_t src_size);

#ifdef __cplusplus
}
#endif

#endif /* P3D_LZ77_DECOMPRESS_H */