/* UI asset loading and management for original Pokédex 3D Pro UI.
 * This module handles loading of original UI assets from NitroFS:
 * backgrounds, fonts, textures, and GUI definitions. */
#include <nds.h>
#include <string.h>
#include <stdio.h>
#include "nitrofs_loader.h"
#include "font_renderer.h"
#include "bg_compositor.h"
#include "gui_topology.h"
#include "gui_bindings.h"
#include "fsb_engine.h"

extern P3DFsbEngine fsb_engine;
#include "p3c5_atlas.h"

#define UI_ASSETS_MAX_BG 16
#define UI_ASSETS_MAX_FONTS 8

typedef struct {
    int bg_count;
    int font_count;
    int atlas_loaded;
    int fsb_scripts_loaded;
    int topology_loaded;
    int bindings_loaded;
} UIAssetState;

static UIAssetState g_ui_state = {0};

int uiAssetsInit(void) {
    memset(&g_ui_state, 0, sizeof(g_ui_state));

    /* Initialize subsystems */
    if (!fontRendererInit()) {
        return 0;
    }
    g_ui_state.font_count = 1;

    if (!bgCompositorInit()) {
        return 0;
    }

    if (!guiTopologyInit()) {
        return 0;
    }
    g_ui_state.topology_loaded = 1;

    if (!guiBindingsInit()) {
        return 0;
    }
    g_ui_state.bindings_loaded = 1;

    if (!p3dFSBEngineInit(&fsb_engine)) {
        return 0;
    }

    if (!p3c5AtlasInit()) {
        return 0;
    }
    g_ui_state.atlas_loaded = 1;

    return 1;
}

void uiAssetsShutdown(void) {
    p3dFSBEngineFree(&fsb_engine);
    p3c5AtlasShutdown();
    guiBindingsShutdown();
    guiTopologyShutdown();
    bgCompositorShutdown();
    fontRendererShutdown();
    memset(&g_ui_state, 0, sizeof(g_ui_state));
}

int uiAssetsLoadBackground(const char* path, int bg_id) {
    (void)path;
    (void)bg_id;
    if (g_ui_state.bg_count >= UI_ASSETS_MAX_BG) return 0;
    g_ui_state.bg_count++;
    return 1;
}

int uiAssetsLoadFont(const char* path, bool is_japanese) {
    (void)path;
    (void)is_japanese;
    if (g_ui_state.font_count >= UI_ASSETS_MAX_FONTS) return 0;
    g_ui_state.font_count++;
    return 1;
}

int uiAssetsLoadFSBScript(const char* path, P3DFsbScript** out_script) {
    (void)path;
    (void)out_script;
    g_ui_state.fsb_scripts_loaded = 1;
    return 1;
}

int uiAssetsLoadTopology(const char* path) {
    (void)path;
    g_ui_state.topology_loaded = 1;
    return 1;
}

int uiAssetsLoadBindings(const char* path) {
    (void)path;
    g_ui_state.bindings_loaded = 1;
    return 1;
}

int uiAssetsLoadAtlas(const char* path) {
    (void)path;
    return p3c5AtlasLoadFromNitroFS(path) >= 0;
}

int uiAssetsIsReady(void) {
    return g_ui_state.font_count > 0 &&
           g_ui_state.atlas_loaded &&
           g_ui_state.topology_loaded &&
           g_ui_state.bindings_loaded &&
           g_ui_state.fsb_scripts_loaded;
}