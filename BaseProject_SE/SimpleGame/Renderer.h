#pragma once
#include "Dependencies/glew.h"
#include "TutorialWorld.h"

namespace tutorial {
struct Vertex { Vec3 position,normal; Color color; float material; };
class Geometry {
public:
    std::vector<Vertex> vertices;
    void Triangle(Vec3 a,Vec3 b,Vec3 c,Color color,float material=0);
    void Box(Vec3 p,Vec3 size,Color color,float material=0);
    void Ellipsoid(Vec3 p,Vec3 size,Color color,int slices=12,int rings=8,float material=0);
    void Disc(Vec3 p,float x,float z,Color color,float material=0);
    void Roof(Vec3 p,float width,float depth,float height,Color color);
    void Path(Vec3 a,Vec3 b,float width,Color color);
};
// GPU ownership is local to the view and released before the GLUT context closes.
class Renderer {
public:
    Renderer()=default;
    ~Renderer();
    Renderer(const Renderer&)=delete;Renderer& operator=(const Renderer&)=delete;
    bool Initialize(const World& world);
    void Resize(int width,int height);
    void Render(const World& world);
    void Shutdown();
    bool IsInitialized() const { return ready; }
private:
    void BuildVillage(const World& world);
    void Animal(Geometry& mesh,Vec3 p,float size,int species,Color coat,Color shirt,float phase,float yaw);
    void Draw(GLuint buffer,size_t count,const float* matrix,float time,bool lit);
    void HUD(const World& world);
    bool CreateTargets();
    void DeleteTargets();
    void BindGeometry(GLuint buffer);
    void Postprocess();
    void BuildParticles(const World& world);
    bool CreateParticleAtlas();
    GLuint shadowProgram=0,postProgram=0,blurProgram=0,particleProgram=0;
    GLuint shadowFbo=0,shadowDepth=0,sceneFbo=0,sceneColor=0,sceneDepth=0;
    GLuint bloomFbo[2]{},bloomColor[2]{},particleAtlas=0,particleBuffer=0;
    GLint sunLocation=-1,shadowSampler=-1;
    GLint shadowMatrixLocation=-1,shadowTimeLocation=-1;
    GLint postSceneLocation=-1,postBloomLocation=-1,postPixelLocation=-1;
    GLint blurImageLocation=-1,blurStepLocation=-1,blurExtractLocation=-1;
    GLint particleMatrixLocation=-1,particleSampler=-1;
    float sunMatrix[16]{};
    Geometry particles;
    bool ready=false;
    static constexpr int ShadowSize=2048;
    GLuint program=0,vao=0,staticBuffer=0,dynamicBuffer=0;
    GLint matrixLocation=-1,timeLocation=-1,lightLocation=-1;
    Geometry scenery,dynamic;
    int width=1280,height=800;
};
}

