#include "species_model_map.h"
#include <stdio.h>
#include <string.h>
#include "nitrofs_loader.h"
/* P3SM v1: magic(4), version LE16(1), count LE16(649), 649 LE16 resource IDs.
   0xffff indicates genuinely unavailable; every other ID must be <738. */
static int read_model_map_file(const char *path, unsigned char *buf, size_t buf_size, size_t *out_size) {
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
/* Static buffers to avoid large stack allocations */
static unsigned char s_model_map_buf[8 + 2 * P3D_SPECIES_COUNT];
static uint16_t s_model_map_parsed[P3D_SPECIES_COUNT];

int p3dModelMapLoad(P3DModelMap *map, const char *path){
    unsigned char head[8];
    if(!map)return 0;
    map->ready=0;
    if(!path)return 0;

    size_t read_size;
    if (!read_model_map_file(path, s_model_map_buf, sizeof(s_model_map_buf), &read_size)) {
        return 0;
    }

    if (read_size < 8 + 2 * P3D_SPECIES_COUNT) return 0;
    memcpy(head, s_model_map_buf, 8);
    if (memcmp(head, "P3SM", 4) != 0 || head[4] != 1 || head[5] != 0 ||
        head[6] != (P3D_SPECIES_COUNT & 255) || head[7] != (P3D_SPECIES_COUNT >> 8)) {
        return 0;
    }
    for (int i = 0; i < P3D_SPECIES_COUNT; i++) {
        unsigned offset = 8 + i * 2;
        s_model_map_parsed[i] = (uint16_t)(s_model_map_buf[offset] | ((unsigned)s_model_map_buf[offset + 1] << 8));
        if (s_model_map_parsed[i] >= P3D_RESOURCE_COUNT && s_model_map_parsed[i] != P3D_MODEL_UNAVAILABLE) {
            return 0;
        }
    }
    memcpy(map->resource, s_model_map_parsed, sizeof(s_model_map_parsed));
    map->ready = 1;
    return 1;
}
int p3dModelMapResolve(const P3DModelMap *map, int species_index){
    if(!map||!map->ready||species_index<0||species_index>=P3D_SPECIES_COUNT)return -1;
    return map->resource[species_index]==P3D_MODEL_UNAVAILABLE?-1:map->resource[species_index];
}