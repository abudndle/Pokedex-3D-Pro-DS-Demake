#ifndef BG_COMPOSITOR_H
#define BG_COMPOSITOR_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BG_MAX_LAYERS 16
#define BG_TRANSITION_FRAMES 30

typedef enum {
    BG_BLEND_NONE = 0,
    BG_BLEND_ALPHA = 1,
    BG_BLEND_ADD = 2,
    BG_BLEND_MULTIPLY = 3,
} BGBlendMode;

typedef enum {
    BG_TRANSITION_NONE = 0,
    BG_TRANSITION_FADE = 1,
    BG_TRANSITION_SLIDE = 2,
} BGTransitionType;

typedef struct {
    int texture_id;
    int x, y;
    int w, h;
    BGBlendMode blend_mode;
    uint16_t color;
    float alpha;
    bool visible;
} BGLayer;

typedef struct {
    BGTransitionType type;
    int current_frame;
    int total_frames;
    int from_bg, to_bg;
} BGTransition;

extern BGLayer g_bg_layers[BG_MAX_LAYERS];
extern int g_bg_layer_count;
extern BGTransition g_bg_transition;

bool bgCompositorInit(void);
void bgCompositorShutdown(void);

int bgLoadRGB555(const char* path);
int bgAddLayer(int texture_id, int x, int y, int w, int h);
void bgSetLayerBlend(int layer_id, BGBlendMode mode, uint16_t color);
void bgSetLayerAlpha(int layer_id, float alpha);
void bgSetLayerVisible(int layer_id, bool visible);
void bgSetLayerPos(int layer_id, int x, int y);

void bgStartTransition(BGTransitionType type, int from_bg, int to_bg, int frames);
void bgUpdateTransition(void);
bool bgIsTransitionActive(void);

void bgRenderBottomScreen(void);
void bgRenderTopScreen(void);

int bgLoadFromNitroFS(const char* path);

#ifdef __cplusplus
}
#endif

#endif // BG_COMPOSITOR_H