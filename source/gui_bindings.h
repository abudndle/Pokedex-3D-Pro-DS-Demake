#ifndef GUI_BINDINGS_H
#define GUI_BINDINGS_H

#include <stdint.h>
#include <stdbool.h>
#include "p3c5_atlas.h"
#include "c5_transform.h"

#ifdef __cplusplus
extern "C" {
#endif

#define GUI_MAX_ELEMENTS 256
#define GUI_MAX_MESHES 64
#define GUI_MAX_MATERIALS 64

typedef enum {
    GUI_BLEND_NONE = 0,
    GUI_BLEND_ALPHA = 1,
    GUI_BLEND_ADD = 2,
    GUI_BLEND_SUB = 3,
} GUIBlendMode;

typedef struct {
    int texture_id;
    uint16_t u, v;
    uint16_t width, height;
    GUIBlendMode blend_mode;
    uint16_t color;
    bool alpha_test;
    int16_t alpha_ref;
} GUIMaterial;

typedef struct {
    int16_t x, y;
    int16_t u, v;
    uint16_t color;
} GUIVertex;

typedef struct {
    GUIVertex vertices[4];
    uint16_t indices[6];
    int material_id;
    int transform_id;
    bool visible;
} GUIMesh;

typedef struct {
    char name[32];
    int mesh_id;
    int material_id;
    int transform_id;
    int parent_id;
    int z_order;
    bool visible;
    int16_t touch_x, touch_y;
    uint16_t touch_w, touch_h;
    bool touch_enabled;
} GUIElement;

extern GUIMaterial g_gui_materials[GUI_MAX_MATERIALS];
extern GUIMesh g_gui_meshes[GUI_MAX_MESHES];
extern GUIElement g_gui_elements[GUI_MAX_ELEMENTS];
extern int g_gui_material_count;
extern int g_gui_mesh_count;
extern int g_gui_element_count;

bool guiBindingsInit(void);
void guiBindingsShutdown(void);

int guiMaterialCreate(int texture_id, int u, int v, int w, int h);
int guiMeshCreateQuad(int x, int y, int w, int h, int material_id, int transform_id);
int guiElementCreate(const char* name, int mesh_id, int material_id, int transform_id);
void guiElementSetTouchBounds(int element_id, int x, int y, int w, int h);
void guiElementSetVisible(int element_id, bool visible);
void guiElementSetZOrder(int element_id, int z_order);

void guiRenderAll(void);
void guiRenderElement(int element_id);

int guiFindElementByName(const char* name);
bool guiCheckTouch(int x, int y, int* out_element_id);

int guiLoadBindingsFromNitroFS(const char* path);

#ifdef __cplusplus
}
#endif

#endif // GUI_BINDINGS_H