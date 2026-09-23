#pragma once
#include "Dependencies/glew.h"
#include "RenderBounds.h"
#include <map>
#include <vector>

namespace tutorial
{
class Geometry;

// Owns immutable model buffers and per-frame instance data, not gameplay Actors.
class InstanceQueue
{
public:
    InstanceQueue() = default;

    ~InstanceQueue()
    {
        Shutdown();
    }

    InstanceQueue(const InstanceQueue&) = delete;
    InstanceQueue& operator=(const InstanceQueue&) = delete;
    void Begin();
    void Submit(const Geometry& model, const SceneMatrix& matrix, float phase, int kind, Color tint);
    void Draw(GLint enabledLocation, const float* clipMatrix);
    void Shutdown();

private:
    struct Instance
    {
        SceneMatrix matrix;
        float normals[12]{};
        float animation[4]{};
        float tint[4]{};
    };

    struct Model
    {
        GLuint vao = 0, vertices = 0, instances = 0;
        GLsizei count = 0;
        RenderBounds bounds;
        std::vector<Instance> queued, visible;
    };

    std::map<const Geometry*, Model> models;
};

class ChunkQueue
{
public:
    ChunkQueue() = default;

    ~ChunkQueue()
    {
        Shutdown();
    }

    ChunkQueue(const ChunkQueue&) = delete;
    ChunkQueue& operator=(const ChunkQueue&) = delete;
    void Rebuild(const Geometry& geometry);
    void Draw(const float* clipMatrix);
    void Shutdown();

private:
    struct Chunk
    {
        GLint first = 0;
        GLsizei count = 0;
        RenderBounds bounds;
    };

    std::vector<Chunk> chunks;
    GLuint vao = 0, buffer = 0;
    std::vector<GLint> visibleStarts;
    std::vector<GLsizei> visibleCounts;
};
} // namespace tutorial
