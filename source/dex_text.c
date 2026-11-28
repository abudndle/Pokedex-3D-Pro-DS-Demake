#include "dex_text.h"
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include "nitrofs_loader.h"
#include "memory_tracker.h"
static uint8_t *s_buffer;
static int s_count;
static int s_owns_buffer;
int p3dDexTextInit(const char *path){
    p3dDexTextClose();
    if (!path) return 0;

    P3DNitrofsFile handle;
    if (!p3dNitrofsOpen(&handle, path, NULL, P3D_NITROFS_MODE_AUTO)) {
        return 0;
    }

    long file_size = p3dNitrofsSize(&handle);
    if (file_size != 8L + (long)P3D_NATIONAL_SPECIES_COUNT * 256L) {
        p3dNitrofsClose(&handle);
        return 0;
    }

    s_buffer = (uint8_t *)p3dMalloc(file_size);
    if (!s_buffer) {
        p3dNitrofsClose(&handle);
        return 0;
    }
    s_owns_buffer = 1;

    int result = p3dNitrofsReadAll(&handle, s_buffer, file_size);
    p3dNitrofsClose(&handle);

    if (result != file_size) {
        p3dFree(s_buffer);
        s_buffer = NULL;
        s_owns_buffer = 0;
        return 0;
    }

    if (memcmp(s_buffer, "P3DX", 4) != 0 || s_buffer[4] != 1 || s_buffer[5] != 0 ||
        s_buffer[6] != (P3D_NATIONAL_SPECIES_COUNT & 255) ||
        s_buffer[7] != (P3D_NATIONAL_SPECIES_COUNT >> 8)) {
        p3dFree(s_buffer);
        s_buffer = NULL;
        s_owns_buffer = 0;
        return 0;
    }

    s_count = P3D_NATIONAL_SPECIES_COUNT;
    return 1;
}
int p3dDexTextRead(int national_index, P3DDexText *out){
    if (!s_buffer || !out || national_index < 0 || national_index >= s_count) return 0;
    size_t offset = 8 + (size_t)national_index * 256;
    memcpy(out, s_buffer + offset, 256);
    out->name[31] = 0;
    out->description[191] = 0;
    out->height[15] = 0;
    out->weight[15] = 0;
    return 1;
}
void p3dDexTextClose(void){
    if (s_owns_buffer && s_buffer) {
        p3dFree(s_buffer);
        s_buffer = NULL;
        s_owns_buffer = 0;
    }
    s_count = 0;
}