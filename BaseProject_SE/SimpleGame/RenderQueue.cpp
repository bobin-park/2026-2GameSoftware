#include "stdafx.h"
#include "RenderQueue.h"
#include "Renderer.h"
#include "DrawCallCounter.h"
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace tutorial
{
namespace
{
void VertexLayout()
{
    const size_t offsets[] = {offsetof(Vertex, position),
                              offsetof(Vertex, normal),
                              offsetof(Vertex, color),
                              offsetof(Vertex, material)};
    for (GLuint i = 0; i < 4; ++i)
    {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i,
                              i == 3 ? 1 : 3,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Vertex),
                              reinterpret_cast<const void*>(offsets[i]));
    }
}
} // namespace

void InstanceQueue::Begin()
{
    for (auto& entry : models)
        entry.second.queued.clear();
}

void InstanceQueue::Submit(const Geometry& geometry,
                           const SceneMatrix& matrix,
                           float phase,
                           int kind,
                           Color tint)
{
    if (geometry.vertices.empty())
        return;
    SceneMatrix inverse;
    if (!matrix.Inverse(inverse))
        return;
    auto& model = models[&geometry];
    if (!model.vao)
    {
        Profiler::Add(PerfCounter::ModelCacheMisses);
        glGenVertexArrays(1, &model.vao);
        glGenBuffers(1, &model.vertices);
        glGenBuffers(1, &model.instances);
        glBindVertexArray(model.vao);
        glBindBuffer(GL_ARRAY_BUFFER, model.vertices);
        DrawCallCounter::BufferData(GL_ARRAY_BUFFER,
                                    geometry.vertices.size() * sizeof(Vertex),
                                    geometry.vertices.data(),
                                    GL_STATIC_DRAW);
        VertexLayout();
        model.count = static_cast<GLsizei>(geometry.vertices.size());
        for (const auto& vertex : geometry.vertices)
            model.bounds.Include(vertex.position);
        glBindBuffer(GL_ARRAY_BUFFER, model.instances);
        for (GLuint i = 0; i < 9; ++i)
        {
            size_t offset = i < 4    ? offsetof(Instance, matrix) + i * 16
                            : i < 7  ? offsetof(Instance, normals) + (i - 4) * 16
                            : i == 7 ? offsetof(Instance, animation)
                                     : offsetof(Instance, tint);
            glEnableVertexAttribArray(4 + i);
            glVertexAttribPointer(4 + i,
                                  4,
                                  GL_FLOAT,
                                  GL_FALSE,
                                  sizeof(Instance),
                                  reinterpret_cast<const void*>(offset));
            glVertexAttribDivisor(4 + i, 1);
        }
    }
    else
        Profiler::Add(PerfCounter::ModelCacheHits);
    Instance instance;
    instance.matrix = matrix;
    for (int column = 0; column < 3; ++column)
        for (int row = 0; row < 3; ++row)
            instance.normals[column * 4 + row] = inverse.m[row * 4 + column];
    instance.animation[0] = phase;
    instance.animation[1] = static_cast<float>(kind);
    instance.tint[0] = tint.r;
    instance.tint[1] = tint.g;
    instance.tint[2] = tint.b;
    instance.tint[3] = tint.r >= 0 ? 1.f : 0.f;
    model.queued.push_back(instance);
}

void InstanceQueue::Draw(GLint enabledLocation, const float* clipMatrix)
{
    Profiler::Set(PerfCounter::ModelCount, models.size());
    std::uint64_t bytes = 0;
    for (const auto& entry : models)
        bytes += std::uint64_t(entry.second.count) * sizeof(Vertex);
    Profiler::Set(PerfCounter::ModelBytes, bytes);
    glUniform1i(enabledLocation, 1);
    for (auto& entry : models)
    {
        auto& model = entry.second;
        model.visible.clear();
        {
            CpuScope scope(CpuMetric::Culling);
            for (const auto& instance : model.queued)
            {
                if (model.bounds.Transformed(instance.matrix).Visible(clipMatrix))
                {
                    model.visible.push_back(instance);
                    Profiler::Add(PerfCounter::InstancesVisible);
                }
                else
                    Profiler::Add(PerfCounter::InstancesCulled);
            }
        }
        if (model.visible.empty())
            continue;
        glBindVertexArray(model.vao);
        glBindBuffer(GL_ARRAY_BUFFER, model.instances);
        DrawCallCounter::BufferData(GL_ARRAY_BUFFER,
                                    model.visible.size() * sizeof(Instance),
                                    model.visible.data(),
                                    GL_STREAM_DRAW);
        DrawCallCounter::DrawArraysInstanced(GL_TRIANGLES,
                                             0,
                                             model.count,
                                             static_cast<GLsizei>(model.visible.size()));
    }
    glUniform1i(enabledLocation, 0);
}

void InstanceQueue::Shutdown()
{
    for (auto& entry : models)
    {
        auto& model = entry.second;
        glDeleteVertexArrays(1, &model.vao);
        glDeleteBuffers(1, &model.vertices);
        glDeleteBuffers(1, &model.instances);
    }
    models.clear();
}

void ChunkQueue::Rebuild(const Geometry& geometry)
{
    CpuScope scope(CpuMetric::StaticGeometry);
    Shutdown();
    std::map<std::pair<int, int>, std::vector<Vertex>> grouped;
    for (size_t i = 0; i + 2 < geometry.vertices.size(); i += 3)
    {
        RenderBounds bounds;
        Vec3 center{};
        for (size_t j = 0; j < 3; ++j)
        {
            bounds.Include(geometry.vertices[i + j].position);
            center = center + geometry.vertices[i + j].position * (1.f / 3);
        }
        // Oversized ground/path triangles stay in a global batch.
        std::pair<int, int> key =
            bounds.high.x - bounds.low.x > 32 || bounds.high.z - bounds.low.z > 32
                ? std::make_pair(1000000, 1000000)
                : std::make_pair(int(std::floor(center.x / 32)), int(std::floor(center.z / 32)));
        auto& vertices = grouped[key];
        vertices.insert(vertices.end(), geometry.vertices.begin() + i, geometry.vertices.begin() + i + 3);
    }
    std::vector<Vertex> combined;
    combined.reserve(geometry.vertices.size());
    for (const auto& entry : grouped)
    {
        const auto& vertices = entry.second;
        Chunk chunk;
        chunk.first = static_cast<GLint>(combined.size());
        chunk.count = static_cast<GLsizei>(vertices.size());
        for (const auto& vertex : vertices)
            chunk.bounds.Include(vertex.position);
        combined.insert(combined.end(), vertices.begin(), vertices.end());
        chunks.push_back(chunk);
    }
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &buffer);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    DrawCallCounter::BufferData(GL_ARRAY_BUFFER,
                                combined.size() * sizeof(Vertex),
                                combined.data(),
                                GL_STATIC_DRAW);
    VertexLayout();
}

void ChunkQueue::Draw(const float* clipMatrix)
{
    Profiler::Set(PerfCounter::ChunkCount, chunks.size());
    std::uint64_t bytes = 0;
    for (const auto& chunk : chunks)
        bytes += std::uint64_t(chunk.count) * sizeof(Vertex);
    Profiler::Set(PerfCounter::ChunkBytes, bytes);
    visibleStarts.clear();
    visibleCounts.clear();
    {
        CpuScope scope(CpuMetric::Culling);
        for (const auto& chunk : chunks)
        {
            if (!chunk.bounds.Visible(clipMatrix))
            {
                Profiler::Add(PerfCounter::ChunksCulled);
                continue;
            }
            Profiler::Add(PerfCounter::ChunksVisible);
            visibleStarts.push_back(chunk.first);
            visibleCounts.push_back(chunk.count);
        }
    }
    glBindVertexArray(vao);
    DrawCallCounter::MultiDrawArrays(GL_TRIANGLES,
                                     visibleStarts.data(),
                                     visibleCounts.data(),
                                     static_cast<GLsizei>(visibleCounts.size()));
}

void ChunkQueue::Shutdown()
{
    if (vao)
        glDeleteVertexArrays(1, &vao);
    if (buffer)
        glDeleteBuffers(1, &buffer);
    vao = buffer = 0;
    chunks.clear();
    visibleStarts.clear();
    visibleCounts.clear();
}
} // namespace tutorial
