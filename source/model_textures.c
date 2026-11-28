#include "model_textures.h"
#include <stdio.h>
#include <string.h>
#include "nitrofs_loader.h"
static unsigned rd16(const unsigned char *p){return (unsigned)p[0]|((unsigned)p[1]<<8);}
static int read_texture_manifest_file(const char *path, unsigned char *buf, size_t buf_size, size_t *out_size) {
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
int p3dTextureManifestLoad(P3DTextureManifest *map,const char *path){
    unsigned char b[8 * P3D_TEXTURE_MAX];
    P3DTextureManifest tmp={0};
    if(!map)return 0;
    map->ready=0;
    if(!path)return 0;

    size_t read_size;
    if (!read_texture_manifest_file(path, b, sizeof(b), &read_size)) {
        return 0;
    }

    if (read_size < 8 || memcmp(b, "P3TX", 4) != 0 || rd16(b+4) != 1 ||
        rd16(b+6) > P3D_TEXTURE_MAX) {
        return 0;
    }
    tmp.count = rd16(b+6);
    for (unsigned i = 0; i < tmp.count; i++) {
        size_t offset = 8 + i * 8;
        if (offset + 8 > read_size) return 0;
        P3DTextureEntry *e = &tmp.entries[i];
        e->id = (uint16_t)rd16(b + offset);
        e->width = (uint16_t)rd16(b + offset + 2);
        e->height = (uint16_t)rd16(b + offset + 4);
        e->format = (uint16_t)rd16(b + offset + 6);
        if (!e->width || !e->height || e->width > 256 || e->height > 256 ||
            (e->width & (e->width - 1)) || (e->height & (e->height - 1)) ||
            e->format != 1 || (i && tmp.entries[i-1].id >= e->id)) return 0;
    }
    tmp.ready = 1;
    *map = tmp;
    return 1;
}
const P3DTextureEntry *p3dTextureFind(const P3DTextureManifest *map,unsigned id){
    if(!map||!map->ready)return NULL;
    for(unsigned i=0;i<map->count;i++){
        if(map->entries[i].id==id)return &map->entries[i];
        if(map->entries[i].id>id)break;
    }
    return NULL;
}