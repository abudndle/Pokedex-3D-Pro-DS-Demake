#include "form_model_map.h"
#include <stdio.h>
#include <string.h>
#include "nitrofs_loader.h"
static unsigned get16(const unsigned char *p){return (unsigned)p[0]|((unsigned)p[1]<<8);}
static int read_form_map_file(const char *path, unsigned char *buf, size_t buf_size, size_t *out_size) {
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
static unsigned char s_form_map_buf[6 * P3D_MAX_FORM_ENTRIES];

int p3dFormMapLoad(P3DFormMap *map,const char *path){
    unsigned char h[8];
    P3DFormMap tmp={0};
    if(!map)return 0;
    map->ready=0;
    if(!path)return 0;

    size_t read_size;
    if (!read_form_map_file(path, s_form_map_buf, sizeof(s_form_map_buf), &read_size)) {
        return 0;
    }

    if (read_size < 8) return 0;
    memcpy(h, s_form_map_buf, 8);
    if (memcmp(h, "P3FM", 4) != 0 || get16(h+4) != 1 ||
        get16(h+6) > P3D_MAX_FORM_ENTRIES) return 0;
    tmp.count = get16(h+6);
    for (unsigned i = 0; i < tmp.count; i++) {
        size_t offset = 8 + i * 6;
        if (offset + 6 > read_size) return 0;
        tmp.entries[i].species = (uint16_t)get16(s_form_map_buf + offset);
        tmp.entries[i].form = (uint16_t)get16(s_form_map_buf + offset + 2);
        tmp.entries[i].resource = (uint16_t)get16(s_form_map_buf + offset + 4);
        if (tmp.entries[i].species >= 649 || tmp.entries[i].form == 0 ||
            tmp.entries[i].resource >= 738) return 0;
        if (i && (tmp.entries[i-1].species > tmp.entries[i].species ||
           (tmp.entries[i-1].species == tmp.entries[i].species &&
            tmp.entries[i-1].form >= tmp.entries[i].form))) return 0;
    }
    tmp.ready = 1;
    *map = tmp;
    return 1;
}
int p3dFormResolve(const P3DFormMap *map,int species,int form){
    if(!map||!map->ready||species<0||species>=649||form<=0)return -1;
    for(unsigned i=0;i<map->count;i++){
        if(map->entries[i].species == species && map->entries[i].form == form)
            return map->entries[i].resource;
        if(map->entries[i].species > species)break;
    }
    return -1;
}
int p3dFormNext(const P3DFormMap *map,int species,int current_form){
    if(!map||!map->ready||species<0||species>=649)return 0;
    int first=0;
    for(unsigned i=0;i<map->count;i++){
        P3DFormEntry e=map->entries[i];
        if(e.species<species)continue;
        if(e.species>species)break;
        if(!first)first=e.form;
        if(e.form>current_form)return e.form;
    }
    return current_form>0?0:first;
}