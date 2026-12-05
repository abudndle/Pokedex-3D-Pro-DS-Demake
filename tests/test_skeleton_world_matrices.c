/* Host test for skeleton world matrix computation.
 * Verifies that p3dOriginalSkeletonComputeWorldMatrices correctly computes
 * world-space bone matrices from local bind-pose matrices and parent hierarchy.
 * No private assets required - constructs a synthetic skeleton in memory. */
#include "original_skeleton.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

/* Helper: set a 3x4 float matrix (column-major: m[col][row]) in node record.
 * P3SK stores 12 float32 = 3x4 matrix at offset 0 of each 56-byte record. */
static void set_node_matrix(P3DOriginalSkeleton *s, unsigned node, const float m[12]) {
    unsigned char *rec = s->records + node * P3D_SKELETON_NODE_BYTES;
    memcpy(rec, m, 48);
}

/* Helper: set parent index (uint16 at offset 48, 65535 = root) */
static void set_node_parent(P3DOriginalSkeleton *s, unsigned node, int parent) {
    unsigned char *rec = s->records + node * P3D_SKELETON_NODE_BYTES + 48;
    uint16_t p = (parent < 0) ? 65535u : (uint16_t)parent;
    rec[0] = p & 0xFF;
    rec[1] = (p >> 8) & 0xFF;
}

/* Helper: set node name (string stored in string table) */
static void set_node_name(P3DOriginalSkeleton *s, unsigned node, const char *name, unsigned *str_off) {
    unsigned char *rec = s->records + node * P3D_SKELETON_NODE_BYTES + 52;
    rec[0] = *str_off & 0xFF;
    rec[1] = (*str_off >> 8) & 0xFF;
    rec[2] = (*str_off >> 16) & 0xFF;
    rec[3] = (*str_off >> 24) & 0xFF;
    strcpy(s->strings + *str_off, name);
    *str_off += (unsigned)strlen(name) + 1;
}

/* Identity 3x4 matrix (column-major: 3 cols x 4 rows = 12 floats) */
static const float IDENTITY[12] = {
    1,0,0,0,  0,1,0,0,  0,0,1,0
};

/* Translation matrix: translate by (tx, ty, tz) */
static void make_translation(float out[12], float tx, float ty, float tz) {
    memcpy(out, IDENTITY, sizeof(IDENTITY));
    out[3] = tx;   /* col 0, row 3 */
    out[7] = ty;   /* col 1, row 3 */
    out[11] = tz;  /* col 2, row 3 */
}

/* Scale matrix */
static void make_scale(float out[12], float sx, float sy, float sz) {
    memcpy(out, IDENTITY, sizeof(IDENTITY));
    out[0] = sx;
    out[5] = sy;
    out[10] = sz;
}

/* Compare two matrices with epsilon */
static int mat_eq(const float a[12], const float b[12], float eps) {
    for (int i = 0; i < 12; i++) {
        if (fabsf(a[i] - b[i]) > eps) return 0;
    }
    return 1;
}

int main(void) {
    P3DOriginalSkeleton skel = {0};
    float world_mats[P3D_SKELETON_MAX_NODES][12];
    unsigned str_off = 0;

    /* Build a simple hierarchy:
     * 0: root (identity)
     * 1: child of 0 (translate +1 on X)
     * 2: child of 1 (translate +2 on Y)
     * 3: child of 0 (scale 2x on Z) */
    skel.model_id = 999;
    skel.node_count = 4;
    skel.root_count = 1;
    skel.ready = 1;
    skel.string_bytes = 0;

    set_node_matrix(&skel, 0, IDENTITY);
    set_node_parent(&skel, 0, -1);
    set_node_name(&skel, 0, "root", &str_off);

    float m1[12]; make_translation(m1, 1.0f, 0.0f, 0.0f);
    set_node_matrix(&skel, 1, m1);
    set_node_parent(&skel, 1, 0);
    set_node_name(&skel, 1, "child1", &str_off);

    float m2[12]; make_translation(m2, 0.0f, 2.0f, 0.0f);
    set_node_matrix(&skel, 2, m2);
    set_node_parent(&skel, 2, 1);
    set_node_name(&skel, 2, "child2", &str_off);

    float m3[12]; make_scale(m3, 1.0f, 1.0f, 2.0f);
    set_node_matrix(&skel, 3, m3);
    set_node_parent(&skel, 3, 0);
    set_node_name(&skel, 3, "child3", &str_off);

    skel.string_bytes = str_off;

    /* This call should fail initially (function not implemented) */
    int ok = p3dOriginalSkeletonComputeWorldMatrices(&skel, world_mats);
    assert(ok == 1);

    /* Verify world matrices */
    /* Root: world = local = identity */
    assert(mat_eq(world_mats[0], IDENTITY, 1e-5));

    /* Child1: world = root_world * local = identity * translate(1,0,0) = translate(1,0,0) */
    float expected1[12]; make_translation(expected1, 1.0f, 0.0f, 0.0f);
    assert(mat_eq(world_mats[1], expected1, 1e-5));

    /* Child2: world = child1_world * local = translate(1,0,0) * translate(0,2,0) = translate(1,2,0) */
    float expected2[12]; make_translation(expected2, 1.0f, 2.0f, 0.0f);
    assert(mat_eq(world_mats[2], expected2, 1e-5));

    /* Child3: world = root_world * local = identity * scale(1,1,2) = scale(1,1,2) */
    float expected3[12]; make_scale(expected3, 1.0f, 1.0f, 2.0f);
    assert(mat_eq(world_mats[3], expected3, 1e-5));

    /* Test invalid inputs */
    assert(p3dOriginalSkeletonComputeWorldMatrices(NULL, world_mats) == 0);
    assert(p3dOriginalSkeletonComputeWorldMatrices(&skel, NULL) == 0);

    P3DOriginalSkeleton not_ready = {0};
    not_ready.ready = 0;
    assert(p3dOriginalSkeletonComputeWorldMatrices(&not_ready, world_mats) == 0);

    /* Test with cycle detection (should not infinite loop) */
    P3DOriginalSkeleton cycle = {0};
    cycle.model_id = 1;
    cycle.node_count = 2;
    cycle.root_count = 0; /* invalid - no root */
    cycle.ready = 1;
    set_node_matrix(&cycle, 0, IDENTITY);
    set_node_parent(&cycle, 0, 1); /* 0's parent is 1 */
    set_node_matrix(&cycle, 1, IDENTITY);
    set_node_parent(&cycle, 1, 0); /* 1's parent is 0 -> cycle */
    assert(p3dOriginalSkeletonComputeWorldMatrices(&cycle, world_mats) == 0);

    puts("Skeleton world matrix computation: PASS");
    return 0;
}
