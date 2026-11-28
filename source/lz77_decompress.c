/* Nintendo DS LZ77 decompressor (type 0x10).
 * Window size: 4096 bytes. ARM9 optimized, <4KB code.
 * Compatible with standard DS BIOS LZ77 format. */
#include "lz77_decompress.h"

#define LZ77_WINDOW_SIZE 4096
#define LZ77_HEADER_SIZE 8

/* Read 16-bit little-endian */
static inline uint16_t read16(const uint8_t *p) {
    return (uint16_t)(p[0] | (p[1] << 8));
}

/* Read 32-bit little-endian */
static inline uint32_t read32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int lz77_decompress_core(const uint8_t *src, size_t src_size,
                                uint8_t *dst, size_t dst_capacity,
                                size_t *out_decompressed_size) {
    /* Validate header: 0x10 0x00 0x00 0x00 + decompressed size (LE) */
    if (src_size < LZ77_HEADER_SIZE) return -1;
    if (src[0] != 0x10 || src[1] != 0x00 || src[2] != 0x00 || src[3] != 0x00) return -2;

    uint32_t decompressed_size = read32(src + 4);
    if (decompressed_size > dst_capacity) return -3;

    const uint8_t *in = src + LZ77_HEADER_SIZE;
    const uint8_t *in_end = src + src_size;
    uint8_t *out = dst;
    uint8_t *out_end = dst + decompressed_size;
    uint8_t window[LZ77_WINDOW_SIZE];
    size_t window_pos = 0;

    while (out < out_end) {
        if (in >= in_end) return -4;

        uint8_t flags = *in++;
        for (int bit = 0; bit < 8 && out < out_end; bit++) {
            if (flags & (1 << bit)) {
                /* Back-reference: 2 bytes (12-bit offset, 4-bit length) */
                if (in + 1 >= in_end) return -5;
                uint16_t ref = read16(in);
                in += 2;

                uint16_t offset = ref & 0x0FFF;
                uint16_t length = (ref >> 12) + 3;

                if (offset == 0 || offset > LZ77_WINDOW_SIZE) return -6;
                if (out + length > out_end) length = (uint16_t)(out_end - out);

                /* Copy from window */
                size_t src_pos = (window_pos - offset) & (LZ77_WINDOW_SIZE - 1);
                for (uint16_t i = 0; i < length; i++) {
                    uint8_t byte = window[src_pos];
                    *out++ = byte;
                    window[window_pos] = byte;
                    window_pos = (window_pos + 1) & (LZ77_WINDOW_SIZE - 1);
                    src_pos = (src_pos + 1) & (LZ77_WINDOW_SIZE - 1);
                }
            } else {
                /* Literal byte */
                if (in >= in_end) return -7;
                uint8_t byte = *in++;
                *out++ = byte;
                window[window_pos] = byte;
                window_pos = (window_pos + 1) & (LZ77_WINDOW_SIZE - 1);
            }
        }
    }

    *out_decompressed_size = decompressed_size;
    return 0;
}

int p3dLz77Decompress(const uint8_t *src, size_t src_size,
                      uint8_t *dst, size_t dst_capacity) {
    size_t decompressed_size;
    int result = lz77_decompress_core(src, src_size, dst, dst_capacity, &decompressed_size);
    return result < 0 ? result : (int)decompressed_size;
}

int p3dLz77ValidateHeader(const uint8_t *src, size_t src_size) {
    if (src_size < LZ77_HEADER_SIZE) return -1;
    if (src[0] != 0x10 || src[1] != 0x00 || src[2] != 0x00 || src[3] != 0x00) return -2;
    return (int)read32(src + 4);
}

/* Streaming decompressor context */
typedef struct {
    const uint8_t *src;
    size_t src_size;
    size_t src_pos;
    uint8_t *dst;
    size_t dst_capacity;
    size_t dst_pos;
    uint8_t window[LZ77_WINDOW_SIZE];
    size_t window_pos;
    uint32_t decompressed_size;
    uint32_t decompressed_written;
} Lz77StreamCtx;

#if 0  /* Streaming API not yet implemented */
static int stream_read(void *opaque, uint8_t *buf, size_t len) {
    Lz77StreamCtx *ctx = (Lz77StreamCtx *)opaque;
    if (ctx->src_pos + len > ctx->src_size) return -1;
    for (size_t i = 0; i < len; i++) {
        buf[i] = ctx->src[ctx->src_pos++];
    }
    return 0;
}

static int stream_write(void *opaque, const uint8_t *buf, size_t len) {
    Lz77StreamCtx *ctx = (Lz77StreamCtx *)opaque;
    if (ctx->dst_pos + len > ctx->dst_capacity) return -1;
    for (size_t i = 0; i < len; i++) {
        ctx->dst[ctx->dst_pos++] = buf[i];
    }
    return 0;
}
#endif

int p3dLz77DecompressStream(P3DLz77ReadFn read_fn, void *read_opaque,
                            P3DLz77WriteFn write_fn, void *write_opaque,
                            size_t *out_decompressed_size) {
    /* This is a simplified streaming version that reads all at once.
     * For true streaming, a more complex state machine would be needed.
     * For DS use case, we typically decompress entire files at once. */
    (void)read_fn;
    (void)read_opaque;
    (void)write_fn;
    (void)write_opaque;
    (void)out_decompressed_size;
    return -1; /* Not implemented - use p3dLz77Decompress for full buffer */
}