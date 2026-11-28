/* Seekable original-ROM-derived Move Dex, designed for DS memory limits. */
#include "move_dex.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nitrofs_loader.h"
#include "memory_tracker.h"
static char s_path[176];
static int s_count;
static uint32_t s_index[P3D_MOVE_COUNT + 1];
static uint32_t s_file_size;
static uint8_t *s_buffer;
static int s_owns_buffer;
static uint16_t le16(const unsigned char *p){return (uint16_t)((unsigned)p[0]|((unsigned)p[1]<<8));}
static uint32_t le32(const unsigned char *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
int p3dMoveDexInit(const char *path){
    s_count = 0;
    s_path[0] = 0;
    s_file_size = 0;
    if (s_owns_buffer && s_buffer) {
        p3dFree(s_buffer);
        s_buffer = NULL;
        s_owns_buffer = 0;
    }
    if (!path || strlen(path) >= sizeof(s_path)) return 0;

    P3DNitrofsFile handle;
    if (!p3dNitrofsOpen(&handle, path, NULL, P3D_NITROFS_MODE_AUTO)) {
        return 0;
    }

    long file_size = p3dNitrofsSize(&handle);
    if (file_size <= 0) {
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

    unsigned char *hdr = s_buffer;
    if (hdr[0] != 'P' || hdr[1] != '3' || hdr[2] != 'D' || hdr[3] != 'M' ||
        le16(hdr + 4) != 1 || le16(hdr + 6) != P3D_MOVE_COUNT) {
        p3dFree(s_buffer);
        s_buffer = NULL;
        s_owns_buffer = 0;
        return 0;
    }

    size_t offset = 8;
    for (size_t i = 0; i < P3D_MOVE_COUNT + 1; i++) {
        if (offset + 4 > (size_t)file_size) {
            p3dFree(s_buffer);
            s_buffer = NULL;
            s_owns_buffer = 0;
            return 0;
        }
        s_index[i] = le32(s_buffer + offset);
        offset += 4;
    }

    if (s_index[0] != 8 + 4 * (P3D_MOVE_COUNT + 1) || s_index[P3D_MOVE_COUNT] != (uint32_t)file_size) {
        p3dFree(s_buffer);
        s_buffer = NULL;
        s_owns_buffer = 0;
        return 0;
    }
    for (size_t i = 0; i < P3D_MOVE_COUNT; i++)
        if (s_index[i+1] <= s_index[i] + 6 || s_index[i+1] - s_index[i] > 2048) {
            p3dFree(s_buffer);
            s_buffer = NULL;
            s_owns_buffer = 0;
            return 0;
        }

    strcpy(s_path, path);
    s_file_size = (uint32_t)file_size;
    s_count = P3D_MOVE_COUNT;
    return 1;
}
int p3dMoveDexCount(void){return s_count;}
int p3dMoveDexRead(int index, P3DMove *out){
    if (!out || s_count != P3D_MOVE_COUNT || index < 0 || index >= s_count) return 0;
    if (!s_buffer) return 0;
    size_t offset = s_index[index];
    size_t size = s_index[index + 1] - s_index[index];
    if (size > 2048 || offset + size > s_file_size) return 0;
    unsigned char *buf = s_buffer + offset;
    unsigned int a = le16(buf);
    unsigned int b = le16(buf + 2);
    unsigned int c = le16(buf + 4);
    if (a == 0 || a >= sizeof(out->name) || b >= sizeof(out->description) || c >= sizeof(out->effect) || (unsigned)(a + b + c + 6) != size) return 0;
    memset(out, 0, sizeof(*out));
    out->id = (uint16_t)(index + 1);
    memcpy(out->name, buf + 6, a);
    memcpy(out->description, buf + 6 + a, b);
    memcpy(out->effect, buf + 6 + a + b, c);
    return 1;
}
int p3dMoveDexFindInitial(int start, char initial, int direction){
    P3DMove m;
    if (s_count != P3D_MOVE_COUNT || (direction != 1 && direction != -1)) return -1;
    if (initial >= 'a' && initial <= 'z') initial = (char)(initial - 32);
    /* Resume/old saves may supply any signed cursor, including INT_MIN.
     * Normalize before adding steps; never overflow signed int. */
    int base = start % s_count;
    if (base < 0) base += s_count;
    for (int step = 1; step <= s_count; step++) {
        int idx = direction > 0 ? (base + step) % s_count :
            (base + s_count - (step % s_count)) % s_count;
        if (p3dMoveDexRead(idx, &m)) {
            char c = m.name[0];
            if (c >= 'a' && c <= 'z') c = (char)(c - 32);
            if (c == initial) return idx;
        }
    }
    return -1;
}