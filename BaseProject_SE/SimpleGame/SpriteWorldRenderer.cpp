#include "stdafx.h"
#include "GrizzlyAnimation.h"
#include "SpriteWorldRenderer.h"
#include "SpriteAtlasLayout.h"
#include "SpriteWorldLayout.h"
#include "SpriteWalkSheet.h"
#include "TailAnimation.h"
#include "RiverLayout.h"
#include "HomeSpriteLayout.h"
#include "FirstLevel.h"
#include "CraftingPropAnchors.h"
#include "WinterPropAnchors.h"
#include "WeatherPropAnchors.h"
#include "DayNightShadowController.h"
#include "DrawCallCounter.h"
#include "GpuProfiler.h"
#include "CameraView.h"
#include <Windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <cstddef>
#include <iostream>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace tutorial
{
namespace
{
const char* VertexSource = R"(#version 330 core
layout(location=0) in vec2 corner;
layout(location=1) in vec4 anchor;
layout(location=2) in vec4 axisRight;
layout(location=3) in vec4 axisUp;
layout(location=4) in vec4 tint;
layout(location=5) in vec2 walk;
uniform mat4 viewProjection;
uniform vec4 walkRects[72];
uniform vec2 walkSizes[72];
out vec2 uv;
out vec3 worldPoint;
out vec4 shade;
flat out float kind;
flat out float tile;
flat out float crop;
flat out vec2 walking;
void main(){
 vec2 shape=corner;
 if(walk.y>.5){
  int frame=clamp(int(walk.y)-1,0,8)*8+int(mod(walk.x,8.));
  shape*=walkSizes[frame];
 }
 worldPoint=anchor.xyz+axisRight.xyz*shape.x+axisUp.xyz*shape.y;
 gl_Position=viewProjection*vec4(worldPoint,1);
 uv=vec2(corner.x+.5,corner.y);
 shade=vec4(tint.rgb,axisUp.w); kind=anchor.w; tile=axisRight.w; crop=tint.w;
 walking=walk;
}
)";
const char* FragmentSource = R"(#version 330 core
in vec2 uv; in vec3 worldPoint; in vec4 shade;
flat in float kind; flat in float tile;
flat in float crop;
flat in vec2 walking;
uniform sampler2D atlas;
uniform sampler2DArray walkSheets;
uniform sampler2D tailParts;
uniform sampler2DArray biomeSheets;
uniform sampler2D riverWater, riverBanks;
uniform sampler2D homeSheets;
uniform sampler2D fireSheet, torchSheet;
uniform sampler2D grizzlySheet;
uniform int fireCount;
uniform vec4 fireLights[17];
uniform vec4 homeRects[2];
uniform vec4 riverRects[16];
uniform vec4 biomeRects[12];
uniform vec4 tailRects[6];
uniform vec4 walkRects[72];
uniform vec4 atlasRects[16];
uniform float clockTime, daylight, groundSaturation;
uniform vec2 groundWeather; // Wetness, snow cover.
uniform vec3 nightObserver;
out vec4 color;
float terrainHash(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}
float terrainNoise(vec2 p){
 vec2 cell=floor(p),f=fract(p); f=f*f*(3.-2.*f);
 return mix(mix(terrainHash(cell),terrainHash(cell+vec2(1,0)),f.x),
            mix(terrainHash(cell+vec2(0,1)),terrainHash(cell+vec2(1,1)),f.x),f.y);
}
vec3 biomeWeight(int mask,ivec2 offset){
 int divisor[9]=int[9](1,3,9,27,81,243,729,2187,6561);
 int biome=(mask/divisor[(offset.y+1)*3+offset.x+1])%3;
 return vec3(biome==0 ? 1. : 0.,biome==1 ? 1. : 0.,biome==2 ? 1. : 0.);
}
vec3 terrainLighting(vec3 palette,float groundGain,float earthMix){
 return mix(palette*groundGain,vec3(.56,.53,.34),earthMix);
}
const vec3 sandPalette=vec3(.695,.555,.32);
const vec3 grassPalette=vec3(.445,.545,.31);
const vec3 forestPalette=vec3(.27,.37,.215);
vec3 terrainPalette(vec3 weight){
 return sandPalette*weight.x+grassPalette*weight.y+forestPalette*weight.z;
}
float terrainTextureDetail(vec2 uvGround,float layer){
 vec3 texel=textureLod(biomeSheets,vec3(uvGround,layer),0.).rgb;
 return max(0.,dot(texel,vec3(.2126,.7152,.0722))-.20)*.034;
}
vec3 blendTerrainEdge(vec2 point,vec2 seedShift,int mask,float groundGain,float earthMix){
 // The same world-space displacement is evaluated from both sides of a chunk face.
 vec2 local=mod(point+50.,32.)-16.;
 vec2 warp=vec2(terrainNoise(point*.15+seedShift),
                terrainNoise(point*.15+seedShift+vec2(37.4,19.1)))-.5;
 vec2 ragged=vec2(terrainNoise(point*.85+seedShift),
                  terrainNoise(point*.85+seedShift+vec2(11.,23.)))-.5;
 vec2 warped=local+warp*3.4+ragged*1.05;
 ivec2 side=ivec2(warped.x<0. ? -1 : 1,warped.y<0. ? -1 : 1);
 vec2 amount=smoothstep(vec2(12.),vec2(20.),abs(warped));
 vec3 weight=mix(mix(biomeWeight(mask,ivec2(0)),biomeWeight(mask,ivec2(side.x,0)),amount.x),
                 mix(biomeWeight(mask,ivec2(0,side.y)),biomeWeight(mask,side),amount.x),amount.y);
 float secondary=max(min(weight.x,weight.y),min(max(weight.x,weight.y),weight.z));
 float edge=smoothstep(0.,.08,secondary);
 if(edge<=0.) return terrainLighting(terrainPalette(weight),groundGain,earthMix);
 // Keep the same base shading as the surrounding ground. The atlas adds only
 // a little surface detail so its painted shadows cannot darken the whole band.
 vec2 uvGround=point/16.;
 float textureDetail=0.;
 if(weight.x>0.) textureDetail+=weight.x*terrainTextureDetail(uvGround,0.);
 if(weight.y>0.) textureDetail+=weight.y*terrainTextureDetail(uvGround,1.);
 if(weight.z>0.) textureDetail+=weight.z*terrainTextureDetail(uvGround,2.);
 // Dry, sunlit soil bridges the large value difference at desert/forest edges.
 // Fade it out on both sides so it does not become a separate strip.
 float dryFringe=smoothstep(0.,.28,weight.x)*smoothstep(0.,.24,weight.z);
 vec3 forest=mix(forestPalette,vec3(.46,.49,.30),dryFringe);
 earthMix=mix(earthMix,max(earthMix,.32),dryFringe);
 vec3 palette=sandPalette*weight.x+grassPalette*weight.y+forest*weight.z;
 return terrainLighting(palette,groundGain,earthMix)+vec3(textureDetail*edge);
}
void main(){
 vec4 c=shade;
 bool fire=kind>12.5 && kind<13.5;
 if(kind==18.){
  float light=0.;
  for(int i=0;i<fireCount;++i){
   if(fireLights[i].w<0.){
    float strength=1.-distance(worldPoint,fireLights[i].xyz)/abs(fireLights[i].w);
    light=max(light,smoothstep(.15,.65,strength));
   }
  }
  vec2 p=abs(uv-.5)*2.;
  float arms=min(max(p.x*5.,p.y),max(p.x,p.y*5.));
  float pulse=.48+.52*pow(.5+.5*sin(clockTime*4.+crop),4.);
  float alpha=(1.-smoothstep(.1,.9,arms))*pulse*light;
  if(alpha<.02) discard;
  color=vec4(.68,.91,1.,alpha);
  return;
 }
 if(kind==17.){
  vec2 p=2.*uv-1.;
  float d;
  vec3 ink;
  if(tile<.5){
   float width=mix(.64,.04,smoothstep(-.25,.91,p.y));
   d=max(length(vec2(p.x/width,(p.y+.03)/.90))-1.,-1.);
   ink=mix(vec3(.16,.62,.98),vec3(.85,.98,1.),1.-smoothstep(.02,.23,length(p-vec2(-.19,-.23))));
  }else if(tile<1.5){
   float bar=max(abs(p.x-.11*p.y)-(.15+.09*p.y),abs(p.y-.31)-.52);
   d=min(bar,length(p-vec2(-.07,-.59))-.20);
   ink=mix(vec3(1.,.48,.10),vec3(1.,.94,.46),clamp(uv.y,0.,1.));
  }else if(tile>2.5){
   d=length(p)-.87;
   vec2 q=vec2(abs(p.x),p.y);
   float eyes=length(q-vec2(.29,.11))-.085;
   float brows=max(abs(q.x-.31)-.19,abs(q.y-.32-.55*(q.x-.31))-.068);
   float mouth=max(abs(p.x)-.34,abs(p.y+.22+1.22*p.x*p.x)-.067);
   ink=mix(vec3(1.,.65,.43),vec3(.28,.10,.075),1.-smoothstep(-.04,.04,min(mouth,min(eyes,brows))));
  }else{
   float a=atan(p.y,p.x);
   d=length(p)-(.66+.20*cos(5.*a));
   ink=mix(shade.rgb,vec3(1.,.82,.24),1.-smoothstep(.18,.27,length(p)));
  }
  float aa=max(.015,fwidth(d));
  float opacity=1.-smoothstep(-aa,aa,d);
  if(opacity<.02) discard;
  color=vec4(ink,shade.a*opacity);
  return;
 }
 if(kind>15.5){
  vec2 local=vec2(uv.x,1.-uv.y);
  if(crop>.5) local.x=1.-local.x;
  local=clamp(local,vec2(.5/256.),vec2(1.-.5/256.));
  vec2 cell=vec2(mod(tile,8.),floor(tile/8.));
  c*=texture(grizzlySheet,(cell+local)/vec2(8.,12.));
  if(c.a<.10) discard;
 }else if(kind>14.5){
  // Bounded prototype ground telegraphs; same quad batch, no transient GPU geometry.
  vec2 q=(uv-.5)*2.;
  float d=length(q);
  if(d>1.) discard;
  if(tile>0.5 && tile<1.5 && q.y/max(d,.001)<.15) discard;
  float outline=step(.90,d);
  float crossMark=tile>1.5 && tile<2.5 ? step(min(abs(q.x),abs(q.y)),.035) : 0.;
  if(tile>2.5 && outline<.5) discard;
  c.a*=max(.12,max(outline,crossMark));
 }else if(fire){
  if(tile>.5){
   // Hand-drawn handheld flame: flat ink silhouette, not the campfire's volume bake.
   float y=(uv.y-.12)/.76;
   if(y<0. || y>1.) discard;
   float sway=sin(clockTime*7.+y*5.)*.035*y;
   float center=.5+sway+sin(y*6.)*.055;
   float width=.27*pow(sin(y*3.14159265),.70)*(1.-.45*y);
   float edge=abs(uv.x-center);
   if(edge>width) discard;
   c=vec4(.22,.10,.035,1.);
   if(edge<width-.018) c=vec4(1.,.55,.10,1.);
   if(y<.70 && edge<width*.57) c=vec4(1.,.88,.36,1.);
   if(y<.37 && edge<width*.28) c=vec4(1.,.97,.72,1.);
  }else{
   // Anchor the base of the volume bake and let the upper flame sway.
   vec2 source = vec2(uv.x, uv.y * 1.45);
   float phase = crop;
   float time = clockTime + phase;
   float lean = .032 * sin(time * 4.2 + source.y * 3.5) + .016 * sin(time * 7.1 - source.y * 5.);
   source.x -= lean * source.y;
   float frame = mod(time * 6., 16.);
   int a = int(floor(frame));
   int b = (a + 1) % 16;
   vec2 local = clamp(vec2(source.x, 1. - source.y), vec2(.004), vec2(.996));
   vec4 first = texture(fireSheet, (vec2(a % 4, a / 4) + local) / 4.);
   vec4 next = texture(fireSheet, (vec2(b % 4, b / 4) + local) / 4.);
   // Interpolate alpha-weighted colors to keep thin wisps from darkening between frames.
   float flameAlpha = mix(first.a, next.a, fract(frame));
   vec3 flame = mix(first.rgb * first.a, next.rgb * next.a, fract(frame)) / max(flameAlpha, .001);
   flameAlpha *= (1. - smoothstep(.94, 1., source.y)) * smoothstep(0., .07, source.x) *
                 (1. - smoothstep(.93, 1., source.x));

   float emberAlpha = 0.;
   float pixelSize = min(.028, max(fwidth(uv.x), fwidth(uv.y)) * .65);
   for (int i = 0; i < 3; ++i)
   {
    float lane = float(i);
    float cycle = time * (.74 + lane * .14) + lane * .37;
    float age = fract(cycle);
    float seed = fract(sin(floor(cycle) * 17.31 + lane * 43.27 + phase) * 4375.91);
    vec2 position = vec2(.5 + (seed - .5) * (.22 + .47 * age) + .035 * sin(age * 6. + lane),
                         .32 + age * (.50 + seed * .11));
    float distanceToEmber = length((uv - position) * vec2(1., 1.3));
    float coverage = 1. - smoothstep(.004, .012 + pixelSize, distanceToEmber);
    emberAlpha = max(emberAlpha, coverage * smoothstep(0., .15, age) *
                     (1. - smoothstep(.48, 1., age)) * .75);
   }
   float opacity = flameAlpha + emberAlpha * (1. - flameAlpha);
   if (opacity < .01) discard;
   vec3 ember = vec3(1., .73, .32);
   c = vec4((flame * flameAlpha + ember * emberAlpha * (1. - flameAlpha)) / opacity, opacity);
  }
 }else if(kind>13.5){
  c*=texture(torchSheet,vec2(uv.x,1.-uv.y));
  if(c.a<.05) discard;
 }else if(kind>0.5 && kind<1.5){
  vec4 rect=atlasRects[clamp(int(tile+.5),0,15)];
  vec2 local=vec2(uv.x,1.-uv.y);
  if(crop==1.) local.y=mix(.64,1.,local.y);
  if(crop==2.) local.y*=.64;
  if(walking.y>.5){
   int clip=clamp(int(walking.y)-1,0,8);
   rect=walkRects[clip*8+int(mod(walking.x,8.))];
   if(walking.x>=8.) local.x=1.-local.x;
   c*=texture(walkSheets,vec3(rect.xy+local*rect.zw,float(clip)));
  }else c*=texture(atlas,rect.xy+local*rect.zw);
  if(c.a<.12) discard;
 }else if(kind>1.5 && kind<2.5){
  float d=length((uv-vec2(.5))*2.);
  c.a*=1.-smoothstep(.35,1.,d);
  if(c.a<.01) discard;
 }else if(kind>2.5 && kind<3.5){
  c=shade*texture(riverWater,worldPoint.xz/16.);
  float ripple=sin(worldPoint.x*2.+worldPoint.z*3.+clockTime*1.4);
  c.rgb+=vec3(.04,.055,.045)*smoothstep(.92,1.,ripple);
 }else if(kind>11.5){
  // Continuous world-space patches: no per-tile border or detailed painted grass repeat.
  vec2 shift=tile>=3. ? vec2(tile*.71,tile*.39) : vec2(0.);
  float broad=terrainNoise(worldPoint.xz*.12+shift);
  float detail=terrainNoise(worldPoint.xz*.65+shift);
  float groundGain=.94+.08*broad+.025*(detail-.5);
  float earthMix=tile>=3. ? smoothstep(.47,.82,broad)*.70 : 0.;
  if(crop>0.){
   c.rgb=blendTerrainEdge(worldPoint.xz,shift,int(crop),groundGain,earthMix);
  }else{
   if(crop<0.){
    int biome=int(-crop)-1;
    c.rgb=terrainPalette(vec3(biome==0 ? 1. : 0.,biome==1 ? 1. : 0.,biome==2 ? 1. : 0.));
   }
   c.rgb=terrainLighting(c.rgb,groundGain,earthMix);
  }
  float luminance=dot(c.rgb,vec3(.299,.587,.114));
  c.rgb=mix(vec3(luminance),c.rgb,groundSaturation);
  if(groundWeather.x>0.){
   float sheen=smoothstep(.50,.84,broad*.55+detail*.45);
   vec3 wet=c.rgb*vec3(.67,.73,.76)+vec3(.10,.13,.15)*sheen;
   c.rgb=mix(c.rgb,wet,groundWeather.x);
  }
  if(groundWeather.y>0.){
   // Use unshifted world coordinates so snow patches cross tile and biome seams.
   float drift=terrainNoise(worldPoint.xz*.24)*.72+terrainNoise(worldPoint.xz*1.25)*.28;
   float coverage=smoothstep(.2,.8,groundWeather.y*1.5+drift-.72);
   vec3 powder=mix(vec3(.72,.80,.86),vec3(.94,.96,.98),drift);
   c.rgb=mix(c.rgb,powder,coverage);
  }
 }else if(kind>10.5){
  vec2 q=abs(uv-vec2(.5));
  float edge=max(q.x,q.y);
  float grain=sin(uv.x*53.+sin(uv.y*31.))*sin(uv.y*47.);
  c.rgb*=mix(.86,1.12,grain*.5+.5);
  if(edge>.44) c.rgb*=.45;
  else c.rgb*=mix(.78,1.,smoothstep(.06,.18,abs(fract(uv.y*4.)-.5)));
 }else if(kind>9.5){
  vec4 rect=homeRects[clamp(int(tile),0,1)];
  c*=texture(homeSheets,rect.xy+vec2(uv.x,1.-uv.y)*rect.zw);
  if(c.a<.12) discard;
 }else if(kind>8.5){
  vec4 rect=riverRects[clamp(int(tile),0,15)];
  c*=texture(riverBanks,rect.xy+vec2(uv.x,1.-uv.y)*rect.zw);
  if(c.a<.5) discard;
 }else if(kind>7.5){
  c*=texture(biomeSheets,vec3(worldPoint.xz/16.,tile));
 }else if(kind>6.5){
  int index=clamp(int(tile),0,11);
  vec4 rect=biomeRects[index];
  c*=texture(biomeSheets,vec3(rect.xy+vec2(uv.x,1.-uv.y)*rect.zw,float(index/4+3)));
  if(c.a<.12) discard;
 }else if(kind>5.5){
  vec4 rect=tailRects[clamp(int(tile),0,5)];
  c*=texture(tailParts,rect.xy+vec2(uv.x,1.-uv.y)*rect.zw);
  if(c.a<.5) discard;
  // Match tail fur median (201,92,38) to body-motion fur (167,76,42).
  // Exclude cream tips and black ink; correct before the shared daylight/gamma pass.
  float furMask=smoothstep(.12,.30,c.r)*(1.-smoothstep(.62,.78,c.g/max(c.r,.001)));
  c.rgb*=mix(vec3(1.),vec3(.830846,.826087,1.105263),furMask);
 }else if(kind>4.5){
  float edge=abs(uv.x-.5);
  float width=mix(.4,.28,uv.y);
  if(edge>width) discard;
  c.rgb=mix(c.rgb,vec3(.08,.055,.035),step(width-.045,edge));
 }else if(kind>3.5){
  float d=length((uv-vec2(.5,.4))*vec2(2.5,1.8));
  c=vec4(1.,.55+.2*sin(clockTime*7.),.08,(1.-smoothstep(.2,.9,d))*.85);
  if(c.a<.01) discard;
 }else{
  float grain=sin(worldPoint.x*7.1+sin(worldPoint.z*3.2))*sin(worldPoint.z*8.3);
  c.rgb*=.97+.025*grain;
 }
 if(!fire){
  float day=smoothstep(0.,.26,daylight);
  vec3 illumination=vec3(1.);
  if(day<1.){
   vec2 offset=worldPoint.xz-nightObserver.xz;
   float nearby=1.-smoothstep(4.,42.25,dot(offset,offset));
   vec3 moonlight=mix(vec3(.043,.063,.102),vec3(.25,.31,.42),nearby);
   illumination=mix(moonlight,vec3(1.),day);
  }
  for(int i=0;i<fireCount;++i){
   float radius=fireLights[i].w;
   float f=max(0.,1.-distance(worldPoint,fireLights[i].xyz)/abs(radius));
   illumination+=vec3(1.18,.82,.48)*f*f*(1.-daylight*.7)*(radius<0.?1.8:1.);
  }
  c.rgb*=illumination;
 }
 color=vec4(pow(max(c.rgb,vec3(0)),vec3(2.2)),c.a);
}
)";

float SeasonalGroundSaturation(const TimeWeatherState& climate, unsigned daysPerSeason)
{
    constexpr float saturation[] = {1.f, .87f, .66f, .41f, 1.f};
    const unsigned season = static_cast<unsigned>(climate.season);
    const double day = climate.dayOfYear % daysPerSeason + climate.hour / 24.0;
    float progress = static_cast<float>(day / daysPerSeason);
    if (climate.season == Season::Winter)
    {
        // Keep the ground subdued through most of winter, then let color return toward spring.
        progress = std::max(0.f, (progress - .65f) / .35f);
    }
    progress = std::min(1.f, progress);
    const float blend = progress * progress * (3.f - 2.f * progress);
    return saturation[season] + (saturation[season + 1] - saturation[season]) * blend;
}

GLuint Compile(GLenum type, const char* source)
{
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[2048]{};
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        std::cerr << "sprite_shader_error: " << log << '\n';
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

bool LoadAtlas(GLuint& texture,
               std::uint64_t& bytes,
               const wchar_t* relativePath = L"Assets\\Sprites\\world-atlas-eyes-v5.png",
               std::vector<unsigned char>* decoded = nullptr,
               UINT* decodedWidth = nullptr,
               UINT* decodedHeight = nullptr)
{
    using Microsoft::WRL::ComPtr;
    if (decodedWidth)
    {
        *decodedWidth = 0;
    }
    if (decodedHeight)
    {
        *decodedHeight = 0;
    }
    wchar_t executable[32768]{};
    DWORD length = GetModuleFileNameW(nullptr, executable, 32768);
    if (!length || length >= 32768)
    {
        std::cerr << "sprite_atlas_load_failed stage=executable_path win32_error=" << GetLastError() << '\n';
        return false;
    }
    std::wstring path(executable, length);
    path.resize(path.find_last_of(L"\\/") + 1);
    path += relativePath;
    HRESULT initialized = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(initialized) && initialized != RPC_E_CHANGED_MODE)
    {
        std::cerr << "sprite_atlas_load_failed stage=com_initialize hresult=0x" << std::hex
                  << static_cast<unsigned long>(initialized) << std::dec << '\n';
        return false;
    }
    bool loaded = false;
    const char* stage = "wic_factory";
    HRESULT result = S_OK;
    UINT width = 0, height = 0;
    {
        ComPtr<IWICImagingFactory> factory;
        ComPtr<IWICBitmapDecoder> decoder;
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICFormatConverter> converter;
        result = CoCreateInstance(CLSID_WICImagingFactory,
                                  nullptr,
                                  CLSCTX_INPROC_SERVER,
                                  IID_PPV_ARGS(factory.GetAddressOf()));
        if (SUCCEEDED(result))
        {
            stage = "png_open";
            result = factory->CreateDecoderFromFilename(path.c_str(),
                                                        nullptr,
                                                        GENERIC_READ,
                                                        WICDecodeMetadataCacheOnLoad,
                                                        &decoder);
        }
        if (SUCCEEDED(result))
        {
            stage = "png_frame";
            result = decoder->GetFrame(0, &frame);
        }
        if (SUCCEEDED(result))
        {
            stage = "converter_create";
            result = factory->CreateFormatConverter(&converter);
        }
        if (SUCCEEDED(result))
        {
            stage = "rgba_convert";
            result = converter->Initialize(frame.Get(),
                                           GUID_WICPixelFormat32bppRGBA,
                                           WICBitmapDitherTypeNone,
                                           nullptr,
                                           0,
                                           WICBitmapPaletteTypeCustom);
        }
        if (SUCCEEDED(result))
        {
            stage = "image_size";
            result = converter->GetSize(&width, &height);
        }
        if (SUCCEEDED(result) && !SupportsSpriteAtlasDimensions(width, height))
        {
            stage = "dimension_validation";
            result = E_INVALIDARG;
        }
        if (SUCCEEDED(result))
        {
            std::vector<unsigned char> pixels(size_t(width) * height * 4);
            stage = "rgba_copy";
            result =
                converter->CopyPixels(nullptr, width * 4, static_cast<UINT>(pixels.size()), pixels.data());
            if (SUCCEEDED(result))
            {
                // Size outputs describe a successful decode in BOTH CPU and GPU paths.
                if (decodedWidth)
                {
                    *decodedWidth = width;
                }
                if (decodedHeight)
                {
                    *decodedHeight = height;
                }
                if (decoded)
                {
                    *decoded = std::move(pixels);
                    loaded = true;
                    bytes = size_t(width) * height * 4;
                }
                else
                {
                    glGenTextures(1, &texture);
                    glBindTexture(GL_TEXTURE_2D, texture);
                    glTexImage2D(GL_TEXTURE_2D,
                                 0,
                                 GL_RGBA8,
                                 width,
                                 height,
                                 0,
                                 GL_RGBA,
                                 GL_UNSIGNED_BYTE,
                                 pixels.data());
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                    Profiler::Add(PerfCounter::UploadBytes, pixels.size());
                    loaded = true;
                    bytes = pixels.size();
                }
            }
        }
    }
    if (SUCCEEDED(initialized))
        CoUninitialize();
    if (!loaded)
    {
        std::cerr << "sprite_atlas_load_failed stage=" << stage << " hresult=0x" << std::hex
                  << static_cast<unsigned long>(result) << std::dec << " width=" << width
                  << " height=" << height << '\n';
        std::wcerr << L"sprite_atlas_load_failed: " << path << L'\n';
    }
    return loaded;
}

bool LoadWalkAtlas(GLuint& texture, std::uint64_t& bytes, GLuint program)
{
    const wchar_t* paths[] = {nullptr,
                              nullptr,
                              nullptr,
                              nullptr,
                              nullptr,
                              L"Assets\\Sprites\\Walk\\hunter.png",
                              L"Assets\\Sprites\\Walk\\traveler.png"};
    std::array<std::vector<unsigned char>, 9> pixels;
    UINT widths[9]{}, heights[9]{};
    UINT arrayWidth = 0, arrayHeight = 0;
    std::array<std::array<WalkFrameRegion, 8>, 9> frames;
    // One authored 4x4 PNG; keep walk/idle as two slices of the existing GPU array.
    GLuint combinedUnused = 0;
    std::uint64_t combinedBytes = 0;
    std::vector<unsigned char> combined;
    UINT combinedWidth = 0, combinedHeight = 0;
    if (!LoadAtlas(combinedUnused,
                   combinedBytes,
                   L"Assets\\Sprites\\MonkeyParts\\body-motion.png",
                   &combined,
                   &combinedWidth,
                   &combinedHeight) ||
        combinedHeight == 0 || combinedHeight % 2 != 0 || combinedWidth == 0 || combinedWidth > 2048 ||
        combinedHeight > 4096)
    {
        return false;
    }
    const size_t halfBytes = size_t(combinedWidth) * (combinedHeight / 2) * 4;
    pixels[7].assign(combined.begin(), combined.begin() + halfBytes);
    pixels[8].assign(combined.begin() + halfBytes, combined.end());
    widths[7] = widths[8] = combinedWidth;
    heights[7] = heights[8] = combinedHeight / 2;
    combined.clear();
    combined.shrink_to_fit();
    for (int clip = 0; clip < 9; ++clip)
    {
        GLuint unused = 0;
        if (clip < 7 && !paths[clip])
            continue;
        std::uint64_t decodedBytes = 0;
        if ((clip < 7 &&
             !LoadAtlas(unused, decodedBytes, paths[clip], &pixels[clip], &widths[clip], &heights[clip])) ||
            widths[clip] > 2048 || heights[clip] > 2048 ||
            !MeasureWalkSheet(pixels[clip], widths[clip], heights[clip], frames[clip]))
        {
            std::cerr << "walk_sheet_invalid clip=" << clip << '\n';
            return false;
        }
        arrayWidth = std::max(arrayWidth, widths[clip]);
        if (clip == 8)
            AlignIdleSheet(frames[clip], widths[clip], heights[clip]);
        if (clip == 7)
        {
            // Body-only sheet keeps its authored cell pivot, not each pose's alpha center.
            WalkFrameRegion common{int(widths[clip]), int(heights[clip]), 0, 0};
            for (int i = 0; i < 8; ++i)
            {
                const int ox = (i % 4) * widths[clip] / 4;
                const int oy = (i / 4) * heights[clip] / 2;
                const auto& box = frames[clip][i];
                common.left = std::min(common.left, box.left - ox);
                common.right = std::max(common.right, box.right - ox);
                common.top = std::min(common.top, box.top - oy);
                common.bottom = std::max(common.bottom, box.bottom - oy);
            }
            for (int i = 0; i < 8; ++i)
            {
                const int ox = (i % 4) * widths[clip] / 4;
                const int oy = (i / 4) * heights[clip] / 2;
                frames[clip][i] = {common.left + ox, common.top + oy, common.right + ox, common.bottom + oy};
            }
        }
        arrayHeight = std::max(arrayHeight, heights[clip]);
    }
    glGenTextures(1, &texture);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D_ARRAY, texture);
    glTexImage3D(GL_TEXTURE_2D_ARRAY,
                 0,
                 GL_RGBA8,
                 arrayWidth,
                 arrayHeight,
                 9,
                 0,
                 GL_RGBA,
                 GL_UNSIGNED_BYTE,
                 nullptr);
    float rects[72 * 4]{}, sizes[72 * 2]{};
    int monkeyHeight = 1;
    for (int clip = 7; clip < 9; ++clip)
    {
        for (const auto& box : frames[clip])
        {
            monkeyHeight = std::max(monkeyHeight, box.bottom - box.top);
        }
    }
    for (int clip = 0; clip < 9; ++clip)
    {
        if (clip < 7 && !paths[clip])
            continue;
        std::vector<unsigned char> layer(size_t(arrayWidth) * arrayHeight * 4, 0);
        for (UINT y = 0; y < heights[clip]; ++y)
            std::copy_n(pixels[clip].data() + size_t(y) * widths[clip] * 4,
                        widths[clip] * 4,
                        layer.data() + size_t(y) * arrayWidth * 4);
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY,
                        0,
                        0,
                        0,
                        clip,
                        arrayWidth,
                        arrayHeight,
                        1,
                        GL_RGBA,
                        GL_UNSIGNED_BYTE,
                        layer.data());
        Profiler::Add(PerfCounter::UploadBytes, layer.size());
        int maxHeight = 1;
        for (const auto& box : frames[clip])
            maxHeight = std::max(maxHeight, box.bottom - box.top);
        if (clip >= 7)
        {
            maxHeight = monkeyHeight;
        }
        for (int frame = 0; frame < 8; ++frame)
        {
            const auto& box = frames[clip][frame];
            int index = clip * 8 + frame;
            rects[index * 4] = (box.left + .5f) / arrayWidth;
            rects[index * 4 + 1] = (box.top + .5f) / arrayHeight;
            rects[index * 4 + 2] = (box.right - box.left - 1.f) / arrayWidth;
            rects[index * 4 + 3] = (box.bottom - box.top - 1.f) / arrayHeight;
            sizes[index * 2] = float(box.right - box.left) / maxHeight;
            sizes[index * 2 + 1] = float(box.bottom - box.top) / maxHeight;
        }
    }
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    bytes = std::uint64_t(arrayWidth) * arrayHeight * 4 * 9;
    glUseProgram(program);
    glUniform1i(glGetUniformLocation(program, "walkSheets"), 1);
    glUniform4fv(glGetUniformLocation(program, "walkRects[0]"), 72, rects);
    glUniform2fv(glGetUniformLocation(program, "walkSizes[0]"), 72, sizes);
    glActiveTexture(GL_TEXTURE0);
    return true;
}
} // namespace

bool SpriteWorldRenderer::Initialize()
{
    CpuScope scope(CpuMetric::ShaderCompile);
    GLuint vertex = Compile(GL_VERTEX_SHADER, VertexSource);
    GLuint fragment = Compile(GL_FRAGMENT_SHADER, FragmentSource);
    if (!vertex || !fragment)
    {
        if (vertex)
            glDeleteShader(vertex);
        if (fragment)
            glDeleteShader(fragment);
        return false;
    }
    program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        char log[2048]{};
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        std::cerr << "sprite_program_link_failed: " << log << '\n';
        Shutdown();
        return false;
    }
    if (!LoadAtlas(atlas, atlasBytes))
    {
        Shutdown();
        return false;
    }
    if (!LoadWalkAtlas(walkAtlas, walkAtlasBytes, program))
    {
        Shutdown();
        return false;
    }
    std::vector<unsigned char> tailPixels;
    UINT tailWidth = 0, tailHeight = 0;
    GLuint unused = 0;
    std::array<WalkFrameRegion, 6> tailRegions;
    if (!LoadAtlas(unused,
                   tailAtlasBytes,
                   L"Assets\\Sprites\\MonkeyParts\\tail-parts.png",
                   &tailPixels,
                   &tailWidth,
                   &tailHeight) ||
        !MeasureTailParts(tailPixels, tailWidth, tailHeight, tailRegions))
    {
        std::cerr << "tail_parts_load_failed\n";
        Shutdown();
        return false;
    }
    glGenTextures(1, &tailAtlas);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, tailAtlas);
    glTexImage2D(GL_TEXTURE_2D,
                 0,
                 GL_RGBA8,
                 tailWidth,
                 tailHeight,
                 0,
                 GL_RGBA,
                 GL_UNSIGNED_BYTE,
                 tailPixels.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    Profiler::Add(PerfCounter::UploadBytes, tailPixels.size());
    float tailRects[24]{};
    for (int i = 0; i < 6; ++i)
    {
        const auto& box = tailRegions[i];
        tailRects[i * 4] = (box.left + .5f) / tailWidth;
        tailRects[i * 4 + 1] = (box.top + .5f) / tailHeight;
        tailRects[i * 4 + 2] = (box.right - box.left - 1.f) / tailWidth;
        tailRects[i * 4 + 3] = (box.bottom - box.top - 1.f) / tailHeight;
        if (i == 2)
        {
            // Use the pale tip and its short brown transition, not the long brown shaft.
            tailRects[i * 4] += tailRects[i * 4 + 2] * .6f;
            tailRects[i * 4 + 2] *= .4f;
            // Preserve the antialiased rounded outline outside the alpha>=128 bounds.
            constexpr float padding = 2.f;
            tailRects[i * 4] -= padding / tailWidth;
            tailRects[i * 4 + 1] -= padding / tailHeight;
            tailRects[i * 4 + 2] += padding * 2 / tailWidth;
            tailRects[i * 4 + 3] += padding * 2 / tailHeight;
        }
        if (i == 1)
        {
            // Repeat only the straight interior, not the cut ends of each tiny segment.
            tailRects[i * 4] += tailRects[i * 4 + 2] * .25f;
            tailRects[i * 4 + 2] *= .5f;
        }
    }
    glUseProgram(program);
    glUniform1i(glGetUniformLocation(program, "tailParts"), 2);
    glUniform4fv(glGetUniformLocation(program, "tailRects[0]"), 6, tailRects);
    glActiveTexture(GL_TEXTURE0);
    const wchar_t* biomePaths[] = {L"Assets\\Biomes\\desert-ground-v1.png",
                                   L"Assets\\Biomes\\grassland-ground-v1.png",
                                   L"Assets\\Biomes\\forest-ground-v1.png",
                                   L"Assets\\Biomes\\desert-props-v1.png",
                                   L"Assets\\Biomes\\grassland-props-v1.png",
                                   L"Assets\\Biomes\\forest-props-v1.png"};
    glGenTextures(1, &biomeAtlas);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D_ARRAY, biomeAtlas);
    UINT biomeWidth = 0, biomeHeight = 0;
    for (int layer = 0; layer < 6; ++layer)
    {
        std::vector<unsigned char> pixels;
        UINT width = 0, height = 0;
        std::uint64_t bytes = 0;
        if (!LoadAtlas(unused, bytes, biomePaths[layer], &pixels, &width, &height) ||
            (layer > 0 && (width != biomeWidth || height != biomeHeight)))
        {
            std::cerr << "biome_atlas_load_failed layer=" << layer << '\n';
            Shutdown();
            return false;
        }
        if (layer == 0)
        {
            biomeWidth = width;
            biomeHeight = height;
            glTexImage3D(GL_TEXTURE_2D_ARRAY,
                         0,
                         GL_RGBA8,
                         width,
                         height,
                         6,
                         0,
                         GL_RGBA,
                         GL_UNSIGNED_BYTE,
                         nullptr);
        }
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY,
                        0,
                        0,
                        0,
                        layer,
                        width,
                        height,
                        1,
                        GL_RGBA,
                        GL_UNSIGNED_BYTE,
                        pixels.data());
        Profiler::Add(PerfCounter::UploadBytes, pixels.size());
        biomeAtlasBytes += pixels.size();
    }
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
    // Hand-measured normalized regions: the forest tree extends past a half-height cell.
    const float biomeRects[] = {.06f, .07f, .40f, .43f, .51f, .10f, .47f, .41f, .06f, .56f, .41f, .39f,
                                .52f, .56f, .44f, .39f, .05f, .12f, .43f, .38f, .54f, .19f, .42f, .31f,
                                .07f, .59f, .39f, .34f, .53f, .61f, .43f, .32f, .01f, .02f, .52f, .58f,
                                .52f, .21f, .47f, .38f, .01f, .61f, .48f, .35f, .50f, .65f, .49f, .31f};
    glUniform1i(glGetUniformLocation(program, "biomeSheets"), 3);
    glUniform4fv(glGetUniformLocation(program, "biomeRects[0]"), 12, biomeRects);
    glActiveTexture(GL_TEXTURE0);
    matrixLocation = glGetUniformLocation(program, "viewProjection");
    timeLocation = glGetUniformLocation(program, "clockTime");
    glActiveTexture(GL_TEXTURE4);
    if (!LoadAtlas(riverWater, riverWaterBytes, L"Assets\\Biomes\\River\\river-water-v1.png"))
    {
        Shutdown();
        return false;
    }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    std::vector<unsigned char> riverPixels;
    UINT riverWidth = 0, riverHeight = 0;
    std::array<float, 64> riverRects{};
    if (!LoadAtlas(unused,
                   riverBankBytes,
                   L"Assets\\Biomes\\River\\riverbank-parts-v1.png",
                   &riverPixels,
                   &riverWidth,
                   &riverHeight) ||
        !MeasureRiverBanks(riverPixels, riverWidth, riverHeight, riverRects))
    {
        Shutdown();
        return false;
    }
    glActiveTexture(GL_TEXTURE5);
    glGenTextures(1, &riverBanks);
    glBindTexture(GL_TEXTURE_2D, riverBanks);
    glTexImage2D(GL_TEXTURE_2D,
                 0,
                 GL_RGBA8,
                 riverWidth,
                 riverHeight,
                 0,
                 GL_RGBA,
                 GL_UNSIGNED_BYTE,
                 riverPixels.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    Profiler::Add(PerfCounter::UploadBytes, riverPixels.size());
    glUseProgram(program);
    glUniform1i(glGetUniformLocation(program, "riverWater"), 4);
    glUniform1i(glGetUniformLocation(program, "riverBanks"), 5);
    glUniform4fv(glGetUniformLocation(program, "riverRects[0]"), 16, riverRects.data());
    glActiveTexture(GL_TEXTURE6);
    if (!LoadAtlas(homeAtlas, homeAtlasBytes, L"Assets\\Sprites\\Home\\home-facilities-v1.png"))
    {
        Shutdown();
        return false;
    }
    float homeRects[8]{};
    for (int i = 0; i < 2; ++i)
    {
        const auto region = HomeSpriteRegion(i);
        homeRects[i * 4] = region.left;
        homeRects[i * 4 + 1] = region.top;
        homeRects[i * 4 + 2] = region.right - region.left;
        homeRects[i * 4 + 3] = region.bottom - region.top;
    }
    glUniform1i(glGetUniformLocation(program, "homeSheets"), 6);
    if (!LoadAtlas(fireAtlas, fireAtlasBytes, L"Assets\\Sprites\\Fire\\fire-loop.png") ||
        !LoadAtlas(torchAtlas, torchAtlasBytes, L"Assets\\Sprites\\Fire\\torch-body-2d.png"))
    {
        Shutdown();
        return false;
    }
    glUniform1i(glGetUniformLocation(program, "fireSheet"), 9);
    glUniform1i(glGetUniformLocation(program, "torchSheet"), 10);
    UINT grizzlyWidth = 0, grizzlyHeight = 0;
    if (!LoadAtlas(grizzlyAtlas,
                   grizzlyAtlasBytes,
                   L"Assets\\Sprites\\Grizzly\\grizzly-cutout-v2.png",
                   nullptr,
                   &grizzlyWidth,
                   &grizzlyHeight) ||
        grizzlyWidth != 2048 || grizzlyHeight != 3072)
    {
        std::cerr << "grizzly_atlas_init_failed expected_width=2048 expected_height=3072 width="
                  << grizzlyWidth << " height=" << grizzlyHeight << '\n';
        Shutdown();
        return false;
    }
    glUniform1i(glGetUniformLocation(program, "grizzlySheet"), 11);
    fireCountLocation = glGetUniformLocation(program, "fireCount");
    fireLightsLocation = glGetUniformLocation(program, "fireLights[0]");
    glUniform4fv(glGetUniformLocation(program, "homeRects[0]"), 2, homeRects);
    glActiveTexture(GL_TEXTURE0);
    lightLocation = glGetUniformLocation(program, "daylight");
    groundSaturationLocation = glGetUniformLocation(program, "groundSaturation");
    groundWeatherLocation = glGetUniformLocation(program, "groundWeather");
    nightObserverLocation = glGetUniformLocation(program, "nightObserver");
    glUseProgram(program);
    glUniform1i(glGetUniformLocation(program, "atlas"), 0);
    // Half-texel inset avoids linear filtering sampling the adjacent region.
    float atlasRects[16 * 4]{};
    for (int cell = 0; cell < 16; ++cell)
    {
        const auto region = SpriteAtlasRegion(cell);
        atlasRects[cell * 4] = (region.left + .5f) / 1254.f;
        atlasRects[cell * 4 + 1] = (region.top + .5f) / 1254.f;
        atlasRects[cell * 4 + 2] = (region.right - region.left - 1.f) / 1254.f;
        atlasRects[cell * 4 + 3] = (region.bottom - region.top - 1.f) / 1254.f;
    }
    glUniform4fv(glGetUniformLocation(program, "atlasRects[0]"), 16, atlasRects);
    const float corners[] = {-.5f, 0, .5f, 0, .5f, 1, -.5f, 0, .5f, 1, -.5f, 1};
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &quad);
    glBindBuffer(GL_ARRAY_BUFFER, quad);
    DrawCallCounter::BufferData(GL_ARRAY_BUFFER, sizeof(corners), corners, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    glGenBuffers(1, &buffer);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    for (GLuint i = 1; i <= 4; ++i)
    {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i,
                              4,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Instance),
                              reinterpret_cast<void*>((i - 1) * 4 * sizeof(float)));
        glVertexAttribDivisor(i, 1);
    }
    glEnableVertexAttribArray(5);
    glVertexAttribPointer(5,
                          2,
                          GL_FLOAT,
                          GL_FALSE,
                          sizeof(Instance),
                          reinterpret_cast<void*>(offsetof(Instance, walkPhase)));
    glVertexAttribDivisor(5, 1);
    glBindVertexArray(0);
    if (!environment.Initialize())
    {
        Shutdown();
        return false;
    }
    // Optional character asset: failure retains the established 2D fallback.
    playerModel.Initialize();
    return true;
}

void SpriteWorldRenderer::Shutdown()
{
    glDeleteTextures(1, &grizzlyAtlas);
    grizzlyAtlas = 0;
    grizzlyAtlasBytes = 0;
    glDeleteTextures(1, &fireAtlas);
    glDeleteTextures(1, &torchAtlas);
    fireAtlas = torchAtlas = 0;
    fireAtlasBytes = torchAtlasBytes = 0;
    environment.Shutdown();
    playerModel.Shutdown();
    glDeleteTextures(1, &homeAtlas);
    homeAtlas = 0;
    homeAtlasBytes = 0;
    glDeleteTextures(1, &riverWater);
    glDeleteTextures(1, &riverBanks);
    riverWater = riverBanks = 0;
    riverWaterBytes = riverBankBytes = 0;
    if (biomeAtlas)
        glDeleteTextures(1, &biomeAtlas);
    biomeAtlas = 0;
    biomeAtlasBytes = 0;
    if (tailAtlas)
        glDeleteTextures(1, &tailAtlas);
    tailAtlas = 0;
    tailAtlasBytes = 0;
    if (atlas)
        glDeleteTextures(1, &atlas);
    if (walkAtlas)
        glDeleteTextures(1, &walkAtlas);
    walkAtlas = 0;
    walkAtlasBytes = 0;
    if (buffer)
        glDeleteBuffers(1, &buffer);
    if (quad)
        glDeleteBuffers(1, &quad);
    if (vao)
        glDeleteVertexArrays(1, &vao);
    if (program)
        glDeleteProgram(program);
    atlas = buffer = quad = vao = program = 0;
    atlasBytes = 0;
    ground.clear();
    shadows.clear();
    sprites.clear();
    walking.clear();
    walkFrame = 0;
    walkRevision = 0;
}

void SpriteWorldRenderer::Submit(const std::vector<Instance>& batch)
{
    if (batch.empty())
        return;
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    DrawCallCounter::BufferData(GL_ARRAY_BUFFER,
                                batch.size() * sizeof(Instance),
                                batch.data(),
                                GL_STREAM_DRAW);
    DrawCallCounter::DrawArraysInstanced(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(batch.size()));
}

namespace
{
struct MenuProp
{
    EnvironmentModel kind;
    float x, y, z, scale, yaw;
};

constexpr MenuProp MenuProps[] = {
#include "StartMenuSceneLayout.inc"
};
}

bool SpriteWorldRenderer::StartMenuSceneReady() const
{
    return std::all_of(std::begin(MenuProps), std::end(MenuProps), [this](const MenuProp& prop)
    {
        return environment.HasModel(prop.kind);
    });
}

void SpriteWorldRenderer::RenderStartMenuScene(float cropX, float cropY, float seconds)
{
    GpuScope gpu(RenderPass::World);
    // Match the Blender camera's 54 mm lens, 36 mm sensor and 1600:1000 frame.
    // Apply the same crop as the baked sky and terrain.
    constexpr float eyeY = 7.25f, eyeZ = 30.f;
    constexpr float nearPlane = .1f, farPlane = 180.f;
    const float length = std::sqrt(32.f * 32.f + 3.6f * 3.6f);
    const float fy = -3.6f / length, fz = -32.f / length;
    const float yScale = 4.8f / (1.f - 2.f * cropY);
    const float depthScale = (farPlane + nearPlane) / (farPlane - nearPlane);
    const float cameraDepth = -fy * eyeY - fz * eyeZ;
    const float matrix[] = {
        3.f / (1.f - 2.f * cropX), 0, 0, 0,
        0, -fz * yScale, fy * depthScale, fy,
        0, fy * yScale, fz * depthScale, fz,
        0, (fz * eyeY - fy * eyeZ) * yScale,
        cameraDepth * depthScale - 2.f * farPlane * nearPlane / (farPlane - nearPlane), cameraDepth,
    };

    // The meadow is small and uses a perspective camera. World culling assumes orthographic projection.
    environment.BeginFrame(nullptr, Season::Spring);
    environment.SetFireLights({}, 0);
    for (const auto& prop : MenuProps)
    {
        Transform transform;
        transform.yaw = prop.yaw;
        Vec3 position{prop.x, prop.y, prop.z};
        if (prop.kind == EnvironmentModel::MenuCloudWest || prop.kind == EnvironmentModel::MenuCloudEast)
        {
            const float speed = prop.kind == EnvironmentModel::MenuCloudWest ? .48f : .34f;
            // Wrap only after the entire mesh is outside the uncropped frame.
            constexpr float edge = 25.f;
            position.x = std::fmod(prop.x + edge + seconds * speed, 2.f * edge) - edge;
        }
        else if (prop.kind == EnvironmentModel::FiberPlant || prop.kind == EnvironmentModel::MushroomPatch)
        {
            // These meshes have no per-vertex sway. Rock them at their ground pivot in the same wind cycle.
            const bool grass = prop.kind == EnvironmentModel::FiberPlant;
            const float phase = prop.x * .37f + prop.z * .23f;
            transform.pitch = std::sin(seconds * 1.5707963f + phase) * (grass ? .14f : .065f);
        }
        environment.Queue(prop.kind, SceneMatrix::FromTransform(transform), position, prop.scale);
    }
    environment.Render(matrix, {-.42f, .83f, .36f}, 1.f, seconds, {});
}

void SpriteWorldRenderer::Render(World& world, const float* matrix, float wetness, float snowCover, bool rainVisible)
{
    const auto& climate = TimeWeatherManager::Instance().State();
    const auto daysPerSeason = TimeWeatherManager::Instance().Settings().daysPerSeason;
    const float seasonDay = static_cast<float>(climate.dayOfYear % daysPerSeason + climate.hour / 24.);
    const float litterScale = climate.season == Season::Autumn ? std::min(1.f, seasonDay * 1.35f)
                              : climate.season == Season::Winter
                                  ? std::max(0.f, 1.f - seasonDay * 1.25f - snowCover) : 0.f;
    environment.BeginFrame(matrix, climate.season);
    const auto view = CameraView::AtTurn(world.cameraTurn);
    const Vec3 right = view.right;
    const Vec3 up = view.up;
    const Vec3 towardCamera = view.forward * -1.73205081f;
    const auto footDepth = [&](Vec3 feet)
    {
        return SpriteFootDepth(feet, towardCamera);
    };
    DayNightShadowController lighting;
    lighting.Update(climate);
    const auto& sun = lighting.State();
    std::array<std::array<float, 4>, 17> fireLights{};
    // Negative radius identifies a torch in the shared light uniforms.
    const float torchLightRadius = world.firstLevel && world.firstLevel->inventory.Equipped(ResourceItem::NightLantern) ? 27.f : -18.f;
    int fireCount = 0;
    enum class Emotion { Sad, Surprised, Happy, Disliked, Hot };
    const auto showEmotion = [&](Vec3 face, Emotion emotion, float t, float size)
    {
        const float fade = std::min(1.f, std::min(t * 9.f, (1.f - t) * 6.f));
        if (fade <= 0.f)
        {
            return;
        }
        const int count = emotion == Emotion::Happy ? 3 : emotion == Emotion::Sad ? 2 : 1;
        for (int i = 0; i < count; ++i)
        {
            float x = .48f;
            float y = .24f;
            float width = .52f;
            float height = .72f;
            float tilt = .10f;
            Color tint{1.f, .54f, .73f};
            if (emotion == Emotion::Sad)
            {
                const float fall = std::fmod(t * 1.6f + .48f * i, 1.f);
                x = (i ? 1.f : -1.f) * (.28f + .10f * fall);
                y = -.03f - .55f * fall * fall;
                width = .27f;
                height = .36f;
                tilt = 0.f;
            }
            else if (emotion == Emotion::Hot)
            {
                x = .60f + .23f * t;
                y = .52f - .56f * t * t;
                width = .24f;
                height = .34f;
                tilt = .25f;
            }
            else if (emotion == Emotion::Happy)
            {
                const float angle = .20f + i * 1.40f + .35f * t;
                x = .76f * std::cos(angle);
                y = .65f * std::sin(angle) + .18f * t;
                width = height = .39f;
                tilt = .30f * std::sin(angle + 4.f * t);
            }
            else
            {
                y += .25f * std::sin(3.14159f * t);
            }
            const Vec3 anchor = face + right * (size * x) + up * (size * y);
            const float icon = float(emotion == Emotion::Hot ? Emotion::Sad : emotion);
            sprites.push_back({anchor, 17, (right - up * tilt) * (width * size), icon,
                               (up + right * tilt) * (height * size), fade, tint, 0, footDepth(anchor)});
        }
    };
    bool player3DVisible = false;
    bool giftHandVisible = false;
    Vec3 residentGiftHand;
    {
        CpuScope collect(CpuMetric::SpriteCollect);
        ground.clear();
        shadows.clear();
        sprites.clear();
        if (walkRevision != world.sceneRevision)
        {
            walking.clear();
            walkRevision = world.sceneRevision;
        }
        ++walkFrame;
        auto visible = [&](Vec3 p, float radius)
        {
            float x = matrix[0] * p.x + matrix[4] * p.y + matrix[8] * p.z + matrix[12];
            float y = matrix[1] * p.x + matrix[5] * p.y + matrix[9] * p.z + matrix[13];
            float margin = radius / world.ViewZoom();
            return std::abs(x) < 1 + margin && std::abs(y) < 1 + margin;
        };
        std::map<ChunkCoordinate, Biome> edgeBiomes;
        std::map<ChunkCoordinate, int> edgeMasks;
        // Negative values select a single biome palette. Positive values pack the surrounding biomes.
        auto terrainEdge = [&](Vec3 center, std::uint32_t seed, int biomeIndex)
        {
            const auto chunk = InfiniteWorldManager::Coordinate(center);
            const float left = chunk.x * InfiniteWorldManager::ChunkSize - FirstLevel::HalfSize;
            const float top = chunk.z * InfiniteWorldManager::ChunkSize - FirstLevel::HalfSize;
            const float x = center.x - left;
            const float z = center.z - top;
            constexpr float band = 8.f;
            const float inner = InfiniteWorldManager::ChunkSize - band;
            if (x >= band && x <= inner && z >= band && z <= inner)
            {
                return -1 - biomeIndex;
            }
            const auto cached = edgeMasks.find(chunk);
            if (cached != edgeMasks.end())
            {
                return cached->second;
            }
            int mask = 0;
            int factor = 1;
            unsigned biomeKinds = 0;
            for (int dz = -1; dz <= 1; ++dz)
            {
                for (int dx = -1; dx <= 1; ++dx)
                {
                    const ChunkCoordinate neighbor{chunk.x + dx, chunk.z + dz};
                    auto found = edgeBiomes.lower_bound(neighbor);
                    if (found == edgeBiomes.end() || neighbor < found->first)
                    {
                        found = edgeBiomes.emplace_hint(
                            found, neighbor, InfiniteWorldManager::BiomeForChunk(seed, neighbor));
                    }
                    const Biome biome = found->second;
                    biomeKinds |= 1u << static_cast<unsigned>(biome);
                    mask += int(biome) * factor;
                    factor *= 3;
                }
            }
            mask = (biomeKinds & (biomeKinds - 1u)) != 0 ? mask : -1 - biomeIndex;
            edgeMasks.emplace(chunk, mask);
            return mask;
        };
        auto tile = [&](Vec3 p,
                        Color color,
                        bool water,
                        const SceneMatrix* placement = nullptr,
                        int biome = -1,
                        int terrainBiome = -1)
        {
            Vec3 center = placement ? placement->Point(p) : p;
            if (!visible(center, 6))
                return;
            p = p + Vec3{0, -.025f, -2};
            Vec3 tileRight{4, 0, 0}, tileUp{0, 0, 4};
            if (placement)
            {
                p = placement->Point(p);
                tileRight = SpriteAxis(*placement, tileRight);
                tileUp = SpriteAxis(*placement, tileUp);
            }
            ground.push_back({p,
                              water ? 3.f : 12.f,
                              tileRight,
                              float(std::max(0, biome)),
                              tileUp,
                              1,
                              water ? Color{1, 1, 1} : color,
                              terrainBiome >= 0 && !water
                                  ? float(terrainEdge(center, world.firstLevel->seed, terrainBiome))
                                  : 0.f});
        };
        const auto snailGlint = [&](const HarvestableObject& resource)
        {
            if (resource.Item() != ResourceItem::Snail || !world.firstLevel->inventory.HasTailLight() ||
                Distance(resource.position, world.player) > 14.f || !visible(resource.position, 1.f))
            {
                return;
            }
            const Vec3 point = resource.position + Vec3{0.f, .58f, 0.f};
            sprites.push_back({point, 18.f, right * .52f, 0.f, up * .52f, 1.f, {1, 1, 1},
                               resource.position.x + resource.position.z, footDepth(point)});
        };
        const float wingPhase = world.time * 10.f;
        auto bee = [&](Vec3 position, float yaw, int health, float cooldown, float deathRemaining, float hitFlash)
        {
            if (health <= 0 && deathRemaining <= 0)
            {
                return;
            }
            if (!visible(position, 2.f))
            {
                Profiler::Add(PerfCounter::InstancesCulled);
                return;
            }
            Transform pose;
            pose.yaw = yaw;
            const int wingPose = static_cast<int>(wingPhase) % 4;
            auto model = wingPose == 0 ? EnvironmentModel::BeeWingUp
                         : wingPose == 2 ? EnvironmentModel::BeeWingDown
                                         : EnvironmentModel::BeeWingMid;
            if (health <= 0)
            {
                const float elapsed = HumanNPC::BeeDeathSeconds - deathRemaining;
                const float fall = std::min(1.f, elapsed / .38f);
                const float settle = std::min(1.f, std::max(0.f, (elapsed - .38f) / .20f));
                model = elapsed < .12f ? model : EnvironmentModel::BeeDead;
                pose.pitch = .85f * fall - .48f * settle;
                position.y += .65f - .49f * fall * fall;
                position.y += .09f * std::sin(settle * 3.1415927f);
                const float fade = std::min(1.f, deathRemaining / .22f);
                pose.scale = {fade, fade, fade};
                position.y -= .16f * (1 - fade);
            }
            else
            {
                position.y += .65f + .08f * std::sin(wingPhase * .55f);
                float lunge = 0;
                if (cooldown > HumanNPC::BeeImpact)
                {
                    const float windup = std::max(0.f, HumanNPC::BeeWindupStart - cooldown) /
                                         (HumanNPC::BeeWindupStart - HumanNPC::BeeImpact);
                    if (windup >= .67f)
                    {
                        model = EnvironmentModel::BeeStingReach;
                    }
                    else if (windup >= .24f)
                    {
                        model = EnvironmentModel::BeeWindup;
                    }
                    const float thrust = std::max(0.f, (windup - .42f) / .58f);
                    lunge = -.22f * std::sin(windup * 3.1415927f) +
                            .44f * thrust * thrust * (3.f - 2.f * thrust);
                    pose.pitch = -.28f * std::sin(windup * 3.1415927f) - .18f * windup;
                    position.y += .16f * std::sin(windup * 3.1415927f);
                }
                else if (cooldown > HumanNPC::BeeRecoveryEnd)
                {
                    const float settle = (cooldown - HumanNPC::BeeRecoveryEnd) /
                                         (HumanNPC::BeeImpact - HumanNPC::BeeRecoveryEnd);
                    model = settle > .78f ? EnvironmentModel::BeeSting
                            : settle > .52f ? EnvironmentModel::BeeStingReach
                                            : EnvironmentModel::BeeRecover;
                    const float eased = settle * settle * (3.f - 2.f * settle);
                    pose.pitch = -.18f * eased;
                    lunge = .44f * eased;
                }
                position = position + Vec3{std::sin(yaw), 0, std::cos(yaw)} * lunge;
            }
            Profiler::Add(PerfCounter::InstancesVisible);
            environment.Queue(model, SceneMatrix::FromTransform(pose), position, 1.485f, hitFlash > 0.f ? Color{1.7f, .15f, .15f} : Color{1, 1, 1});
        };
        auto sprite = [&](const std::string& name,
                          int cell,
                          float size,
                          float bob = 0.f,
                          float verticalOffset = 0.f,
                          Vec3 offset = Vec3{},
                          int biomeProp = -1,
                          Color environmentTint = {1, 1, 1},
                          EnvironmentModel mesh = EnvironmentModel::Count)
        {
            const Actor* actor = world.scene.Find(name);
            if (!actor || !world.scene.IsVisible(actor->Id()))
                return;
            Vec3 p = world.scene.WorldPosition(actor->Id()) + offset;
            p.y += verticalOffset;
            // Route approved resource meshes through the existing bounded environment batches.
            const auto model = mesh == EnvironmentModel::Count ? EnvironmentModelForSprite(name, cell) : mesh;
            if (model != EnvironmentModel::Count)
            {
                if (model == EnvironmentModel::Tree && litterScale > .08f && visible(p, 3.f))
                {
                    Transform leafPose;
                    leafPose.yaw = p.x * .39f + p.z * .63f;
                    environment.Queue(EnvironmentModel::AutumnLeafLitter, SceneMatrix::FromTransform(leafPose),
                                      {p.x, .004f, p.z}, litterScale * size / 5.5f);
                }
                environment.Queue(model,
                                  world.scene.WorldMatrix(actor->Id()),
                                  p,
                                  size * (cell == 12                        ? .7f
                                          : model == EnvironmentModel::Rock ? 1.2f
                                                                            : .9f),
                                  environmentTint);
                return;
            }
            // Rock atlas entry: enlarge visuals only, preserving collision/harvest rules.
            if (cell == 11)
            {
                size *= 2.5f;
            }
            if (!visible(p, size))
            {
                Profiler::Add(PerfCounter::InstancesCulled);
                return;
            }
            Profiler::Add(PerfCounter::InstancesVisible);
            // Feet at roughly 96% of the cell height; card remains camera-facing.
            const auto& transform = world.scene.WorldMatrix(actor->Id());
            Vec3 scaleVector = SpriteAxis(transform, {1, 0, 0});
            float scale = std::sqrt(scaleVector.x * scaleVector.x + scaleVector.y * scaleVector.y +
                                    scaleVector.z * scaleVector.z);
            size *= scale;
            float walkPhase = 0, walkAmount = 0;
            const int clip = WalkClipForCell(cell);
            if (clip != 0)
            {
                auto found = walking.find(actor->Id());
                if (found == walking.end())
                {
                    WalkState state{p, 0, walkFrame};
                    state.lastSampleTime = world.time;
                    walking.emplace(actor->Id(), state);
                }
                else
                {
                    float distance = Distance(p, found->second.previous);
                    // Only actual travel enables walking; teleports do not count.
                    if (!world.paused && SpriteWalkDistance(distance))
                    {
                        if (name == "player")
                            found->second.phase = AdvanceWalkSheet(found->second.phase, distance, size * .5f);
                        found->second.lastMoveTime = world.time;
                        Vec3 direction = p - found->second.previous;
                        found->second.yaw = std::atan2(direction.x, direction.z);
                    }
                    if (distance >= 2.f)
                        found->second.lastMoveTime = -1;
                    // Hold briefly between fixed updates instead of blinking idle.
                    walkAmount = !world.paused && found->second.lastMoveTime >= 0 &&
                                         world.time - found->second.lastMoveTime < .08f
                                     ? 1.f
                                     : 0.f;
                    if (name == "player" && (!world.moving || world.neckAction.Busy()))
                        walkAmount = 0;
                    if (name != "player")
                        found->second.phase = AdvanceNpcWalk(found->second.phase,
                                                             distance,
                                                             world.time - found->second.lastSampleTime,
                                                             size * .5f,
                                                             walkAmount > 0);
                    found->second.lastSampleTime = world.time;
                    found->second.previous = p;
                    found->second.seen = walkFrame;
                    const float phase = name == "player" ? world.movementPhase : found->second.phase;
                    const float facing = name == "player" ? world.yaw : found->second.yaw;
                    walkPhase = float(WalkSheetFrame(phase, facing - view.yaw));
                    if (name != "player" && walkAmount > 0 && found->second.lastFrame != int(walkPhase))
                        Profiler::Add(PerfCounter::SpriteNpcFrameChanges);
                    found->second.lastFrame = int(walkPhase);
                }
                bob = 0;
                if (walkAmount > 0)
                    walkAmount = float(clip);
            }
            // Dedicated planted-foot idle layer, retaining the same direction/mirroring rules.
            if (cell == 16)
            {
                if (!world.moving || world.neckAction.Busy() || walkAmount == 0)
                {
                    walkPhase =
                        float(IdleSheetFrame(world.neckAction.Busy() ? 0.f : world.idleTime, world.yaw - view.yaw));
                    walkAmount = 9;
                }
            }
            bool animated = walkAmount > 0;
            if (animated && clip == 3)
                Profiler::Add(PerfCounter::SpriteBearWalkers);
            if (animated && clip == 4)
                Profiler::Add(PerfCounter::SpriteFoxWalkers);
            if (animated && clip == 6)
                Profiler::Add(PerfCounter::SpriteHunterWalkers);
            sprites.push_back({animated ? p : p + up * (bob - size * .04f),
                               biomeProp >= 0 ? 7.f : 1.f,
                               right * (animated ? size * .9f : size),
                               biomeProp >= 0 ? float(biomeProp) : float(cell),
                               up * (animated ? size * .9f : size),
                               1,
                               {1, 1, 1},
                               0,
                               footDepth(p),
                               walkPhase,
                               walkAmount});
            if (ShouldCastSpriteShadow(name, size, p, world.player, world.ViewZoom(), sun.shadowsEnabled))
            {
                float length = size * .25f;
                Vec3 offset{-sun.toSun.x * length, .015f, -sun.toSun.z * length};
                shadows.push_back({p + offset + Vec3{0, 0, -size * .13f},
                                   2,
                                   {size * .55f, 0, 0},
                                   0,
                                   {0, 0, size * .26f},
                                   .22f,
                                   {.12f, .09f, .06f},
                                   0});
            }
        };
        if (world.firstLevel)
        {
            auto& level = *world.firstLevel;
            Profiler::Set(PerfCounter::WorldSeed, level.seed);
            Profiler::Set(PerfCounter::Residents, level.residents.size());
            Profiler::Set(PerfCounter::Enemies, level.enemies.size());
            Profiler::Set(PerfCounter::Loot, level.loot.size());
            const auto facilitySprite = [&](const std::string& name, int kind, bool preview,
                                            ResourceItem decoration = ResourceItem::Count, bool gateOpen = false,
                                            float pitch = 0.f)
            {
                const Actor* actor = world.scene.Find(name);
                if (!actor || !world.scene.IsVisible(actor->Id()))
                {
                    return;
                }
                const Vec3 p = world.scene.WorldPosition(actor->Id());
                const auto model = gateOpen ? EnvironmentModel::DecorWoodenGateOpen
                                   : IsBaseDecor(decoration) ? EnvironmentModelForHeldItem(decoration)
                                   : kind == 4   ? EnvironmentModel::DryingRack
                                   : kind == 3 ? EnvironmentModel::Campfire
                                   : kind == 0 ? EnvironmentModel::Chest
                                   : kind == 1 ? EnvironmentModel::Cooking
                                               : EnvironmentModel::Garden;
                const Color tint = preview
                                       ? (level.placementValid ? Color{.55f, 1, .55f} : Color{1, .4f, .35f})
                                       : Color{1, 1, 1};
                const float size = IsBaseDecor(decoration) ? FurnitureSize(decoration).scale : 2.6f;
                auto transform = world.scene.WorldMatrix(actor->Id());
                if (pitch != 0.f)
                {
                    Transform rock;
                    rock.pitch = pitch;
                    transform = transform * SceneMatrix::FromTransform(rock);
                }
                environment.Queue(model, transform, p, size, tint, preview);
            };
            const auto queueDisplay = [&](const HomeFacility& facility, const std::string& name, bool preview)
            {
                const Actor* actor = world.scene.Find(name);
                if (!actor || !world.scene.IsVisible(actor->Id()))
                {
                    return;
                }
                const auto matrix = world.scene.WorldMatrix(actor->Id());
                constexpr float heights[] = {.278f, .748f, 1.228f};
                for (int slot = 0; slot < facility.DisplayCapacity(); ++slot)
                {
                    const auto& display = facility.storage.At(slot);
                    if (display.count > 0)
                    {
                        const float height = facility.decoration == ResourceItem::TeaTable
                                                 ? HomeFacility::TeaTableTop : heights[slot];
                        environment.QueueShelfItem(EnvironmentModelForDrop(display.item), matrix,
                                                   height * FurnitureSize(facility.decoration).scale, preview);
                    }
                }
            };
            for (const auto& facility : level.home.facilities)
            {
                const float pitch = facility.decoration == ResourceItem::RockingChair &&
                                            level.seat.facility == facility.id
                                        ? level.seat.Pitch() : 0.f;
                facilitySprite(facility.ActorName(level.seed), int(facility.kind), false,
                               facility.decoration, facility.gateOpen, pitch);
                if (facility.DisplayCapacity() > 0)
                {
                    queueDisplay(facility, facility.ActorName(level.seed), false);
                }
                if (IsPottedFlower(facility.flower))
                {
                    const Actor* actor = world.scene.Find(facility.ActorName(level.seed));
                    if (actor && world.scene.IsVisible(actor->Id()))
                    {
                        const auto matrix = world.scene.WorldMatrix(actor->Id());
                        const auto flower = EnvironmentModelForHarvest(facility.flower);
                        const float scale = FurnitureSize(facility.decoration).scale;
                        environment.Queue(flower, matrix, matrix.Point({0, .36f * scale, 0}), .78f * scale);
                    }
                }
                if (facility.kind == FacilityKind::Campfire && facility.clayPot)
                {
                    const Actor* actor = world.scene.Find(facility.ActorName(level.seed));
                    if (actor && world.scene.IsVisible(actor->Id()))
                    {
                        const Vec3 p = world.scene.WorldPosition(actor->Id());
                        if (visible(p, 3))
                        {
                            const auto matrix = world.scene.WorldMatrix(actor->Id());
                            environment.Queue(EnvironmentModel::ClayPot,
                                              matrix,
                                              p + matrix.Normal({0, .62f, 0}),
                                              2);
                        }
                    }
                }
                if (facility.kind == FacilityKind::DryingRack && facility.crop != ResourceItem::Count)
                {
                    const Actor* actor = world.scene.Find(facility.ActorName(level.seed));
                    if (actor && world.scene.IsVisible(actor->Id()))
                    {
                        const Vec3 p = world.scene.WorldPosition(actor->Id());
                        if (visible(p, 3))
                        {
                            const auto model =
                                facility.crop == ResourceItem::Banana     ? EnvironmentModel::RackBanana
                                : facility.crop == ResourceItem::Mushroom ? EnvironmentModel::RackMushroom
                                                                          : EnvironmentModel::RackSeaweed;
                            const float floor =
                                facility.crop == ResourceItem::Banana     ? crafting_props::RackBananaFloor
                                : facility.crop == ResourceItem::Mushroom ? crafting_props::RackMushroomFloor
                                                                          : crafting_props::RackSeaweedFloor;
                            const auto matrix = world.scene.WorldMatrix(actor->Id());
                            environment.Queue(model, matrix, p + matrix.Normal({0, floor * 2.6f, 0}), 2.6f);
                        }
                    }
                }
                if (facility.kind == FacilityKind::Campfire && facility.fuelSeconds > 0)
                {
                    const Actor* actor = world.scene.Find(facility.ActorName(level.seed));
                    if (actor && world.scene.IsVisible(actor->Id()))
                    {
                        const Vec3 p = world.scene.WorldPosition(actor->Id());
                        if (fireCount < static_cast<int>(fireLights.size()) - 1 && visible(p, 7.f))
                        {
                            fireLights[fireCount++] = {{p.x, p.y + .8f, p.z, 7.f}};
                        }
                        if (visible(p, 3))
                        {
                            sprites.push_back({p + up * .15f,
                                               13,
                                               right * (facility.clayPot ? 1.5f : 2.3f),
                                               0,
                                               up * (facility.clayPot ? .85f : 2.3f) * 1.45f,
                                               1,
                                               {1, 1, 1},
                                               p.x * .31f + p.z * .21f,
                                               footDepth(p) + .002f});
                        }
                    }
                }
                if (facility.kind == FacilityKind::Garden && facility.crop != ResourceItem::Count)
                {
                    const bool ready = facility.Ready(world.elapsed);
                    sprite(facility.ActorName(level.seed),
                           10,
                           ready ? 1.7f : .85f,
                           0,
                           .29f,
                           {},
                           -1,
                           ready ? Color{1, .95f, .7f} : Color{.6f, .8f, .45f},
                           EnvironmentModelForHarvest(facility.crop));
                }
            }
            const auto placement = level.PlacementItem();
            if (IsFacilityKit(placement))
            {
                facilitySprite("home/preview",
                               placement == ResourceItem::StorageKit      ? 0
                               : placement == ResourceItem::DryingRackKit ? 4
                               : placement == ResourceItem::GardenKit     ? 2
                               : placement == ResourceItem::CampfireKit   ? 3 : 1,
                               true, placement);
                if (const auto* furniture = level.home.Find(level.movingFurniture))
                {
                    queueDisplay(*furniture, "home/preview", true);
                }
            }
            const Actor* sceneryRoot = world.scene.Find("scenery");
            Actor& terrain = world.scene.Ensure("sprite_terrain", sceneryRoot->Id());
            const SceneMatrix terrainMatrix = world.scene.WorldMatrix(terrain.Id());
            if (world.scene.IsVisible(terrain.Id()))
            {
                environment.SetLake(level.cells, level.seed, terrainMatrix);
            }
            if (level.HasBaseCamp())
            {
                sprite("travel/hatch", 0, 1.f, 0, 0, {}, -1, {1, 1, 1}, EnvironmentModel::TravelHatch);
            }
            if (level.InBaseCamp(world.player))
            {
                const Vec3 center = FirstLevel::BaseCampCenter();
                const float half = level.CurrentBaseCampHalfSize();
                for (float z = -half + 2.f; z < half; z += 4.f)
                {
                    for (float x = -half + 2.f; x < half; x += 4.f)
                    {
                        tile(center + Vec3{x, 0, z}, {.49f, .58f, .34f}, false, &terrainMatrix, 1);
                    }
                }
            }
            // A fruit tree replaces its underlying obstacle visual, not its collider or resource ID.
            std::array<bool, FirstLevel::CellCount> fruitTreeCells{};
            for (const auto& resource : level.resources)
            {
                const int cell = level.CellIndex(resource.position);
                if (resource.KeepsTree() && cell >= 0 && cell < FirstLevel::CellCount)
                {
                    fruitTreeCells[cell] = true;
                }
            }
            const bool sharedBiome = level.SharesBiome();
            const bool natural = level.Terrain() == WorldTerrain::Natural;
            const int terrainVariant = natural || sharedBiome ? 3 + int(level.seed % 4093) : -1;
            for (int i = 0; i < FirstLevel::CellCount; ++i)
            {
                Vec3 p = level.CellCenter(i);
                Color color{.43f, .51f, .30f};
                if (sharedBiome)
                {
                    color = level.groundColors[i];
                }
                else if (!natural)
                {
                    color = level.layers[i] == WorldLayer::Village ? Color{.48f, .53f, .31f}
                                                                   : Color{.38f, .46f, .28f};
                    if (std::abs(p.x) < 3 || std::abs(p.z) < 3)
                        color = {.62f, .53f, .35f};
                    if (level.layers[i] == WorldLayer::Riverside)
                        color = {.56f, .54f, .35f};
                }
                if (world.scene.IsVisible(terrain.Id()))
                {
                    tile(p, color, false, &terrainMatrix, terrainVariant,
                         sharedBiome ? static_cast<int>(level.groundBiomes[i]) : -1);
                }
                if (level.cells[i] == 1 && !fruitTreeCells[i])
                {
                    const bool tree = level.IsTreeObstacle(i);
                    sprite("cell/" + std::to_string(i), tree ? 10 : 11, tree ? 5.5f : 3.8f);
                }
            }
            for (size_t i = 0; i < level.resources.size(); ++i)
            {
                const auto& resource = level.resources[i];
                if (level.InBaseCamp(resource.position) != level.InBaseCamp(world.player) ||
                    (!resource.AvailableToHarvest() && !resource.KeepsTree()))
                {
                    continue;
                }
                snailGlint(resource);
                const auto item = resource.Item();
                sprite("resource/" + std::to_string(i),
                       0,
                       resource.Aquatic() || item == ResourceItem::Stone || item >= ResourceItem::PlantFiber
                           ? 2.2f
                           : 6.f,
                       0,
                       -resource.position.y,
                       {},
                       -1,
                       {1, 1, 1},
                       EnvironmentModelForHarvest(item));
                for (unsigned fruit = 0; resource.KeepsTree() && fruit < resource.FruitCount(); ++fruit)
                    if (resource.FruitAvailable(fruit))
                        sprite("resource/" + std::to_string(i),
                               0,
                               1.1f,
                               0,
                               0,
                               resource.FruitPosition(fruit) - resource.position,
                               -1,
                               {1, 1, 1},
                               EnvironmentModelForHeldItem(item));
            }
            for (const auto& entry : level.infiniteWorld.Chunks())
            {
                const auto& chunk = entry.second;
                const Actor* owner = world.scene.Find(chunk.id);
                if (!owner || !world.scene.IsVisible(owner->Id()))
                    continue;
                const SceneMatrix chunkMatrix = world.scene.WorldMatrix(owner->Id());
                const Color legacyBiomeColors[] = {{.64f, .57f, .39f},
                                                   {.48f, .53f, .31f},
                                                   {.38f, .46f, .28f}};
                const Color chunkColor =
                    sharedBiome ? chunk.groundColor : legacyBiomeColors[int(chunk.biome)];
                for (Vec3 p : chunk.tiles)
                    tile(p, chunkColor, false, &chunkMatrix, sharedBiome ? terrainVariant : -1,
                         sharedBiome ? static_cast<int>(chunk.biome) : -1);
                if (chunk.lakeRadius > 0)
                {
                    sprite(chunk.id + "/lake",
                           0,
                           chunk.lakeRadius / .9f,
                           0,
                           0,
                           {},
                           -1,
                           {1, 1, 1},
                           EnvironmentModel::StreamLake);
                }
                if (chunk.lakeShape >= 0)
                {
                    const auto model =
                        EnvironmentModel(int(EnvironmentModel::StreamLakeWide) + chunk.lakeShape);
                    sprite(chunk.id + "/lake", 0, 1.f / .9f, 0, 0, {}, -1, {1, 1, 1}, model);
                }
                for (const auto& resource : chunk.resources)
                {
                    if (!resource.harvest.AvailableToHarvest() && !resource.harvest.KeepsTree())
                    {
                        continue;
                    }
                    snailGlint(resource.harvest);
                    bool rock = resource.kind == BasicResourceKind::Rock;
                    const int biome = static_cast<int>(chunk.biome);
                    // Species follows the existing harvest item; individual fruit slots remain unchanged.
                    const int prop = resource.kind == BasicResourceKind::FruitTree
                                         ? -1
                                         : biome * 4 + (rock         ? 1
                                                        : biome == 0 ? 3
                                                                     : 0);
                    sprite(resource.id,
                           rock ? 11 : 10,
                           resource.harvest.Aquatic() || resource.harvest.Item() >= ResourceItem::PlantFiber
                               ? 2.2f
                           : rock ? 2.4f
                                  : 6.f,
                           0,
                           (level.Terrain() >= WorldTerrain::LakeSeaweed &&
                            resource.harvest.Item() == ResourceItem::Seaweed) ||
                                   (level.Terrain() >= WorldTerrain::LakeSnails &&
                                    resource.harvest.Item() == ResourceItem::Snail)
                               ? 0.f
                               : -resource.harvest.position.y,
                           {},
                           resource.harvest.Item() >= ResourceItem::PlantFiber ? -1 : prop,
                           {1, 1, 1},
                           EnvironmentModelForHarvest(resource.harvest.Item()));
                    for (unsigned fruit = 0;
                         resource.harvest.KeepsTree() && fruit < resource.harvest.FruitCount();
                         ++fruit)
                        if (resource.harvest.FruitAvailable(fruit))
                            sprite(resource.id,
                                   0,
                                   1.1f,
                                   0,
                                   0,
                                   resource.harvest.FruitPosition(fruit) - resource.harvest.position,
                                   -1,
                                   {1, 1, 1},
                                   EnvironmentModelForHeldItem(resource.harvest.Item()));
                }
                for (const auto& human : chunk.humans)
                {
                    if (human.role == HumanRole::Civilian)
                    {
                        if (human.health > 0 && world.ActorActive(human.id) && visible(human.position, 3))
                        {
                            const bool bear = chunk.biome == Biome::Forest;
                            const bool rabbit = chunk.biome == Biome::Grassland;
                            const auto species = bear ? AnimalSpecies::Bear :
                                                 rabbit ? AnimalSpecies::Rabbit : AnimalSpecies::Meerkat;
                            const auto model = bear ? EnvironmentModel::ResidentBear
                                               : rabbit ? EnvironmentModel::ResidentRabbit
                                                        : EnvironmentModel::ResidentMeerkat;
                            Transform pose;
                            pose.position = human.position;
                            pose.yaw = human.yaw;
                            const float hip = bear ? .91f : rabbit ? .5624f : .7304f;
                            const auto variant = level.seed ^ (static_cast<unsigned>(chunk.coordinate.x) * 83u) ^
                                                 (static_cast<unsigned>(chunk.coordinate.z) * 37u);
                            const auto appearance = ResidentAppearance::Variant(species, variant);
                            environment.Queue(model, SceneMatrix::FromTransform(pose), pose.position,
                                              1.35f * appearance.size, appearance.coat, false, human.animationPhase,
                                              human.moving ? hip : 0.f);
                        }
                        continue;
                    }
                    if (human.species == MonsterSpecies::Bee)
                    {
                        if (human.health <= 0 || world.ActorActive(human.id))
                        {
                            bee(human.position, human.yaw, human.health, human.attackCooldown,
                                human.beeDeathRemaining, human.hitFlash);
                        }
                        continue;
                    }
                    if (human.health > 0 && human.species == MonsterSpecies::Pillbug)
                    {
                        const Actor* actor = world.scene.Find(human.id);
                        if (!actor || !world.scene.IsVisible(actor->Id()))
                        {
                            continue;
                        }
                        Vec3 position = world.scene.WorldPosition(actor->Id());
                        if (!visible(position, 1.65f))
                        {
                            Profiler::Add(PerfCounter::InstancesCulled);
                            continue;
                        }
                        Profiler::Add(PerfCounter::InstancesVisible);
                        const auto& attack = human.pillbug;
                        const float curl = attack.CurlAmount();
                        const float gait = std::sin(human.animationPhase * 2.f);
                        auto pose = EnvironmentModel::PillbugIdle;
                        Transform transform;
                        transform.yaw = human.yaw;
                        if (curl >= .86f)
                        {
                            pose = EnvironmentModel::PillbugBall;
                            position.y += PillbugAttack::Radius;
                            if (attack.phase == PillbugAttack::Phase::Rolling)
                            {
                                transform.pitch = attack.rollDistance / PillbugAttack::Radius;
                            }
                            else if (attack.phase == PillbugAttack::Phase::Uncurling)
                            {
                                transform.pitch = attack.restAngle * ((curl - .86f) / .14f);
                            }
                        }
                        else if (curl >= .55f)
                        {
                            pose = EnvironmentModel::PillbugCurlB;
                        }
                        else if (curl >= .23f)
                        {
                            pose = EnvironmentModel::PillbugCurlA;
                        }
                        else if (human.moving && std::abs(gait) >= .35f)
                        {
                            pose = gait > 0 ? EnvironmentModel::PillbugWalkA : EnvironmentModel::PillbugWalkB;
                        }
                        constexpr float localBallRadius = .55f;
                        constexpr float scale = PillbugAttack::Radius / localBallRadius;
                        const auto matrix = SceneMatrix::FromTransform(transform);
                        if (pose == EnvironmentModel::PillbugBall)
                        {
                            // The mesh is grounded on disk. Rotate around its center in world space.
                            position = position - matrix.Point({0, PillbugAttack::Radius, 0});
                        }
                        environment.Queue(pose, matrix, position, scale, human.hitFlash > 0.f ? Color{1.7f, .15f, .15f} : Color{1, 1, 1});
                        continue;
                    }
                    if (human.health > 0)
                    {
                        const float gait = std::sin(human.animationPhase * 2.f);
                        auto model = !human.moving || std::abs(gait) < .35f ? EnvironmentModel::ScorpionIdle
                                     : gait > 0 ? EnvironmentModel::ScorpionWalkA
                                                : EnvironmentModel::ScorpionWalkB;
                        const float cooldown = human.attackCooldown;
                        if (cooldown > HumanNPC::ScorpionImpact + .19f)
                        {
                            model = EnvironmentModel::ScorpionWindup;
                        }
                        else if (cooldown > HumanNPC::ScorpionImpact + .065f)
                        {
                            model = EnvironmentModel::ScorpionStraighten;
                        }
                        else if (cooldown > HumanNPC::ScorpionImpact)
                        {
                            model = EnvironmentModel::ScorpionThrust;
                        }
                        else if (cooldown > HumanNPC::ScorpionImpact - .12f)
                        {
                            model = EnvironmentModel::ScorpionSting;
                        }
                        else if (cooldown > HumanNPC::ScorpionImpact - .20f)
                        {
                            model = EnvironmentModel::ScorpionStraighten;
                        }
                        else if (cooldown > HumanNPC::ScorpionRecoveryEnd)
                        {
                            model = EnvironmentModel::ScorpionRecover;
                        }
                        sprite(human.id, 0, 2.5f, 0, 0, {}, -1, human.hitFlash > 0.f ? Color{1.7f, .15f, .15f} : Color{1, 1, 1}, model);
                    }
                }
            }
            const auto& boss = level.grizzly;
            const auto bossId = GrizzlyBoss::Id(level.seed);
            const auto* den = world.scene.Find(bossId + "/den");
            if (den && world.scene.IsVisible(den->Id()))
            {
                const Vec3 home = world.scene.WorldPosition(den->Id());
                auto ring = [&](const std::string& name,
                                Vec3 center,
                                float radius,
                                Vec3 forward,
                                float shape,
                                Color color,
                                float alpha)
                {
                    const auto* actor = world.scene.Find(name);
                    if (!actor || !world.scene.IsVisible(actor->Id()) || !visible(center, radius))
                    {
                        return;
                    }
                    const Vec3 planeUp = forward * (radius * 2);
                    const Vec3 planeRight{forward.z * radius * 2, 0, -forward.x * radius * 2};
                    ground.push_back({center + Vec3{0, .045f, 0} - planeUp * .5f,
                                      15,
                                      planeRight,
                                      shape,
                                      planeUp,
                                      alpha,
                                      color,
                                      0});
                };
                ring(bossId + "/den",
                     home,
                     1.3f,
                     {0, 0, 1},
                     2,
                     boss.progress >= 2 ? Color{.75f, .85f, .4f} : Color{.9f, .8f, .6f},
                     .95f);
                if (boss.Active())
                {
                    ring(bossId + "/den", home, 14, {0, 0, 1}, 3, {.85f, .72f, .42f}, .6f);
                    ring(bossId + "/warning",
                         boss.ImpactCenter(),
                         boss.Radius(),
                         boss.direction,
                         boss.pattern == GrizzlyPattern::Sweep  ? 1.f
                         : boss.pattern == GrizzlyPattern::Leap ? 2.f
                                                                : 0.f,
                         boss.stage == GrizzlyStage::Strike ? Color{1, .95f, .75f} : Color{1, .35f, .08f},
                         .85f);
                }
                const auto* actor = world.scene.Find(bossId);
                if (actor && world.scene.IsVisible(actor->Id()) &&
                    (boss.Active() || boss.deathVisualRemaining > 0))
                {
                    const Vec3 foot = world.scene.WorldPosition(actor->Id());
                    const Vec3 axis = SpriteAxis(world.scene.WorldMatrix(actor->Id()), {1, 0, 0});
                    const float actorScale = std::sqrt(axis.x * axis.x + axis.y * axis.y + axis.z * axis.z);
                    const float size = 11.4f * actorScale;
                    if (visible(foot, size))
                    {
                        Profiler::Add(PerfCounter::InstancesVisible);
                        const auto sample = SampleGrizzlySprite(boss, world.time);
                        const float flip = boss.direction.x * right.x + boss.direction.z * right.z > 0 ? 1.f : 0.f;
                        const float alpha = boss.stage == GrizzlyStage::Defeated
                                                ? std::min(1.f, boss.deathVisualRemaining / .25f)
                                                : 1.f;
                        const Color tint = boss.hitVisualRemaining > 0 ? Color{1.7f, .2f, .2f}
                                           : boss.phaseTwo             ? Color{1, .90f, .85f}
                                                                       : Color{1, 1, 1};
                        sprites.push_back(
                            {GrizzlySpriteOrigin(foot, right, up, actorScale, flip > .5f, boss.jumpHeight),
                             16,
                             right * size,
                             float(sample.Tile()),
                             up * size,
                             alpha,
                             tint,
                             flip,
                             footDepth(foot)});
                        if (sun.shadowsEnabled &&
                            SpriteShadowWithinRange(foot, world.player, world.ViewZoom()))
                        {
                            shadows.push_back({foot + Vec3{0, .015f, -.8f},
                                               2,
                                               {3.3f * actorScale, 0, 0},
                                               0,
                                               {0, 0, 1.6f * actorScale},
                                               .22f * alpha,
                                               {.12f, .09f, .06f},
                                               0});
                        }
                    }
                    else
                    {
                        Profiler::Add(PerfCounter::InstancesCulled);
                    }
                }
            }
            for (size_t i = 0; i < level.enemies.size(); ++i)
            {
                const auto& enemy = level.enemies[i];
                const std::string id = "monster/" + std::to_string(i);
                if (enemy.health <= 0 || world.ActorActive(id))
                {
                    bee(enemy.actor.position, enemy.actor.yaw, enemy.health, enemy.attackCooldown,
                        enemy.beeDeathRemaining, enemy.hitFlash);
                }
            }
            for (const auto& bag : level.loot)
            {
                const std::string id = "loot/" + std::to_string(bag.instance);
                const auto* actor = world.scene.Find(id);
                if (!actor || !world.scene.IsVisible(actor->Id()))
                {
                    Profiler::Add(PerfCounter::InstancesCulled);
                    continue;
                }
                const auto matrix = world.scene.WorldMatrix(actor->Id());
                const auto origin = world.scene.WorldPosition(actor->Id());
                int visibleItems = 0;
                for (int slot = 0; slot < Inventory::Capacity; ++slot)
                {
                    const auto& item = bag.contents.At(slot);
                    if (item.count <= 0)
                        continue;
                    const auto model = EnvironmentModelForDrop(item.item);
                    if (!environment.HasModel(model))
                        continue;
                    Vec3 position = origin;
                    // Mixed recovery containers show each stack; a single dropped stack stays centered.
                    if (visibleItems > 0)
                    {
                        position.x += ((visibleItems - 1) % 5 - 2) * .38f;
                        position.z += (.45f + (visibleItems - 1) / 5 * .38f);
                    }
                    const float size = item.item == ResourceItem::Stone ? .6f : 1.1f;
                    const Color tint = item.item == ResourceItem::RoastedBanana    ? Color{.73f, .55f, .30f}
                                       : item.item == ResourceItem::RoastedCoconut ? Color{.8f, .65f, .45f}
                                       : item.item == ResourceItem::HerbalPoultice ? Color{.94f, .89f, .74f}
                                                                                   : Color{1, 1, 1};
                    environment.Queue(model, matrix, position, size, tint);
                    ++visibleItems;
                }
                // Currency-only enemy rewards have no inventory stack: display a shared chest.
                if (visibleItems == 0)
                {
                    environment.Queue(EnvironmentModel::Chest, matrix, origin, .7f);
                }
            }
            if (level.errandActive)
                for (size_t i = 0; i < level.herbSites.size(); ++i)
                    if (!level.herbsCollected[i])
                        sprite("herb/" + std::to_string(i),
                               0,
                               1.6f,
                               0,
                               0,
                               {},
                               -1,
                               {1, 1, 1},
                               EnvironmentModelForDrop(ResourceItem::ClimateHerb));
        }
        else
        {
            for (int z = -25; z <= 25; ++z)
                for (int x = -25; x <= 25; ++x)
                {
                    const Vec3 p{x * 4.f, 0, z * 4.f};
                    bool water = std::pow((p.x - 29) / 10.3f, 2.f) + std::pow((p.z + 13) / 15.3f, 2.f) < 1;
                    tile(p, water ? Color{.28f, .43f, .42f} : Color{.48f, .49f, .27f}, water);
                }
            for (size_t i = 0; i < world.trees.size(); ++i)
                sprite("tree/" + std::to_string(i), 10, 6.f);
            for (size_t i = 0; i < world.monsters.size(); ++i)
            {
                const auto model = int(world.time * 12.f) % 2 == 0 ? EnvironmentModel::BeeWingUp
                                                                   : EnvironmentModel::BeeWingDown;
                sprite("monster/" + std::to_string(i), 0, 1.65f, 0, .65f, {}, -1, {1, 1, 1}, model);
            }
        }
        const auto& houses = world.firstLevel ? world.firstLevel->houses : world.houses;
        for (size_t i = 0; i < houses.size(); ++i)
        {
            // Match the visible footprint to the quarter-view projection of
            // the existing building, rather than using a nine-unit card everywhere.
            float size = std::max(4.5f, std::min(9.f, (houses[i].width + houses[i].depth) * .70710678f));
            sprite("house/" + std::to_string(i), 12, size);
        }
        const auto& people = world.firstLevel ? world.firstLevel->residents : world.residents;
        for (size_t i = 0; i < people.size(); ++i)
        {
            const auto name = "resident/" + std::to_string(i);
            {
                const auto species = static_cast<AnimalSpecies>(people[i].species);
                const auto model = species == AnimalSpecies::Bear ? EnvironmentModel::ResidentBear
                                   : species == AnimalSpecies::Rabbit ? EnvironmentModel::ResidentRabbit
                                   : species == AnimalSpecies::Owl ? EnvironmentModel::ResidentOwl
                                   : species == AnimalSpecies::Meerkat ? EnvironmentModel::ResidentMeerkat
                                                                       : EnvironmentModel::Count;
                if (model != EnvironmentModel::Count)
                {
                    const Actor* actor = world.scene.Find(name);
                    if (actor && world.scene.IsVisible(actor->Id()))
                    {
                        const Vec3 position = world.scene.WorldPosition(actor->Id());
                        if (visible(position, 3))
                        {
                            const auto appearance = world.firstLevel ? world.firstLevel->animals[i].appearance :
                                                    ResidentAppearance::Variant(species, static_cast<unsigned>(i));
                            const float scale = 1.35f * appearance.size;
                            auto matrix = world.scene.WorldMatrix(actor->Id());
                            auto poseModel = model;
                            float walkPhase = 0.f;
                            float walkHip = 0.f;
                            float motionWeight = 0.f;
                            const bool exchanging = world.firstLevel &&
                                                    world.firstLevel->giftExchange.resident == static_cast<int>(i) &&
                                                    world.firstLevel->giftExchange.remaining > 0.f;
                            if (exchanging)
                            {
                                const auto& exchange = world.firstLevel->giftExchange;
                                const Vec3 toward = world.player - position;
                                const float heading = world.scene.WorldYaw(actor->Id());
                                const float turn = std::remainder(std::atan2(toward.x, toward.z) - heading,
                                                                  6.2831853f);
                                const float reach = exchange.Reach();
                                Transform pose;
                                pose.position = position;
                                pose.yaw = heading + std::min(reach * 2.f, 1.f) * turn;
                                pose.pitch = .09f * reach;
                                matrix = SceneMatrix::FromTransform(pose);
                                const float hip = species == AnimalSpecies::Bear ? .91f
                                                  : species == AnimalSpecies::Rabbit ? .5624f
                                                  : species == AnimalSpecies::Owl ? .45f : .7304f;
                                walkHip = -hip;
                                walkPhase = reach;
                                residentGiftHand = matrix.Point({0, scale * hip * (1.03f + .25f * reach),
                                                                 scale * hip * (.18f + .45f * reach)});
                                giftHandVisible = true;
                            }
                            else if (world.firstLevel && world.firstLevel->speakingResident == static_cast<int>(i) &&
                                     world.firstLevel->conversationGestureRemaining > 0)
                            {
                                const float t = 1.f - world.firstLevel->conversationGestureRemaining /
                                                         FirstLevel::ConversationGestureDuration;
                                const float envelope = std::sin(t * 3.14159265f);
                                const float chuckle = std::sin(t * 6.2831853f);
                                const Vec3 towardPlayer = world.player - position;
                                const float heading = world.scene.WorldYaw(actor->Id());
                                const float turn = std::remainder(std::atan2(towardPlayer.x, towardPlayer.z) -
                                                                      heading,
                                                                  6.2831853f);
                                Transform pose;
                                pose.position = position;
                                pose.yaw = heading + std::min(envelope * 1.65f, 1.f) * turn;
                                pose.pitch = envelope * (.075f + .05f * chuckle);
                                if (world.firstLevel->dislikedGiftReaction)
                                {
                                    pose.pitch = -.12f * envelope;
                                    pose.yaw += .22f * envelope * std::sin(t * 12.56637f);
                                }
                                pose.scale.y = 1.f + .02f * envelope * chuckle;
                                matrix = SceneMatrix::FromTransform(pose);
                                if (envelope > .20f && species != AnimalSpecies::Owl && !world.firstLevel->dislikedGiftReaction)
                                {
                                    const auto smile = model == EnvironmentModel::ResidentBear
                                                           ? EnvironmentModel::ResidentBearSmile
                                                       : model == EnvironmentModel::ResidentRabbit
                                                           ? EnvironmentModel::ResidentRabbitSmile
                                                           : EnvironmentModel::ResidentMeerkatSmile;
                                    environment.Queue(smile, matrix, position, scale);
                                }
                            }
                            else if (world.firstLevel && !world.firstLevel->animals[i].walking && world.firstLevel->animals[i].IsCold(climate))
                            {
                                const auto coldModel = model == EnvironmentModel::ResidentBear
                                                           ? EnvironmentModel::ResidentBearCold
                                                       : model == EnvironmentModel::ResidentRabbit
                                                           ? EnvironmentModel::ResidentRabbitCold
                                                           : EnvironmentModel::ResidentMeerkatCold;
                                if (species != AnimalSpecies::Owl && environment.HasModel(coldModel))
                                {
                                    poseModel = coldModel;
                                }
                                const float phase = world.time * 26.f + static_cast<float>(i);
                                Transform pose;
                                pose.position = position;
                                pose.yaw = world.scene.WorldYaw(actor->Id()) + .023f * std::sin(phase);
                                pose.pitch = .10f + .025f * std::sin(phase * 1.15f);
                                pose.scale.y = .965f + .012f * std::cos(phase);
                                matrix = SceneMatrix::FromTransform(pose);
                            }
                            else if (world.firstLevel && !climate.raining && !world.firstLevel->animals[i].walking &&
                                     world.firstLevel->animals[i].IsHot(climate))
                            {
                                const float cycle = std::fmod(world.time + static_cast<float>(i) * .73f, 3.6f);
                                const float ramp = std::min(cycle / .45f, (2.85f - cycle) / .45f);
                                float fanWeight = std::max(0.f, std::min(1.f, ramp));
                                fanWeight *= fanWeight * (3.f - 2.f * fanWeight);
                                motionWeight = fanWeight;
                                walkPhase = cycle * 7.5f;
                                walkHip = species == AnimalSpecies::Bear ? -.91f :
                                          species == AnimalSpecies::Rabbit ? -.5624f :
                                          species == AnimalSpecies::Owl ? -.45f : -.7304f;

                                Transform pose;
                                pose.position = position;
                                pose.yaw = world.scene.WorldYaw(actor->Id());
                                pose.pitch = -.065f * fanWeight;
                                pose.scale.y = 1.f + .025f * fanWeight * std::sin(cycle * 4.5f);
                                matrix = SceneMatrix::FromTransform(pose);

                                const float faceHeight = species == AnimalSpecies::Owl ? 1.12f : -walkHip * 2.25f;
                                const Vec3 face = matrix.Point({0, faceHeight * scale, 0}) + Vec3{.44f, .32f, .44f};
                                showEmotion(face, Emotion::Hot, (cycle - .5f) / 1.7f, scale);
                                if (fanWeight == 0.f)
                                {
                                    walkHip = 0.f;
                                }
                            }
                            else if (world.firstLevel && world.firstLevel->animals[i].walking)
                            {
                                Transform pose;
                                walkPhase = world.firstLevel->animals[i].walkPhase;
                                const bool running = world.firstLevel->animals[i].running;
                                motionWeight = running ? 1.f : 0.f;
                                walkHip = species == AnimalSpecies::Bear ? .91f : species == AnimalSpecies::Rabbit ? .5624f : species == AnimalSpecies::Owl ? .35f : .7304f;
                                const float step = walkPhase;
                                pose.yaw = world.scene.WorldYaw(actor->Id());
                                pose.position = position;
                                pose.position.y += (running ? .062f : .035f) * std::abs(std::sin(step));
                                pose.pitch = (running ? .12f : 0.f) + .025f * std::sin(step);
                                matrix = SceneMatrix::FromTransform(pose);
                            }
                            if (world.firstLevel)
                            {
                                const auto& level = *world.firstLevel;
                                const float eyeY = species == AnimalSpecies::Bear ? 1.97f :
                                                   species == AnimalSpecies::Rabbit ? 1.53f : 1.57f;
                                const Vec3 face = matrix.Point({0, eyeY * scale, 0}) + Vec3{.44f,.32f,.44f};
                                if (!exchanging && level.speakingResident == static_cast<int>(i) &&
                                    level.conversationGestureRemaining > 0)
                                {
                                    showEmotion(face, level.dislikedGiftReaction ? Emotion::Disliked : Emotion::Happy,
                                                1.f - level.conversationGestureRemaining /
                                                FirstLevel::ConversationGestureDuration, scale);
                                }
                                else if (level.surpriseVisual > 0 && Distance(position, world.player) < 7.f)
                                {
                                    showEmotion(face, Emotion::Surprised, 1.f - level.surpriseVisual / .8f, scale);
                                }
                                else if (level.animals[i].IsCold(climate))
                                {
                                    showEmotion(face, Emotion::Sad, std::fmod(world.time + i, 4.f) / 1.4f, scale);
                                }
                            }
                            environment.Queue(poseModel, matrix, position, scale, appearance.coat, false,
                                              walkPhase, walkHip, motionWeight);
                        }
                    }
                    continue;
                }
            }
        }
        // World yaw zero points +Z.
        float x = std::sin(world.yaw), z = std::cos(world.yaw);
        size_t playerBegin = sprites.size();
        sprite("player", 16, 3.6f);
        const Actor* playerActor = world.scene.Find("player");
        player3DVisible = playerModel.Ready() && playerActor && sprites.size() > playerBegin;
        if (player3DVisible)
        {
            const ResourceItem selected =
                world.firstLevel ? world.firstLevel->inventory.Selected() : ResourceItem::Count;
            const auto toolItem = world.firstLevel ? world.firstLevel->inventory.Tool() : ResourceItem::Count;
            const CharacterTool heldTool =
                toolItem == ResourceItem::Axe       ? CharacterTool::Axe
                : toolItem == ResourceItem::Pickaxe ? CharacterTool::Pickaxe
                : toolItem == ResourceItem::VenomSpear ? CharacterTool::Carry
                : EnvironmentModelForHeldItem(toolItem) != EnvironmentModel::Count &&
                        !HeldItemUsesLeftHand(toolItem) && !world.neckAction.Busy()
                    ? CharacterTool::Carry
                    : CharacterTool::None;
            const bool holdingTorch = world.ActorActive("player/tail/torch") && world.firstLevel &&
                                      world.firstLevel->stats.health > 0 &&
                                      world.firstLevel->inventory.HasTailLight();
            unsigned action = 0;
            float progress = 0;
            if (world.firstLevel && world.firstLevel->deathTimer > 0)
            {
                action = 6;
                progress = 1 - world.firstLevel->deathTimer / 2.f;
            }
            else if (world.firstLevel && world.firstLevel->hurtVisual > 0)
            {
                action = 5;
                progress = 1 - world.firstLevel->hurtVisual / .25f;
            }
            else if (world.neckAction.Busy())
            {
                action = world.neckAction.Action() == NeckAction::Gather && !world.neckAction.UsesRightTool()
                             ? 3
                             : 4;
                // Authored contact poses: Harvest 40%, ToolUse 46%. Gameplay contact stays at .25s.
                const float contact = action == 3 ? .40f : .46f;
                const float elapsed = world.neckAction.Elapsed();
                progress = elapsed <= .25f ? contact * elapsed / .25f
                                           : contact + (1 - contact) * (elapsed - .25f) / .35f;
            }
            const float consumeProgress = world.firstLevel && action == 0 && world.firstLevel->consumeVisual > 0.f
                                              ? 1.f - world.firstLevel->consumeVisual / FirstLevel::ConsumeSeconds
                                              : -1.f;
            const bool drinking = consumeProgress >= 0.f &&
                                  (world.firstLevel->consumedItem == ResourceItem::NightFlowerTea ||
                                   world.firstLevel->consumedItem == ResourceItem::HoneyNightFlowerTea);
            const float pickupProgress = consumeProgress < 0.f && world.firstLevel && action == 0 && !world.moving &&
                                                 world.firstLevel->pickupVisual > 0.f
                                             ? 1.f - world.firstLevel->pickupVisual / FirstLevel::PickupSeconds
                                             : -1.f;
            auto playerMatrix = world.scene.WorldMatrix(playerActor->Id());
            float seatWeight = 0.f;
            float seatHeight = 0.f;
            if (world.firstLevel && action == 0 && world.firstLevel->seat.facility)
            {
                const auto& seated = world.firstLevel->seat;
                if (const auto* chair = world.firstLevel->home.Find(seated.facility))
                {
                    seatWeight = seated.Weight();
                    seatHeight = seated.height;
                    Transform local;
                    local.position = chair->position;
                    local.yaw = DecorYaw(chair->quarterTurns);
                    local.pitch = seated.Pitch();
                    const Vec3 point = SceneMatrix::FromTransform(local).Point(seated.offset);
                    local.position = world.player + (point - world.player) * seatWeight;
                    playerMatrix = SceneMatrix::FromTransform(local);
                }
            }
            const float giftReach = giftHandVisible && action == 0 && !world.moving
                                        ? world.firstLevel->giftExchange.Reach() : 0.f;
            playerModel.Prepare(
                playerMatrix,
                world.time,
                world.sceneRevision,
                world.paused,
                world.moving && !world.neckAction.Busy(),
                world.running,
                world.movementPhase,
                action,
                progress,
                world.neckAction.GatherPoint(),
                action == 3 && world.neckAction.TailGathering() &&
                        !(world.firstLevel && world.firstLevel->inventory.HasTailLight())
                    ? world.neckAction.Amount()
                    : 0,
                heldTool,
                holdingTorch,
                world.firstLevel && world.firstLevel->happyVisual > 0,
                world.idleTime,
                HeldItemUsesLeftHand(selected) && !world.neckAction.Busy(),
                pickupProgress,
                consumeProgress,
                drinking,
                seatHeight,
                seatWeight,
                giftReach);
        }
        if (world.firstLevel && sprites.size() > playerBegin && world.firstLevel->stats.health > 0)
        {
            const auto& level = *world.firstLevel;
            const Vec3 face = (player3DVisible ? playerModel.BonePoint("head") : world.player + Vec3{0,2.f,0})
                              + Vec3{.48f,.52f,.48f};
            if (level.surpriseVisual > 0)
            {
                showEmotion(face, Emotion::Surprised, 1.f - level.surpriseVisual / .8f, 1.35f);
            }
            else if (level.happyVisual > 0)
            {
                showEmotion(face, Emotion::Happy, 1.f - level.happyVisual / .9f, 1.35f);
            }
            else if (level.stats.health < level.stats.MaxHealth() * .3f)
            {
                showEmotion(face, Emotion::Sad, std::fmod(world.time, 4.f) / 1.4f, 1.35f);
            }
        }
        // Breathing is authored into the idle frames; never lift the planted feet off the ground.
        const Actor* tailActor = world.scene.Find("player/tail");
        if (!player3DVisible && sprites.size() > playerBegin && tailActor &&
            world.scene.IsVisible(tailActor->Id()))
        {
            const Instance player = sprites[playerBegin];
            const bool holdingTorch = world.ActorActive("player/tail/torch") && world.firstLevel &&
                                      world.firstLevel->stats.health > 0 &&
                                      world.firstLevel->inventory.HasTailLight();
            const float side = x - z >= 0 ? 1.f : -1.f;
            const bool gathering = world.neckAction.TailGathering();
            const float reach = gathering ? world.neckAction.Amount() : 0;
            Vec3 root = world.scene.WorldPosition(tailActor->Id()) - right * (side * .25f);
            if ((player.walkAmount == 8 || player.walkAmount == 9) && !world.neckAction.Busy())
                root = IdleTailRoot(player.position,
                                    player.right,
                                    player.up,
                                    side,
                                    int(player.walkPhase) % 8 >= 4);
            // Fixed rest curve for idle and walking; only gathering may extend the tail.
            Vec3 idleTip = RestTailTip(root, right, up, side);
            Vec3 tip = gathering ? idleTip + (world.neckAction.HeadPosition(world.scene) - idleTip) * reach
                                 : idleTip;
            // Keep idle controls inside the root-to-tip extent: the former second
            // control overshot the tip and forced the last section to turn backwards.
            Vec3 first = root - right * (side * .55f) - up * .18f;
            const Vec3 idleSecond = idleTip + right * (side * .2f) - up * .35f;
            const Vec3 reachSecond = tip - (tip - root) * .25f;
            Vec3 second = idleSecond * (1 - reach) + reachSecond * reach;
            if (holdingTorch)
            {
                // Feed the hook horizontally so it curls around the handle rather than
                // rotating into a sharp elbow. Keep the flame outside the head silhouette.
                tip = root - right * (side * .95f) + up * .55f;
                first = root - right * (side * .60f) - up * .18f;
                second = tip + right * (side * .35f);
            }
            // Project the curve into the billboard plane; world-space tip remains the hit anchor.
            auto dot = [](Vec3 a, Vec3 b)
            {
                return a.x * b.x + a.y * b.y + a.z * b.z;
            };
            auto planar = [&](Vec3 point)
            {
                const Vec3 delta = point - root;
                return root + right * dot(delta, right) + up * dot(delta, up);
            };
            first = planar(first);
            second = planar(second);
            tip = planar(tip);
            constexpr int segments = 40;
            Vec3 previous = root;
            Vec3 tangent = right;
            for (int i = 0; i < segments; ++i)
            {
                Vec3 next = TailCurve(root, first, second, tip, float(i + 1) / segments);
                Vec3 delta = next - previous;
                const float length = std::sqrt(dot(delta, delta));
                if (length > .0001f)
                {
                    tangent = delta * (1.f / length);
                    const Vec3 normal = up * dot(tangent, right) - right * dot(tangent, up);
                    const float thickness = .23f;
                    sprites.push_back({(previous + next) * .5f - normal * (thickness * .5f),
                                       6,
                                       delta * 1.08f,
                                       1.f,
                                       normal * thickness,
                                       1,
                                       {1, 1, 1},
                                       0,
                                       player.footDepth + (i < 3 ? -.001f : .001f)});
                    Profiler::Add(PerfCounter::TailSegments);
                }
                previous = next;
            }
            const Vec3 normal = TailCapNormal(tangent, right, up, side);
            const bool hooked = holdingTorch || (gathering && reach > .15f);
            const float part = holdingTorch ? 5.f
                               : hooked     ? (reach > .85f   ? 5.f
                                               : reach > .45f ? 4.f
                                                              : 3.f)
                                            : 2.f;
            if (holdingTorch)
            {
                const Vec3 grip = TailTorchGrip(tip, tangent, normal);
                const Vec3 torchUp = up * 1.35f - right * (side * .16f);
                const Vec3 base = grip - torchUp * .28333333f;
                Vec3 flame = base + torchUp * .90833333f;
                if (environment.HasModel(EnvironmentModel::Torch))
                {
                    Transform torch;
                    torch.position = grip - Vec3{0, .28103413f * 1.25f, 0};
                    torch.yaw = world.yaw;
                    environment.Queue(EnvironmentModel::Torch,
                                      SceneMatrix::FromTransform(torch),
                                      torch.position,
                                      1.25f);
                    flame = grip + Vec3{0, .75f * 1.25f, 0};
                }
                else
                {
                    sprites.push_back(
                        {base, 14, right * .9f, 0, torchUp, 1, {1, 1, 1}, 0, player.footDepth + .0008f});
                }
                environment.Queue(EnvironmentModel::TorchFlame, SceneMatrix::Identity(), flame, 1.25f);
                if (fireCount < static_cast<int>(fireLights.size()))
                {
                    fireLights[fireCount++] = {{flame.x, flame.y, flame.z, torchLightRadius}};
                }
            }
            // Hook parts enter along their lower edge, not through their image center.
            // Idle uses the straight rounded cap with the same thickness as the shaft.
            // Match the widened shaft, including the transparent outline margin.
            const float capHeight = hooked ? .66125f : .244375f;
            const float entryHeight = hooked ? .10f : .5f;
            // Shared quad X is [-.5,.5]: move its CENTER forward by half the cap length.
            // Otherwise half the cap folds back over the curved shaft and creates a kink.
            const float capLength = holdingTorch ? .85f : hooked ? .46f : .28f;
            sprites.push_back({tip + tangent * (capLength * .5f - .02f) - normal * (capHeight * entryHeight),
                               6,
                               tangent * capLength,
                               part,
                               normal * capHeight,
                               1,
                               {1, 1, 1},
                               0,
                               player.footDepth + .001f});
            Profiler::Set(PerfCounter::TailGatherActive, gathering ? 1 : 0);
        }
        if (sprites.size() > playerBegin && world.firstLevel)
        {
            const ResourceItem tool = world.firstLevel->inventory.Tool();
            if (tool == ResourceItem::Axe || tool == ResourceItem::Pickaxe)
            {
                const auto model =
                    tool == ResourceItem::Axe ? EnvironmentModel::Axe : EnvironmentModel::Pickaxe;
                if (player3DVisible && environment.HasModel(model))
                {
                    const auto socket = playerModel.RightToolMatrix();
                    environment.Queue(model, socket, socket.Point({0, -.18f, 0}), 1);
                }
                else
                {
                    const Instance player = sprites[playerBegin];
                    const float swing = world.neckAction.TailGathering() ? 0 : world.neckAction.Amount();
                    const float side = x - z >= 0 ? 1.f : -1.f;
                    const Vec3 hand = player3DVisible ? playerModel.BonePoint("hand_R")
                                                      : player.position + up * 1.05f +
                                                            right * (side * (.65f + swing * .35f));
                    const Vec3 handle = up * (.9f - swing * .4f) + right * (side * swing * .65f);
                    sprites.push_back(
                        {hand, 5, right * .12f, 0, handle, 1, {.48f, .28f, .12f}, 0, player.footDepth});
                    sprites.push_back({hand + handle * .8f,
                                       5,
                                       right * (tool == ResourceItem::Pickaxe ? .65f : .38f),
                                       0,
                                       up * .22f,
                                       1,
                                       {.65f, .72f, .70f},
                                       0,
                                       player.footDepth});
                }
            }
        }
        if (!player3DVisible && sprites.size() > playerBegin && world.neckAction.Busy())
        {
            // Whole-body anticipation: no giraffe neck split or scaling.
            sprites[playerBegin].up =
                sprites[playerBegin].up + Vec3{x, 0, z} * (world.neckAction.Amount() * .35f);
        }
        if (!player3DVisible && sprites.size() > playerBegin && world.firstLevel &&
            world.firstLevel->inventory.Equipped(ResourceItem::WinterCoat))
        {
            const Instance player = sprites[playerBegin];
            sprites.push_back({player.position + up * .45f,
                               5,
                               right * 1.5f,
                               0,
                               up * .85f,
                               1,
                               {.38f, .24f, .14f},
                               0,
                               player.footDepth});
        }
        if (player3DVisible)
        {
            if (world.firstLevel && world.firstLevel->stats.health > 0)
            {
                const auto queueCarried = [&](ResourceItem item)
                {
                    const auto model = EnvironmentModelForHeldItem(item);
                    if (environment.HasModel(model))
                    {
                        const auto matrix = HeldItemUsesLeftHand(item) ? playerModel.LeftFoodMatrix()
                                                                       : playerModel.RightToolMatrix();
                        const bool pot =
                            model == EnvironmentModel::ClayPot || model == EnvironmentModel::FoodSoup;
                        const float size = pot ? 1.1f
                                           : model == EnvironmentModel::VenomSpear ? 1.2f
                                           : model == EnvironmentModel::FoodSkewer ||
                                                 model == EnvironmentModel::HoneySkewer ? .75f
                                                                                         : .55f;
                        const Vec3 offset = pot ? Vec3{-.50f, .01f, 0}
                                           : item == ResourceItem::Bucket || item == ResourceItem::WaterBucket
                                               ? Vec3{0, -.55f, 0}
                                                                                : Vec3{0, .02f, 0};
                        const Color tint = item == ResourceItem::RoastedBanana    ? Color{.73f, .55f, .30f}
                                           : item == ResourceItem::RoastedCoconut ? Color{.8f, .65f, .45f}
                                                                                  : Color{1, 1, 1};
                        environment.Queue(model, matrix, matrix.Point(offset), size, tint);
                    }
                };
                const auto selected = world.firstLevel->inventory.Selected();
                const bool consuming = world.firstLevel->consumeVisual > 0 && world.firstLevel->hurtVisual <= 0 &&
                                       world.firstLevel->deathTimer <= 0 && !world.neckAction.Busy();
                const bool gifting = giftHandVisible && !world.moving && !world.neckAction.Busy() &&
                                     world.firstLevel->hurtVisual <= 0.f;
                if (gifting)
                {
                    const auto& exchange = world.firstLevel->giftExchange;
                    const Vec3 playerHand = playerModel.LeftFoodMatrix().Point({});
                    const Vec3 from = exchange.playerReceives ? residentGiftHand : playerHand;
                    const Vec3 to = exchange.playerReceives ? playerHand : residentGiftHand;
                    const float flight = std::max(0.f, std::min(1.f, (exchange.Progress() - .39f) / .20f));
                    auto gift = SceneMatrix::Identity();
                    const Vec3 position = from + (to - from) * flight +
                                          Vec3{0, .13f * std::sin(flight * 3.14159265f), 0};
                    gift.m[12] = position.x;
                    gift.m[13] = position.y;
                    gift.m[14] = position.z;
                    if (exchange.Progress() < .85f)
                    {
                        environment.QueueShelfItem(EnvironmentModelForDrop(exchange.item), gift, 0.f);
                    }
                }
                else if (consuming)
                {
                    constexpr float propTime = FirstLevel::ConsumeSeconds * .44f;
                    if (world.firstLevel->consumeVisual > propTime)
                    {
                        queueCarried(world.firstLevel->consumedItem);
                    }
                }
                else if (!world.neckAction.Busy() && HeldItemUsesLeftHand(selected))
                {
                    queueCarried(selected);
                }
                const auto tool = world.firstLevel->inventory.Tool();
                if ((!world.neckAction.Busy() || tool == ResourceItem::VenomSpear) &&
                    !HeldItemUsesLeftHand(tool))
                    queueCarried(tool);
            }
            if (world.firstLevel)
            {
                const auto queueWearable = [&](EnvironmentModel model, const char* bone, float floor)
                {
                    if (environment.HasModel(model))
                    {
                        const auto matrix = playerModel.AttachmentMatrix(bone, floor);
                        environment.Queue(model, matrix, matrix.Point({}), 1);
                    }
                };
                const auto& inventory = world.firstLevel->inventory;
                if (inventory.Equipped(ResourceItem::RainCover))
                {
                    queueWearable(EnvironmentModel::CoverBody, "chest", crafting_props::CoverBodyFloor);
                    queueWearable(EnvironmentModel::CoverHood, "head", crafting_props::CoverHoodFloor);
                }
                if ((inventory.Equipped(ResourceItem::ShellVest) || inventory.Equipped(ResourceItem::OwlCloak)) && environment.HasModel(EnvironmentModel::ShellVest))
                {
                    const auto matrix = playerModel.AttachmentMatrix("chest", .38f);
                    environment.Queue(EnvironmentModel::ShellVest, matrix, matrix.Point({}), 1.f);
                }
                if (inventory.Equipped(ResourceItem::Umbrella) && world.firstLevel->stats.health > 0 &&
                    environment.HasModel(EnvironmentModel::UmbrellaWorn) &&
                    environment.HasModel(EnvironmentModel::UmbrellaGrip))
                {
                    queueWearable(EnvironmentModel::UmbrellaWorn, "chest", weather_props::UmbrellaWornFloor);
                    const auto chest = playerModel.AttachmentMatrix("chest", 0);
                    const Vec3 origin = chest.Point({});
                    const Vec3 grip = playerModel.Socket();
                    environment.Queue(EnvironmentModel::UmbrellaGrip,
                                      chest,
                                      grip + (chest.Point({0, weather_props::UmbrellaGripFloor, 0}) - origin),
                                      1);
                    const Vec3 shaftStart =
                        grip + (chest.Point({.13f, weather_props::UmbrellaGripJoinFloor, 0}) - origin);
                    const Vec3 bend = chest.Point({0, 2.42f, -.61f});
                    const Vec3 crown = chest.Point({0, weather_props::UmbrellaCrownJoinFloor, -.10f});
                    const auto queueShaft = [&](Vec3 from, Vec3 to)
                    {
                        const Vec3 delta = to - from;
                        const float length = Distance(from, to);
                        if (length < .001f)
                            return;
                        const Vec3 direction = delta * (1.f / length);
                        const float horizontal =
                            std::sqrt(direction.x * direction.x + direction.z * direction.z);
                        const Vec3 right = horizontal > .001f
                                               ? Vec3{direction.z / horizontal, 0, -direction.x / horizontal}
                                               : Vec3{1, 0, 0};
                        const Vec3 back{right.y * direction.z - right.z * direction.y,
                                        right.z * direction.x - right.x * direction.z,
                                        right.x * direction.y - right.y * direction.x};
                        auto shaft = SceneMatrix::Identity();
                        shaft.m[0] = right.x;
                        shaft.m[1] = right.y;
                        shaft.m[2] = right.z;
                        shaft.m[4] = delta.x;
                        shaft.m[5] = delta.y;
                        shaft.m[6] = delta.z;
                        shaft.m[8] = back.x;
                        shaft.m[9] = back.y;
                        shaft.m[10] = back.z;
                        environment.Queue(EnvironmentModel::UmbrellaShaft, shaft, from, 1);
                    };
                    queueShaft(shaftStart, bend);
                    queueShaft(bend, crown);
                }
                if (inventory.Equipped(ResourceItem::IceBag))
                {
                    queueWearable(EnvironmentModel::IceBagWorn, "pelvis", weather_props::IceBagWornFloor);
                }
                if (inventory.Equipped(ResourceItem::WinterCoat))
                {
                    queueWearable(EnvironmentModel::CoatBody, "chest", winter_props::CoatBodyFloor);
                    queueWearable(EnvironmentModel::CoatUpperL, "upper_arm_L", winter_props::CoatUpperLFloor);
                    queueWearable(EnvironmentModel::CoatUpperR, "upper_arm_R", winter_props::CoatUpperRFloor);
                    queueWearable(EnvironmentModel::CoatForeL, "forearm_L", winter_props::CoatForeLFloor);
                    queueWearable(EnvironmentModel::CoatForeR, "forearm_R", winter_props::CoatForeRFloor);
                }
                if (!inventory.Equipped(ResourceItem::RainCover) &&
                    inventory.Equipped(ResourceItem::FiberBag))
                {
                    queueWearable(EnvironmentModel::BagWorn, "spine", crafting_props::BagWornFloor);
                }
            }
            const float footDepth = sprites[playerBegin].footDepth;
            // Remove only the old body card. Its existing ground shadow is retained.
            sprites.erase(sprites.begin() + playerBegin);
            if (tailActor && world.scene.IsVisible(tailActor->Id()) &&
                world.ActorActive("player/tail/torch") && world.firstLevel &&
                world.firstLevel->stats.health > 0 &&
                world.firstLevel->inventory.HasTailLight())
            {
                const Vec3 grip = playerModel.Socket();
                const Vec3 torchUp = up * 1.35f;
                const Vec3 base = grip - torchUp * .28333333f;
                Vec3 flame = base + torchUp * .90833333f;
                if (environment.HasModel(EnvironmentModel::Torch))
                {
                    const auto socket = playerModel.SocketMatrix();
                    const Vec3 bottom = socket.Point({0, -.28103413f, 0});
                    environment.Queue(EnvironmentModel::Torch, socket, bottom, 1);
                    flame = socket.Point({0, .75f, 0});
                }
                else
                {
                    sprites.push_back(
                        {base, 14, right * .9f, 0, torchUp, 1, {1, 1, 1}, 0, footDepth + .0008f});
                }
                environment.Queue(EnvironmentModel::TorchFlame, SceneMatrix::Identity(), flame, 1.f);
                if (fireCount < static_cast<int>(fireLights.size()))
                {
                    fireLights[fireCount++] = {{flame.x, flame.y, flame.z, torchLightRadius}};
                }
            }
        }
        if (!world.hasResin)
            sprite("resin", 0, 1.8f, 0, 0, {}, -1, {1, 1, 1}, EnvironmentModelForDrop(ResourceItem::Resin));
        if (!world.hasStone)
            sprite("stone", 11, 1.8f);
        sprite("lantern", 13, 5.f);
        if (world.complete)
        {
            const Actor* actor = world.scene.Find("lantern");
            if (actor && world.scene.IsVisible(actor->Id()))
            {
                Vec3 p = world.scene.WorldPosition(actor->Id()) + Vec3{0, 2.5f, 0};
                sprites.push_back({p,
                                   4,
                                   right * .8f,
                                   0,
                                   up * 1.1f,
                                   1,
                                   {1, 1, 1},
                                   0,
                                   footDepth(world.scene.WorldPosition(actor->Id()))});
            }
        }
        std::stable_sort(sprites.begin(),
                         sprites.end(),
                         [&](const Instance& a, const Instance& b)
                         {
                             return a.footDepth < b.footDepth;
                         });
        for (auto it = walking.begin(); it != walking.end();)
        {
            if (it->second.seen != walkFrame)
                it = walking.erase(it);
            else
                ++it;
        }
    }
    CpuScope submit(CpuMetric::WorldSubmit);
    GpuScope gpu(RenderPass::World);
    environment.SetFireLights(fireLights, fireCount);
    Profiler::Set(PerfCounter::FireLightSources, fireCount);
    Profiler::Set(PerfCounter::TailTorchActive,
                  world.firstLevel && world.firstLevel->stats.health > 0 &&
                          world.firstLevel->inventory.HasTailLight() &&
                          world.ActorActive("player/tail/torch")
                      ? 1
                      : 0);
    glUseProgram(program);
    glUniform1i(fireCountLocation, fireCount);
    glUniform4fv(fireLightsLocation, fireCount, fireLights[0].data());
    glBindVertexArray(vao);
    glUniformMatrix4fv(matrixLocation, 1, GL_FALSE, matrix);
    glUniform1f(timeLocation, world.time);
    glUniform1f(lightLocation, climate.daylight);
    glUniform3f(nightObserverLocation, world.player.x, world.player.y, world.player.z);
    glUniform1f(groundSaturationLocation, SeasonalGroundSaturation(climate, daysPerSeason));
    glUniform2f(groundWeatherLocation, wetness, snowCover);
    glActiveTexture(GL_TEXTURE9);
    glBindTexture(GL_TEXTURE_2D, fireAtlas);
    glActiveTexture(GL_TEXTURE10);
    glBindTexture(GL_TEXTURE_2D, torchAtlas);
    glActiveTexture(GL_TEXTURE11);
    glBindTexture(GL_TEXTURE_2D, grizzlyAtlas);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D_ARRAY, walkAtlas);
    glActiveTexture(GL_TEXTURE6);
    glBindTexture(GL_TEXTURE_2D, homeAtlas);
    glActiveTexture(GL_TEXTURE5);
    glBindTexture(GL_TEXTURE_2D, riverBanks);
    glActiveTexture(GL_TEXTURE4);
    glBindTexture(GL_TEXTURE_2D, riverWater);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D_ARRAY, biomeAtlas);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, tailAtlas);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, atlas);
    glDisable(GL_CULL_FACE);
    glDisable(GL_POLYGON_OFFSET_FILL);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    Submit(ground);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    // Ground is complete. Paper sprites overlay it in stable painter order;
    // tilted cards must not intersect ground depths and lose horizontal strips.
    glDisable(GL_DEPTH_TEST);
    Submit(shadows);
    // Keep the existing flat terrain from slicing through tilted character cards.
    // Scenery writes a fresh depth layer; 2D characters/items test against real 3D volumes.
    glDepthMask(GL_TRUE);
    glClear(GL_DEPTH_BUFFER_BIT);
    const float drawdown = (climate.season == Season::Summer ? std::min(1.f, seasonDay) :
                            climate.season == Season::Autumn ? std::max(0.f, 1.f - seasonDay) : 0.f) *
                           (1.f - .72f * climate.groundWetness);
    environment.Render(matrix, sun.toSun, climate.daylight, world.time, world.player, snowCover,
                       {drawdown, climate.LakeFrozen(), rainVisible});
    Profiler::Set(PerfCounter::PlayerModelVertices, 0);
    Profiler::Set(PerfCounter::PlayerModelTextureBytes, 0);
    if (player3DVisible)
    {
        playerModel.Render(matrix, sun.toSun, climate.daylight, fireLights, fireCount, nullptr, world.firstLevel ? world.firstLevel->hurtVisual / .25f : 0.f);
    }
    glUseProgram(program);
    glBindVertexArray(vao);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    Submit(sprites);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glBindVertexArray(0);
    Profiler::Set(PerfCounter::SunShadowsEnabled, sun.shadowsEnabled ? 1 : 0);
    Profiler::Set(PerfCounter::SpriteInstances, sprites.size());
    Profiler::Set(PerfCounter::SpriteGround, ground.size());
    Profiler::Set(PerfCounter::SpriteShadows, shadows.size());
    Profiler::Set(PerfCounter::SpriteAtlasBytes,
                  atlasBytes + walkAtlasBytes + tailAtlasBytes + biomeAtlasBytes + riverWaterBytes +
                      riverBankBytes + homeAtlasBytes + fireAtlasBytes + torchAtlasBytes + grizzlyAtlasBytes);
}
} // namespace tutorial
