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
layout(location=14) in vec3 gait;
uniform mat4 viewProjection;
uniform float windSeconds;
uniform vec3 lakeWeather; // Drawdown, ice, visible rain.
uniform int skinningEnabled;
layout(std140) uniform SkinPalette
{
    mat4 boneMatrices[128]; // Four shared phase palettes; avoid large loose vertex-uniform arrays.
};
out vec3 n;
out vec4 albedo;
out vec3 instanceTint;
flat out int bossShell;
out vec2 texCoord;
out vec4 worldTangent;
out vec3 localPosition;
out vec3 fireWorldPoint;
flat out int materialLayer;
void main()
{
    float phase=dot(model[3].xz,vec2(.37,.23));
    vec3 moved=p+vec3(sin(windSeconds*1.5707963+phase+p.y)*.012,0.,
                     cos(windSeconds*1.5707963+phase)*.006)*sway;
    if(material == -13. && uv.y>=0.)
    {
        moved.y-=.045*lakeWeather.x*smoothstep(0.,.38,uv.y);
    }
    else if(material == -13. && uv.y< -2.)
    {
        float reedTip=-uv.y-2.;
        float gust=sin(windSeconds*2.7+phase+p.x*.63+p.z*.41);
        moved.xz+=vec2(.18,.095)*reedTip*gust*(1.+lakeWeather.z*.45);
    }
    if(material == -2.)
    {
        float h=max(p.y,0.);
        moved.xz+=h*h*vec2(.44*sin(7.*windSeconds-5.*h)+.19*sin(11.*windSeconds+3.*h),
                            .33*cos(6.*windSeconds-4.*h));
        moved.y+=h*(.09*sin(9.*windSeconds+5.*p.x)+.055*cos(13.*windSeconds-4.*h));
    }
    mat3 localNormal=mat3(1);
    mat3 localTangent=mat3(1);
    if(gait.y<0.&&gait.z<0.)
    {
        float hip=-gait.y;
        float weight=-gait.z;
        float y=p.y/hip;
        float hand=smoothstep(.44,.76,abs(p.x)/hip)*smoothstep(.4,.8,y);
        float leg=(1.-hand)*(1.-smoothstep(.26,.66,-p.z/hip))*(1.-smoothstep(.86,1.10,y));
        float knee=1.-smoothstep(.50,1.,y);
        float shin=clamp((.53-y)/.53,0.,1.);
        vec2 seated=vec2(hip*(1.-shin*gait.x),p.z+.74*hip*knee);
        moved.yz=mix(p.yz,seated,leg*weight);
        float angle=-1.15*leg*weight*smoothstep(.48,.75,y);
        float c=cos(angle),s=sin(angle);
        localNormal[1].yz=vec2(c,s);
        localNormal[2].yz=vec2(-s,c);
        localTangent=localNormal;
    }
    else if(gait.y>0.)
    {
        float hip=gait.y;
        float y=p.y/hip;
        float side=smoothstep(-.10,.10,p.x/hip)*2.-1.;
        float hand=smoothstep(.44,.76,abs(p.x)/hip)*smoothstep(.40,.78,y);
        float leg=(1.-hand)*(1.-smoothstep(.35,.85,-p.z/hip));
        float swing=sin(gait.x)*side;
        float stride=mix(.32,.48,gait.z);
        float armAngle=-stride*hand*swing*(1.-smoothstep(1.15,1.85,y));
        float legAngle=stride*leg*swing*(1.-smoothstep(.76,1.15,y));
        float angle=armAngle+legAngle;
        float pivot=hip*mix(1.,1.78,hand);
        float c=cos(angle), s=sin(angle);
        mat2 turn=mat2(c,s,-s,c);
        moved.yz=turn*(p.yz-vec2(pivot,0.))+vec2(pivot,0.);
        moved.y+=mix(.12,.18,gait.z)*hip*max(0.,-side*cos(gait.x))*leg*(1.-smoothstep(.16,.90,y));
        localNormal[1].yz=turn[0];
        localNormal[2].yz=turn[1];
        localTangent=localNormal;
    }
    else if(gait.y<0.)
    {
        // Resident meshes bake the idle silhouette. Raise the arm region around the shoulder.
        float hip=-gait.y;
        float y=p.y/hip;
        float arm=smoothstep(.43,.78,abs(p.x)/hip)*smoothstep(.55,.88,y)*
                  (1.-smoothstep(1.68,2.01,y));
        float reach=gait.x;
        if(gait.z>0.)
        {
            float activeSide=smoothstep(.25,.70,p.x/hip);
            reach=(.95+.27*sin(gait.x))*gait.z*activeSide;
        }
        // A tool strike retargets the player's authored right-arm pitch instead of the work gesture.
        bool toolStrike=gait.z>1.5;
        float angle=toolStrike ? gait.x*arm*step(0.,p.x) : -.95*reach*arm;
        float c=cos(angle), s=sin(angle);
        mat2 turn=mat2(c,s,-s,c);
        vec2 pivot=toolStrike ? vec2(hip*1.78,0.) : vec2(hip*1.67,0.);
        moved.yz=turn*(p.yz-pivot)+pivot;
        localNormal[1].yz=turn[0];
        localNormal[2].yz=turn[1];
        localTangent=localNormal;
    }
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
    localPosition=material == -3. ? p : moved;
    mat3 linearModel=mat3(model);
    n=normalize(transpose(inverse(linearModel))*localNormal*normal);
    vec3 t=linearModel*localTangent*tangent.xyz;
    t-=n*dot(t,n);
    if(dot(t,t)<.000001)
        t=cross(abs(n.y)<.9?vec3(0,1,0):vec3(1,0,0),n);
    worldTangent=vec4(normalize(t),tangent.w*(determinant(linearModel)<0.?-1.:1.));
    albedo=vec4(color,1)*tint;
    bossShell=tint.a>2. ? 1 : 0;
    albedo.a-=float(bossShell)*2.;
    if(material == -14.)
    {
        // Blend the tint across the baked white-to-pink gradient, keeping eyes and accents intact.
        float fur=smoothstep(.60,.81,color.g)*(1.-smoothstep(.065,.19,color.r-color.g));
        albedo.rgb=color*mix(vec3(1.),tint.rgb,fur);
    }
    else if(material == -16.)
    {
        float fur=smoothstep(.14,.42,max(color.r,max(color.g,color.b)));
        albedo.rgb=color*mix(vec3(1.),tint.rgb,fur);
    }
    else if(material == -15.) albedo.rgb=color;
    if(material == -13.) albedo.a*=uv.x;
    instanceTint=tint.rgb;
    texCoord=uv;
    materialLayer=int(material);
}
)GLSL";

static const char* Fragment = R"GLSL(#version 330 core
in vec3 n;
in vec4 albedo;
in vec3 instanceTint;
flat in int bossShell;
in vec2 texCoord;
in vec4 worldTangent;
in vec3 localPosition;
flat in int materialLayer;
in vec3 fireWorldPoint;
uniform int fireCount;
uniform vec4 fireLights[17];
uniform vec3 lightDirection;
uniform vec3 viewDirection;
uniform float daylight;
uniform vec3 nightObserver;
uniform int materialsReady;
uniform int seasonalLeaves; // 0: base, 1: autumn, 2: summer.
uniform vec2 surfaceSnow; // Coverage from the calendar, local height above which snow settles.
uniform vec3 lakeWeather;
uniform float windSeconds;
uniform sampler2DArray colorRoughness;
uniform sampler2DArray normalHeight;
// normal strength, height-gradient scale in UV units, color contrast, dielectric specular.
uniform vec4 materialParams[7];
out vec4 color;
float cellHash(vec3 p)
{
    p=fract(p*vec3(.1031,.11369,.13787));
    p+=dot(p,p.yzx+19.19);
    return fract((p.x+p.y)*p.z);
}
float cuticleNoise(vec3 p)
{
    vec3 i=floor(p);
    vec3 f=fract(p);
    f=f*f*(3.-2.*f);
    vec4 a=vec4(cellHash(i),cellHash(i+vec3(0,1,0)),
                cellHash(i+vec3(0,0,1)),cellHash(i+vec3(0,1,1)));
    vec4 b=vec4(cellHash(i+vec3(1,0,0)),cellHash(i+vec3(1,1,0)),
                cellHash(i+vec3(1,0,1)),cellHash(i+vec3(1,1,1)));
    vec4 c=mix(a,b,f.x);
    return mix(mix(c.x,c.y,f.y),mix(c.z,c.w,f.y),f.z);
}
float lakeRainRing(vec2 p,float seconds,float variant)
{
    vec2 grid=p*.95+variant;
    vec2 cell=floor(grid);
    float seed=cellHash(vec3(cell,variant));
    float age=fract(seconds*(.80+.34*seed)+seed);
    vec2 center=.30+.40*vec2(seed,cellHash(vec3(cell,variant+9.2)));
    float ring=abs(length(fract(grid)-center)-(.018+.22*age));
    float width=max(.010,fwidth(ring));
    return (1.-smoothstep(width,width*2.,ring))*sin(age*3.14159265);
}
vec3 cuticleNormal(vec3 normal,float dhdx,float dhdy,float limit)
{
    vec3 dpdx=dFdx(fireWorldPoint),dpdy=dFdy(fireWorldPoint);
    vec3 acrossX=cross(dpdy,normal),acrossY=cross(normal,dpdx);
    float area=dot(dpdx,acrossX);
    if(abs(area)<=1e-8)
        return normal;
    vec3 gradient=(dhdx*acrossX+dhdy*acrossY)/area;
    return normalize(normal-gradient*min(1.,limit/max(.001,length(gradient))));
}
vec4 waspTexture(sampler2DArray atlas, vec3 point, vec3 normal)
{
    vec3 weight=pow(abs(normal),vec3(4.));
    weight/=max(.001,weight.x+weight.y+weight.z);
    return texture(atlas,vec3(point.yz,6.))*weight.x+
           texture(atlas,vec3(point.xz,6.))*weight.y+
           texture(atlas,vec3(point.xy,6.))*weight.z;
}
void main()
{
    if(materialLayer == -13 && albedo.a <= .004) discard;
    vec3 normal=normalize(n);
    if(materialLayer == -12)
    {
        // Clouds retain sky fill on the underside instead of darkening like solid props.
        float sun = max(dot(normal, normalize(lightDirection)), 0.);
        color = vec4(albedo.rgb * (.87 + .13 * sun), albedo.a);
        return;
    }
    if(materialLayer == -2)
    {
        float h=clamp(localPosition.y/.53,0.,1.);
        float center=abs(dot(normal,normalize(viewDirection)));
        float warmth=smoothstep(.12,.86,h+(1.-center)*.31);
        color=vec4(mix(vec3(1.,.94,.57),vec3(1.,.32,.045),warmth),1.);
        return;
    }
    vec3 modulation=vec3(1);
    vec3 surfaceColor=albedo.rgb;
    float shapeContrast=0.;
    float roughness=1.;
    float specular=0.;
    if(materialLayer == -13 && texCoord.y>=0.)
    {
        vec2 point=fireWorldPoint.xz;
        float depth=texCoord.y;
        if(lakeWeather.y>.5)
        {
            float frost=cuticleNoise(vec3(point*.85,4.));
            float line=abs(fract(point.x*.31+point.y*.47+frost*.68)-.5);
            float cracks=(1.-smoothstep(.009,.028,line))*smoothstep(.38,.74,frost);
            vec3 ice=mix(vec3(.42,.63,.71),vec3(.81,.89,.91),frost);
            surfaceColor=mix(ice,vec3(.88,.95,.97),cracks*.70);
            roughness=.34;
            specular=.23;
        }
        else
        {
            float silt=cuticleNoise(vec3(point*1.3,6.));
            float exposed=1.-smoothstep(lakeWeather.x*.34-.06,lakeWeather.x*.34+.035,depth+(silt-.5)*.10);
            exposed*=smoothstep(0.,.18,lakeWeather.x);
            float ripples=0.;
            if(lakeWeather.z>.5)
            {
                ripples=lakeRainRing(point,windSeconds,1.4)+.64*lakeRainRing(point,windSeconds,8.8);
            }
            surfaceColor+=vec3(.17,.24,.24)*ripples;
            vec3 sediment=mix(vec3(.37,.33,.22),vec3(.53,.48,.32),silt);
            surfaceColor=mix(surfaceColor,sediment,exposed);
        }
    }
    vec2 dx=dFdx(texCoord),dy=dFdy(texCoord);
    if(materialLayer==-3)
    {
        // Keep coat color even at gameplay zoom, with fine strands visible up close.
        vec3 fur=localPosition;
        fur.y+=.13*sin(fur.x*5.)+.08*sin(fur.z*6.);
        float clumps=cuticleNoise(fur*vec3(10.,3.4,10.));
        vec3 strands=fur*vec3(90.,17.,90.);
        float resolved=1.-smoothstep(.35,1.25,length(fwidth(strands)));
        float grain=(cuticleNoise(strands)-.5)*resolved;
        float pigment=mix(.955,1.045,smoothstep(.24,.75,clumps))+.12*grain;
        surfaceColor*=vec3(pigment,pigment*.99,pigment*.96);
        roughness=.86;
    }
    else if(materialLayer==5)
    {
        int surface=int(texCoord.x+.5);
        bool eye=surface==5;
        bool rim=surface==1;
        bool membrane=surface==3;
        roughness=eye?.07:membrane?.78:rim?.32:.48;
        specular=eye?.52:membrane?.035:rim?.19:.13;
        if(!eye)
        {
            vec3 p=localPosition*vec3(13.,17.,10.);
            float footprint=length(fwidth(localPosition));
            float mottling=cuticleNoise(p);
            float detail=1.-smoothstep(.006,.028,footprint);
            float fineNoise=cuticleNoise(p*7.4+13.)-.5;
            float grain=fineNoise*detail;
            float textureStrength=surface==4?.42:surface==2?.65:1.;
            float contrast=mix(1.,mix(.76,1.21,mottling)+grain*.19,textureStrength);
            vec3 mineral=mix(vec3(.91,.97,.99),vec3(1.08,1.11,.94),mottling);
            surfaceColor*=contrast*mix(vec3(1),mineral,textureStrength);
            roughness=clamp(roughness+.23*(mottling-.5)+grain*.18,.19,.85);

            // Surface gradient from the band-limited height, in world units.
            float dhdx=textureStrength*(.005*dFdx(mottling)+.0027*detail*dFdx(fineNoise));
            float dhdy=textureStrength*(.005*dFdy(mottling)+.0027*detail*dFdy(fineNoise));
            normal=cuticleNormal(normal,dhdx,dhdy,.32);
        }
    }
    else if(materialLayer==-7)
    {
        float shimmer=cuticleNoise(localPosition*vec3(20.,4.,61.));
        float grazing=1.-abs(dot(normal,normalize(viewDirection)));
        float tint=.5+.5*sin(shimmer*5.4+grazing*4.);
        surfaceColor*=mix(vec3(.98,1.06,1.09),vec3(1.11,.99,.95),tint);
        specular=mix(.43,.76,shimmer);
        roughness=mix(.20,.37,shimmer);
    }
)GLSL"
R"GLSL(
    else if(materialLayer==-18)
    {
        // Amber and black cuticle retain their distinct pigments under the waxy surface.
        float amber=smoothstep(.32,.78,surfaceColor.r);
        vec3 micro=localPosition*vec3(125.,95.,175.);
        float resolved=1.-smoothstep(.4,1.3,length(fwidth(micro)));
        float grain=cuticleNoise(micro);
        float bands=cuticleNoise(localPosition*vec3(23.,41.,20.));
        vec3 scoring=localPosition*vec3(39.,58.,28.);
        float scoringVisible=1.-smoothstep(.46,1.26,length(fwidth(scoring)));
        float grooves=(1.-smoothstep(.21,.44,cuticleNoise(scoring)))*scoringVisible;
        float soil=smoothstep(.42,.76,cuticleNoise(localPosition*vec3(17.,26.,15.)));
        float flecks=smoothstep(.61,.80,grain)*resolved;
        float pits=1.-smoothstep(.19,.49,grain);
        surfaceColor*=mix(vec3(.63,.61,.59),vec3(.95,.92,.80),amber);
        surfaceColor*=1.+.17*(grain-.5)*resolved+.13*(bands-.5);
        float dust=soil*.36+flecks*.16;
        surfaceColor=mix(surfaceColor,vec3(.48,.35,.21)*instanceTint,dust);
        surfaceColor*=1.-grooves*.32-pits*resolved*.10;
        float relief=.0056*bands-.0045*grooves+.0016*resolved*(grain-pits*.65);
        normal=cuticleNormal(normal,dFdx(relief),dFdy(relief),.34);
        roughness=clamp(mix(mix(.30,.44,amber),.84,dust)+.11*(bands-.5)+pits*.08*resolved,.24,.86);
        specular=mix(mix(.62,.43,amber),.17,max(dust,grooves*.65));
        if(materialsReady>6)
        {
            vec4 grainMap=waspTexture(colorRoughness,localPosition*2.8,n);
            float height=waspTexture(normalHeight,localPosition*2.8,n).a*.005;
            surfaceColor*=mix(vec3(1.),sqrt(grainMap.rgb),.77);
            roughness=mix(roughness,grainMap.a,.69);
            normal=cuticleNormal(normal,dFdx(height),dFdy(height),.27);
        }
        shapeContrast=.77;
    }
    else if(materialLayer==-19)
    {
        // Longitudinal thorax setae are represented by clustered, matte texture detail.
        vec3 fiberDirection=localPosition;
        fiberDirection.x+=.035*sin(localPosition.z*13.);
        vec3 strands=fiberDirection*vec3(145.,185.,21.);
        float resolved=1.-smoothstep(.35,1.1,length(fwidth(strands)));
        float clusters=cuticleNoise(localPosition*vec3(27.,31.,12.));
        float hairs=cuticleNoise(strands+vec3(clusters*3.));
        float undercoat=cuticleNoise(fiberDirection*vec3(62.,78.,16.));
        float strandsMask=smoothstep(.49,.79,hairs)*resolved;
        float flecks=strandsMask*smoothstep(.30,.65,undercoat);
        surfaceColor*=mix(.74,1.13,.65*clusters+.35*undercoat);
        surfaceColor=mix(surfaceColor,surfaceColor*vec3(1.34,1.56,1.75),flecks*.55);
        float dust=smoothstep(.43,.76,clusters)*.25+flecks*.12;
        surfaceColor=mix(surfaceColor,vec3(.49,.37,.24)*instanceTint,dust);
        float relief=.0030*clusters+.0016*undercoat+.0015*resolved*hairs;
        normal=cuticleNormal(normal,dFdx(relief),dFdy(relief),.24);
        float grazing=1.-abs(dot(normal,normalize(viewDirection)));
        surfaceColor+=surfaceColor*vec3(1.05,.82,.59)*pow(grazing,3.)*(.06+.09*undercoat);
        roughness=mix(.79,.91,clusters);
        specular=.10;
        if(materialsReady>6)
        {
            vec3 fiberUV=fiberDirection*vec3(2.,2.2,.9);
            vec4 fiberMap=waspTexture(colorRoughness,fiberUV,n);
            float height=waspTexture(normalHeight,fiberUV,n).a*.006;
            surfaceColor*=mix(vec3(.72),vec3(1.12,1.05,.94),sqrt(fiberMap.r));
            normal=cuticleNormal(normal,dFdx(height),dFdy(height),.22);
        }
        shapeContrast=.44;
    }
    else if(materialLayer==-22)
    {
        roughness=.27;
        specular=.62;
    }
    else if(materialLayer==-20)
    {
        vec3 cells=localPosition*165.;
        float resolved=1.-smoothstep(.32,.95,length(fwidth(cells)));
        float facet=cuticleNoise(cells);
        surfaceColor*=mix(1.,.83+.27*facet,resolved);
        roughness=.15+.09*facet*resolved;
        specular=.76;
    }
    else if(materialLayer==-21)
    {
        vec3 striae=localPosition*vec3(52.,142.,91.);
        float resolved=1.-smoothstep(.35,1.18,length(fwidth(striae)));
        float ripple=cuticleNoise(striae);
        float grazing=1.-abs(dot(normal,normalize(viewDirection)));
        float film=.5+.5*sin(8.*grazing+ripple*resolved*.65);
        vec3 membrane=mix(vec3(.66,.60,.45),vec3(.70,.79,.81),film);
        float membraneGrain=(ripple-.5)*resolved;
        surfaceColor=mix(surfaceColor,membrane,.63)*(1.+.12*membraneGrain);
        float relief=membraneGrain*.00085;
        normal=cuticleNormal(normal,dFdx(relief),dFdy(relief),.11);
        roughness=.33+.15*ripple;
        specular=.48;
    }
    else if(materialLayer==-17)
    {
        float striation=cuticleNoise(localPosition*vec3(80.,20.,20.));
        surfaceColor*=mix(.90,1.10,striation);
        specular=.63;
        roughness=mix(.22,.34,striation);
    }
    else if(materialLayer==-6)
    {
        float glazeCloud=cuticleNoise(localPosition*vec3(6.,1.,6.));
        float resolved=1.-smoothstep(.012,.055,length(fwidth(localPosition)));
        float flecks=cuticleNoise(localPosition*vec3(88.,1.,88.))-.5;
        surfaceColor*=mix(vec3(.89,.93,.99),vec3(1.13,1.085,1.02),glazeCloud);
        surfaceColor*=1.+flecks*.09*resolved;
        roughness=mix(.09,.18,glazeCloud);
        specular=.76;
    }
    else if(materialLayer==-8)
    {
        roughness=.72;
        specular=.14;
    }
    else if(materialLayer==-9)
    {
        roughness=.84;
        specular=.12;
    }
    else if(materialLayer==-10)
    {
        roughness=.91;
        specular=.08;
    }
    else if(materialLayer==-11)
    {
        roughness=.76;
        specular=.15;
    }
    else if(materialLayer>=0 && materialLayer<materialsReady && materialLayer<5)
    {
        bool bakedBoss=materialLayer==4 && bossShell==1 && materialsReady>5;
        int sourceLayer=bakedBoss ? 5 : materialLayer;
        vec3 coord=vec3(texCoord,float(sourceLayer));
        vec4 base=textureGrad(colorRoughness,coord,dx,dy);
        vec4 surface=textureGrad(normalHeight,coord,dx,dy);
        vec4 params=materialParams[sourceLayer];
        modulation=clamp(vec3(1)+(base.rgb*2.-1.)*params.z,vec3(.55),vec3(1.45));
        roughness=clamp(base.a,.45,1.);
        specular=params.w;
        if(materialLayer==4)
        {
            // Scorpion uses a UV atlas with absolute albedo, unlike tiled environment modulation.
            surfaceColor=pow(max(base.rgb,vec3(0)),vec3(1./2.2))*instanceTint;
            modulation=vec3(1);
            roughness=clamp(base.a,.05,1.);
            if(bakedBoss)
                shapeContrast=1.;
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
        float armorRelief=0.;
        if(materialLayer==4 && bossShell==1 && !bakedBoss)
        {
            // Preserve the atlas's dark joints, plate edges and baked normal detail.
            vec3 atlasColor=pow(max(base.rgb,vec3(0)),vec3(1./2.2));
            float pigment=dot(atlasColor,vec3(.299,.587,.114));
            float shell=smoothstep(.20,.58,pigment);
            vec2 footprint=max(abs(dx),abs(dy));
            float fineDetail=1.-smoothstep(.55,1.4,length(footprint*440.));
            float grain=cuticleNoise(vec3(texCoord*vec2(220.,490.),2.3));
            float pores=1.-smoothstep(.18,.44,cuticleNoise(vec3(texCoord*440.,7.1)));
            vec3 chitin=atlasColor*mix(vec3(.50,.43,.41),vec3(.74,.61,.49),shell);
            chitin*=1.+fineDetail*((grain-.5)*.17-pores*.13);
            float deposit=smoothstep(.32,.72,cuticleNoise(vec3(texCoord*35.,11.7)));
            float crease=smoothstep(.30,.78,base.a)*(1.-shell*.64);
            float wornEdge=smoothstep(.11,.50,length(mapped.xy))*(1.-crease);
            float wearLines=cuticleNoise(vec3(texCoord*vec2(410.,82.),4.));
            float abrasion=smoothstep(.57,.76,wearLines)*wornEdge*fineDetail;
            vec3 scoring=vec3(texCoord*vec2(92.,157.),6.9);
            float scoringVisible=1.-smoothstep(.48,1.45,length(fwidth(scoring)));
            float grooves=(1.-smoothstep(.19,.43,cuticleNoise(scoring)))*scoringVisible;
            float grains=smoothstep(.55,.78,grain)*fineDetail;
            float sand=clamp(deposit*(.14+.60*crease)+grains*.16,0.,.72);
            chitin+=wornEdge*vec3(.078,.051,.024)+abrasion*vec3(.15,.10,.062);
            chitin*=1.-crease*.16;
            surfaceColor=mix(chitin,vec3(.64,.49,.31),sand)*instanceTint;
            surfaceColor*=1.-crease*.21-grooves*.31;
            roughness=clamp(mix(.64,.38,shell)+(roughness-.5)*.58+sand*.40-wornEdge*.08+
                            abrasion*.12+grooves*.14,.23,.90);
            specular=mix(mix(.19,.52,shell)+wornEdge*.09,.12,max(sand,grooves*.6));
            mapped=normalize(mapped+vec3((grain-.5)*(.12+sand*.18),(pores-.25)*.075,0.)*fineDetail);
            armorRelief=-.0038*grooves+.0013*abrasion;
            shapeContrast=1.;
        }
        vec3 t=worldTangent.xyz-normal*dot(normal,worldTangent.xyz);
        if(dot(t,t)<.000001)
            t=cross(abs(normal.y)<.9?vec3(0,1,0):vec3(1,0,0),normal);
        t=normalize(t);
        vec3 b=cross(normal,t)*worldTangent.w;
        normal=normalize(mat3(t,b,normal)*mapped);
        if(!gl_FrontFacing)
            normal=-normal;
        if(materialLayer==4 && bossShell==1 && !bakedBoss)
        {
            normal=cuticleNormal(normal,dFdx(armorRelief),dFdy(armorRelief),.26);
        }
    }
    if(seasonalLeaves!=0 && (materialLayer==1 || materialLayer==-5))
    {
        float patches=cuticleNoise(localPosition*vec3(7.,9.,7.));
        if(seasonalLeaves==1)
        {
            vec3 autumn=mix(vec3(.72,.22,.065),vec3(.96,.62,.16),smoothstep(.1,.86,patches));
            float shade=clamp(dot(surfaceColor,vec3(.299,.587,.114))/.50,.62,1.18);
            surfaceColor=autumn*shade;
        }
        else
        {
            // Keep the earth-toned spring pigment and deepen the summer canopy without lifting highlights.
            vec3 summer=mix(vec3(.81,.88,.86),vec3(.91,.98,.92),smoothstep(.12,.88,patches));
            surfaceColor*=summer;
        }
    }
    if(surfaceSnow.x>0.)
    {
        float upward=smoothstep(.32,.73,normalize(n).y);
        float aboveBase=smoothstep(surfaceSnow.y,surfaceSnow.y+.08,localPosition.y);
        float drift=cuticleNoise(localPosition*vec3(11.,8.,13.));
        float snowAmount=smoothstep(.20,.76,surfaceSnow.x*1.27+(drift-.6)*.55);
        float coat=upward*aboveBase*snowAmount;
        surfaceColor=mix(surfaceColor,mix(vec3(.73,.81,.87),vec3(.94,.96,.98),drift),coat);
        modulation=mix(modulation,vec3(1.),coat);
        roughness=mix(roughness,.90,coat);
    }
    vec3 light=normalize(lightDirection);
    float diffuse=max(dot(normal,light),0.);
    float day=smoothstep(0.,.26,daylight);
    vec3 ambient=vec3(1.);
    if(day<1.)
    {
        vec2 offset=fireWorldPoint.xz-nightObserver.xz;
        float nearby=1.-smoothstep(4.,42.25,dot(offset,offset));
        vec3 moonlight=mix(vec3(.043,.063,.102),vec3(.25,.31,.42),nearby);
        ambient=mix(moonlight,vec3(1.),day);
    }
    float shadowFloor=mix(.55,.37,shapeContrast);
    vec3 lit=surfaceColor*(shadowFloor+(1.-shadowFloor)*diffuse)*ambient;
    for(int i=0;i<fireCount;++i)
    {
        float radius=fireLights[i].w;
        float falloff=max(0.,1.-distance(fireWorldPoint,fireLights[i].xyz)/abs(radius));
        lit+=surfaceColor*vec3(1.18,.82,.48)*falloff*falloff*(1.-daylight*.7)*(radius<0.?1.8:1.);
    }
    if (materialLayer == -4)
    {
        lit += surfaceColor * .52 * (1. - smoothstep(0., .26, daylight));
    }
    // Keep the existing display-to-linear approximation; neutral texture means preserve the palette.
    vec3 linearColor=pow(max(lit,vec3(0)),vec3(2.2))*modulation;
    vec3 halfVector=light+normalize(viewDirection);
    if(dot(halfVector,halfVector)>.000001)
    {
        float highlight=pow(max(dot(normal,normalize(halfVector)),0.),mix(48.,4.,roughness));
        linearColor+=vec3(highlight*specular*(1.-roughness)*diffuse*daylight);
    }
    if(materialLayer==-6)
    {
        // Analytic sky reflection keeps polished ceramic readable outside the sun's highlight.
        vec3 view=normalize(viewDirection);
        vec3 reflected=reflect(-view,normal);
        float sky=smoothstep(.04,.65,reflected.y);
        float fresnel=.045+.36*pow(1.-clamp(dot(normal,view),0.,1.),4.);
        float skyBand=1.-smoothstep(.055,.24,abs(reflected.y-.61));
        vec3 reflectedSky=vec3(.64,.83,1.)*sky*(fresnel*.60+skyBand*.047);
        linearColor+=reflectedSky*smoothstep(.04,.62,daylight);
    }
    color=vec4(linearColor,albedo.a);
}
)GLSL";
} // namespace environment_shaders
} // namespace tutorial
