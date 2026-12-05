#ifndef FONT_RENDERER_H
#define FONT_RENDERER_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FONT_MAX_GLYPHS 4096
#define FONT_ATLAS_WIDTH 256
#define FONT_ATLAS_HEIGHT 256
#define FONT_MAX_FONTS 8

typedef struct {
    int16_t x, y;
    int16_t w, h;
    int16_t advance;
    int16_t bearing_x, bearing_y;
} FontGlyph;

typedef struct {
    char name[32];
    int atlas_texture_id;
    FontGlyph glyphs[256];
    int glyph_count;
    int ascent, descent, line_height;
    bool is_japanese;
} Font;

typedef struct {
    int font_id;
    int x, y;
    uint16_t color;
    uint16_t shadow_color;
    bool shadow;
    int max_width;
    int line_spacing;
    uint8_t align;
} TextLayout;

extern Font g_fonts[FONT_MAX_FONTS];
extern int g_font_count;
extern int g_font_atlas_texture;

bool fontRendererInit(void);
void fontRendererShutdown(void);

int fontLoadBCFNA(const char* path, bool is_japanese);
int fontLoadDDM(const char* path);

void fontSetSize(int font_id, int size);

int fontCreateTextLayout(int font_id, const char* text, int x, int y,
                          uint16_t color, int max_width);
void fontDrawTextLayout(int layout_id);

int16_t fontGetTextWidth(int font_id, const char* text);
int16_t fontGetTextHeight(int font_id, const char* text, int max_width);

int fontLoadFromNitroFS(const char* path);

#ifdef __cplusplus
}
#endif

#endif // FONT_RENDERER_H