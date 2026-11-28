#ifndef C7_PREVIEW_STREAM_H
#define C7_PREVIEW_STREAM_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* Initialize the preview stream subsystem (filesystem, FAT fallback). */
int previewStreamInit(void);

/* Legacy single-model API (deprecated, kept for compatibility). */
int previewStreamLoad(int resource_index);
int previewStreamHasModel(void);
int previewStreamHasUv(void);
int previewStreamUvRangeUnit(int first_triangle,int triangle_count);
int previewStreamIsChunked(void);
void previewStreamPreferChunks(int enabled);
int previewStreamPrefersChunks(void);
int previewStreamTriangleCount(void);
int previewStreamOriginalTriangleCount(void);
void previewStreamDrawRange(int first_triangle,int triangle_count,int texture_width,int texture_height);
void previewStreamDrawMode(int texture_width,int texture_height);
void previewStreamDraw(void);

/* New on-demand multi-model API with reference counting.
 * Supports up to 2 resident models (current + next for smooth transition). */

/* Load a model by ID. Increments reference count.
 * Returns 1 on success, 0 on failure (not found, OOM, cache full with no evictable). */
int p3dPreviewStreamLoadModel(uint16_t model_id);

/* Unload a model by ID. Decrements reference count.
 * Frees resources when count reaches 0.
 * Returns 1 if model was found and unloaded, 0 if not resident. */
int p3dPreviewStreamUnloadModel(uint16_t model_id);

/* Set the active model for drawing (legacy API uses this implicitly).
 * Model must have been loaded via p3dPreviewStreamLoadModel.
 * Returns 1 on success, 0 if model not resident. */
int p3dPreviewStreamSetActive(uint16_t model_id);

/* Get the currently active model ID, or 0xFFFF if none. */
uint16_t p3dPreviewStreamGetActive(void);

/* Query functions for the active model (same as legacy but explicit). */
int p3dPreviewStreamActiveHasModel(void);
int p3dPreviewStreamActiveHasUv(void);
int p3dPreviewStreamActiveUvRangeUnit(int first_triangle,int triangle_count);
int p3dPreviewStreamActiveIsChunked(void);
int p3dPreviewStreamActiveTriangleCount(void);
int p3dPreviewStreamActiveOriginalTriangleCount(void);

/* Draw functions for the active model. */
void p3dPreviewStreamActiveDrawRange(int first_triangle,int triangle_count,int texture_width,int texture_height);
void p3dPreviewStreamActiveDrawMode(int texture_width,int texture_height);
void p3dPreviewStreamActiveDraw(void);

/* Debug: get resident model count. */
int p3dPreviewStreamResidentCount(void);

/* Shutdown: free all resident models and reset subsystem. */
void p3dPreviewStreamShutdown(void);

/* Enable/disable FAT fallback for preview stream (legacy compatibility). */
void previewStreamUseFatFallback(int enabled);

#ifdef __cplusplus
}
#endif
#endif
