#include "stdafx.h"
#include "Dependencies/glew.h"
#include "GpuProfiler.h"
#include <array>

namespace tutorial
{
namespace
{
struct Query
{
    GLuint id = 0;
    bool pending = false;
    std::uint64_t frame = 0;
    RenderPass pass = RenderPass::None;
};

std::array<Query, 96> queries;
bool ready = false;
int active = -1;
} // namespace

void GpuProfiler::Initialize()
{
    if (ready || !Profiler::Enabled() || !Profiler::GPUTimingRequested() ||
        !(GLEW_VERSION_3_3 || GLEW_ARB_timer_query))
        return;
    GLint bits = 0;
    glGetQueryiv(GL_TIME_ELAPSED, GL_QUERY_COUNTER_BITS, &bits);
    if (!bits)
        return;
    for (auto& query : queries)
        glGenQueries(1, &query.id);
    ready = true;
}

void GpuProfiler::Poll()
{
    CpuScope scope(CpuMetric::GPUReadback);
    Profiler::Set(PerfCounter::GPUTiming, ready ? 1 : 0);
    if (!ready)
        return;
    for (auto& query : queries)
    {
        if (!query.pending)
            continue;
        GLint available = GL_FALSE;
        glGetQueryObjectiv(query.id, GL_QUERY_RESULT_AVAILABLE, &available);
        if (!available)
            continue;
        GLuint64 nanoseconds = 0;
        glGetQueryObjectui64v(query.id, GL_QUERY_RESULT, &nanoseconds);
        Profiler::GPU(query.frame, query.pass, double(nanoseconds) / 1000000.0);
        query.pending = false;
    }
}

int GpuProfiler::Begin(RenderPass pass)
{
    Profiler::Pass(pass);
    if (!ready || active >= 0)
        return -1;
    for (size_t i = 0; i < queries.size(); ++i)
    {
        auto& query = queries[i];
        if (query.pending)
            continue;
        query.frame = Profiler::Frame();
        query.pass = pass;
        glBeginQuery(GL_TIME_ELAPSED, query.id);
        active = static_cast<int>(i);
        return active;
    }
    Profiler::Add(PerfCounter::GPUQueryDropped);
    return -1;
}

void GpuProfiler::End(int slot)
{
    if (slot < 0)
        return;
    glEndQuery(GL_TIME_ELAPSED);
    queries[slot].pending = true;
    active = -1;
}

void GpuProfiler::Shutdown()
{
    if (!ready)
        return;
    Poll();
    for (auto& query : queries)
    {
        if (query.pending)
            Profiler::Add(PerfCounter::GPUQueryDropped);
        glDeleteQueries(1, &query.id);
        query = {};
    }
    ready = false;
}

GpuScope::GpuScope(RenderPass pass) : slot(GpuProfiler::Begin(pass))
{
}

GpuScope::~GpuScope()
{
    GpuProfiler::End(slot);
}
} // namespace tutorial
