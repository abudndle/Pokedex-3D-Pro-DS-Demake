#ifndef GUI_TOPOLOGY_H
#define GUI_TOPOLOGY_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TOPO_MAX_VERTICES 1024
#define TOPO_MAX_INDICES 2048
#define TOPO_MAX_MESHES 64
#define TOPO_NINE_SLICE_COUNT 9

typedef struct {
    int16_t x, y;
    int16_t u, v;
    uint16_t color;
} TopoVertex;

typedef struct {
    TopoVertex* vertices;
    uint16_t* indices;
    int vertex_count;
    int index_count;
    int material_id;
} TopoMesh;

typedef struct {
    int texture_id;
    int slices[TOPO_NINE_SLICE_COUNT][4];
    int slice_w[3];
    int slice_h[3];
} NineSliceAtlas;

extern TopoMesh g_topo_meshes[TOPO_MAX_MESHES];
extern int g_topo_mesh_count;

bool guiTopologyInit(void);
void guiTopologyShutdown(void);

int topoMeshCreate(int vertex_capacity, int index_capacity, int material_id);
void topoMeshDestroy(int mesh_id);

int topoAddVertex(int mesh_id, int16_t x, int16_t y, int16_t u, int16_t v, uint16_t color);
void topoAddQuad(int mesh_id, int v0, int v1, int v2, int v3);

int topoCreateNineSlice(int texture_id, int w, int h,
                         int left_w, int center_w, int right_w,
                         int top_h, int middle_h, int bottom_h);
void topoDrawNineSlice(int mesh_id, int x, int y, int w, int h);

int topoCreateTextMesh(const char* text, int font_atlas_id, int x, int y,
                        int max_width, uint16_t color);
void topoUpdateTextMesh(int mesh_id, const char* text);

int topoLoadFromNitroFS(const char* path);

#ifdef __cplusplus
}
#endif

#endif // GUI_TOPOLOGY_H