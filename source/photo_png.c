#include "photo_png.h"
#include <string.h>
#include "nitrofs_loader.h"
#include "memory_tracker.h"
/* Keep the pinned decoder and inflater in one private translation unit.
 * Gamma correction is disabled: no libm dependency or gamma lookup heap. */
#define PNGLE_NO_GAMMA_CORRECTION
#define MINIZ_USE_UNALIGNED_LOADS_AND_STORES 0
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#pragma GCC diagnostic ignored "-Wtype-limits"
#pragma GCC diagnostic ignored "-Wsign-compare"
#endif
#include "../third_party/pngle/miniz.c"
#include "../third_party/pngle/pngle.c"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
typedef struct {
    uint16_t *pixels;
    unsigned width,height,drawn,dw,dh,left,top;
    int done,bad;
} PhotoDecode;
static unsigned photo_be32(const unsigned char *p){
    return ((unsigned)p[0]<<24)|((unsigned)p[1]<<16)|((unsigned)p[2]<<8)|p[3];
}
static void photo_draw(pngle_t *png,uint32_t x,uint32_t y,uint32_t w,uint32_t h,const uint8_t rgba[4]){
    PhotoDecode *d=pngle_get_user_data(png);
    if(d->bad)return;
    if(w!=1||h!=1||x!=d->drawn%d->width||y!=d->drawn/d->width||y>=d->height){
        d->bad=1;return;
    }
    d->drawn++;
    /* Nearest-neighbor scale while preserving aspect ratio; no full source
     * framebuffer exists. Blend source alpha over the black letterbox. */
    unsigned x0=(x*d->dw+d->width-1)/d->width;
    unsigned x1=((x+1)*d->dw+d->width-1)/d->width;
    unsigned y0=(y*d->dh+d->height-1)/d->height;
    unsigned y1=((y+1)*d->dh+d->height-1)/d->height;
    unsigned r=((unsigned)rgba[0]*rgba[3]+127)/255;
    unsigned g=((unsigned)rgba[1]*rgba[3]+127)/255;
    unsigned b=((unsigned)rgba[2]*rgba[3]+127)/255;
    uint16_t color=(uint16_t)(0x8000u|(r>>3)|((g>>3)<<5)|((b>>3)<<10));
    for(unsigned dy=y0;dy<y1;dy++)
        for(unsigned dx=x0;dx<x1;dx++)
            d->pixels[(dy+d->top)*256+dx+d->left]=color;
}
static void photo_done(pngle_t *png){
    PhotoDecode *d=pngle_get_user_data(png);
    d->done=1;
}

/* Read entire file (with LZ77 decompression if needed) into memory buffer */
static int read_full_file(const char *path, uint8_t **out_buf, size_t *out_size) {
    if (!path || !out_buf || !out_size) return 0;
    *out_buf = NULL;
    *out_size = 0;

    P3DNitrofsFile handle;
    if (!p3dNitrofsOpen(&handle, path, NULL, P3D_NITROFS_MODE_AUTO)) {
        return 0;
    }

    long file_size = p3dNitrofsSize(&handle);
    if (file_size <= 0 || file_size > P3D_PHOTO_FILE_MAX) {
        p3dNitrofsClose(&handle);
        return 0;
    }

    uint8_t *buf = (uint8_t *)p3dMalloc(file_size);
    if (!buf) {
        p3dNitrofsClose(&handle);
        return 0;
    }

    int result = p3dNitrofsReadAll(&handle, buf, file_size);
    p3dNitrofsClose(&handle);

    if (result != file_size) {
        p3dFree(buf);
        return 0;
    }

    *out_buf = buf;
    *out_size = file_size;
    return 1;
}

int p3dPhotoPngDecode(const char *path, uint16_t pixels[256u*192u],
                      unsigned *width, unsigned *height, P3DPhotoIdentity *identity) {
    uint8_t *buf = NULL;
    size_t buf_size = 0;
    size_t pending = 0;
    int ok = 0;
    uint32_t source_crc = 0;
    PhotoDecode d = {0};
    pngle_t *png = NULL;

    if (width) *width = 0;
    if (height) *height = 0;
    if (identity) memset(identity, 0, sizeof(*identity));
    if (!path || !pixels || !width || !height || !identity) return 0;

    for (unsigned i = 0; i < 256u*192u; i++) pixels[i] = 0x8000;

    /* Read entire file into memory */
    if (!read_full_file(path, &buf, &buf_size)) return 0;

    /* Validate the actual first header before pngle can allocate a scanline. */
    if (buf_size < 33 || memcmp(buf, "\x89PNG\r\n\x1a\n", 8) ||
        photo_be32(buf + 8) != 13 || memcmp(buf + 12, "IHDR", 4) || buf[28] != 0) {
        p3dFree(buf);
        return 0;
    }
    d.width = photo_be32(buf + 16);
    d.height = photo_be32(buf + 20);
    if (!d.width || !d.height || d.width > 640 || d.height > 480) {
        p3dFree(buf);
        return 0;
    }
    d.pixels = pixels;
    if (d.width * 192u >= d.height * 256u) { d.dw = 256; d.dh = d.height * 256 / d.width; }
    else { d.dh = 192; d.dw = d.width * 192 / d.height; }
    if (!d.dw) d.dw = 1;
    if (!d.dh) d.dh = 1;
    d.left = (256 - d.dw) / 2; d.top = (192 - d.dh) / 2;

    png = pngle_new();
    if (!png) { p3dFree(buf); return 0; }
    pngle_set_user_data(png, &d);
    pngle_set_draw_callback(png, photo_draw);
    pngle_set_done_callback(png, photo_done);

    /* Feed entire file at once since we have it all in memory */
    pending = buf_size;
    source_crc = (uint32_t)mz_crc32(source_crc, buf, buf_size);

    for (;;) {
        int consumed = pngle_feed(png, buf, pending);
        if (consumed < 0 || (size_t)consumed > pending || d.bad) goto end;
        pending -= (size_t)consumed;
        if (pending) memmove(buf, buf + consumed, pending);
        if (d.done) {
            if (pending != 0 || d.drawn != d.width * d.height) goto end;
            ok = 1; break;
        }
        if (pending == buf_size) goto end;
        /* No more data to feed since we fed it all at once */
        goto end;
    }
end:
    pngle_destroy(png);
    p3dFree(buf);
    if (ok) {
        *width = d.width; *height = d.height;
        identity->checksum = source_crc; identity->bytes = (uint32_t)buf_size;
    } else {
        for (unsigned i = 0; i < 256u*192u; i++) pixels[i] = 0x8000;
    }
    return ok;
}