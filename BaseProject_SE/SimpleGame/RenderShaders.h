#pragma once

// Embedded shaders: the shipped executable does not depend on its working directory.
namespace tutorial
{
namespace shaders
{
static const char* WorldVertex = R"GLSL(#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 color;
layout(location=3) in float material;
uniform mat4 viewProjection;
uniform mat4 sunMatrix;
uniform bool useInstances;
layout(location=4) in mat4 instanceModel;
layout(location=8) in vec4 instanceNormal0;
layout(location=9) in vec4 instanceNormal1;
layout(location=10) in vec4 instanceNormal2;
layout(location=11) in vec4 instanceAnimation;
layout(location=12) in vec4 instanceTint;
uniform float clockTime;
out vec3 worldPosition;
out vec3 surfaceNormal;
out vec3 tint;
out float kind;
out vec4 sunPosition;
void main(){
 vec3 p=position;
 vec3 n=normal;
 vec3 vertexTint=color;
 if(useInstances)
 {
     if(instanceAnimation.y>.5)
     {
         float legHeight=instanceAnimation.y>1.5 ? .96 : .62;
         bool leg=p.y<legHeight && abs(p.x)<.42;
         bool arm=abs(p.x)>.45 && p.y>.64 && p.y<1.45;
         if(leg||arm) p.z+=(p.x<0. ? 1. : -1.)*sin(instanceAnimation.x)*.21*(arm ? -1. : 1.);
     }
     p=(instanceModel*vec4(p,1.)).xyz;
     n=mat3(instanceNormal0.xyz,instanceNormal1.xyz,instanceNormal2.xyz)*normal;
     if(instanceTint.w>.5) vertexTint=instanceTint.rgb;
 }
 if((material>.5&&material<1.5)||(material>10.5&&material<11.5))
 {
     p.y += sin(p.x*.9+clockTime)*cos(p.z*.65+clockTime*.7)*.06;
 }
 if(material>11.5&&material<12.5)
 {
     float height = max(p.y-.3, 0.);
     p.x += sin(clockTime*5.+height*4.)*height*.16;
     p.z += cos(clockTime*3.7+height*5.)*height*.1;
     p.y += sin(clockTime*7.+p.x*3.)*height*.07;
 }
 if(material>1.5&&material<2.5)p.x+=sin(clockTime*1.3+p.z*.6)*.12;
 worldPosition=p;surfaceNormal=n;tint=vertexTint;kind=material;
 sunPosition=sunMatrix*vec4(p,1);gl_Position=viewProjection*vec4(p,1);
})GLSL";
static const char* WorldFragment = R"GLSL(#version 330 core
in vec3 worldPosition;in vec3 surfaceNormal;in vec3 tint;in float kind;in vec4 sunPosition;
uniform sampler2D shadowMap;
uniform float clockTime;
uniform float lanternLit;
uniform float daylight;
uniform vec3 sunDirection;
uniform float sunIntensity;
uniform bool shadowsEnabled;
out vec4 outputColor;
float hash(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}
float noise(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);
 return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+vec2(1)),f.x),f.y);}
float visibility(vec3 n){
 if(!shadowsEnabled)return 1.;
 vec3 p=sunPosition.xyz/sunPosition.w*.5+.5;
 if(p.z<=0.||p.z>=1.||any(lessThan(p.xy,vec2(0)))||any(greaterThan(p.xy,vec2(1))))return 1.;
 float bias=max(.00045*(1.-dot(n,normalize(sunDirection))),.00012);
 vec2 texel=1./vec2(textureSize(shadowMap,0));float light=0.;
 for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++)
  light+=p.z-bias<=texture(shadowMap,p.xy+vec2(x,y)*texel*1.25).r?1.:0.;
 return light/9.;
}
void main(){
 vec3 p=worldPosition,n=normalize(surfaceNormal),base=tint;
 int m=int(kind+.5);
 vec2 uv=abs(n.y)>.5?p.xz:(abs(n.x)>.5?p.zy:p.xy);
 if(m==4){base*=.86+.25*noise(p.xz*.8)+.09*noise(p.xz*8.);}
 if(m==5){
  vec2 q=uv*1.8;q.x+=mod(floor(q.y),2.)*.5;vec2 f=fract(q);
  float grout=1.-smoothstep(.025,.075,min(min(f.x,1.-f.x),min(f.y,1.-f.y)));
  base*=mix(.87+.22*hash(floor(q)),.62,grout);
 }
 if(m==6){base*=.93+.12*noise(uv*10.);}
 if(m==7){
  float grain=sin(uv.y*5.+noise(uv*vec2(2.,.22))*7.);
  float seam=1.-smoothstep(.015,.06,min(fract(uv.x*2.),1.-fract(uv.x*2.)));
  base*=.92+.07*grain-seam*.24;
 }
 if(m==8){
  vec2 q=p.xz*2.;q.x+=mod(floor(q.y),2.)*.5;vec2 f=fract(q);
  base*=.82+.23*hash(floor(q));base*=mix(.68,1.,smoothstep(.02,.09,min(f.x,f.y)));
 }
 if(m==9)base*=.77+.35*noise(uv*3.);
 float diffuse=max(dot(n,normalize(sunDirection)),0.)*sunIntensity;
 float shade=visibility(n);
 vec3 c=base*(vec3(.30,.37,.34)+vec3(.88,.73,.50)*diffuse*shade);
 if(m==1){
  vec2 lake=(p.xz-vec2(29,-13))/vec2(10.3,15.3);
  float edge=length(lake);
  float wave=sin(p.x*2.1+p.z*1.2+clockTime*1.8);
  float foam=smoothstep(.89,.99,edge)*(.5+.5*sin(edge*145.-clockTime*2.));
  c=mix(vec3(.06,.27,.31),vec3(.2,.53,.5),clamp(edge,0.,1.));
  c+=vec3(.24,.38,.32)*pow(max(wave,0.),24.)+vec3(.5,.62,.47)*foam;
  c*=.65+.35*shade;
 }
 if(m==3||m==10)c=base*2.3;
 if(m==11)
 {
     float wave = sin(p.x*2.1+p.z*1.2+clockTime*1.8);
     float ripple = sin(length(fract(p.xz*.25)-.5)*38.-clockTime*3.);
     c = vec3(.08,.35,.42) + vec3(.12,.24,.2)*pow(max(wave,0.),18.);
     c += vec3(.025,.045,.045)*ripple;
     c *= .65+.35*shade;
 }
 if(m==12)
 {
     float flicker = noise(vec2(p.x*7.,p.y*5.-clockTime*4.));
     c = mix(vec3(2.8,.35,.025),vec3(3.8,2.5,.4),clamp(1.-p.y*.5+flicker*.3,0.,1.));
 }
 if(m!=3&&m!=10&&m!=12)c*=mix(vec3(.20,.27,.43),vec3(1.),daylight);
 float glow=exp(-dot(p.xz,p.xz)*.045)*lanternLit;
 c+=vec3(.52,.22,.025)*glow;
 float fog=smoothstep(45.,125.,length(p.xz))*.30;
 c=mix(c,vec3(.49,.62,.51),fog);
 outputColor=vec4(c,1);
})GLSL";
static const char* ShadowFragment = R"GLSL(#version 330 core
in float kind;
void main(){if((kind>.5&&kind<1.5)||(kind>2.5&&kind<3.5)||kind>9.5)discard;}
)GLSL";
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
static const char* ParticleVertex = R"GLSL(#version 330 core
layout(location=0) in vec3 position;layout(location=1) in vec3 texcoord;
layout(location=2) in vec3 color;layout(location=3) in float frame;
uniform mat4 viewProjection;
out vec2 uv;out vec3 tint;
void main(){vec2 cell=vec2(mod(frame,4.),floor(frame/4.));uv=(cell+texcoord.xy)/4.;tint=color;gl_Position=viewProjection*vec4(position,1);}
)GLSL";
static const char* ParticleFragment = R"GLSL(#version 330 core
in vec2 uv;in vec3 tint;uniform sampler2D spriteAtlas;out vec4 outputColor;
void main(){vec4 c=texture(spriteAtlas,uv);if(c.a<.015)discard;outputColor=vec4(c.rgb*tint,c.a);}
)GLSL";
} // namespace shaders
} // namespace tutorial
