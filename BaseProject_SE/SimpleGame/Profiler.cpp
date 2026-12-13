#include "stdafx.h"
#include "Profiler.h"
#include <Windows.h>
#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <sstream>
#include <iomanip>
#include <thread>
#include <vector>
#include <algorithm>
#include <locale>
#include <exception>

namespace tutorial
{
namespace
{
using Clock = std::chrono::steady_clock;
constexpr size_t CPUCount = static_cast<size_t>(CpuMetric::Count);
constexpr size_t CounterCount = static_cast<size_t>(PerfCounter::Count);
constexpr size_t PassCount = static_cast<size_t>(RenderPass::Count);
const char* cpuNames[] = {"render",
                          "game_update",
                          "scene_sync",
                          "scene_transform",
                          "collision",
                          "navigation",
                          "residents",
                          "enemies",
                          "combat",
                          "interaction",
                          "static_geometry",
                          "dynamic_geometry",
                          "geometry_resolve",
                          "buffer_upload",
                          "ui_collect",
                          "ui_submit",
                          "glyph_raster_upload",
                          "render_targets",
                          "shadow_submit",
                          "world_submit",
                          "particle_submit",
                          "bloom_submit",
                          "composite_submit",
                          "present_wait",
                          "log_enqueue",
                          "world_generate",
                          "gpu_query_poll",
                          "frustum_culling",
                          "shader_compile_link",
                          "model_factory",
                          "giraffe_movement",
                          "neck_action",
                          "collision_cache_refresh",
                          "time_weather_update",
                          "world_connectivity_repair",
                          "stat_progression",
                          "harvest_resolve",
                          "day_night_shadow_update",
                          "world_stream_update",
                          "world_stream_generate",
                          "crafting_transaction",
                          "inventory_mutation",
                          "temperature_survival_update",
                          "human_npc_update",
                          "monitor_snapshot_collect",
                          "monitor_snapshot_publish",
                          "starting_tutorial_flow",
                          "sprite_world_collect",
                          "survival",
                          "save_game",
                          "load_game",
                          "home_base",
                          "environment_mesh_import",
                          "environment_material_import",
                          "skeleton_import",
                          "animation_sample",
                          "grizzly_boss_update",
                          "audio_effect_submit"};
const char* counterNames[] = {"draw_calls",
                              "array_draw_calls",
                              "instanced_draw_calls",
                              "immediate_draw_calls",
                              "submitted_vertices",
                              "gpu_upload_bytes",
                              "actor_count",
                              "transform_cache_hits",
                              "transform_cache_misses",
                              "collision_queries",
                              "collider_tests",
                              "navigation_nodes",
                              "fixed_updates",
                              "ui_quads",
                              "ui_batches",
                              "glyph_cache_misses",
                              "atlas_pages",
                              "atlas_capacity_fallbacks",
                              "model_cache_hits",
                              "model_cache_misses",
                              "visible_instance_submissions",
                              "culled_instance_submissions",
                              "visible_chunk_submissions",
                              "culled_chunk_submissions",
                              "gpu_query_dropped",
                              "frame_width_px",
                              "frame_height_px",
                              "paused",
                              "first_level",
                              "world_seed",
                              "static_vertices",
                              "dynamic_vertices",
                              "particle_vertices",
                              "cached_gpu_models",
                              "cached_model_vertex_bytes",
                              "static_chunks",
                              "static_chunk_vertex_bytes",
                              "multi_draw_calls",
                              "multi_draw_subdraws",
                              "resident_count",
                              "enemy_count",
                              "loot_count",
                              "glyph_atlas_bytes",
                              "render_target_estimated_bytes",
                              "gpu_timing_enabled",
                              "model_factory_cache_hits",
                              "model_factory_cache_misses",
                              "neck_trigger_events",
                              "neck_target_hits",
                              "collision_cache_rebuilds",
                              "collision_cache_entries_refreshed",
                              "world_generation_attempts",
                              "world_generation_bfs_nodes",
                              "world_generation_carved_cells",
                              "player_level_ups",
                              "harvest_neck_hits",
                              "harvest_rewards",
                              "sun_shadows_enabled",
                              "stream_chunks_loaded",
                              "stream_chunks_unloaded",
                              "stream_active_chunks",
                              "stream_resource_overrides",
                              "craft_attempts",
                              "craft_successes",
                              "harvest_tool_blocked",
                              "item_durability_lost",
                              "item_broken",
                              "thermal_damage_hp",
                              "body_temperature_millicelsius",
                              "human_npc_active",
                              "human_npc_simulated",
                              "human_npc_route_requests",
                              "human_npc_attacks",
                              "human_npc_rewards",
                              "human_npc_changed_records",
                              "monitor_snapshot_entities",
                              "monitor_publications",
                              "monitor_publish_failures",
                              "starting_tutorial_transitions",
                              "sprite_world_instances",
                              "sprite_ground_instances",
                              "sprite_shadow_instances",
                              "sprite_atlas_bytes",
                              "sprite_bear_walkers",
                              "sprite_fox_walkers",
                              "sprite_hunter_walkers",
                              "sprite_npc_walk_frame_changes",
                              "ui_texture_bytes",
                              "ui_triangles",
                              "tail_segments",
                              "tail_gather_active",
                              "hunger_damage",
                              "fullness_milli",
                              "save_bytes",
                              "load_bytes",
                              "environment_imported_models",
                              "environment_imported_vertices",
                              "environment_material_layers",
                              "environment_texture_bytes",
                              "skeleton_bones",
                              "skeleton_vertices",
                              "animation_palettes",
                              "animation_uniform_bytes",
                              "fire_light_sources",
                              "tail_torch_active",
                              "grizzly_boss_active",
                              "grizzly_boss_impact_requests",
                              "player_model_vertices",
                              "player_model_texture_bytes",
                              "environment_lod_high",
                              "environment_lod_low",
                              "environment_lod_culled"};
const char* passNames[] =
    {"none", "shadow", "world", "particles", "bloom", "composite", "ui", "inventory_portrait"};
static_assert(sizeof(cpuNames) / sizeof(*cpuNames) == CPUCount, "CPU schema mismatch");
static_assert(sizeof(counterNames) / sizeof(*counterNames) == CounterCount, "Counter schema mismatch");
static_assert(sizeof(passNames) / sizeof(*passNames) == PassCount, "Render pass schema mismatch");

struct Record
{
    std::uint64_t frame = 0;
    bool gpu = false, terminal = false;
    RenderPass pass = RenderPass::None;
    double gpuMs = 0, intervalMs = 0, elapsedMs = 0;
    bool hasInterval = false;
    std::array<double, CPUCount> cpu{};
    std::array<std::uint64_t, CPUCount> calls{};
    std::array<std::uint64_t, CounterCount> counters{};
    std::array<std::uint64_t, PassCount> draws{};
};

struct ProfileState
{
    bool enabled = false, detailed = false, initialized = false, stop = false;
    Record current;
    RenderPass pass = RenderPass::None;
    Clock::time_point previousEnd, sessionStart;
    bool hasEnd = false;
    std::mutex mutex;
    std::condition_variable wake;
    std::deque<Record> queue;
    std::thread writer;
    std::atomic<std::uint64_t> dropped{0};
    std::wstring prefix;
    std::string metadata;
};

ProfileState& State()
{
    static ProfileState state;
    return state;
}

bool Flag(const char* name, bool fallback)
{
    char* value = nullptr;
    size_t length = 0;
    _dupenv_s(&value, &length, name);
    bool result = value ? value[0] != '0' : fallback;
    std::free(value);
    return result;
}

std::string Escape(const std::string& text)
{
    std::string result;
    for (unsigned char c : text)
    {
        if (c == '\\' || c == '"')
            result += '\\';
        result += c < 32 ? ' ' : char(c);
    }
    return result;
}

template <class T, size_t N>
void Fields(std::ostream& out, const std::array<T, N>& values, const char* const* names)
{
    out << '{';
    for (size_t i = 0; i < N; ++i)
    {
        if (i)
            out << ',';
        out << '"' << names[i] << "\":" << values[i];
    }
    out << '}';
}

std::string Serialize(const Record& r)
{
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(4);
    out << "{\"schema_version\":1,\"event\":\""
        << (r.terminal ? "session_end"
            : r.gpu    ? "gpu_pass"
                       : "frame")
        << "\",\"frame_id\":" << r.frame;
    if (r.terminal)
        out << ",\"gpu_query_unresolved_at_shutdown\":"
            << r.counters[static_cast<size_t>(PerfCounter::GPUQueryDropped)];
    else if (r.gpu)
        out << ",\"pass\":\"" << passNames[static_cast<size_t>(r.pass)] << "\",\"gpu_ms\":" << r.gpuMs;
    else
    {
        out << ",\"time_since_start_ms\":" << r.elapsedMs;
        out << ",\"warmup\":" << (r.frame <= 60 ? "true" : "false") << ",\"frame_interval_ms\":";
        if (r.hasInterval)
            out << r.intervalMs;
        else
            out << "null";
        out << ",\"cpu_inclusive_ms\":";
        Fields(out, r.cpu, cpuNames);
        out << ",\"cpu_scope_calls\":";
        Fields(out, r.calls, cpuNames);
        out << ",\"counters\":";
        Fields(out, r.counters, counterNames);
        out << ",\"draw_calls_by_pass\":";
        Fields(out, r.draws, passNames);
    }
    out << ",\"logger_dropped_records_total\":" << State().dropped.load() << "}\n";
    return out.str();
}

void WriteLoop()
{
    auto& s = State();
    FILE* file = nullptr;
    size_t bytes = 0, segment = 0;
    std::vector<double> intervals;
    double windowMs = 0, drawSum = 0;
    auto open = [&]()
    {
        if (file)
            std::fclose(file);
        std::wstring path = s.prefix + L"-" + std::to_wstring(segment++ % 4) + L".jsonl";
        file = nullptr;
        _wfopen_s(&file, path.c_str(), L"wb");
        bytes = 0;
        if (file)
        {
            std::fwrite(s.metadata.data(), 1, s.metadata.size(), file);
            bytes = s.metadata.size();
        }
    };
    open();
    if (!file)
        std::fprintf(stderr, "Profiler: log file unavailable; console summaries only.\n");
    while (true)
    {
        Record record;
        {
            std::unique_lock<std::mutex> lock(s.mutex);
            s.wake.wait(lock,
                        [&]
                        {
                            return s.stop || !s.queue.empty();
                        });
            if (s.queue.empty() && s.stop)
                break;
            record = s.queue.front();
            s.queue.pop_front();
        }
        std::string line = Serialize(record);
        if (file)
        {
            if (bytes + line.size() > 8 * 1024 * 1024)
                open();
            if (file)
            {
                size_t written = std::fwrite(line.data(), 1, line.size(), file);
                bytes += written;
                if (written != line.size())
                {
                    std::fprintf(stderr, "Profiler: disk write failed; file logging stopped.\n");
                    std::fclose(file);
                    file = nullptr;
                }
            }
        }
        if (!record.gpu && !record.terminal && record.hasInterval)
        {
            intervals.push_back(record.intervalMs);
            windowMs += record.intervalMs;
            drawSum += double(record.counters[static_cast<size_t>(PerfCounter::DrawCalls)]);
            if (windowMs >= 1000)
            {
                std::sort(intervals.begin(), intervals.end());
                double p95 = intervals[static_cast<size_t>((intervals.size() - 1) * .95)];
                std::printf("[PERF] fps=%.1f frame_p95_ms=%.2f draw_calls_avg=%.1f dropped=%llu\n",
                            intervals.size() * 1000.0 / windowMs,
                            p95,
                            drawSum / intervals.size(),
                            static_cast<unsigned long long>(s.dropped.load()));
                if (file)
                    std::fflush(file);
                intervals.clear();
                windowMs = drawSum = 0;
            }
        }
    }
    if (file)
        std::fclose(file);
}

void Enqueue(const Record& record)
{
    auto& s = State();
    std::unique_lock<std::mutex> lock(s.mutex, std::try_to_lock);
    if (!lock.owns_lock() || s.queue.size() >= 512)
    {
        ++s.dropped;
        return;
    }
    s.queue.push_back(record);
    lock.unlock();
    s.wake.notify_one();
}
} // namespace

void Profiler::Initialize(const std::string& graphics)
{
    auto& s = State();
    if (s.initialized)
        return;
    s.initialized = true;
    s.enabled = Flag("SG_PROFILE", true);
    s.detailed = Flag("SG_PROFILE_DETAIL", false);
    if (!s.enabled)
        return;
    wchar_t exe[32768]{};
    GetModuleFileNameW(nullptr, exe, 32768);
    std::wstring directory(exe);
    directory = directory.substr(0, directory.find_last_of(L"\\/")) + L"\\Logs";
    CreateDirectoryW(directory.c_str(), nullptr);
    auto stamp = std::chrono::duration_cast<std::chrono::milliseconds>(
                     std::chrono::system_clock::now().time_since_epoch())
                     .count();
    s.prefix =
        directory + L"\\profile-" + std::to_wstring(stamp) + L"-" + std::to_wstring(GetCurrentProcessId());
#ifdef NDEBUG
    const char* build = "release";
#else
    const char* build = "debug";
#endif
    s.metadata =
        "{\"schema_version\":1,\"event\":\"session\",\"session_id\":\"" + std::to_string(stamp) + "-" +
        std::to_string(GetCurrentProcessId()) + "\",\"build\":\"" + build + "\",\"graphics\":\"" +
        Escape(graphics) + "\",\"detailed_cpu\":" + (s.detailed ? "true" : "false") +
        ",\"timer_interval_ms\":" + (Uncapped() ? "0" : "16") +
        ",\"gpu_timing_requested\":" + (GPUTimingRequested() ? "true" : "false") +
        ",\"render_pipeline\":\"actor_queue_v1\",\"gpu_result_policy\":\"asynchronous_frame_id_join\",\"retention_bytes\":33554432}\n";
    s.stop = false;
    s.sessionStart = Clock::now();
    try
    {
        s.writer = std::thread(WriteLoop);
    }
    catch (const std::exception&)
    {
        s.enabled = false;
        std::fprintf(stderr, "Profiler: writer thread unavailable; profiling disabled.\n");
        return;
    }
    std::printf("Profiler JSONL: %ls-[0..3].jsonl\n", s.prefix.c_str());
}

void Profiler::Shutdown()
{
    auto& s = State();
    if (!s.initialized)
        return;
    if (s.enabled)
    {
        Record terminal;
        terminal.terminal = true;
        terminal.frame = s.current.frame;
        terminal.counters = s.current.counters;
        Enqueue(terminal);
    }
    s.enabled = false;
    {
        std::lock_guard<std::mutex> lock(s.mutex);
        s.stop = true;
    }
    s.wake.notify_one();
    if (s.writer.joinable())
        s.writer.join();
}

bool Profiler::Enabled()
{
    return State().enabled;
}

bool Profiler::Detailed()
{
    return State().detailed;
}

bool Profiler::GPUTimingRequested()
{
    static bool value = Flag("SG_PROFILE_GPU", true);
    return value;
}

bool Profiler::Uncapped()
{
    static bool value = Flag("SG_UNCAPPED", false);
    return value;
}

std::uint64_t Profiler::Frame()
{
    return State().current.frame;
}

void Profiler::BeginFrame()
{
    if (Enabled())
        ++State().current.frame;
}

void Profiler::EndFrame()
{
    if (!Enabled())
        return;
    auto& s = State();
    auto now = Clock::now();
    s.current.elapsedMs = std::chrono::duration<double, std::milli>(now - s.sessionStart).count();
    s.current.hasInterval = s.hasEnd;
    s.current.intervalMs =
        s.hasEnd ? std::chrono::duration<double, std::milli>(now - s.previousEnd).count() : 0;
    s.previousEnd = now;
    s.hasEnd = true;
    auto begin = Clock::now();
    Enqueue(s.current);
    auto id = s.current.frame;
    s.current = Record{};
    s.current.frame = id;
    CPU(CpuMetric::LogEnqueue, std::chrono::duration<double, std::milli>(Clock::now() - begin).count());
}

void Profiler::Add(PerfCounter c, std::uint64_t value)
{
    if (Enabled())
        State().current.counters[static_cast<size_t>(c)] += value;
}

void Profiler::Set(PerfCounter c, std::uint64_t value)
{
    if (Enabled())
        State().current.counters[static_cast<size_t>(c)] = value;
}

void Profiler::CPU(CpuMetric metric, double ms)
{
    if (!Enabled())
        return;
    State().current.cpu[static_cast<size_t>(metric)] += ms;
    ++State().current.calls[static_cast<size_t>(metric)];
}

void Profiler::GPU(std::uint64_t frame, RenderPass pass, double ms)
{
    if (!Enabled())
        return;
    Record record;
    record.gpu = true;
    record.frame = frame;
    record.pass = pass;
    record.gpuMs = ms;
    Enqueue(record);
}

void Profiler::Pass(RenderPass pass)
{
    State().pass = pass;
}

void Profiler::Draw(std::uint64_t vertices, bool instanced, bool immediate, bool multi)
{
    Add(PerfCounter::DrawCalls);
    Add(immediate   ? PerfCounter::ImmediateDraws
        : instanced ? PerfCounter::InstanceDraws
        : multi     ? PerfCounter::MultiDraws
                    : PerfCounter::ArrayDraws);
    Add(PerfCounter::SubmittedVertices, vertices);
    if (Enabled())
        ++State().current.draws[static_cast<size_t>(State().pass)];
}

CpuScope::CpuScope(CpuMetric metric, bool detailed)
    : metric(metric), enabled(Profiler::Enabled() && (!detailed || Profiler::Detailed()))
{
    if (enabled)
        start = Clock::now();
}

CpuScope::~CpuScope()
{
    if (enabled)
        Profiler::CPU(metric, std::chrono::duration<double, std::milli>(Clock::now() - start).count());
}
} // namespace tutorial
