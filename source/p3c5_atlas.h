#ifndef P3C5_ATLAS_H
#define P3C5_ATLAS_H

#include <nds.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    P3C5_FORMAT_RGBA8 = 0,
    P3C5_FORMAT_RGB8  = 1,
    P3C5_FORMAT_L8    = 2,
    P3C5_FORMAT_LA8   = 3,
    P3C5_FORMAT_RGBA4 = 4,
} P3C5Format;

typedef struct {
    uint16_t width;
    uint16_t height;
    uint16_t tile_width;
    uint16_t tile_height;
    uint32_t data_offset;
    uint32_t data_size;
} P3C5SubTexture;

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint16_t atlas_width;
    uint16_t atlas_height;
    uint8_t format;
    uint8_t subtexture_count;
    uint16_t reserved;
    P3C5SubTexture subtextures[32];
} P3C5Header;

typedef struct {
    int tex_id;
    uint16_t u, v;
    uint16_t width, height;
    bool in_vram;
    int ref_count;
} P3C5Texture;

#define P3C5_MAX_TEXTURES 128
#define P3C5_MAX_ATLASES 16

extern P3C5Texture g_p3c5_textures[P3C5_MAX_TEXTURES];
extern int g_p3c5_texture_count;

bool p3c5AtlasInit(void);
void p3c5AtlasShutdown(void);

int p3c5AtlasLoad(const char* path);
int p3c5AtlasLoadFromNitroFS(const char* path);

void p3c5TextureBind(int texture_id);
void p3c5TextureRelease(int texture_id);

int p3c5GetTextureWidth(int texture_id);
int p3c5GetTextureHeight(int texture_id);

bool p3c5DecodeMorton(const uint8_t* src, uint8_t* dst,
                       uint32_t width, uint32_t height,
                       P3C5Format format);

uint16_t p3c5ConvertPixel(const uint8_t* pixel, P3C5Format format);

#ifdef __cplusplus
}
#endif

#endif // P3C5_ATLAS_H