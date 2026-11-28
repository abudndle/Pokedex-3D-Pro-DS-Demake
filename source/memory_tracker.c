#ifdef P3D_DEBUG_LEAKS

#include "memory_tracker.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

P3DAllocRecord g_p3d_alloc_records[P3D_MAX_TRACKED_ALLOCS];
int g_p3d_alloc_count = 0;
size_t g_p3d_total_allocated = 0;
size_t g_p3d_peak_allocated = 0;

static int find_record(void *ptr) {
    for (int i = 0; i < g_p3d_alloc_count; i++) {
        if (g_p3d_alloc_records[i].ptr == ptr && g_p3d_alloc_records[i].active) {
            return i;
        }
    }
    return -1;
}

static int find_free_slot(void) {
    for (int i = 0; i < P3D_MAX_TRACKED_ALLOCS; i++) {
        if (!g_p3d_alloc_records[i].active) {
            return i;
        }
    }
    return -1;
}

void *p3dTrackedMalloc(size_t size, const char *file, int line) {
    void *ptr = malloc(size);
    if (ptr) {
        int slot = find_free_slot();
        if (slot >= 0) {
            g_p3d_alloc_records[slot].ptr = ptr;
            g_p3d_alloc_records[slot].size = size;
            g_p3d_alloc_records[slot].file = file;
            g_p3d_alloc_records[slot].line = line;
            g_p3d_alloc_records[slot].active = 1;
            g_p3d_alloc_count++;
            g_p3d_total_allocated += size;
            if (g_p3d_total_allocated > g_p3d_peak_allocated) {
                g_p3d_peak_allocated = g_p3d_total_allocated;
            }
        }
    }
    return ptr;
}

void *p3dTrackedCalloc(size_t nmemb, size_t size, const char *file, int line) {
    void *ptr = calloc(nmemb, size);
    if (ptr) {
        size_t total = nmemb * size;
        int slot = find_free_slot();
        if (slot >= 0) {
            g_p3d_alloc_records[slot].ptr = ptr;
            g_p3d_alloc_records[slot].size = total;
            g_p3d_alloc_records[slot].file = file;
            g_p3d_alloc_records[slot].line = line;
            g_p3d_alloc_records[slot].active = 1;
            g_p3d_alloc_count++;
            g_p3d_total_allocated += total;
            if (g_p3d_total_allocated > g_p3d_peak_allocated) {
                g_p3d_peak_allocated = g_p3d_total_allocated;
            }
        }
    }
    return ptr;
}

void *p3dTrackedRealloc(void *ptr, size_t size, const char *file, int line) {
    if (!ptr) {
        return p3dTrackedMalloc(size, file, line);
    }
    if (size == 0) {
        p3dTrackedFree(ptr, file, line);
        return NULL;
    }

    int idx = find_record(ptr);
    size_t old_size = 0;
    if (idx >= 0) {
        old_size = g_p3d_alloc_records[idx].size;
        g_p3d_alloc_records[idx].active = 0;
        g_p3d_alloc_count--;
        g_p3d_total_allocated -= old_size;
    }

    void *new_ptr = realloc(ptr, size);
    if (new_ptr) {
        int slot = find_free_slot();
        if (slot >= 0) {
            g_p3d_alloc_records[slot].ptr = new_ptr;
            g_p3d_alloc_records[slot].size = size;
            g_p3d_alloc_records[slot].file = file;
            g_p3d_alloc_records[slot].line = line;
            g_p3d_alloc_records[slot].active = 1;
            g_p3d_alloc_count++;
            g_p3d_total_allocated += size;
            if (g_p3d_total_allocated > g_p3d_peak_allocated) {
                g_p3d_peak_allocated = g_p3d_total_allocated;
            }
        }
    }
    return new_ptr;
}

void p3dTrackedFree(void *ptr, const char *file, int line) {
    (void)file;
    (void)line;
    if (!ptr) return;

    int idx = find_record(ptr);
    if (idx >= 0) {
        g_p3d_total_allocated -= g_p3d_alloc_records[idx].size;
        g_p3d_alloc_records[idx].active = 0;
        g_p3d_alloc_count--;
    }
    free(ptr);
}

void p3dMemoryReport(void) {
    printf("\n=== P3D Memory Report ===\n");
    printf("Active allocations: %d\n", g_p3d_alloc_count);
    printf("Current allocated:  %zu bytes (%.2f KB)\n", g_p3d_total_allocated, g_p3d_total_allocated / 1024.0);
    printf("Peak allocated:     %zu bytes (%.2f KB)\n", g_p3d_peak_allocated, g_p3d_peak_allocated / 1024.0);

    if (g_p3d_alloc_count > 0) {
        printf("\nActive allocations:\n");
        for (int i = 0; i < P3D_MAX_TRACKED_ALLOCS; i++) {
            if (g_p3d_alloc_records[i].active) {
                const char *fname = g_p3d_alloc_records[i].file;
                const char *short_name = strrchr(fname, '/');
                if (!short_name) short_name = strrchr(fname, '\\');
                if (short_name) short_name++;
                else short_name = fname;
                printf("  %p: %zu bytes at %s:%d\n",
                       g_p3d_alloc_records[i].ptr,
                       g_p3d_alloc_records[i].size,
                       short_name,
                       g_p3d_alloc_records[i].line);
            }
        }
    }
    printf("==========================\n");
}

#else

#include "memory_tracker.h"

#endif /* P3D_DEBUG_LEAKS */