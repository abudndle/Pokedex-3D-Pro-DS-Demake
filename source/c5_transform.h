#ifndef C5_TRANSFORM_H
#define C5_TRANSFORM_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define C5_MAX_NODES 128
#define C5_MAX_TRANSFORMS 256

typedef struct {
    int16_t m[3][4];
} C5Transform;

typedef struct {
    char name[32];
    int parent_id;
    C5Transform local_transform;
    C5Transform world_transform;
    bool dirty;
} C5Node;

extern C5Node g_c5_nodes[C5_MAX_NODES];
extern int g_c5_node_count;

bool c5TransformInit(void);
void c5TransformShutdown(void);

int c5NodeCreate(const char* name, int parent_id);
void c5NodeSetLocalTransform(int node_id, const C5Transform* transform);
void c5NodeUpdateWorldTransform(int node_id);
void c5NodeUpdateAll(void);

const C5Transform* c5NodeGetWorldTransform(int node_id);

void c5TransformMul(const C5Transform* a, const C5Transform* b, C5Transform* out);
void c5TransformVec2(const C5Transform* t, int16_t x, int16_t y, int16_t* out_x, int16_t* out_y);

int c5LoadTransformsFromNitroFS(const char* path);

#ifdef __cplusplus
}
#endif

#endif // C5_TRANSFORM_H