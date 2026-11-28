#include "model_materials.h"
#include <stdio.h>
#include <string.h>
#include "nitrofs_loader.h"
static unsigned rd16(const unsigned char *p){return (unsigned)p[0]|((unsigned)p[1]<<8);}
static int read_material_map_file(const char *path, unsigned char *buf, size_t buf_size, size_t *out_size) {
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
int p3dMaterialMapLoad(P3DMaterialMap *map,const char *path,unsigned model_triangles){
    unsigned char b[8 * P3D_MATERIAL_MAX];
    P3DMaterialMap tmp={0};
    if(!map)return 0;
    map->ready=0;
    if(!path||model_triangles==0||model_triangles>600)return 0;

    size_t read_size;
    if (!read_material_map_file(path, b, sizeof(b), &read_size)) {
        return 0;
    }

    if (read_size < 8 || memcmp(b, "P3MT", 4) != 0 || rd16(b+4) != 1 ||
        rd16(b+6) == 0 || rd16(b+6) > P3D_MATERIAL_MAX) {
        return 0;
    }
    tmp.count = rd16(b+6);
    unsigned cursor = 0;
    for (unsigned i = 0; i < tmp.count; i++) {
        size_t offset = 8 + i * 8;
        if (offset + 8 > read_size) return 0;
        P3DMaterialRange *r = &tmp.ranges[i];
        r->first_triangle = (uint16_t)rd16(b + offset);
        r->triangle_count = (uint16_t)rd16(b + offset + 2);
        r->material_id = (uint16_t)rd16(b + offset + 4);
        r->texture_id = (uint16_t)rd16(b + offset + 6);
        if (!r->triangle_count || r->first_triangle != cursor ||
            r->triangle_count > model_triangles - cursor) return 0;
        cursor += r->triangle_count;
    }
    if (cursor != model_triangles) return 0;
    tmp.ready = 1;
    *map = tmp;
    return 1;
}
int p3dMaterialForTriangle(const P3DMaterialMap *map,unsigned triangle){
    if(!map||!map->ready)return -1;
    for(unsigned i=0;i<map->count;i++){
        const P3DMaterialRange *r=&map->ranges[i];
        if(triangle>=r->first_triangle &&
           triangle-(unsigned)r->first_triangle<r->triangle_count)return (int)r->material_id;
    }
    return -1;
}