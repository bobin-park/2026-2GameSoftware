#include "stdafx.h"
#include "Renderer.h"
#include "Profiler.h"
#include <algorithm>

namespace tutorial
{
void Geometry::BeginScene(SceneGraph& graph, const std::string& group)
{
    scene = &graph;
    prefix = group;
    root = graph.Ensure(group, graph.Ensure("world").Id()).Id();
    vertices.clear();
    sourceVertices.clear();
    batches.clear();
    resolvedState.clear();
    objectIndex = 0;
    captureDepth = 0;
}

ActorGeometryScope::ActorGeometryScope(Geometry& mesh,
                                       const std::string& name,
                                       Vec3 position,
                                       float sourceYaw,
                                       const std::string& parentName)
    : geometry(mesh), origin(position), yaw(sourceYaw)
{
    if (!geometry.scene)
        return;
    owner = geometry.captureDepth++ == 0;
    if (!owner)
        return;
    // Procedural effects retain their animated vertex positions; their Actor adds a scene offset.
    if (name.empty() && geometry.prefix != "scenery")
        origin = position = {};
    std::string key =
        name.empty() ? geometry.prefix + "/object/" + std::to_string(geometry.objectIndex++) : name;
    begin = geometry.vertices.size();
    geometry.captureActor = 0;
    geometry.captureOrigin = origin;
    geometry.captureYaw = yaw;
    if (geometry.scene->WasDestroyed(key))
        return;
    const Actor* parent = parentName.empty() ? nullptr : geometry.scene->Find(parentName);
    if (!parentName.empty() && !parent)
        return;
    auto existing = geometry.scene->Find(key);
    actor = geometry.scene->Ensure(key, parent ? parent->Id() : geometry.root).Id();
    geometry.captureActor = actor;
    if (!existing && !parent)
        geometry.scene->SetWorldPosition(actor, position);
    begin = geometry.vertices.size();
}

ActorGeometryScope::~ActorGeometryScope()
{
    if (!geometry.scene)
        return;
    --geometry.captureDepth;
    if (owner)
        geometry.batches.push_back({actor, begin, geometry.vertices.size(), origin, yaw});
}

void Geometry::EndScene(bool sprite)
{
    spriteGeometry = sprite;
    std::vector<ActorId> current;
    for (const auto& batch : batches)
        current.push_back(batch.actor);
    std::sort(current.begin(), current.end());
    for (ActorId id : previousActors)
        if (!std::binary_search(current.begin(), current.end(), id))
            scene->Destroy(id, false);
    previousActors = std::move(current);
    sourceVertices = vertices;
    ResolveScene();
}

bool Geometry::ResolveScene()
{
    CpuScope scope(CpuMetric::GeometryResolve);
    if (!scene)
        return false;
    std::vector<float> state;
    for (const auto& batch : batches)
    {
        SceneMatrix matrix = scene->WorldMatrix(batch.actor);
        state.insert(state.end(), matrix.m, matrix.m + 16);
        state.push_back(scene->IsVisible(batch.actor) ? 1.f : 0.f);
    }
    if (state == resolvedState)
        return false;
    resolvedState = std::move(state);
    vertices.clear();
    for (const auto& batch : batches)
    {
        if (!scene->IsVisible(batch.actor))
            continue;
        SceneMatrix matrix = scene->WorldMatrix(batch.actor);
        SceneMatrix inverse;
        if (!matrix.Inverse(inverse))
            continue;
        float cosine = std::cos(batch.yaw), sine = std::sin(batch.yaw);
        auto unrotate = [cosine, sine](Vec3 p)
        {
            return Vec3{cosine * p.x - sine * p.z, p.y, sine * p.x + cosine * p.z};
        };
        for (size_t i = batch.begin; i < batch.end; ++i)
        {
            Vertex vertex = sourceVertices[i];
            vertex.position = matrix.Point(unrotate(vertex.position - batch.origin));
            if (!spriteGeometry)
            {
                Vec3 n = unrotate(vertex.normal);
                n = {inverse.m[0] * n.x + inverse.m[1] * n.y + inverse.m[2] * n.z,
                     inverse.m[4] * n.x + inverse.m[5] * n.y + inverse.m[6] * n.z,
                     inverse.m[8] * n.x + inverse.m[9] * n.y + inverse.m[10] * n.z};
                float length = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
                vertex.normal = length > .000001f ? n * (1.f / length) : Vec3{0, 1, 0};
            }
            vertices.push_back(vertex);
        }
    }
    if (spriteGeometry)
    {
        std::vector<std::array<Vertex, 6>> sprites(vertices.size() / 6);
        for (size_t i = 0; i < sprites.size(); ++i)
            std::copy_n(vertices.begin() + i * 6, 6, sprites[i].begin());
        // Fixed quarter-view camera looks along (-1, -1, -1).
        std::stable_sort(sprites.begin(),
                         sprites.end(),
                         [](const std::array<Vertex, 6>& a, const std::array<Vertex, 6>& b)
                         {
                             Vec3 pa = a[0].position + a[2].position;
                             Vec3 pb = b[0].position + b[2].position;
                             return pa.x + pa.y + pa.z < pb.x + pb.y + pb.z;
                         });
        vertices.clear();
        for (const auto& sprite : sprites)
            vertices.insert(vertices.end(), sprite.begin(), sprite.end());
    }
    return true;
}
} // namespace tutorial
