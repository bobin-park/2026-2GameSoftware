#pragma once
#include "Profiler.h"

namespace tutorial
{
class GpuProfiler
{
public:
    static void Initialize();
    static void Poll();
    static void Shutdown();
    static int Begin(RenderPass pass);
    static void End(int slot);
};

class GpuScope
{
public:
    explicit GpuScope(RenderPass pass);
    ~GpuScope();
    GpuScope(const GpuScope&) = delete;
    GpuScope& operator=(const GpuScope&) = delete;

private:
    int slot;
};
} // namespace tutorial
