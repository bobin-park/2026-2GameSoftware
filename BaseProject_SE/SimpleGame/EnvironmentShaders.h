#pragma once

namespace tutorial
{
namespace environment_shaders
{
static const char* Vertex = R"GLSL(#version 330 core
layout(location=0) in vec3 p;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 color;
layout(location=3) in mat4 model;
layout(location=7) in vec4 tint;
layout(location=8) in float sway;
layout(location=9) in vec2 uv;
layout(location=10) in vec4 tangent;
layout(location=11) in float material;
layout(location=12) in uvec4 joints;
layout(location=13) in vec4 weights;
uniform mat4 viewProjection;
uniform float windSeconds;
uniform int skinningEnabled;
layout(std140) uniform SkinPalette
{
    mat4 boneMatrices[128]; // Four shared phase palettes; avoid large loose vertex-uniform arrays.
};
out vec3 n;
out vec4 albedo;
out vec3 instanceTint;
out vec2 texCoord;
out vec4 worldTangent;
out vec3 localPosition; // Retained only by the transform-feedback validation program.
out vec3 fireWorldPoint;
flat out int materialLayer;
void main()
{
    float phase=dot(model[3].xz,vec2(.37,.23));
    vec3 moved=p+vec3(sin(windSeconds*1.5707963+phase+p.y)*.012,0.,
                     cos(windSeconds*1.5707963+phase)*.006)*sway;
    mat3 localNormal=mat3(1);
    mat3 localTangent=mat3(1);
    if(skinningEnabled==1)
    {
        int phaseIndex=int(floor(fract(dot(model[3].xz,vec2(.137,.193)))*4.));
        ivec4 bone=ivec4(joints)+ivec4(phaseIndex*32);
        mat4 skin=boneMatrices[bone.x]*weights.x+boneMatrices[bone.y]*weights.y+
                  boneMatrices[bone.z]*weights.z+boneMatrices[bone.w]*weights.w;
        moved=(skin*vec4(p,1)).xyz; // Do not add the old procedural sway a second time.
        localTangent=mat3(skin);
        if(abs(determinant(localTangent))>.000001)
            localNormal=transpose(inverse(localTangent));
    }
    gl_Position=viewProjection*model*vec4(moved,1);
    fireWorldPoint=(model*vec4(moved,1)).xyz;
    localPosition=moved;
    mat3 linearModel=mat3(model);
    n=normalize(transpose(inverse(linearModel))*localNormal*normal);
    vec3 t=linearModel*localTangent*tangent.xyz;
    t-=n*dot(t,n);
    if(dot(t,t)<.000001)
        t=cross(abs(n.y)<.9?vec3(0,1,0):vec3(1,0,0),n);
    worldTangent=vec4(normalize(t),tangent.w*(determinant(linearModel)<0.?-1.:1.));
    albedo=vec4(color,1)*tint;
    instanceTint=tint.rgb;
    texCoord=uv;
    materialLayer=int(material);
}
)GLSL";

static const char* Fragment = R"GLSL(#version 330 core
in vec3 n;
in vec4 albedo;
in vec3 instanceTint;
in vec2 texCoord;
in vec4 worldTangent;
flat in int materialLayer;
in vec3 fireWorldPoint;
uniform int fireCount;
uniform vec4 fireLights[17];
uniform vec3 lightDirection;
uniform vec3 viewDirection;
uniform float daylight;
uniform int materialsReady;
uniform sampler2DArray colorRoughness;
uniform sampler2DArray normalHeight;
// normal strength, height-gradient scale in UV units, color contrast, dielectric specular.
uniform vec4 materialParams[5];
out vec4 color;
void main()
{
    vec3 normal=normalize(n);
    vec3 modulation=vec3(1);
    vec3 surfaceColor=albedo.rgb;
    float roughness=1.;
    float specular=0.;
    vec2 dx=dFdx(texCoord),dy=dFdy(texCoord);
    if(materialLayer>=0 && materialLayer<materialsReady && materialLayer<5)
    {
        vec3 coord=vec3(texCoord,float(materialLayer));
        vec4 base=textureGrad(colorRoughness,coord,dx,dy);
        vec4 surface=textureGrad(normalHeight,coord,dx,dy);
        vec4 params=materialParams[materialLayer];
        modulation=clamp(vec3(1)+(base.rgb*2.-1.)*params.z,vec3(.55),vec3(1.45));
        roughness=clamp(base.a,.45,1.);
        specular=params.w;
        if(materialLayer==4)
        {
            // Scorpion uses a UV atlas with absolute albedo, unlike tiled environment modulation.
            surfaceColor=pow(max(base.rgb,vec3(0)),vec3(1./2.2))*instanceTint;
            modulation=vec3(1);
            roughness=clamp(base.a,.05,1.);
        }
        // A four-texel radius limits 8-bit height quantization bands at close range.
        vec2 stepUV=max(4./vec2(textureSize(normalHeight,0).xy),max(abs(dx),abs(dy)));
        float hx0=textureGrad(normalHeight,coord-vec3(stepUV.x,0,0),dx,dy).a;
        float hx1=textureGrad(normalHeight,coord+vec3(stepUV.x,0,0),dx,dy).a;
        float hy0=textureGrad(normalHeight,coord-vec3(0,stepUV.y,0),dx,dy).a;
        float hy1=textureGrad(normalHeight,coord+vec3(0,stepUV.y,0),dx,dy).a;
        vec2 gradient=vec2(hx1-hx0,hy1-hy0)/(2.*stepUV);
        vec3 mapped=surface.xyz*2.-1.; // OpenGL tangent-space +Y, never gamma decoded.
        mapped=normalize(vec3(mapped.xy*params.x-gradient*params.y,max(mapped.z,.15)));
        vec3 t=worldTangent.xyz-normal*dot(normal,worldTangent.xyz);
        if(dot(t,t)<.000001)
            t=cross(abs(normal.y)<.9?vec3(0,1,0):vec3(1,0,0),normal);
        t=normalize(t);
        vec3 b=cross(normal,t)*worldTangent.w;
        normal=normalize(mat3(t,b,normal)*mapped);
        if(!gl_FrontFacing)
            normal=-normal;
    }
    vec3 light=normalize(lightDirection);
    float diffuse=max(dot(normal,light),0.);
    vec3 lit=surfaceColor*(.55+.45*diffuse)*mix(vec3(.48,.52,.65),vec3(1),daylight);
    for(int i=0;i<fireCount;++i)
    {
        float radius=fireLights[i].w;
        float falloff=max(0.,1.-distance(fireWorldPoint,fireLights[i].xyz)/abs(radius));
        lit+=surfaceColor*vec3(.65,.35,.10)*falloff*falloff*(1.-daylight*.7)*(radius<0.?3.:1.);
    }
    // Keep the existing display-to-linear approximation; neutral texture means preserve the palette.
    vec3 linearColor=pow(max(lit,vec3(0)),vec3(2.2))*modulation;
    vec3 halfVector=light+normalize(viewDirection);
    if(dot(halfVector,halfVector)>.000001)
    {
        float highlight=pow(max(dot(normal,normalize(halfVector)),0.),mix(48.,4.,roughness));
        linearColor+=vec3(highlight*specular*(1.-roughness)*diffuse*daylight);
    }
    color=vec4(linearColor,albedo.a);
}
)GLSL";
} // namespace environment_shaders
} // namespace tutorial
