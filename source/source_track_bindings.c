#include "source_track_bindings.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nitrofs_loader.h"
#include "memory_tracker.h"
#define P3TB_HEADER_BYTES 20u
#define P3TB_SOURCE_GROUP_RECORDS 3u
static unsigned get16(const unsigned char *p){return (unsigned)p[0]|((unsigned)p[1]<<8);}
static uint32_t get32(const unsigned char *p){return (uint32_t)get16(p)|((uint32_t)get16(p+2)<<16);}
static uint32_t crc_update(uint32_t crc,const unsigned char *p,unsigned n){
    for(unsigned i=0;i<n;i++){
        crc^=p[i];
        for(unsigned k=0;k<8;k++)crc=(crc>>1)^((crc&1u)?0xedb88320u:0u);
    }
    return crc;
}
void p3dSourceTrackBindingsClear(P3DSourceTrackBindings *out){
    if(out)memset(out,0,sizeof(*out));
}
static int read_track_bindings_file(const char *path, unsigned char *buf, size_t buf_size, size_t *out_size) {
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
int p3dSourceTrackBindingsLoad(P3DSourceTrackBindings *out,
    const P3DOriginalSkeleton *rig,const char *path,unsigned expected_model_id){
    unsigned char record[P3D_TRACK_BINDING_RECORD_BYTES];
    unsigned count, prev = 0;
    uint32_t crc = 0xffffffffu, rig_crc = 0xffffffffu;
    if(!out)return 0;
    p3dSourceTrackBindingsClear(out);
    if(!rig||!rig->ready||!path||expected_model_id>=738u||
       rig->model_id!=expected_model_id||rig->node_count<1||
       rig->node_count>P3D_SKELETON_MAX_NODES||
       rig->string_bytes>P3D_SKELETON_MAX_STRING_BYTES)return 0;

    size_t max_records = rig->node_count;
    size_t buf_size = P3TB_HEADER_BYTES + max_records * P3D_TRACK_BINDING_RECORD_BYTES;
    unsigned char *buf = (unsigned char *)p3dMalloc(buf_size);
    if (!buf) return 0;

    size_t read_size;
    if (!read_track_bindings_file(path, buf, buf_size, &read_size)) {
        p3dFree(buf);
        return 0;
    }

    if (read_size < P3TB_HEADER_BYTES || memcmp(buf, "P3TB", 4) != 0 ||
        get16(buf+4) != 1 || get16(buf+6) != expected_model_id || get16(buf+10) != 0) {
        p3dFree(buf);
        return 0;
    }
    count = get16(buf+8);
    if (count < 1 || count > rig->node_count) {
        p3dFree(buf);
        return 0;
    }
    if (read_size != P3TB_HEADER_BYTES + count * P3D_TRACK_BINDING_RECORD_BYTES) {
        p3dFree(buf);
        return 0;
    }

    rig_crc = crc_update(rig_crc, rig->records,
                         (unsigned)rig->node_count * P3D_SKELETON_NODE_BYTES);
    rig_crc = crc_update(rig_crc, (const unsigned char *)rig->strings, rig->string_bytes);
    if ((rig_crc ^ 0xffffffffu) != get32(buf+12)) {
        p3dFree(buf);
        return 0;
    }

    for (unsigned i = 0; i < count; i++) {
        unsigned node, offset, first;
        const char *original;
        const unsigned char *source_record;
        const unsigned char *end;
        size_t offset_rec = P3TB_HEADER_BYTES + i * P3D_TRACK_BINDING_RECORD_BYTES;
        memcpy(record, buf + offset_rec, sizeof(record));
        crc = crc_update(crc, record, sizeof(record));
        node = get16(record); offset = get16(record+2); first = get32(record+4);
        if (node >= rig->node_count || offset >= rig->string_bytes ||
            (i && (first <= prev || first - prev < P3TB_SOURCE_GROUP_RECORDS))) {
            p3dFree(buf);
            return 0;
        }
        source_record = rig->records + node * P3D_SKELETON_NODE_BYTES;
        if (get32(source_record + 52) != offset) {
            p3dFree(buf);
            return 0;
        }
        original = p3dOriginalSkeletonName(rig, node);
        end = (const unsigned char *)memchr(record + 8, 0, P3D_TRACK_BINDING_NAME_BYTES);
        if (!original || !end || end == record + 8 ||
            (unsigned)(end - (record + 8)) > 96u ||
            strcmp(original, (const char *)record + 8) != 0) {
            p3dFree(buf);
            return 0;
        }
        for (const unsigned char *p = end + 1; p < record + sizeof(record); p++)
            if (*p) {
                p3dFree(buf);
                return 0;
            }
        for (unsigned j = 0; j < i; j++) if (out->node[j] == node) {
            p3dFree(buf);
            return 0;
        }
        out->node[i] = (uint16_t)node;
        out->source_first_track[i] = first;
        prev = first;
    }

    if ((crc ^ 0xffffffffu) != get32(buf+16)) {
        p3dFree(buf);
        return 0;
    }
    p3dFree(buf);
    out->model_id = (uint16_t)expected_model_id;
    out->count = (uint16_t)count;
    out->ready = 1;
    return 1;
}