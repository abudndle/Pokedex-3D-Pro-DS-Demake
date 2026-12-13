#include <assert.h>
#include "source_material_texture_match.h"
#include <stdio.h>
#include "source_shader_caps.h"
#include "source_material_texture_match.h"
#include "source_material_words.h"
#include "source_color_ranges.h"
int main(int argc,char **argv){
    static P3DMaterialMap candidate;
    static P3DTextureManifest tex;
    static P3DSourceMaterialMap source;
    static P3DSourceShaderCaps shaders;
    static P3DSourceMaterialWords words;
    static P3DSourceColorRanges selected;
    assert(argc==15);
    assert(p3dMaterialMapLoad(&candidate,argv[1],3));
    assert(p3dTextureManifestLoad(&tex,argv[2]));
    assert(p3dSourceMaterialLoad(&source,argv[3],25,3));
    assert(p3dSourceShaderCapsLoad(&shaders,argv[4],25));
    assert(shaders.ready && shaders.count==13);
    assert(shaders.materials[10].flags&P3D_SHADER_CAP_COLORMAP);
    /* C113 source C5 material registers must independently agree with
     * source C90 P3MR and C112 P3SC before native texture routing. */
    assert(p3dSourceMaterialWordsLoad(&words,argv[10],25));
    assert(words.ready && words.count==13);
    assert(words.words[10][1]==0xffff0002u);
    assert(p3dSourceMaterialWordsMatch(&words,&shaders,&source,25,3));
    /* C115: preserve the proven simple-color region even if another
     * original source material has unknown bump/effect shader behavior. */
    assert(p3dSourceColorRangesBuild(&selected,&words,&shaders,
                                     &source,&candidate,&tex,25,3));
    assert(selected.ready && selected.count==2 && selected.approved==2);
    assert(selected.enabled[0] && selected.enabled[1]);
    /* C447: verified source roles drive a complete per-face native
     * texture/no-texture plan. Unknown shaders must retain geometry only. */
    uint16_t faces[4]={99,99,99,99};
    assert(p3dSourceColorRangesFacePlan(&selected,&candidate,3,faces,4));
    assert(faces[0]==2 && faces[1]==2 && faces[2]==7);
    assert(faces[3]==P3D_SOURCE_MATERIAL_NO_TEXTURE);

    shaders.materials[10].flags=P3D_SHADER_CAP_COLORMAP|P3D_SHADER_CAP_BUMPMAP;
    assert(p3dSourceColorRangesBuild(&selected,&words,&shaders,
                                     &source,&candidate,&tex,25,3));
    assert(selected.ready && selected.approved==1 &&
           !selected.enabled[0] && selected.enabled[1]);
    assert(p3dSourceColorRangesFacePlan(&selected,&candidate,3,faces,4));
    assert(faces[0]==P3D_SOURCE_MATERIAL_NO_TEXTURE &&
           faces[1]==P3D_SOURCE_MATERIAL_NO_TEXTURE && faces[2]==7);
    shaders.materials[12].flags=P3D_SHADER_CAP_COLORMAP|P3D_SHADER_CAP_OTHER;
    assert(p3dSourceColorRangesBuild(&selected,&words,&shaders,
                                     &source,&candidate,&tex,25,3));
    assert(selected.ready && selected.approved==0);
    assert(p3dSourceColorRangesFacePlan(&selected,&candidate,3,faces,4));
    for(unsigned i=0;i<4;i++)assert(faces[i]==P3D_SOURCE_MATERIAL_NO_TEXTURE);
    assert(!p3dSourceColorRangesFacePlan(&selected,&candidate,4,faces,4));
    assert(!p3dSourceColorRangesFacePlan(&selected,&candidate,3,faces,2));
    assert(!p3dSourceColorRangesFacePlan(&selected,&candidate,3,NULL,4));
    assert(!p3dSourceColorRangesFacePlan(NULL,&candidate,3,faces,4));
    /* Forged range maps or a mismatched approved count must not leak
     * stale texture IDs when planning the next species. */
    selected.approved=1;
    faces[0]=2;
    assert(!p3dSourceColorRangesFacePlan(&selected,&candidate,3,faces,4));
    assert(faces[0]==P3D_SOURCE_MATERIAL_NO_TEXTURE);
    selected.approved=0;

    shaders.materials[10].flags=P3D_SHADER_CAP_COLORMAP;
    shaders.materials[12].flags=P3D_SHADER_CAP_COLORMAP;
    candidate.ranges[0].texture_id=8;
    assert(!p3dSourceColorRangesBuild(&selected,&words,&shaders,
                                      &source,&candidate,&tex,25,3));
    assert(!selected.ready && !selected.approved);
    candidate.ranges[0].texture_id=2;
    assert(!p3dSourceColorRangesBuild(&selected,&words,&shaders,
                                      &source,&candidate,&tex,25,2));
    assert(!selected.ready);
    assert(!p3dSourceColorRangesBuild(NULL,&words,&shaders,
                                      &source,&candidate,&tex,25,3));
    assert(!p3dSourceMaterialWordsMatch(&words,&shaders,&source,26,3));
    assert(!p3dSourceMaterialWordsMatch(&words,&shaders,&source,25,2));
    words.words[10][1]=0xffff0008u;
    assert(!p3dSourceMaterialWordsMatch(&words,&shaders,&source,25,3));
    words.words[10][1]=0xffff0002u;
    assert(p3dSourceMaterialWordsMatch(&words,&shaders,&source,25,3));
    assert(p3dSourceShaderColorReferencesMatch(
        &shaders,&source,&candidate,&tex,25,3));
    assert(!p3dSourceShaderColorReferencesMatch(
        &shaders,&source,&candidate,&tex,25,2));
    assert(!p3dSourceShaderColorReferencesMatch(
        &shaders,&source,&candidate,&tex,26,3));
    /* A C5 source material with two distinct texture references is NOT
     * a proof of diffuse/color sampler routing. Do not guess. */
    source.ranges[0].source_texture1=7;
    shaders.materials[10].texture1=7;
    assert(p3dSourceMaterialTextureReferencesMatch(
        &source,&candidate,&tex,25,3));
    assert(!p3dSourceShaderColorReferencesMatch(
        &shaders,&source,&candidate,&tex,25,3));
    source.ranges[0].source_texture1=P3D_SOURCE_MATERIAL_NO_TEXTURE;
    shaders.materials[10].texture1=P3D_SOURCE_MATERIAL_NO_TEXTURE;
    /* A valid source material and original texture ID still do NOT
     * become color if the C5 shader lacks CF_COLORMAP. */
    shaders.materials[10].flags=P3D_SHADER_CAP_BUMPMAP;
    assert(!p3dSourceShaderColorReferencesMatch(
        &shaders,&source,&candidate,&tex,25,3));
    shaders.materials[10].flags=P3D_SHADER_CAP_COLORMAP|P3D_SHADER_CAP_BUMPMAP;
    /* CF_COLORMAP plus CF_BUMPMAP is NOT a proven color-only sampler. */
    assert(!p3dSourceShaderColorReferencesMatch(
        &shaders,&source,&candidate,&tex,25,3));
    shaders.materials[10].flags=P3D_SHADER_CAP_COLORMAP|P3D_SHADER_CAP_OTHER;
    /* A source CF_COLORMAP mixed with any OTHER C5 capability is
     * not evidence for a simple original diffuse-only sampler. */
    assert(!p3dSourceShaderColorReferencesMatch(
        &shaders,&source,&candidate,&tex,25,3));
    shaders.materials[10].flags=P3D_SHADER_CAP_COLORMAP;
    assert(p3dSourceShaderColorReferencesMatch(
        &shaders,&source,&candidate,&tex,25,3));
    shaders.materials[10].texture0=8;
    assert(!p3dSourceShaderColorReferencesMatch(
        &shaders,&source,&candidate,&tex,25,3));
    shaders.materials[10].texture0=2;
    candidate.ranges[0].texture_id=8;
    assert(!p3dSourceShaderColorReferencesMatch(
        &shaders,&source,&candidate,&tex,25,3));
    candidate.ranges[0].texture_id=2;
    /* Reject more than one source texture even with CF_COLORMAP. */
    source.ranges[1].source_texture0=P3D_SOURCE_MATERIAL_NO_TEXTURE;
    source.ranges[1].source_texture1=P3D_SOURCE_MATERIAL_NO_TEXTURE;
    shaders.materials[12].texture0=P3D_SOURCE_MATERIAL_NO_TEXTURE;
    shaders.materials[12].texture1=P3D_SOURCE_MATERIAL_NO_TEXTURE;
    assert(!p3dSourceShaderColorReferencesMatch(
        &shaders,&source,&candidate,&tex,25,3));
    assert(!p3dSourceShaderCapsLoad(&shaders,argv[4],26));
    assert(!shaders.ready);
    assert(!p3dSourceShaderCapsLoad(&shaders,argv[5],25));
    assert(!shaders.ready);
    assert(!p3dSourceShaderCapsLoad(&shaders,argv[6],25));
    assert(!shaders.ready);
    assert(!p3dSourceShaderCapsLoad(&shaders,argv[7],25));
    assert(!shaders.ready);
    assert(!p3dSourceShaderCapsLoad(&shaders,argv[8],25));
    assert(!shaders.ready); /* Legacy v1 dropped source shader flags. */
    assert(!p3dSourceShaderCapsLoad(&shaders,argv[9],25));
    assert(!shaders.ready); /* Unsupported high bits, CRC still valid. */
    assert(!p3dSourceShaderCapsLoad(&shaders,NULL,25));
    assert(!shaders.ready);
    /* Check incomplete/corrupt source operation words never retain READY.
     * A matching CRC with the wrong source slot must also fail the join. */
    assert(!p3dSourceMaterialWordsLoad(&words,argv[11],25));
    assert(!words.ready);
    assert(!p3dSourceMaterialWordsLoad(&words,argv[12],25));
    assert(!words.ready);
    assert(!p3dSourceMaterialWordsLoad(&words,argv[13],25));
    assert(!words.ready);
    assert(p3dSourceMaterialWordsLoad(&words,argv[14],25));
    assert(!p3dSourceMaterialWordsMatch(&words,&shaders,&source,25,3));
    assert(!p3dSourceMaterialWordsLoad(&words,NULL,25));
    assert(!words.ready);
    puts("C113: source C5 13-dword material provenance and shader flags: PASS");
    return 0;
}
