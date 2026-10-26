#pragma once
#include "Dependencies/glew.h"
#include "Profiler.h"

namespace tutorial
{
class DrawCallCounter
{
public:
    static void BeginFrame()
    {
        Profiler::BeginFrame();
    }

    static void EndFrame()
    {
        Profiler::EndFrame();
    }

    static void DrawArrays(GLenum mode, GLint first, GLsizei count)
    {
        if (count <= 0)
            return;
        Profiler::Draw(static_cast<std::uint64_t>(count));
        glDrawArrays(mode, first, count);
    }

    static void DrawArraysInstanced(GLenum mode, GLint first, GLsizei count, GLsizei instances)
    {
        if (count <= 0 || instances <= 0)
            return;
        Profiler::Draw(static_cast<std::uint64_t>(count) * instances, true);
        glDrawArraysInstanced(mode, first, count, instances);
    }

    static void MultiDrawArrays(GLenum mode, const GLint* first, const GLsizei* counts, GLsizei batches)
    {
        if (batches <= 0)
            return;
        std::uint64_t vertices = 0;
        for (GLsizei i = 0; i < batches; ++i)
            vertices += counts[i];
        Profiler::Draw(vertices, false, false, true);
        Profiler::Add(PerfCounter::MultiSubdraws, batches);
        glMultiDrawArrays(mode, first, counts, batches);
    }

    static void Begin(GLenum mode)
    {
        Profiler::Draw(0, false, true);
        glBegin(mode);
    }

    static void BufferData(GLenum target, GLsizeiptr bytes, const void* data, GLenum usage)
    {
        CpuScope scope(CpuMetric::BufferUpload);
        Profiler::Add(PerfCounter::UploadBytes, static_cast<std::uint64_t>(bytes));
        glBufferData(target, bytes, data, usage);
    }

    static void BufferSubData(GLenum target, GLintptr offset, GLsizeiptr bytes, const void* data)
    {
        CpuScope scope(CpuMetric::BufferUpload);
        Profiler::Add(PerfCounter::UploadBytes, static_cast<std::uint64_t>(bytes));
        glBufferSubData(target, offset, bytes, data);
    }
};
} // namespace tutorial
