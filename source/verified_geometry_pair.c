#include "verified_geometry_pair.h"
#include "verified_primitive_stream.h"
#include <stdio.h>
#include <string.h>
#include "nitrofs_loader.h"

static int read_bounded_nitrofs(const char *path, uint8_t *data, size_t cap, size_t *size) {
    if (!path || !data || !size) return 0;
    *size = 0;

    P3DNitrofsFile handle;
    if (!p3dNitrofsOpen(&handle, path, NULL, P3D_NITROFS_MODE_AUTO)) {
        return 0;
    }

    long file_size = p3dNitrofsSize(&handle);
    if (file_size <= 0 || (size_t)file_size > cap) {
        p3dNitrofsClose(&handle);
        return 0;
    }

    int result = p3dNitrofsReadAll(&handle, data, file_size);
    p3dNitrofsClose(&handle);

    if (result != file_size) return 0;
    *size = result;
    return 1;
}

static int accept(void *context, uint16_t mesh, const int16_t *a,
                  const int16_t *b, const int16_t *c) {
    (void)context; (void)mesh; (void)a; (void)b; (void)c;
    return 1;
}

void p3dVerifiedGeometryPairClear(P3DVerifiedGeometryPair *pair) {
    if (pair) memset(pair, 0, sizeof(*pair));
}

int p3dVerifiedGeometryPairLoad(P3DVerifiedGeometryPair *pair,
    const char *vertex_path, const char *index_path, uint16_t model) {
    size_t vx_size = 0, ix_size = 0, mesh_count = 0;
    P3DVerifiedIndexInfo info;
    uint32_t emitted = 0;
    if (!pair) return 0;
    p3dVerifiedGeometryPairClear(pair);
    if (!read_bounded_nitrofs(vertex_path, pair->vx, sizeof(pair->vx), &vx_size) ||
       !read_bounded_nitrofs(index_path, pair->ix, sizeof(pair->ix), &ix_size) ||
       !p3dVerifiedVerticesDecode(pair->vx, vx_size, model, pair->meshes,
           P3D_VERTEX_MAX_MESHES, pair->xyz, P3D_VERTEX_MAX_VERTICES * 3u,
           &mesh_count) ||
       !p3dVerifiedIndexInspect(pair->ix, ix_size, model, &info) ||
       info.triangles > P3D_GEOMETRY_MAX_TRIANGLES ||
       !p3dVerifiedPrimitiveBridge(pair->ix, ix_size, model, pair->meshes,
                                   mesh_count, accept, NULL, &emitted) ||
       emitted != info.triangles) {
        p3dVerifiedGeometryPairClear(pair);
        return 0;
    }
    pair->mesh_count = mesh_count;
    pair->vx_size = vx_size;
    pair->ix_size = ix_size;
    pair->triangles = emitted;
    pair->model = model;
    pair->ready = 1;
    return 1;
}