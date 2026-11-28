#ifndef P3D_MEMORY_TRACKER_H
#define P3D_MEMORY_TRACKER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Enable with: -DP3D_DEBUG_LEAKS=1
 * Tracks all allocations with file/line info for leak detection.
 * Call p3dMemoryReport() to print current allocations to debug console. */

#ifdef P3D_DEBUG_LEAKS

#define P3D_MAX_TRACKED_ALLOCS 256

typedef struct {
    void *ptr;
    size_t size;
    const char *file;
    int line;
    int active;
} P3DAllocRecord;

extern P3DAllocRecord g_p3d_alloc_records[P3D_MAX_TRACKED_ALLOCS];
extern int g_p3d_alloc_count;
extern size_t g_p3d_total_allocated;
extern size_t g_p3d_peak_allocated;

void *p3dTrackedMalloc(size_t size, const char *file, int line);
void *p3dTrackedCalloc(size_t nmemb, size_t size, const char *file, int line);
void *p3dTrackedRealloc(void *ptr, size_t size, const char *file, int line);
void p3dTrackedFree(void *ptr, const char *file, int line);

#define TRACK_ALLOC(ptr, size) do { } while(0)
#define TRACK_FREE(ptr) do { } while(0)

#define p3dMalloc(size) p3dTrackedMalloc(size, __FILE__, __LINE__)
#define p3dCalloc(nmemb, size) p3dTrackedCalloc(nmemb, size, __FILE__, __LINE__)
#define p3dRealloc(ptr, size) p3dTrackedRealloc(ptr, size, __FILE__, __LINE__)
#define p3dFree(ptr) p3dTrackedFree(ptr, __FILE__, __LINE__)

/* Print memory report to debug console (top screen console) */
void p3dMemoryReport(void);

#else

#define p3dMalloc(size) malloc(size)
#define p3dCalloc(nmemb, size) calloc(nmemb, size)
#define p3dRealloc(ptr, size) realloc(ptr, size)
#define p3dFree(ptr) free(ptr)

#define TRACK_ALLOC(ptr, size) do { } while(0)
#define TRACK_FREE(ptr) do { } while(0)

static inline void p3dMemoryReport(void) { }

#endif

#ifdef __cplusplus
}
#endif

#endif /* P3D_MEMORY_TRACKER_H */