#include "font_renderer.h"
#include "nitrofs_loader.h"
#include "p3c5_atlas.h"
#include "ds_texture_upload.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <nds.h>

Font g_fonts[FONT_MAX_FONTS];
int g_font_count = 0;
int g_font_atlas_texture = -1;

static uint16_t* s_font_atlas_pixels = NULL;

bool fontRendererInit(void) {
    memset(g_fonts, 0, sizeof(g_fonts));
    g_font_count = 0;

    s_font_atlas_pixels = (uint16_t*)malloc(FONT_ATLAS_WIDTH * FONT_ATLAS_HEIGHT * 2);
    if (!s_font_atlas_pixels) return false;

    memset(s_font_atlas_pixels, 0, FONT_ATLAS_WIDTH * FONT_ATLAS_HEIGHT * 2);

    P3DTexturePixels atlas_pixels;
    atlas_pixels.ready = 1;
    atlas_pixels.version = 1;
    atlas_pixels.width = FONT_ATLAS_WIDTH;
    atlas_pixels.height = FONT_ATLAS_HEIGHT;
    memcpy(atlas_pixels.pixels, s_font_atlas_pixels, FONT_ATLAS_WIDTH * FONT_ATLAS_HEIGHT * 2);

    if (!p3dDsTextureUpload(&atlas_pixels, &g_font_atlas_texture)) {
        free(s_font_atlas_pixels);
        s_font_atlas_pixels = NULL;
        return false;
    }

    return true;
}

void fontRendererShutdown(void) {
    if (s_font_atlas_pixels) {
        free(s_font_atlas_pixels);
        s_font_atlas_pixels = NULL;
    }
    if (g_font_atlas_texture > 0) {
        glDeleteTextures(1, &g_font_atlas_texture);
        g_font_atlas_texture = -1;
    }
    g_font_count = 0;
}

int fontLoadBCFNA(const char* path, bool is_japanese) {
    void* data = NULL;
    size_t size = 0;

    P3DNitrofsFile handle;
    if (!p3dNitrofsOpen(&handle, path, NULL, P3D_NITROFS_MODE_AUTO)) {
        return -1;
    }

    long file_size = p3dNitrofsSize(&handle);
    if (file_size <= 0) {
        p3dNitrofsClose(&handle);
        return -1;
    }

    data = malloc(file_size);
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

    size = file_size;

    if (g_font_count >= FONT_MAX_FONTS) {
        free(data);
        return -1;
    }

    int font_id = g_font_count++;
    Font* font = &g_fonts[font_id];
    strncpy(font->name, path, 31);
    font->is_japanese = is_japanese;
    font->atlas_texture_id = g_font_atlas_texture;
    font->glyph_count = 0;
    font->ascent = 12;
    font->descent = 4;
    font->line_height = 16;

    uint8_t* ptr = (uint8_t*)data;
    if (size < 16) {
        free(data);
        return -1;
    }

    uint32_t* header = (uint32_t*)ptr;
    if (header[0] != 0x414E4642) {  /* "BFNA" magic */
        free(data);
        return -1;
    }

    ptr += 16;

    for (int i = 0; i < 256 && font->glyph_count < 256; i++) {
        if (ptr + 8 > (uint8_t*)data + size) break;
        int16_t* glyph_data = (int16_t*)ptr;
        FontGlyph* glyph = &font->glyphs[font->glyph_count++];
        glyph->x = glyph_data[0];
        glyph->y = glyph_data[1];
        glyph->w = glyph_data[2];
        glyph->h = glyph_data[3];
        glyph->advance = glyph_data[4];
        glyph->bearing_x = glyph_data[5];
        glyph->bearing_y = glyph_data[6];
        ptr += 8;
    }

    free(data);
    return font_id;
}

int fontLoadDDM(const char* path) {
    return fontLoadBCFNA(path, false);
}

void fontSetSize(int font_id, int size) {
    if (font_id < 0 || font_id >= g_font_count) return;
    // Font size scaling would be implemented here
}

int fontCreateTextLayout(int font_id, const char* text, int x, int y,
                          uint16_t color, int max_width) {
    return 0;
}

void fontDrawTextLayout(int layout_id) {
}

int16_t fontGetTextWidth(int font_id, const char* text) {
    if (font_id < 0 || font_id >= g_font_count) return 0;
    Font* font = &g_fonts[font_id];
    int width = 0;
    for (const char* c = text; *c; c++) {
        if ((uint8_t)*c < font->glyph_count) {
            width += font->glyphs[(uint8_t)*c].advance;
        } else {
            width += 8;
        }
    }
    return width;
}

int16_t fontGetTextHeight(int font_id, const char* text, int max_width) {
    if (font_id < 0 || font_id >= g_font_count) return 0;
    Font* font = &g_fonts[font_id];
    int lines = 1;
    int cur_width = 0;
    for (const char* c = text; *c; c++) {
        if (*c == '\n') {
            lines++;
            cur_width = 0;
        } else {
            int gw = (uint8_t)*c < font->glyph_count ? font->glyphs[(uint8_t)*c].advance : 8;
            cur_width += gw;
            if (cur_width > max_width) {
                lines++;
                cur_width = gw;
            }
        }
    }
    return lines * font->line_height;
}

int fontLoadFromNitroFS(const char* path) {
    return fontLoadBCFNA(path, false);
}