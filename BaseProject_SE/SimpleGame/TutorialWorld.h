#pragma once
#include <cmath>
#include <string>
#include <vector>

// Prototype world data: intentionally independent of GLUT and OpenGL.
namespace tutorial {
struct Vec3 {
    float x, y, z;
    Vec3(float x=0, float y=0, float z=0) : x(x), y(y), z(z) {}
    Vec3 operator+(Vec3 b) const { return {x+b.x,y+b.y,z+b.z}; }
    Vec3 operator-(Vec3 b) const { return {x-b.x,y-b.y,z-b.z}; }
    Vec3 operator*(float s) const { return {x*s,y*s,z*s}; }
};
inline float Distance(Vec3 a, Vec3 b) { return std::sqrt((a.x-b.x)*(a.x-b.x)+(a.z-b.z)*(a.z-b.z)); }
struct Transform { Vec3 position; Vec3 scale{1,1,1}; float yaw=0; };
struct Color { float r,g,b; Color(float r=1,float g=1,float b=1):r(r),g(g),b(b){} };
struct Resident {
    const char* name; const char* line; Vec3 home; Vec3 position;
    float size; int species; Color coat; Color shirt; bool wander;
};
struct House { Vec3 position; float width,depth,height; Color roof; };
struct Tree { Vec3 position; float size; int kind; };
struct Obstacle { Vec3 center; float x,z; bool circle; };
struct Input {
    bool down[256]{}; bool pressed[256]{};
    void Key(unsigned char key,bool value);
    void Clear();
    void Consume();
};
class World {
public:
    World();
    void Reset();
    void Update(float dt,Input& input);
    bool CanWalk(Vec3 p) const;
    Vec3 Goal() const;
    std::string Objective() const;
    std::string Prompt() const;
    std::string Region() const;
    int Target() const;
    bool QuitRequested() const { return quit; }
    Vec3 player{0,0,19},camera{0,0,19};
    const Vec3 resin{-25,0,-24},stone{17,0,-19},lantern{0,0,0};
    std::vector<Resident> residents;
    std::vector<House> houses;
    std::vector<Tree> trees;
    std::vector<Obstacle> obstacles;
    std::vector<Vec3> route;
    bool accepted=false,hasResin=false,hasStone=false,repaired=false,complete=false;
    bool paused=false,journal=false,moving=false;
    float time=0,elapsed=0,finishedTime=0,yaw=0,zoom=23;
    std::string speaker,dialogue;
    int friendships=0;
private:
    bool quit=false;
    float routeCountdown=0;
    void FindRoute();
    void Interact(int target);
    void Say(const std::string& name,const std::string& text);
};
}
