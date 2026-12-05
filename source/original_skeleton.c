#include "original_skeleton.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nitrofs_loader.h"
#include "memory_tracker.h"
#define P3SK_HEADER_BYTES 20u
static unsigned get16(const unsigned char *p){return (unsigned)p[0]|((unsigned)p[1]<<8);}
static uint32_t get32(const unsigned char *p){return (uint32_t)get16(p)|((uint32_t)get16(p+2)<<16);}
static uint32_t crc_update(uint32_t crc,const unsigned char *p,unsigned n){
    for(unsigned i=0;i<n;i++){
        crc^=p[i];
        for(unsigned k=0;k<8;k++)
            crc=(crc>>1)^((crc&1u)?0xedb88320u:0u);
    }
    return crc;
}
void p3dOriginalSkeletonClear(P3DOriginalSkeleton *out){
    if(out)memset(out,0,sizeof(*out));
}
const char *p3dOriginalSkeletonName(const P3DOriginalSkeleton *s,unsigned index){
    if(!s||!s->ready||index>=s->node_count)return NULL;
    const unsigned char *node=s->records+index*P3D_SKELETON_NODE_BYTES;
    uint32_t offset=get32(node+52);
    if(offset>=s->string_bytes)return NULL;
    return s->strings+offset;
}
int p3dOriginalSkeletonParent(const P3DOriginalSkeleton *s,unsigned index){
    if(!s||!s->ready||index>=s->node_count)return -2;
    unsigned parent=get16(s->records+index*P3D_SKELETON_NODE_BYTES+48);
    return parent==65535u?-1:(int)parent;
}
const unsigned char *p3dOriginalSkeletonMatrixBytes(const P3DOriginalSkeleton *s,unsigned index){
    if(!s||!s->ready||index>=s->node_count)return NULL;
    return s->records+index*P3D_SKELETON_NODE_BYTES;
}
static int read_skeleton_file(const char *path, unsigned char *buf, size_t buf_size, size_t *out_size) {
    if (!path || !buf || !out_size) return 0;
    *out_size = 0;

    P3DNitrofsFile handle;
    if (!p3dNitrofsOpen(&handle, path, NULL, P3D_NITROFS_MODE_AUTO)) {
        return 0;
    }

    long file_size = p3dNitrofsSize(&handle);
    if (file_size <= 0 || (size_t)file_size > buf_size) {
        p3dNitrofsClose(&handle);
        return 0;
    }

    int result = p3dNitrofsReadAll(&handle, buf, file_size);
    p3dNitrofsClose(&handle);

    if (result != file_size) return 0;
    *out_size = result;
    return 1;
}
int p3dOriginalSkeletonLoad(P3DOriginalSkeleton *out,const char *path,unsigned expected_model_id){
    unsigned model,n,roots,string_len,table_len,seen_roots=0;
    uint32_t expected_crc,crc=0xffffffffu;
    if(!out)return 0;
    p3dOriginalSkeletonClear(out);
    if(!path||expected_model_id>=738u)return 0;

    size_t total_buf_size = sizeof(out->records) + sizeof(out->strings);
    unsigned char *buf = (unsigned char *)p3dMalloc(total_buf_size + P3SK_HEADER_BYTES);
    if (!buf) return 0;

    size_t read_size;
    if (!read_skeleton_file(path, buf, total_buf_size + P3SK_HEADER_BYTES, &read_size)) {
        p3dFree(buf);
        return 0;
    }

    if (read_size < P3SK_HEADER_BYTES ||
        memcmp(buf, "P3SK", 4) != 0 || get16(buf+4) != 1 ||
        get16(buf+6) != expected_model_id) {
        p3dFree(buf);
        return 0;
    }
    model = get16(buf+6);
    n = get16(buf+8);
    roots = get16(buf+10);
    string_len = get32(buf+12);
    expected_crc = get32(buf+16);
    if (n < 1 || n > P3D_SKELETON_MAX_NODES || roots < 1 || roots > n ||
        string_len < 1 || string_len > P3D_SKELETON_MAX_STRING_BYTES) {
        p3dFree(buf);
        return 0;
    }
    table_len = n * P3D_SKELETON_NODE_BYTES;
    if (read_size != P3SK_HEADER_BYTES + table_len + string_len) {
        p3dFree(buf);
        return 0;
    }

    memcpy(out->records, buf + P3SK_HEADER_BYTES, table_len);
    memcpy(out->strings, buf + P3SK_HEADER_BYTES + table_len, string_len);
    p3dFree(buf);

    crc = crc_update(crc, out->records, table_len);
    crc = crc_update(crc, (const unsigned char *)out->strings, string_len);
    if ((crc ^ 0xffffffffu) != expected_crc) {
        p3dOriginalSkeletonClear(out);
        return 0;
    }
    for (unsigned i = 0; i < n; i++) {
        const unsigned char *node = out->records + i * P3D_SKELETON_NODE_BYTES;
        unsigned parent = get16(node + 48);
        unsigned kind = get16(node + 50);
        uint32_t offset = get32(node + 52);
        if (kind != 1 || (parent != 65535u && parent >= i) || offset >= string_len) {
            p3dOriginalSkeletonClear(out);
            return 0;
        }
        if (parent == 65535u) seen_roots++;
        for (unsigned j = 0; j < 12; j++) {
            uint32_t bits = get32(node + j * 4);
            /* Reject NaN and infinity by IEEE float32 exponent bits,
             * without introducing a DS floating-point runtime dependency. */
            if ((bits & 0x7f800000u) == 0x7f800000u) {
                p3dOriginalSkeletonClear(out);
                return 0;
            }
        }
        unsigned pos = offset;
        if (out->strings[pos] == 0) {
            p3dOriginalSkeletonClear(out);
            return 0;
        }
        while (pos < string_len && out->strings[pos]) {
            unsigned char c = (unsigned char)out->strings[pos];
            if (c < 32 || c > 126 || pos - offset >= 96) {
                p3dOriginalSkeletonClear(out);
                return 0;
            }
            pos++;
        }
        if (pos == string_len) {
            p3dOriginalSkeletonClear(out);
            return 0;
        }
        /* Original C5 string suffix interning is allowed, but duplicate
         * names in one verified hierarchy remain invalid/ambiguous. */
        for (unsigned j = 0; j < i; j++) {
            unsigned old = get32(out->records + j * P3D_SKELETON_NODE_BYTES + 52);
            if (strcmp(out->strings + old, out->strings + offset) == 0) {
                p3dOriginalSkeletonClear(out);
                return 0;
            }
        }
    }
    if (seen_roots != roots) {
        p3dOriginalSkeletonClear(out);
        return 0;
    }
    out->model_id = (uint16_t)model;
    out->node_count = (uint16_t)n;
    out->root_count = (uint16_t)roots;
    out->string_bytes = string_len;
    out->ready = 1;
    return 1;
}
/* C150: exact original node name attachment for source-verified tracks.
 * The loader already rejects duplicate names and invalid parent indices. */
int p3dOriginalSkeletonFindNode(const P3DOriginalSkeleton *s,const char *name){
    unsigned length=0;
    if(!s||!s->ready||!name||!name[0])return -1;
    /* Source node names are bounded to 96 bytes in P3SK. Never match an
     * arbitrary long or truncated caller string. */
    while(length<=96u && name[length])length++;
    if(length==0||length>96u)return -1;
    for(unsigned i=0;i<s->node_count;i++){
        const char *source=p3dOriginalSkeletonName(s,i);
        if(source && strcmp(source,name)==0)return (int)i;
    }
    return -1;
}
int p3dOriginalSkeletonIsAncestor(const P3DOriginalSkeleton *s,
                                  unsigned ancestor,unsigned descendant){
    if(!s||!s->ready||ancestor>=s->node_count||
       descendant>=s->node_count||ancestor==descendant)return 0;
    /* Even if memory is modified after loading, this bounded walk cannot
     * cycle indefinitely or read outside the source-validated node table. */
    unsigned current=descendant;
    for(unsigned depth=0;depth<s->node_count;depth++){
        int parent=p3dOriginalSkeletonParent(s,current);
        if(parent<0||(unsigned)parent>=current)return 0;
        if((unsigned)parent==ancestor)return 1;
        current=(unsigned)parent;
    }
    return 0;
}

/* Read a 3x4 column-major float matrix from node record (48 bytes at offset 0). */
static void read_node_matrix(const P3DOriginalSkeleton *s, unsigned node, float out[12]) {
    const unsigned char *rec = s->records + node * P3D_SKELETON_NODE_BYTES;
    const float *src = (const float *)rec;
    for (int i = 0; i < 12; i++) out[i] = src[i];
}

/* Multiply two 3x4 column-major affine matrices: out = a * b.
 * a and b are [R|t] where R is 3x3 (col-major), t is translation at indices 3,7,11. */
static void mat_mul_3x4(const float a[12], const float b[12], float out[12]) {
    /* Rotation/scale part: C_R = A_R * B_R */
    for (int col = 0; col < 3; col++) {
        for (int row = 0; row < 3; row++) {
            float sum = 0.0f;
            for (int k = 0; k < 3; k++) {
                sum += a[k * 4 + row] * b[col * 4 + k];
            }
            out[col * 4 + row] = sum;
        }
    }
    /* Translation part: C_t = A_R * B_t + A_t */
    out[3] = a[0] * b[3] + a[4] * b[7] + a[8] * b[11] + a[3];
    out[7] = a[1] * b[3] + a[5] * b[7] + a[9] * b[11] + a[7];
    out[11] = a[2] * b[3] + a[6] * b[7] + a[10] * b[11] + a[11];
}

int p3dOriginalSkeletonComputeWorldMatrices(const P3DOriginalSkeleton *rig,
                                            float world_mats[][12]) {
    if (!rig || !rig->ready || !world_mats || rig->node_count == 0 ||
        rig->node_count > P3D_SKELETON_MAX_NODES)
        return 0;

    unsigned n = rig->node_count;
    char visited[P3D_SKELETON_MAX_NODES] = {0};
    char computing[P3D_SKELETON_MAX_NODES] = {0};

    float local[12];

    for (unsigned i = 0; i < n; i++) {
        if (visited[i]) continue;

        /* Iterative DFS with cycle detection */
        unsigned stack[P3D_SKELETON_MAX_NODES];
        unsigned stack_top = 0;
        unsigned curr = i;

        while (1) {
            if (curr >= n) return 0;
            if (computing[curr]) return 0; /* cycle detected */
            if (visited[curr]) break;

            computing[curr] = 1;
            stack[stack_top++] = curr;

            int parent = p3dOriginalSkeletonParent(rig, curr);
            if (parent < 0) {
                /* Root node: world = local */
                read_node_matrix(rig, curr, world_mats[curr]);
                visited[curr] = 1;
                computing[curr] = 0;
                stack_top--;
                break;
            }

            if (visited[(unsigned)parent]) {
                /* Parent already computed, compute this node */
                read_node_matrix(rig, curr, local);
                mat_mul_3x4(world_mats[(unsigned)parent], local, world_mats[curr]);
                visited[curr] = 1;
                computing[curr] = 0;
                stack_top--;
                break;
            }

            /* Need to compute parent first */
            curr = (unsigned)parent;

            /* If stack would overflow, hierarchy too deep */
            if (stack_top >= n) return 0;
        }

        /* Unwind stack, computing each node */
        while (stack_top > 0) {
            unsigned node = stack[--stack_top];
            if (visited[node]) continue;
            int parent = p3dOriginalSkeletonParent(rig, node);
            if (parent < 0) {
                read_node_matrix(rig, node, world_mats[node]);
            } else {
                read_node_matrix(rig, node, local);
                mat_mul_3x4(world_mats[(unsigned)parent], local, world_mats[node]);
            }
            visited[node] = 1;
            computing[node] = 0;
        }
    }

    return 1;
}