#include "p3c5_atlas.h"
#include "nitrofs_loader.h"
#include "ds_texture_upload.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <nds.h>

P3C5Texture g_p3c5_textures[P3C5_MAX_TEXTURES];
int g_p3c5_texture_count = 0;

static uint32_t mortonDecode2D(uint32_t x, uint32_t y) {
    uint32_t result = 0;
    for (int i = 0; i < 16; i++) {
        result |= ((x >> i) & 1) << (2 * i);
        result |= ((y >> i) & 1) << (2 * i + 1);
    }
    return result;
}

static void mortonDecodeTile(const uint8_t* src, uint8_t* dst,
                             uint32_t tile_w, uint32_t tile_h,
                             uint32_t atlas_w, uint32_t atlas_h,
                             P3C5Format format) {
    int bpp = (format == P3C5_FORMAT_RGBA8) ? 4 :
              (format == P3C5_FORMAT_RGB8)  ? 3 :
              (format == P3C5_FORMAT_LA8)   ? 2 :
              (format == P3C5_FORMAT_RGBA4) ? 2 : 1;

    for (uint32_t ty = 0; ty < tile_h; ty++) {
        for (uint32_t tx = 0; tx < tile_w; tx++) {
            uint32_t morton_idx = mortonDecode2D(tx, ty);
            uint32_t morton_x = morton_idx % tile_w;
            uint32_t morton_y = morton_idx / tile_w;

            if (morton_x < tile_w && morton_y < tile_h) {
                const uint8_t* s = src + (morton_y * tile_w + morton_x) * bpp;
                uint8_t* d = dst + (ty * tile_w + tx) * bpp;
                memcpy(d, s, bpp);
            }
        }
    }
}

bool p3c5DecodeMorton(const uint8_t* src, uint8_t* dst,
                       uint32_t width, uint32_t height,
                       P3C5Format format) {
    if (!src || !dst || width == 0 || height == 0) return false;

    const uint32_t tile_w = 64;
    const uint32_t tile_h = 64;
    int bpp = (format == P3C5_FORMAT_RGBA8) ? 4 :
              (format == P3C5_FORMAT_RGB8)  ? 3 :
              (format == P3C5_FORMAT_LA8)   ? 2 :
              (format == P3C5_FORMAT_RGBA4) ? 2 : 1;

    uint32_t tiles_x = (width + tile_w - 1) / tile_w;
    uint32_t tiles_y = (height + tile_h - 1) / tile_h;

    for (uint32_t ty = 0; ty < tiles_y; ty++) {
        for (uint32_t tx = 0; tx < tiles_x; tx++) {
            uint32_t tile_w_actual = (tx == tiles_x - 1 && width % tile_w) ? width % tile_w : tile_w;
            uint32_t tile_h_actual = (ty == tiles_y - 1 && height % tile_h) ? height % tile_h : tile_h;

            const uint8_t* tile_src = src + ((ty * tiles_x + tx) * tile_w * tile_h) * bpp;
            uint8_t* tile_dst = dst + (ty * tile_h * width + tx * tile_w) * bpp;

            for (uint32_t y = 0; y < tile_h_actual; y++) {
                for (uint32_t x = 0; x < tile_w_actual; x++) {
                    uint32_t morton_idx = mortonDecode2D(x, y);
                    uint32_t morton_x = morton_idx % tile_w_actual;
                    uint32_t morton_y = morton_idx / tile_w_actual;

                    if (morton_x < tile_w_actual && morton_y < tile_h_actual) {
                        const uint8_t* s = tile_src + (morton_y * tile_w_actual + morton_x) * bpp;
                        uint8_t* d = tile_dst + (y * width + x) * bpp;
                        memcpy(d, s, bpp);
                    }
                }
            }
        }
    }
    return true;
}

uint16_t p3c5ConvertPixel(const uint8_t* pixel, P3C5Format format) {
    switch (format) {
        case P3C5_FORMAT_RGBA8: {
            uint8_t r = pixel[0] >> 3;
            uint8_t g = pixel[1] >> 3;
            uint8_t b = pixel[2] >> 3;
            uint8_t a = pixel[3] > 127 ? 1 : 0;
            return (r << 11) | (g << 6) | (b << 1) | a;
        }
        case P3C5_FORMAT_RGB8: {
            uint8_t r = pixel[0] >> 3;
            uint8_t g = pixel[1] >> 3;
            uint8_t b = pixel[2] >> 3;
            return (r << 11) | (g << 6) | (b << 1) | 1;
        }
        case P3C5_FORMAT_L8: {
            uint8_t l = pixel[0] >> 3;
            return (l << 11) | (l << 6) | (l << 1) | 1;
        }
        case P3C5_FORMAT_LA8: {
            uint8_t l = pixel[0] >> 3;
            uint8_t a = pixel[1] > 127 ? 1 : 0;
            return (l << 11) | (l << 6) | (l << 1) | a;
        }
        case P3C5_FORMAT_RGBA4: {
            uint8_t r = pixel[0] >> 4;
            uint8_t g = pixel[1] >> 4;
            uint8_t b = pixel[0] & 0xF;
            uint8_t a = (pixel[1] & 0xF) > 7 ? 1 : 0;
            return (r << 11) | (g << 6) | (b << 1) | a;
        }
    }
    return 0;
}

bool p3c5AtlasInit(void) {
    memset(g_p3c5_textures, 0, sizeof(g_p3c5_textures));
    g_p3c5_texture_count = 0;
    return true;
}

void p3c5AtlasShutdown(void) {
    for (int i = 0; i < g_p3c5_texture_count; i++) {
        if (g_p3c5_textures[i].in_vram && g_p3c5_textures[i].tex_id > 0) {
            glDeleteTextures(1, &g_p3c5_textures[i].tex_id);
        }
    }
    g_p3c5_texture_count = 0;
}

int p3c5AtlasLoadFromNitroFS(const char* path) {
    P3DNitrofsFile handle;
    if (!p3dNitrofsOpen(&handle, path, NULL, P3D_NITROFS_MODE_AUTO)) {
        return -1;
    }

    long file_size = p3dNitrofsSize(&handle);
    if (file_size < (long)sizeof(P3C5Header)) {
        p3dNitrofsClose(&handle);
        return -1;
    }

    void* data = malloc(file_size);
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

    int ret = -1;
    uint8_t* ptr = (uint8_t*)data;

    if (file_size < (long)sizeof(P3C5Header)) {
        free(data);
        return -1;
    }

    P3C5Header* header = (P3C5Header*)ptr;
    ptr += sizeof(P3C5Header);

    if (header->magic != 0x35433350) {
        free(data);
        return -1;
    }

    P3C5Format format = (P3C5Format)header->format;
    int bpp = (format == P3C5_FORMAT_RGBA8) ? 4 :
              (format == P3C5_FORMAT_RGB8)  ? 3 :
              (format == P3C5_FORMAT_LA8)   ? 2 :
              (format == P3C5_FORMAT_RGBA4) ? 2 : 1;

    for (uint8_t i = 0; i < header->subtexture_count && g_p3c5_texture_count < P3C5_MAX_TEXTURES; i++) {
        P3C5SubTexture* sub = &header->subtextures[i];

        uint32_t tex_size = sub->width * sub->height * 2;
        uint16_t* tex_data = (uint16_t*)malloc(tex_size);
        if (!tex_data) continue;

        const uint8_t* sub_src = (const uint8_t*)data + sub->data_offset;
        uint8_t* decoded = (uint8_t*)malloc(sub->width * sub->height * bpp);
        if (!decoded) {
            free(tex_data);
            continue;
        }

        if (p3c5DecodeMorton(sub_src, decoded, sub->width, sub->height, format)) {
            for (uint32_t p = 0; p < sub->width * sub->height; p++) {
                tex_data[p] = p3c5ConvertPixel(&decoded[p * bpp], format);
            }

            P3DTexturePixels pixels;
            pixels.ready = 1;
            pixels.version = (format == P3C5_FORMAT_RGBA8 || format == P3C5_FORMAT_LA8 || format == P3C5_FORMAT_RGBA4) ? 2 : 1;
            pixels.width = sub->width;
            pixels.height = sub->height;
            memcpy(pixels.pixels, tex_data, sub->width * sub->height * 2);

            int tex_id = 0;
            if (p3dDsTextureUpload(&pixels, &tex_id)) {
                P3C5Texture* tex = &g_p3c5_textures[g_p3c5_texture_count];
                tex->tex_id = tex_id;
                tex->u = sub->width;
                tex->v = sub->height;
                tex->width = sub->width;
                tex->height = sub->height;
                tex->in_vram = true;
                tex->ref_count = 1;

                ret = g_p3c5_texture_count;
                g_p3c5_texture_count++;
            }
        }

        free(decoded);
        free(tex_data);
    }

    free(data);
    return ret;
}

int p3c5AtlasLoad(const char* path) {
    return p3c5AtlasLoadFromNitroFS(path);
}

void p3c5TextureBind(int texture_id) {
    if (texture_id >= 0 && texture_id < g_p3c5_texture_count) {
        glBindTexture(0, g_p3c5_textures[texture_id].tex_id);
    }
}

void p3c5TextureRelease(int texture_id) {
    if (texture_id >= 0 && texture_id < g_p3c5_texture_count) {
        P3C5Texture* tex = &g_p3c5_textures[texture_id];
        if (tex->ref_count > 0) {
            tex->ref_count--;
            if (tex->ref_count == 0 && tex->in_vram) {
                glDeleteTextures(1, &tex->tex_id);
                tex->in_vram = false;
            }
        }
    }
}

int p3c5GetTextureWidth(int texture_id) {
    if (texture_id >= 0 && texture_id < g_p3c5_texture_count) {
        return g_p3c5_textures[texture_id].width;
    }
    return 0;
}

int p3c5GetTextureHeight(int texture_id) {
    if (texture_id >= 0 && texture_id < g_p3c5_texture_count) {
        return g_p3c5_textures[texture_id].height;
    }
    return 0;
}