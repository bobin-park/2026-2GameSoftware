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
uniform sampler2D sceneDepth;
uniform vec3 dustOrigin;
uniform vec2 dustSpan;
uniform float dustStrength;
uniform vec4 precipitation;
uniform vec4 heatHaze; // Strength and orthographic depth-to-height coefficients.
float rainHash(vec2 cell){
 vec3 p=fract(vec3(cell.xyx)*.1031);
 p+=dot(p,p.yzx+33.33);
 return fract((p.x+p.y)*p.z);
}
float rainStreaks(vec2 p,float scale,float speed,float layer){
 p.x+=p.y*.22;
 vec2 grid=vec2(p.x*scale,p.y*scale*.33+precipitation.y*speed);
 vec2 cell=floor(grid), f=fract(grid);
 float seed=rainHash(cell+layer);
 float center=.13+.74*rainHash(cell+layer+57.);
 float streak=1.-smoothstep(.012,.055,abs(f.x-center));
 streak*=smoothstep(.13,.25,f.y)*(1.-smoothstep(.42+seed*.28,.78+seed*.16,f.y));
 return streak*smoothstep(.57,.87,seed);
}
float snowFlakes(vec2 p,float scale,float speed,float layer){
 float time=precipitation.y;
 p.x-=sin(p.y*7.+time*.85+layer)*.018;
 vec2 grid=p*scale+vec2(-time*speed*.23,time*speed);
 vec2 cell=floor(grid), f=fract(grid);
 float seed=rainHash(cell+layer);
 vec2 center=.18+.64*vec2(rainHash(cell+layer+31.),rainHash(cell+layer+73.));
 float radius=mix(.018,.058,seed);
 return (1.-smoothstep(radius*.45,radius,length(f-center)))*smoothstep(.54,.84,seed);
}
float luma(vec3 c){return dot(c,vec3(.299,.587,.114));}
vec3 tonemap(vec3 x){return clamp((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14),0.,1.);}
float heatHeight(vec2 p,float depth){
 return dot(vec2(p.y,depth)*2.-1.,heatHaze.yz)+heatHaze.w;
}
void main(){
 vec2 source=uv;
 if(heatHaze.x>0.){
  float depth=texture(sceneDepth,uv).r;
  float height=heatHeight(uv,depth);
  float groundMask=1.-smoothstep(.12,1.7,abs(height));
  if(depth<.99999 && groundMask>0.){
   float time=precipitation.y;
   float wave=sin(uv.y*142.-time*6.2831853+sin(uv.x*18.+time*1.5707963));
   float drift=sin(uv.x*46.+uv.y*87.+time*4.712389);
   vec2 offset=vec2(1.8*wave+1.25*drift,.9*drift);
   vec2 warped=clamp(uv+offset*pixel*heatHaze.x*groundMask,pixel*.5,1.-pixel*.5);
   float warpedDepth=texture(sceneDepth,warped).r;
   float edge=abs(heatHeight(warped,warpedDepth)-height);
   if(warpedDepth<.99999) source=mix(warped,uv,smoothstep(.12,.65,edge));
  }
 }
 vec3 c=texture(sceneImage,source).rgb;
 vec3 n=texture(sceneImage,source+vec2(0,pixel.y)).rgb,s=texture(sceneImage,source-vec2(0,pixel.y)).rgb;
 vec3 e=texture(sceneImage,source+vec2(pixel.x,0)).rgb,w=texture(sceneImage,source-vec2(pixel.x,0)).rgb;
 float lo=min(luma(c),min(min(luma(n),luma(s)),min(luma(e),luma(w))));
 float hi=max(luma(c),max(max(luma(n),luma(s)),max(luma(e),luma(w))));
 // Conservative edge-aware resolve keeps fine material patterns legible.
 if(hi-lo>max(.065,hi*.22))c=mix(c,(n+s+e+w)*.25,.3);
 c+=texture(bloomImage,uv).rgb*.24;
 c=tonemap(c*1.12);
 c=mix(vec3(luma(c)),c,1.04)*vec3(1.015,1.,.975);
 if(dustStrength>0.){
  float depth=texture(sceneDepth,uv).r;
  vec3 delta=vec3(uv*2.-1.,depth*2.-1.)-dustOrigin;
  // Use the reference yaw: the XZ length is invariant under the camera's yaw rotation.
  vec2 offset=delta.x*dustSpan.x*vec2(.707107,-.707107)
             -delta.y*dustSpan.y*vec2(.408248)
             -delta.z*120.*vec2(.577350);
  float mask=depth>=.99999?1.:smoothstep(5.,24.,length(offset));
  vec3 haze=mix(vec3(.23,.16,.083),vec3(.63,.47,.25),
                clamp((dustStrength-.33)/.27,0.,1.));
  c=mix(c,haze,mask*dustStrength);
 }
 if(precipitation.x>0.){
  vec2 p=uv*vec2(pixel.y/pixel.x,1.);
  float streaks=rainStreaks(p,54.,46.,17.)*.50+rainStreaks(p,33.,34.,51.)*.30;
  vec3 overcast=mix(vec3(.035,.050,.077),vec3(.26,.34,.40),precipitation.z);
  c=mix(c,overcast,precipitation.x*.19);
  c+=vec3(.44,.58,.70)*streaks*precipitation.x*(.38+.62*precipitation.z);
 }
 if(precipitation.w>0.){
  vec2 p=uv*vec2(pixel.y/pixel.x,1.);
  float flakes=snowFlakes(p,44.,3.1,13.)*.52+snowFlakes(p,23.,3.9,47.)*.80;
  c=mix(c,vec3(.43,.49,.55),precipitation.w*.095);
  c=mix(c,vec3(.92,.96,1.),clamp(flakes*precipitation.w,0.,1.));
 }
 c*=1.-.13*smoothstep(.2,.72,length(uv-.5));
 outputColor=vec4(pow(max(c,vec3(0)),vec3(1./2.2)),1);
})GLSL";
} // namespace shaders
} // namespace tutorial
