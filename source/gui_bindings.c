#include "gui_bindings.h"
#include "nitrofs_loader.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

GUIMaterial g_gui_materials[GUI_MAX_MATERIALS];
GUIMesh g_gui_meshes[GUI_MAX_MESHES];
GUIElement g_gui_elements[GUI_MAX_ELEMENTS];
int g_gui_material_count = 0;
int g_gui_mesh_count = 0;
int g_gui_element_count = 0;

bool guiBindingsInit(void) {
    memset(g_gui_materials, 0, sizeof(g_gui_materials));
    memset(g_gui_meshes, 0, sizeof(g_gui_meshes));
    memset(g_gui_elements, 0, sizeof(g_gui_elements));
    g_gui_material_count = 0;
    g_gui_mesh_count = 0;
    g_gui_element_count = 0;
    return true;
}

void guiBindingsShutdown(void) {
    g_gui_material_count = 0;
    g_gui_mesh_count = 0;
    g_gui_element_count = 0;
}

int guiMaterialCreate(int texture_id, int u, int v, int w, int h) {
    if (g_gui_material_count >= GUI_MAX_MATERIALS) return -1;

    int id = g_gui_material_count++;
    GUIMaterial* mat = &g_gui_materials[id];
    mat->texture_id = texture_id;
    mat->u = u;
    mat->v = v;
    mat->width = w;
    mat->height = h;
    mat->blend_mode = GUI_BLEND_ALPHA;
    mat->color = 0xFFFF;
    mat->alpha_test = false;
    mat->alpha_ref = 0;
    return id;
}

int guiMeshCreateQuad(int x, int y, int w, int h, int material_id, int transform_id) {
    if (g_gui_mesh_count >= GUI_MAX_MESHES) return -1;

    int id = g_gui_mesh_count++;
    GUIMesh* mesh = &g_gui_meshes[id];

    mesh->vertices[0] = (GUIVertex){x, y, 0, 0, 0xFFFF};
    mesh->vertices[1] = (GUIVertex){x + w, y, 1 << 12, 0, 0xFFFF};
    mesh->vertices[2] = (GUIVertex){x + w, y + h, 1 << 12, 1 << 12, 0xFFFF};
    mesh->vertices[3] = (GUIVertex){x, y + h, 0, 1 << 12, 0xFFFF};

    mesh->indices[0] = 0; mesh->indices[1] = 1; mesh->indices[2] = 2;
    mesh->indices[3] = 0; mesh->indices[4] = 2; mesh->indices[5] = 3;

    mesh->material_id = material_id;
    mesh->transform_id = transform_id;
    mesh->visible = true;

    return id;
}

int guiElementCreate(const char* name, int mesh_id, int material_id, int transform_id) {
    if (g_gui_element_count >= GUI_MAX_ELEMENTS) return -1;

    int id = g_gui_element_count++;
    GUIElement* elem = &g_gui_elements[id];

    strncpy(elem->name, name, 31);
    elem->name[31] = '\0';
    elem->mesh_id = mesh_id;
    elem->material_id = material_id;
    elem->transform_id = transform_id;
    elem->parent_id = -1;
    elem->z_order = 0;
    elem->visible = true;
    elem->touch_x = 0;
    elem->touch_y = 0;
    elem->touch_w = 0;
    elem->touch_h = 0;
    elem->touch_enabled = false;

    return id;
}

void guiElementSetTouchBounds(int element_id, int x, int y, int w, int h) {
    if (element_id < 0 || element_id >= g_gui_element_count) return;
    GUIElement* elem = &g_gui_elements[element_id];
    elem->touch_x = x;
    elem->touch_y = y;
    elem->touch_w = w;
    elem->touch_h = h;
    elem->touch_enabled = (w > 0 && h > 0);
}

void guiElementSetVisible(int element_id, bool visible) {
    if (element_id < 0 || element_id >= g_gui_element_count) return;
    g_gui_elements[element_id].visible = visible;
}

void guiElementSetZOrder(int element_id, int z_order) {
    if (element_id < 0 || element_id >= g_gui_element_count) return;
    g_gui_elements[element_id].z_order = z_order;
}

static int compareZOrder(const void* a, const void* b) {
    const GUIElement* ea = (const GUIElement*)a;
    const GUIElement* eb = (const GUIElement*)b;
    return ea->z_order - eb->z_order;
}

void guiRenderAll(void) {
    int indices[GUI_MAX_ELEMENTS];
    for (int i = 0; i < g_gui_element_count; i++) indices[i] = i;
    qsort(indices, g_gui_element_count, sizeof(int), compareZOrder);

    for (int i = 0; i < g_gui_element_count; i++) {
        guiRenderElement(indices[i]);
    }
}

void guiRenderElement(int element_id) {
    if (element_id < 0 || element_id >= g_gui_element_count) return;

    GUIElement* elem = &g_gui_elements[element_id];
    if (!elem->visible) return;

    GUIMesh* mesh = &g_gui_meshes[elem->mesh_id];
    if (!mesh->visible) return;

    GUIMaterial* mat = &g_gui_materials[elem->material_id];

    p3c5TextureBind(mat->texture_id);

    const C5Transform* transform = NULL;
    if (elem->transform_id >= 0) {
        transform = c5NodeGetWorldTransform(elem->transform_id);
    }

    glBegin(GL_TRIANGLES);
    for (int i = 0; i < 6; i++) {
        GUIVertex* v = &mesh->vertices[mesh->indices[i]];
        int16_t vx = v->x, vy = v->y;
        if (transform) {
            c5TransformVec2(transform, v->x, v->y, &vx, &vy);
        }
        int16_t vz = 0;
        glTexCoord2t16(v->u, v->v);
        glColor3b((mat->color >> 11) & 0x1F, (mat->color >> 6) & 0x1F, (mat->color >> 1) & 0x1F);
        glVertex3v16(vx, vy, vz);
    }
    glEnd();
}

int guiFindElementByName(const char* name) {
    for (int i = 0; i < g_gui_element_count; i++) {
        if (strcmp(g_gui_elements[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

bool guiCheckTouch(int x, int y, int* out_element_id) {
    for (int i = g_gui_element_count - 1; i >= 0; i--) {
        GUIElement* elem = &g_gui_elements[i];
        if (!elem->visible || !elem->touch_enabled) continue;

        if (x >= elem->touch_x && x < elem->touch_x + elem->touch_w &&
            y >= elem->touch_y && y < elem->touch_y + elem->touch_h) {
            if (out_element_id) *out_element_id = i;
            return true;
        }
    }
    return false;
}

int guiLoadBindingsFromNitroFS(const char* path) {
    P3DNitrofsFile handle;
    if (!p3dNitrofsOpen(&handle, path, NULL, P3D_NITROFS_MODE_AUTO)) {
        return -1;
    }

    long file_size = p3dNitrofsSize(&handle);
    if (file_size < 12) {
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

    uint32_t* header = (uint32_t*)data;
    if (header[0] != 0x444E4942) {
        free(data);
        return -1;
    }

    free(data);
    return 0;
}