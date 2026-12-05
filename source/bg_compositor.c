#include "bg_compositor.h"
#include "nitrofs_loader.h"
#include "p3c5_atlas.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define BG_PIXELS (256 * 192)

static unsigned short g_bg_pixels[BG_MAX_LAYERS][BG_PIXELS];
static int g_bg_layer_ready[BG_MAX_LAYERS] = {0};

BGLayer g_bg_layers[BG_MAX_LAYERS];
int g_bg_layer_count = 0;
BGTransition g_bg_transition = {0};

bool bgCompositorInit(void) {
    memset(g_bg_layers, 0, sizeof(g_bg_layers));
    memset(g_bg_layer_ready, 0, sizeof(g_bg_layer_ready));
    g_bg_layer_count = 0;
    memset(&g_bg_transition, 0, sizeof(BGTransition));
    return true;
}

void bgCompositorShutdown(void) {
    g_bg_layer_count = 0;
    memset(&g_bg_transition, 0, sizeof(BGTransition));
}

static int load_bg_bitmap(const char* path, unsigned short* buffer) {
    if (!path || !buffer) return 0;

    P3DNitrofsFile handle;
    if (!p3dNitrofsOpen(&handle, path, NULL, P3D_NITROFS_MODE_AUTO)) {
        return 0;
    }

    long file_size = p3dNitrofsSize(&handle);
    if (file_size != (long)(BG_PIXELS * sizeof(unsigned short))) {
        p3dNitrofsClose(&handle);
        return 0;
    }

    int result = p3dNitrofsReadAll(&handle, (uint8_t*)buffer, file_size);
    p3dNitrofsClose(&handle);

    return result == (int)file_size;
}

int bgLoadRGB555(const char* path) {
    if (g_bg_layer_count >= BG_MAX_LAYERS) return -1;

    int layer_id = g_bg_layer_count;
    if (!load_bg_bitmap(path, g_bg_pixels[layer_id])) {
        return -1;
    }

    g_bg_layer_ready[layer_id] = 1;

    BGLayer* layer = &g_bg_layers[layer_id];
    layer->texture_id = layer_id;  /* Use layer index as texture ID */
    layer->x = 0;
    layer->y = 0;
    layer->w = 256;
    layer->h = 192;
    layer->blend_mode = BG_BLEND_NONE;
    layer->color = 0xFFFF;
    layer->alpha = 1.0f;
    layer->visible = true;

    g_bg_layer_count++;
    return layer_id;
}

int bgAddLayer(int texture_id, int x, int y, int w, int h) {
    if (g_bg_layer_count >= BG_MAX_LAYERS) return -1;
    if (texture_id < 0 || texture_id >= BG_MAX_LAYERS) return -1;
    if (!g_bg_layer_ready[texture_id]) return -1;

    int id = g_bg_layer_count++;
    BGLayer* layer = &g_bg_layers[id];
    layer->texture_id = texture_id;
    layer->x = x;
    layer->y = y;
    layer->w = w;
    layer->h = h;
    layer->blend_mode = BG_BLEND_NONE;
    layer->color = 0xFFFF;
    layer->alpha = 1.0f;
    layer->visible = true;

    return id;
}

void bgSetLayerBlend(int layer_id, BGBlendMode mode, uint16_t color) {
    if (layer_id < 0 || layer_id >= g_bg_layer_count) return;
    g_bg_layers[layer_id].blend_mode = mode;
    g_bg_layers[layer_id].color = color;
}

void bgSetLayerAlpha(int layer_id, float alpha) {
    if (layer_id < 0 || layer_id >= g_bg_layer_count) return;
    g_bg_layers[layer_id].alpha = alpha;
}

void bgSetLayerVisible(int layer_id, bool visible) {
    if (layer_id < 0 || layer_id >= g_bg_layer_count) return;
    g_bg_layers[layer_id].visible = visible;
}

void bgSetLayerPos(int layer_id, int x, int y) {
    if (layer_id < 0 || layer_id >= g_bg_layer_count) return;
    g_bg_layers[layer_id].x = x;
    g_bg_layers[layer_id].y = y;
}

void bgStartTransition(BGTransitionType type, int from_bg, int to_bg, int frames) {
    g_bg_transition.type = type;
    g_bg_transition.current_frame = 0;
    g_bg_transition.total_frames = frames > 0 ? frames : BG_TRANSITION_FRAMES;
    g_bg_transition.from_bg = from_bg;
    g_bg_transition.to_bg = to_bg;
}

void bgUpdateTransition(void) {
    if (g_bg_transition.type == BG_TRANSITION_NONE) return;

    g_bg_transition.current_frame++;
    if (g_bg_transition.current_frame >= g_bg_transition.total_frames) {
        g_bg_transition.type = BG_TRANSITION_NONE;
        g_bg_transition.current_frame = 0;
    }
}

bool bgIsTransitionActive(void) {
    return g_bg_transition.type != BG_TRANSITION_NONE;
}

static void renderLayerToBG(BGLayer* layer, unsigned short* dst) {
    if (!layer->visible || layer->texture_id < 0 || layer->texture_id >= BG_MAX_LAYERS) return;
    if (!g_bg_layer_ready[layer->texture_id]) return;

    unsigned short* src = g_bg_pixels[layer->texture_id];
    int x = layer->x;
    int y = layer->y;
    int w = layer->w;
    int h = layer->h;

    if (x < 0) { w += x; src -= x; x = 0; }
    if (y < 0) { h += y; src -= y * 256; y = 0; }
    if (x + w > 256) w = 256 - x;
    if (y + h > 192) h = 192 - y;
    if (w <= 0 || h <= 0) return;

    for (int row = 0; row < h; row++) {
        unsigned short* dst_row = dst + (y + row) * 256 + x;
        const unsigned short* src_row = src + row * 256;
        for (int col = 0; col < w; col++) {
            dst_row[col] = src_row[col] | 0x8000u;  /* Set opaque bit */
        }
    }
}

void bgRenderBottomScreen(void) {
    unsigned short* dst = (unsigned short*)BG_BMP_RAM_SUB(0);
    for (int i = 0; i < g_bg_layer_count; i++) {
        renderLayerToBG(&g_bg_layers[i], dst);
    }

    if (g_bg_transition.type != BG_TRANSITION_NONE) {
        /* Transition rendering would go here */
    }
}

void bgRenderTopScreen(void) {
    unsigned short* dst = (unsigned short*)BG_BMP_RAM(0);
    for (int i = 0; i < g_bg_layer_count; i++) {
        renderLayerToBG(&g_bg_layers[i], dst);
    }
}

int bgLoadFromNitroFS(const char* path) {
    return bgLoadRGB555(path);
}