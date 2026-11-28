#include "ds_material_texture_cache.h"
#include "texture_asset.h"
#include "model_material_texture.h"
#include <string.h>
#ifdef C7_TEST_HOST
static void release_texture(int id){(void)id;}
#else
#include <nds.h>
static void release_texture(int id){if(id>0)glDeleteTextures(1,&id);}
#endif

typedef struct {
    uint16_t ids[P3D_DS_TEXTURE_CACHE_MAX];
    uint16_t gl_ids[P3D_DS_TEXTURE_CACHE_MAX];
    unsigned count,bytes;
    unsigned last_access[P3D_DS_TEXTURE_CACHE_MAX];
    unsigned access_tick;
} TextureBudget;

static inline void budget_init(TextureBudget *budget){
    memset(budget,0,sizeof(*budget));
    budget->access_tick = 1;
}

static int budget_add(TextureBudget *budget,const P3DTextureManifest *manifest,
                      unsigned id){
    for(unsigned i=0;i<budget->count;i++)
        if(budget->ids[i]==id){
            budget->last_access[i] = budget->access_tick++;
            return 1;
        }
    const P3DTextureEntry *entry=p3dTextureFind(manifest,id);
    if(!entry || entry->format!=1 || entry->width<8 || entry->height<8 ||
       entry->width>256 || entry->height>256 ||
       (entry->width&(entry->width-1)) || (entry->height&(entry->height-1)) ||
       budget->count>=P3D_DS_TEXTURE_CACHE_MAX)return 0;
    unsigned size=(unsigned)entry->width*(unsigned)entry->height*2u;
    while(budget->bytes + size > P3D_DS_VRAM_BUDGET_BYTES && budget->count > 0){
        unsigned lru_idx = 0;
        for(unsigned i=1;i<budget->count;i++)
            if(budget->last_access[i] < budget->last_access[lru_idx])
                lru_idx = i;
        release_texture(budget->gl_ids[lru_idx]);
        budget->bytes -= (unsigned)budget->gl_ids[lru_idx] ?
            (p3dTextureFind(manifest,budget->ids[lru_idx])->width *
             p3dTextureFind(manifest,budget->ids[lru_idx])->height * 2u) : 0;
        budget->ids[lru_idx] = budget->ids[--budget->count];
        budget->gl_ids[lru_idx] = budget->gl_ids[budget->count];
        budget->last_access[lru_idx] = budget->last_access[budget->count];
    }
    if(budget->bytes + size > P3D_DS_VRAM_BUDGET_BYTES)return 0;
    budget->ids[budget->count]=(uint16_t)id;
    budget->gl_ids[budget->count]=0;
    budget->last_access[budget->count] = budget->access_tick++;
    budget->bytes+=size;
    budget->count++;
    return 1;
}

static void budget_evict_lru(TextureBudget *budget, const P3DTextureManifest *manifest){
    while(budget->count > 0 && budget->bytes > P3D_DS_VRAM_BUDGET_BYTES){
        unsigned lru_idx = 0;
        for(unsigned i=1;i<budget->count;i++)
            if(budget->last_access[i] < budget->last_access[lru_idx])
                lru_idx = i;
        release_texture(budget->gl_ids[lru_idx]);
        budget->bytes -= (unsigned)budget->gl_ids[lru_idx] ?
            (p3dTextureFind(manifest,budget->ids[lru_idx])->width *
             p3dTextureFind(manifest,budget->ids[lru_idx])->height * 2u) : 0;
        budget->ids[lru_idx] = budget->ids[--budget->count];
        budget->gl_ids[lru_idx] = budget->gl_ids[budget->count];
        budget->last_access[lru_idx] = budget->last_access[budget->count];
    }
}

int p3dDsMaterialTextureBudgetValid(const P3DMaterialMap *materials,
    const P3DTextureManifest *manifest,unsigned triangle_count){
    TextureBudget budget={0};
    budget_init(&budget);
    if(!p3dModelMaterialTexturesMatchMesh(materials,manifest,triangle_count))
        return 0;
    for(unsigned i=0;i<materials->count;i++)
        if(!budget_add(&budget,manifest,materials->ranges[i].texture_id))return 0;
    return budget.count>0;
}
int p3dDsMaterialTextureCacheFits(const P3DDsMaterialTextureCache *cache,
    const unsigned *needed,unsigned count){
    TextureBudget budget={0};
    budget_init(&budget);
    if(!cache || !cache->ready || !cache->manifest ||
       cache->manifest->count>P3D_TEXTURE_MAX || !needed || !count ||
       count>P3D_DS_TEXTURE_CACHE_MAX || cache->count>P3D_DS_TEXTURE_CACHE_MAX)
        return 0;
    for(unsigned i=0;i<cache->count;i++)
        if(!budget_add(&budget,cache->manifest,cache->ids[i]))return 0;
    for(unsigned i=0;i<count;i++)
        if(!budget_add(&budget,cache->manifest,needed[i]))return 0;
    return 1;
}
int p3dDsMaterialTextureCacheInit(P3DDsMaterialTextureCache *cache,
    const P3DTextureManifest *manifest,P3DDsTexturePathResolver resolver,
    void *resolver_context){
    if(!cache)return 0;
    memset(cache,0,sizeof(*cache));
    if(!manifest||!manifest->ready||!manifest->count||
       manifest->count>P3D_TEXTURE_MAX||!resolver)return 0;
    cache->manifest=manifest;
    cache->resolve_path=resolver;
    cache->resolver_context=resolver_context;
    cache->ready=1;
    cache->access_tick = 1;
    return 1;
}
int p3dDsMaterialTextureCacheGet(P3DDsMaterialTextureCache *cache,
    unsigned texture_id,P3DTexturePixels *scratch,int *hardware_texture_id){
    const P3DTextureEntry *entry;
    const char *path;
    int uploaded=0;
    if(!hardware_texture_id)return 0;
    *hardware_texture_id=0;
    if(!cache||!cache->ready||!scratch)return 0;
    for(unsigned i=0;i<cache->count;i++){
        if(cache->ids[i]==texture_id){
            cache->last_access[i] = cache->access_tick++;
            *hardware_texture_id=cache->texture_ids[i];
            return 1;
        }
    }
    entry=p3dTextureFind(cache->manifest,texture_id);
    if(!entry||entry->format!=1||
       cache->count>=P3D_DS_TEXTURE_CACHE_MAX)return 0;
    path=cache->resolve_path(cache->resolver_context,texture_id);
    if(!path||!p3dTextureAssetLoad(scratch,cache->manifest,texture_id,path)||
       !p3dDsTextureUpload(scratch,&uploaded)||uploaded<=0)return 0;
    while(cache->count > 0 &&
          cache->bytes + (unsigned)entry->width * (unsigned)entry->height * 2u > P3D_DS_VRAM_BUDGET_BYTES){
        unsigned lru_idx = 0;
        for(unsigned i=1;i<cache->count;i++)
            if(cache->last_access[i] < cache->last_access[lru_idx])
                lru_idx = i;
        release_texture(cache->texture_ids[lru_idx]);
        const P3DTextureEntry *evicted = p3dTextureFind(cache->manifest, cache->ids[lru_idx]);
        if(evicted) cache->bytes -= (unsigned)evicted->width * (unsigned)evicted->height * 2u;
        cache->ids[lru_idx] = cache->ids[--cache->count];
        cache->texture_ids[lru_idx] = cache->texture_ids[cache->count];
        cache->last_access[lru_idx] = cache->last_access[cache->count];
    }
    if(cache->bytes + (unsigned)entry->width * (unsigned)entry->height * 2u > P3D_DS_VRAM_BUDGET_BYTES)
        return 0;
    cache->ids[cache->count]=(uint16_t)texture_id;
    cache->texture_ids[cache->count]=uploaded;
    cache->last_access[cache->count] = cache->access_tick++;
    cache->bytes += (unsigned)entry->width * (unsigned)entry->height * 2u;
    cache->count++;
    *hardware_texture_id=uploaded;
    return 1;
}
void p3dDsMaterialTextureCacheTrim(P3DDsMaterialTextureCache *cache){
    if(!cache||!cache->ready)return;
    while(cache->count > 0 && cache->bytes > P3D_DS_VRAM_BUDGET_BYTES){
        unsigned lru_idx = 0;
        for(unsigned i=1;i<cache->count;i++)
            if(cache->last_access[i] < cache->last_access[lru_idx])
                lru_idx = i;
        release_texture(cache->texture_ids[lru_idx]);
        const P3DTextureEntry *evicted = p3dTextureFind(cache->manifest, cache->ids[lru_idx]);
        if(evicted) cache->bytes -= (unsigned)evicted->width * (unsigned)evicted->height * 2u;
        cache->ids[lru_idx] = cache->ids[--cache->count];
        cache->texture_ids[lru_idx] = cache->texture_ids[cache->count];
        cache->last_access[lru_idx] = cache->last_access[cache->count];
    }
}
void p3dDsMaterialTextureCacheDestroy(P3DDsMaterialTextureCache *cache){
    if(!cache)return;
    for(unsigned i=0;i<cache->count;i++)release_texture(cache->texture_ids[i]);
    memset(cache,0,sizeof(*cache));
}

/* Mark all textures from the old model as evictable by setting their
 * access tick to 0. This ensures they are the first to be evicted
 * on the next trim when switching models. */
void p3dDsMaterialTextureCacheMarkEvictable(P3DDsMaterialTextureCache *cache,
    const unsigned *old_texture_ids, unsigned count){
    if(!cache || !cache->ready || !old_texture_ids || !count)return;
    for(unsigned i=0;i<cache->count;i++){
        for(unsigned j=0;j<count;j++){
            if(cache->ids[i] == old_texture_ids[j]){
                cache->last_access[i] = 0;
                break;
            }
        }
    }
}

/* Return cache statistics for debug overlay.
 * Populates: current_bytes, budget_bytes, count, max_count, lru_texture_id */
void p3dDsMaterialTextureCacheStats(const P3DDsMaterialTextureCache *cache,
    unsigned *current_bytes, unsigned *budget_bytes,
    unsigned *count, unsigned *max_count, unsigned *lru_texture_id){
    if(!cache){
        if(current_bytes)*current_bytes=0;
        if(budget_bytes)*budget_bytes=P3D_DS_VRAM_BUDGET_BYTES;
        if(count)*count=0;
        if(max_count)*max_count=P3D_DS_TEXTURE_CACHE_MAX;
        if(lru_texture_id)*lru_texture_id=0;
        return;
    }
    if(current_bytes)*current_bytes=cache->bytes;
    if(budget_bytes)*budget_bytes=P3D_DS_VRAM_BUDGET_BYTES;
    if(count)*count=cache->count;
    if(max_count)*max_count=P3D_DS_TEXTURE_CACHE_MAX;
    if(lru_texture_id){
        unsigned lru_idx = 0;
        for(unsigned i=1;i<cache->count;i++)
            if(cache->last_access[i] < cache->last_access[lru_idx])
                lru_idx = i;
        *lru_texture_id = cache->count > 0 ? cache->ids[lru_idx] : 0;
    }
}
