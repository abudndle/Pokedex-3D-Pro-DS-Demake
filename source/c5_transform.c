#include "c5_transform.h"
#include "nitrofs_loader.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

C5Node g_c5_nodes[C5_MAX_NODES];
int g_c5_node_count = 0;

bool c5TransformInit(void) {
    memset(g_c5_nodes, 0, sizeof(g_c5_nodes));
    g_c5_node_count = 0;

    int root_id = c5NodeCreate("root", -1);
    C5Transform identity = {0};
    identity.m[0][0] = 4096;
    identity.m[1][1] = 4096;
    identity.m[2][2] = 4096;
    c5NodeSetLocalTransform(root_id, &identity);

    return true;
}

void c5TransformShutdown(void) {
    g_c5_node_count = 0;
}

int c5NodeCreate(const char* name, int parent_id) {
    if (g_c5_node_count >= C5_MAX_NODES) return -1;

    int id = g_c5_node_count++;
    C5Node* node = &g_c5_nodes[id];

    strncpy(node->name, name, 31);
    node->name[31] = '\0';
    node->parent_id = parent_id;
    memset(&node->local_transform, 0, sizeof(C5Transform));
    memset(&node->world_transform, 0, sizeof(C5Transform));
    node->dirty = true;

    return id;
}

void c5NodeSetLocalTransform(int node_id, const C5Transform* transform) {
    if (node_id < 0 || node_id >= g_c5_node_count) return;

    g_c5_nodes[node_id].local_transform = *transform;
    g_c5_nodes[node_id].dirty = true;

    for (int i = 0; i < g_c5_node_count; i++) {
        if (g_c5_nodes[i].parent_id == node_id) {
            g_c5_nodes[i].dirty = true;
        }
    }
}

void c5TransformMul(const C5Transform* a, const C5Transform* b, C5Transform* out) {
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 4; col++) {
            int32_t sum = 0;
            for (int k = 0; k < 3; k++) {
                sum += (int32_t)a->m[row][k] * b->m[k][col];
            }
            if (col == 3) {
                sum += (int32_t)a->m[row][3] * 4096;
            }
            out->m[row][col] = (int16_t)(sum >> 12);
        }
    }
}

void c5NodeUpdateWorldTransform(int node_id) {
    if (node_id < 0 || node_id >= g_c5_node_count) return;

    C5Node* node = &g_c5_nodes[node_id];
    if (!node->dirty) return;

    if (node->parent_id >= 0) {
        c5NodeUpdateWorldTransform(node->parent_id);
        c5TransformMul(&g_c5_nodes[node->parent_id].world_transform,
                       &node->local_transform, &node->world_transform);
    } else {
        node->world_transform = node->local_transform;
    }

    node->dirty = false;
}

void c5NodeUpdateAll(void) {
    for (int i = 0; i < g_c5_node_count; i++) {
        if (g_c5_nodes[i].dirty) {
            c5NodeUpdateWorldTransform(i);
        }
    }
}

const C5Transform* c5NodeGetWorldTransform(int node_id) {
    if (node_id < 0 || node_id >= g_c5_node_count) return NULL;
    c5NodeUpdateWorldTransform(node_id);
    return &g_c5_nodes[node_id].world_transform;
}

void c5TransformVec2(const C5Transform* t, int16_t x, int16_t y, int16_t* out_x, int16_t* out_y) {
    int32_t tx = ((int32_t)t->m[0][0] * x + (int32_t)t->m[0][1] * y) >> 12;
    int32_t ty = ((int32_t)t->m[1][0] * x + (int32_t)t->m[1][1] * y) >> 12;
    tx += t->m[0][3];
    ty += t->m[1][3];
    *out_x = (int16_t)tx;
    *out_y = (int16_t)ty;
}

int c5LoadTransformsFromNitroFS(const char* path) {
    P3DNitrofsFile handle;
    if (!p3dNitrofsOpen(&handle, path, NULL, P3D_NITROFS_MODE_AUTO)) {
        return -1;
    }

    long file_size = p3dNitrofsSize(&handle);
    if (file_size < 8) {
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
    uint32_t magic = header[0];
    uint32_t count = header[1];

    if (magic != 0x54354350) {
        free(data);
        return -1;
    }

    C5Transform* transforms = (C5Transform*)(header + 2);
    int loaded = 0;

    for (uint32_t i = 0; i < count && loaded < C5_MAX_NODES; i++) {
        int parent = (int16_t)transforms[i].m[2][3];
        int id = c5NodeCreate("node", parent);
        if (id >= 0) {
            c5NodeSetLocalTransform(id, &transforms[i]);
            loaded++;
        }
    }

    free(data);
    return loaded;
}