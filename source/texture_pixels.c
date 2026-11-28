#include "texture_pixels.h"
#include <stdio.h>
#include <string.h>
#include "nitrofs_loader.h"

static unsigned rd16(const unsigned char *p) {
    return (unsigned)p[0] | ((unsigned)p[1] << 8);
}

/* P3PX v1 is legacy direct color; v2 stores DS A1 RGB555 (bit 15 alpha).
 * Both carry exactly width*height LE 16-bit words. No alpha is invented. */
static int read_p3px_header(const char *path, unsigned char *header, size_t header_size) {
    if (!path || !header || header_size < 10) return 0;

    P3DNitrofsFile handle;
    if (!p3dNitrofsOpen(&handle, path, NULL, P3D_NITROFS_MODE_AUTO)) {
        return 0;
    }

    int result = p3dNitrofsRead(&handle, header, header_size);
    p3dNitrofsClose(&handle);

    return result == (int)header_size;
}

static int read_p3px_pixels(const char *path, size_t header_size,
                            uint16_t *pixels, size_t pixel_count) {
    if (!path || !pixels || pixel_count == 0) return 0;

    P3DNitrofsFile handle;
    if (!p3dNitrofsOpen(&handle, path, NULL, P3D_NITROFS_MODE_AUTO)) {
        return 0;
    }

    /* Seek past header */
    if (handle.is_compressed) {
        /* For compressed files, we already decompressed everything,
         * so we need to read from the decompressed buffer */
        p3dNitrofsSeek(&handle, (long)header_size, SEEK_SET);
    } else {
        fseek(handle.file, (long)header_size, SEEK_SET);
    }

    unsigned char pixel[2];
    for (size_t i = 0; i < pixel_count; ++i) {
        int result = handle.is_compressed
            ? p3dNitrofsRead(&handle, pixel, 2)
            : (int)fread(pixel, 1, 2, handle.file);
        if (result != 2) {
            p3dNitrofsClose(&handle);
            return 0;
        }
        pixels[i] = (uint16_t)rd16(pixel);
    }

    /* Verify EOF */
    unsigned char extra;
    int extra_read = handle.is_compressed
        ? p3dNitrofsRead(&handle, &extra, 1)
        : (int)fread(&extra, 1, 1, handle.file);
    p3dNitrofsClose(&handle);

    if (extra_read != 0) return 0;
    return 1;
}

int p3dTexturePixelsLoad(P3DTexturePixels *image, const char *path) {
    unsigned char h[10];
    unsigned version, w, hgt;
    if (!image) return 0;
    image->ready = 0;
    image->width = 0;
    image->height = 0;
    image->version = 0;
    if (!path) return 0;

    if (!read_p3px_header(path, h, sizeof(h))) return 0;
    if (memcmp(h, "P3PX", 4) != 0) return 0;

    version = rd16(h + 4);
    w = rd16(h + 6);
    hgt = rd16(h + 8);
    if ((version != 1 && version != 2) ||
        w < 8 || hgt < 8 || w > 256 || hgt > 256 ||
        (w & (w - 1)) || (hgt & (hgt - 1))) {
        return 0;
    }

    size_t pixel_count = (size_t)w * (size_t)hgt;
    if (!read_p3px_pixels(path, sizeof(h), image->pixels, pixel_count)) return 0;

    image->width = (uint16_t)w;
    image->height = (uint16_t)hgt;
    image->version = (uint16_t)version;
    image->ready = 1;
    return 1;
}