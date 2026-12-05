#ifndef P3D_ORIGINAL_SKELETON_H
#define P3D_ORIGINAL_SKELETON_H
#include <stdint.h>
/* C149: source-preserving native loader for private original P3SK v1 rigs.
 * These records carry original 3x4 float matrix bytes and parent/name refs.
 * NO skin weights or original action clips are inferred by this loader. */
#define P3D_SKELETON_MAX_NODES 160u
#define P3D_SKELETON_NODE_BYTES 56u
#define P3D_SKELETON_MAX_STRING_BYTES 4096u
typedef struct {
    uint16_t model_id;
    uint16_t node_count;
    uint16_t root_count;
    int ready;
    unsigned char records[P3D_SKELETON_MAX_NODES*P3D_SKELETON_NODE_BYTES];
    char strings[P3D_SKELETON_MAX_STRING_BYTES];
    unsigned string_bytes;
} P3DOriginalSkeleton;
/* Clear rig when switching models or when the optional private file is absent. */
void p3dOriginalSkeletonClear(P3DOriginalSkeleton *out);
/* Fail-closed: output must be zero/invalid after every rejected input. */
int p3dOriginalSkeletonLoad(P3DOriginalSkeleton *out,const char *path,unsigned expected_model_id);
const char *p3dOriginalSkeletonName(const P3DOriginalSkeleton *out,unsigned node_index);
int p3dOriginalSkeletonParent(const P3DOriginalSkeleton *out,unsigned node_index);
/* Returns a pointer to the exact 48 little-endian bytes of the original
 * node matrix; the consumer must explicitly handle float/matrix convention. */
const unsigned char *p3dOriginalSkeletonMatrixBytes(const P3DOriginalSkeleton *out,unsigned node_index);
/* Source node labels are unique within a CRC-verified P3SK hierarchy.
 * Return exact node index, or -1 for a missing/invalid name or rig.
 * No heuristic suffix, prefix or case-insensitive matches. */
int p3dOriginalSkeletonFindNode(const P3DOriginalSkeleton *out,const char *source_name);
/* Strict original-source ancestry: 1 if parent chain of descendant contains
 * ancestor, 0 otherwise. A node is not its own strict ancestor. */
int p3dOriginalSkeletonIsAncestor(const P3DOriginalSkeleton *out,unsigned ancestor,unsigned descendant);

/* Compute world-space bone matrices from local bind-pose matrices and parent hierarchy.
 * Input: validated P3DOriginalSkeleton (ready=1, CRC-verified).
 * Output: world_mats[node_count][12] receives 3x4 column-major float matrices.
 * Returns 1 on success, 0 on invalid input or hierarchy cycle.
 * The caller must provide storage for at least node_count matrices.
 * Each matrix is 12 float32: [R|t] where R is 3x3 rotation/scale, t is translation. */
int p3dOriginalSkeletonComputeWorldMatrices(const P3DOriginalSkeleton *rig,
                                            float world_mats[][12]);
#endif
