#include "gui_topology.h"
#include "nitrofs_loader.h"
#include "p3c5_atlas.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <nds.h>

TopoMesh g_topo_meshes[TOPO_MAX_MESHES];
int g_topo_mesh_count = 0;

bool guiTopologyInit(void) {
    memset(g_topo_meshes, 0, sizeof(g_topo_meshes));
    g_topo_mesh_count = 0;
    return true;
}

void guiTopologyShutdown(void) {
    for (int i = 0; i < g_topo_mesh_count; i++) {
        if (g_topo_meshes[i].vertices) free(g_topo_meshes[i].vertices);
        if (g_topo_meshes[i].indices) free(g_topo_meshes[i].indices);
    }
    g_topo_mesh_count = 0;
}

int topoMeshCreate(int vertex_capacity, int index_capacity, int material_id) {
    if (g_topo_mesh_count >= TOPO_MAX_MESHES) return -1;

    int id = g_topo_mesh_count++;
    TopoMesh* mesh = &g_topo_meshes[id];

    mesh->vertices = (TopoVertex*)malloc(vertex_capacity * sizeof(TopoVertex));
    mesh->indices = (uint16_t*)malloc(index_capacity * sizeof(uint16_t));
    if (!mesh->vertices || !mesh->indices) {
        if (mesh->vertices) free(mesh->vertices);
        if (mesh->indices) free(mesh->indices);
        g_topo_mesh_count--;
        return -1;
    }

    mesh->vertex_count = 0;
    mesh->index_count = 0;
    mesh->material_id = material_id;

    return id;
}

void topoMeshDestroy(int mesh_id) {
    if (mesh_id < 0 || mesh_id >= g_topo_mesh_count) return;
    TopoMesh* mesh = &g_topo_meshes[mesh_id];
    if (mesh->vertices) free(mesh->vertices);
    if (mesh->indices) free(mesh->indices);
    mesh->vertices = NULL;
    mesh->indices = NULL;
    mesh->vertex_count = 0;
    mesh->index_count = 0;
}

int topoAddVertex(int mesh_id, int16_t x, int16_t y, int16_t u, int16_t v, uint16_t color) {
    if (mesh_id < 0 || mesh_id >= g_topo_mesh_count) return -1;
    TopoMesh* mesh = &g_topo_meshes[mesh_id];
    int idx = mesh->vertex_count;
    mesh->vertices[idx] = (TopoVertex){x, y, u, v, color};
    mesh->vertex_count++;
    return idx;
}

void topoAddQuad(int mesh_id, int v0, int v1, int v2, int v3) {
    if (mesh_id < 0 || mesh_id >= g_topo_mesh_count) return;
    TopoMesh* mesh = &g_topo_meshes[mesh_id];
    uint16_t* idx = &mesh->indices[mesh->index_count];
    idx[0] = v0; idx[1] = v1; idx[2] = v2;
    idx[3] = v0; idx[4] = v2; idx[5] = v3;
    mesh->index_count += 6;
}

int topoCreateNineSlice(int texture_id, int w, int h,
                         int left_w, int center_w, int right_w,
                         int top_h, int middle_h, int bottom_h) {
    int mesh_id = topoMeshCreate(36, 54, texture_id);
    if (mesh_id < 0) return -1;

    int x_pos[4] = {0, left_w, left_w + center_w, w};
    int y_pos[4] = {0, top_h, top_h + middle_h, h};

    int u_pos[4] = {0, left_w << 12, (left_w + center_w) << 12, w << 12};
    int v_pos[4] = {0, top_h << 12, (top_h + middle_h) << 12, h << 12};

    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) {
            int v0 = topoAddVertex(mesh_id, x_pos[col], y_pos[row], u_pos[col], v_pos[row], 0xFFFF);
            int v1 = topoAddVertex(mesh_id, x_pos[col+1], y_pos[row], u_pos[col+1], v_pos[row], 0xFFFF);
            int v2 = topoAddVertex(mesh_id, x_pos[col+1], y_pos[row+1], u_pos[col+1], v_pos[row+1], 0xFFFF);
            int v3 = topoAddVertex(mesh_id, x_pos[col], y_pos[row+1], u_pos[col], v_pos[row+1], 0xFFFF);
            topoAddQuad(mesh_id, v0, v1, v2, v3);
        }
    }

    return mesh_id;
}

void topoDrawNineSlice(int mesh_id, int x, int y, int w, int h) {
    if (mesh_id < 0 || mesh_id >= g_topo_mesh_count) return;
    TopoMesh* mesh = &g_topo_meshes[mesh_id];

    if (mesh->vertex_count == 0 || mesh->index_count == 0) return;

    p3c5TextureBind(mesh->material_id);

    glBegin(GL_TRIANGLES);
    for (int i = 0; i < mesh->index_count; i++) {
        TopoVertex* v = &mesh->vertices[mesh->indices[i]];
        int16_t vx = v->x + x;
        int16_t vy = v->y + y;
        int16_t vz = 0;
        glTexCoord2t16(v->u, v->v);
        glVertex3v16(vx, vy, vz);
    }
    glEnd();
}

int topoCreateTextMesh(const char* text, int font_atlas_id, int x, int y,
                        int max_width, uint16_t color) {
    int len = strlen(text);
    int mesh_id = topoMeshCreate(len * 4, len * 6, font_atlas_id);
    if (mesh_id < 0) return -1;

    int cursor_x = 0;
    int cursor_y = 0;
    int char_w = 8;
    int char_h = 16;

    for (int i = 0; i < len; i++) {
        char c = text[i];
        if (c == '\n') {
            cursor_x = 0;
            cursor_y += char_h;
            continue;
        }

        int u = (c % 16) * 8;
        int v = (c / 16) * 16;

        int v0 = topoAddVertex(mesh_id, cursor_x, cursor_y, u << 12, v << 12, color);
        int v1 = topoAddVertex(mesh_id, cursor_x + char_w, cursor_y, (u + 8) << 12, v << 12, color);
        int v2 = topoAddVertex(mesh_id, cursor_x + char_w, cursor_y + char_h, (u + 8) << 12, (v + 16) << 12, color);
        int v3 = topoAddVertex(mesh_id, cursor_x, cursor_y + char_h, u << 12, (v + 16) << 12, color);
        topoAddQuad(mesh_id, v0, v1, v2, v3);

        cursor_x += char_w;
        if (cursor_x >= max_width) {
            cursor_x = 0;
            cursor_y += char_h;
        }
    }

    return mesh_id;
}

void topoUpdateTextMesh(int mesh_id, const char* text) {
    // Rebuild mesh with new text
}

int topoLoadFromNitroFS(const char* path) {
    return 0;
}