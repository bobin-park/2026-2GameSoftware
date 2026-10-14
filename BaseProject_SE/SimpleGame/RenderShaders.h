#pragma once

// Shared full-screen 2D postprocessing shaders; world sprite shaders live in SpriteWorldRenderer.cpp.
namespace tutorial
{
namespace shaders
{
static const char* ScreenVertex = R"GLSL(#version 330 core
out vec2 uv;
void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);uv=p;gl_Position=vec4(p*2.-1.,0,1);}
)GLSL";
static const char* BlurFragment = R"GLSL(#version 330 core
in vec2 uv;out vec4 outputColor;
uniform sampler2D sourceImage;uniform vec2 sampleStep;uniform int extractBright;
vec3 sampleColor(vec2 p){vec3 c=texture(sourceImage,p).rgb;return extractBright==1?max(c-vec3(.85),vec3(0)):c;}
void main(){
 vec3 c=sampleColor(uv)*.227027;
 c+=(sampleColor(uv+sampleStep*1.384615)+sampleColor(uv-sampleStep*1.384615))*.316216;
 c+=(sampleColor(uv+sampleStep*3.230769)+sampleColor(uv-sampleStep*3.230769))*.070270;
 outputColor=vec4(c,1);
})GLSL";
static const char* PostFragment = R"GLSL(#version 330 core
in vec2 uv;out vec4 outputColor;
uniform sampler2D sceneImage;uniform sampler2D bloomImage;uniform vec2 pixel;
float luma(vec3 c){return dot(c,vec3(.299,.587,.114));}
vec3 tonemap(vec3 x){return clamp((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14),0.,1.);}
void main(){
 vec3 c=texture(sceneImage,uv).rgb;
 vec3 n=texture(sceneImage,uv+vec2(0,pixel.y)).rgb,s=texture(sceneImage,uv-vec2(0,pixel.y)).rgb;
 vec3 e=texture(sceneImage,uv+vec2(pixel.x,0)).rgb,w=texture(sceneImage,uv-vec2(pixel.x,0)).rgb;
 float lo=min(luma(c),min(min(luma(n),luma(s)),min(luma(e),luma(w))));
 float hi=max(luma(c),max(max(luma(n),luma(s)),max(luma(e),luma(w))));
 // Conservative edge-aware resolve keeps fine material patterns legible.
 if(hi-lo>max(.065,hi*.22))c=mix(c,(n+s+e+w)*.25,.3);
 c+=texture(bloomImage,uv).rgb*.24;
 c=tonemap(c*1.12);
 c=mix(vec3(luma(c)),c,1.04)*vec3(1.015,1.,.975);
 c*=1.-.13*smoothstep(.2,.72,length(uv-.5));
 outputColor=vec4(pow(max(c,vec3(0)),vec3(1./2.2)),1);
})GLSL";
} // namespace shaders
} // namespace tutorial
