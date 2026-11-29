#include "form_names.h"
#include <stdio.h>
#include <string.h>
#include "nitrofs_loader.h"
static unsigned rd16(const unsigned char *p){return (unsigned)p[0]|((unsigned)p[1]<<8);}
static int read_form_names_file(const char *path, unsigned char *buf, size_t buf_size, size_t *out_size) {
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
static unsigned char s_form_names_buf[28 * P3D_FORM_LABELS_MAX];

int p3dFormNamesLoad(P3DFormNames *names,const char *path){
    unsigned char h[8];
    P3DFormNames tmp={0};
    if(!names)return 0;
    names->ready=0;
    if(!path)return 0;

    size_t read_size;
    if (!read_form_names_file(path, s_form_names_buf, sizeof(s_form_names_buf), &read_size)) {
        return 0;
    }

    if (read_size < 8) return 0;
    memcpy(h, s_form_names_buf, 8);
    if (memcmp(h, "P3FN", 4) != 0 || rd16(h+4) != 1 ||
        rd16(h+6) > P3D_FORM_LABELS_MAX) return 0;
    tmp.count = rd16(h+6);
    for (unsigned i = 0; i < tmp.count; i++) {
        size_t offset = 8 + i * 28;
        if (offset + 28 > read_size) return 0;
        P3DFormLabel *e = &tmp.entries[i];
        e->species = (uint16_t)rd16(s_form_names_buf + offset);
        e->form = (uint16_t)rd16(s_form_names_buf + offset + 2);
        memcpy(e->label, s_form_names_buf + offset + 4, P3D_FORM_NAME_BYTES);
        if (e->species >= 649 || !e->form || e->label[0] == 0 ||
            !memchr(e->label, 0, P3D_FORM_NAME_BYTES)) return 0;
        for (unsigned j = 0; e->label[j]; j++)
            if ((unsigned char)e->label[j] < 32 || (unsigned char)e->label[j] > 126)
                return 0;
        if (i && (tmp.entries[i-1].species > e->species ||
           (tmp.entries[i-1].species == e->species && tmp.entries[i-1].form >= e->form))) {
            return 0;
        }
    }
    tmp.ready = 1;
    *names = tmp;
    return 1;
}
const char *p3dFormName(const P3DFormNames *names,int species,int form){
    if(!names||!names->ready||species<0||species>=649||form<=0)return NULL;
    for(unsigned i=0;i<names->count;i++){
        if(names->entries[i].species==species&&names->entries[i].form==form)
            return names->entries[i].label;
        if(names->entries[i].species>species)break;
    }
    return NULL;
}