#include "stdafx.h"
#include "SceneGraph.h"
#include "Profiler.h"
#include <cmath>
#include <stdexcept>

namespace tutorial
{
SceneMatrix SceneMatrix::Identity()
{
    SceneMatrix result;
    result.m[0] = result.m[5] = result.m[10] = result.m[15] = 1;
    return result;
}

SceneMatrix SceneMatrix::FromTransform(const Transform& t, bool screen)
{
    SceneMatrix result = Identity();
    float c = std::cos(t.yaw), s = std::sin(t.yaw);
    result.m[0] = c * t.scale.x;
    result.m[2] = -s * t.scale.x;
    result.m[5] = t.scale.y;
    result.m[8] = s * t.scale.z;
    result.m[10] = c * t.scale.z;
    result.m[12] = t.position.x;
    result.m[13] = t.position.y;
    result.m[14] = t.position.z;
    if (!screen)
    {
        // R_yaw * R_pitch * Scale: positive local pitch bends +Y toward local +Z.
        float cp = std::cos(t.pitch), sp = std::sin(t.pitch);
        result.m[4] = s * sp * t.scale.y;
        result.m[5] = cp * t.scale.y;
        result.m[6] = c * sp * t.scale.y;
        result.m[8] = s * cp * t.scale.z;
        result.m[9] = -sp * t.scale.z;
        result.m[10] = c * cp * t.scale.z;
    }
    if (screen)
    {
        result.m[1] = s * t.scale.x;
        result.m[2] = 0;
        result.m[4] = -s * t.scale.y;
        result.m[5] = c * t.scale.y;
        result.m[8] = 0;
        result.m[10] = t.scale.z;
    }
    return result;
}

SceneMatrix SceneMatrix::operator*(const SceneMatrix& b) const
{
    SceneMatrix result;
    for (int column = 0; column < 4; ++column)
        for (int row = 0; row < 4; ++row)
            for (int k = 0; k < 4; ++k)
                result.m[column * 4 + row] += m[k * 4 + row] * b.m[column * 4 + k];
    return result;
}

Vec3 SceneMatrix::Point(Vec3 p) const
{
    return {m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12],
            m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
            m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]};
}

bool SceneMatrix::Inverse(SceneMatrix& r) const
{
    float determinant = m[0] * (m[5] * m[10] - m[9] * m[6]) - m[4] * (m[1] * m[10] - m[9] * m[2]) +
                        m[8] * (m[1] * m[6] - m[5] * m[2]);
    if (std::abs(determinant) < .000001f)
        return false;
    r = Identity();
    r.m[0] = (m[5] * m[10] - m[9] * m[6]) / determinant;
    r.m[4] = (m[8] * m[6] - m[4] * m[10]) / determinant;
    r.m[8] = (m[4] * m[9] - m[8] * m[5]) / determinant;
    r.m[1] = (m[9] * m[2] - m[1] * m[10]) / determinant;
    r.m[5] = (m[0] * m[10] - m[8] * m[2]) / determinant;
    r.m[9] = (m[8] * m[1] - m[0] * m[9]) / determinant;
    r.m[2] = (m[1] * m[6] - m[5] * m[2]) / determinant;
    r.m[6] = (m[4] * m[2] - m[0] * m[6]) / determinant;
    r.m[10] = (m[0] * m[5] - m[4] * m[1]) / determinant;
    Vec3 translation = r.Point({-m[12], -m[13], -m[14]});
    r.m[12] = translation.x;
    r.m[13] = translation.y;
    r.m[14] = translation.z;
    return true;
}

Vec3 SceneMatrix::Normal(Vec3 p) const
{
    SceneMatrix inverse;
    if (!Inverse(inverse))
        return {0, 1, 0};
    Vec3 result{inverse.m[0] * p.x + inverse.m[1] * p.y + inverse.m[2] * p.z,
                inverse.m[4] * p.x + inverse.m[5] * p.y + inverse.m[6] * p.z,
                inverse.m[8] * p.x + inverse.m[9] * p.y + inverse.m[10] * p.z};
    float length = std::sqrt(result.x * result.x + result.y * result.y + result.z * result.z);
    return length > .000001f ? result * (1.f / length) : Vec3{0, 1, 0};
}

ActorId Actor::Id() const
{
    return id;
}

ActorId Actor::Parent() const
{
    return parent;
}

const std::string& Actor::Name() const
{
    return name;
}

const Transform& Actor::LocalTransform() const
{
    return local;
}

void Actor::SetLocalTransform(const Transform& value)
{
    if (local.position.x == value.position.x && local.position.y == value.position.y &&
        local.position.z == value.position.z && local.scale.x == value.scale.x &&
        local.scale.y == value.scale.y && local.scale.z == value.scale.z && local.yaw == value.yaw &&
        local.pitch == value.pitch)
        return;
    local = value;
    ++localRevision;
    if (collisionRevision && subtreeColliders != 0)
        ++*collisionRevision;
}

void Actor::SetVisible(bool value)
{
    visible = value;
}

void Actor::SetActive(bool value)
{
    if (active == value)
        return;
    active = value;
    if (collisionRevision && subtreeColliders != 0)
        ++*collisionRevision;
}

bool Actor::Visible() const
{
    return visible;
}

bool Actor::Active() const
{
    return active;
}

SceneSpace Actor::Space() const
{
    return space;
}

Actor& SceneGraph::Create(const std::string& name, ActorId parent, SceneSpace space)
{
    if (Find(name) || (parent && !Find(parent)))
        throw std::invalid_argument("Duplicate actor name or missing parent");
    auto actor = std::make_unique<Actor>();
    removedNames.erase(name);
    actor->id = nextId++;
    actor->collisionRevision = &collisionRevision;
    ++revision;
    actor->name = name;
    actor->parent = parent;
    actor->space = parent ? Find(parent)->Space() : space;
    Actor& result = *actor;
    names.emplace(name, actor->id);
    actors.emplace(actor->id, std::move(actor));
    return result;
}

Actor& SceneGraph::Ensure(const std::string& name, ActorId parent, Vec3 position)
{
    if (auto actor = Find(name))
        return *actor;
    Actor& actor = Create(name, parent);
    actor.local.position = position;
    return actor;
}

Actor* SceneGraph::Find(ActorId id)
{
    auto found = actors.find(id);
    return found == actors.end() ? nullptr : found->second.get();
}

const Actor* SceneGraph::Find(ActorId id) const
{
    auto found = actors.find(id);
    return found == actors.end() ? nullptr : found->second.get();
}

Actor* SceneGraph::Find(const std::string& name)
{
    auto found = names.find(name);
    return found == names.end() ? nullptr : Find(found->second);
}

const Actor* SceneGraph::Find(const std::string& name) const
{
    auto found = names.find(name);
    return found == names.end() ? nullptr : Find(found->second);
}

bool SceneGraph::Reparent(ActorId child, ActorId parent)
{
    Actor* actor = Find(child);
    if (!actor || (parent && (!Find(parent) || Find(parent)->Space() != actor->Space())))
        return false;
    for (ActorId at = parent; at; at = Find(at)->Parent())
        if (at == child)
            return false;
    if (actor->subtreeColliders != 0)
    {
        AdjustColliderAncestors(actor->parent, actor->subtreeColliders, false);
        AdjustColliderAncestors(parent, actor->subtreeColliders, true);
        ++collisionRevision;
    }
    actor->parent = parent;
    ++actor->localRevision;
    return true;
}

void SceneGraph::Destroy(ActorId id, bool remember)
{
    const Actor* root = Find(id);
    if (!root)
    {
        return;
    }
    if (root->subtreeColliders != 0)
    {
        AdjustColliderAncestors(root->parent, root->subtreeColliders, false);
        ++collisionRevision;
    }

    std::map<ActorId, std::vector<ActorId>> children;
    for (const auto& pair : actors)
        children[pair.second->Parent()].push_back(pair.first);

    std::vector<ActorId> pending{id};
    std::vector<ActorId> removed;
    while (!pending.empty())
    {
        const ActorId current = pending.back();
        pending.pop_back();
        removed.push_back(current);

        const auto found = children.find(current);
        if (found != children.end())
            pending.insert(pending.end(), found->second.begin(), found->second.end());
    }

    for (ActorId actorId : removed)
    {
        const Actor* actor = Find(actorId);
        if (!actor)
            continue;
        if (remember)
            removedNames.insert(actor->Name());
        names.erase(actor->Name());
        colliders.erase(actorId);
        actors.erase(actorId);
    }

    ++revision;
}

void SceneGraph::Clear()
{
    actors.clear();
    names.clear();
    colliders.clear();
    collisionSnapshots.clear();
    ++collisionRevision;
    removedNames.clear();
    ++revision;
    // Never reuse a stale ID after a level transition.
}

SceneMatrix SceneGraph::WorldMatrix(ActorId id) const
{
    const Actor* actor = Find(id);
    if (!actor)
        return SceneMatrix::Identity();
    SceneMatrix parentMatrix = WorldMatrix(actor->Parent());
    const Actor* parent = Find(actor->Parent());
    std::uint64_t parentVersion = parent ? parent->worldRevision : 0;
    if (actor->cachedRevision != actor->localRevision || actor->parentRevision != parentVersion)
    {
        CpuScope scope(CpuMetric::SceneTransform, true);
        Profiler::Add(PerfCounter::TransformMisses);
        actor->cachedWorld = parentMatrix * SceneMatrix::FromTransform(actor->LocalTransform(),
                                                                       actor->Space() == SceneSpace::Screen);
        actor->invertible = actor->cachedWorld.Inverse(actor->cachedInverse);
        actor->cachedRevision = actor->localRevision;
        actor->parentRevision = parentVersion;
        actor->worldRevision = ++revision;
    }
    else
        Profiler::Add(PerfCounter::TransformHits);
    return actor->cachedWorld;
}

Vec3 SceneGraph::WorldPosition(ActorId id) const
{
    return WorldMatrix(id).Point({});
}

bool SceneGraph::SetWorldPosition(ActorId id, Vec3 position)
{
    auto actor = Find(id);
    if (!actor)
        return false;
    SceneMatrix inverse;
    if (!WorldMatrix(actor->Parent()).Inverse(inverse))
        return false;
    Transform next = actor->local;
    next.position = inverse.Point(position);
    actor->SetLocalTransform(next);
    return true;
}

bool SceneGraph::IsActive(ActorId id) const
{
    if (!Find(id))
        return false;
    for (auto actor = Find(id); actor; actor = Find(actor->Parent()))
        if (!actor->Active())
            return false;
    return true;
}

float SceneGraph::WorldYaw(ActorId id) const
{
    SceneMatrix matrix = WorldMatrix(id);
    return std::atan2(matrix.m[8], matrix.m[10]);
}

bool SceneGraph::SetWorldYaw(ActorId id, float yaw)
{
    Actor* actor = Find(id);
    if (!actor || actor->Space() != SceneSpace::World)
        return false;
    SceneMatrix inverse;
    if (!WorldMatrix(actor->Parent()).Inverse(inverse))
        return false;
    Vec3 direction = inverse.Point({std::sin(yaw), 0, std::cos(yaw)}) - inverse.Point({});
    Transform next = actor->local;
    next.yaw = std::atan2(direction.x, direction.z);
    actor->SetLocalTransform(next);
    return true;
}

bool SceneGraph::IsVisible(ActorId id) const
{
    if (!IsActive(id))
        return false;
    for (auto actor = Find(id); actor; actor = Find(actor->Parent()))
        if (!actor->Visible())
            return false;
    return true;
}

void SceneGraph::Visit(const std::function<void(const Actor&)>& visitor) const
{
    std::map<ActorId, std::vector<ActorId>> children;
    for (const auto& pair : actors)
        children[pair.second->Parent()].push_back(pair.first);
    std::function<void(ActorId)> visit = [&](ActorId parent)
    {
        for (ActorId id : children[parent])
        {
            if (const Actor* actor = Find(id))
            {
                visitor(*actor);
                visit(id);
            }
        }
    };
    visit(0);
}

std::size_t SceneGraph::Size() const
{
    return actors.size();
}

bool SceneGraph::WasDestroyed(const std::string& name) const
{
    return removedNames.count(name) != 0;
}

void SceneGraph::SetCollider(ActorId actor, ActorCollider collider)
{
    if (!Find(actor))
        return;
    auto found = colliders.find(actor);
    if (found != colliders.end() && found->second.halfX == collider.halfX &&
        found->second.halfZ == collider.halfZ && found->second.ellipse == collider.ellipse)
        return;

    if (found == colliders.end())
    {
        AdjustColliderAncestors(actor, 1, true);
    }
    colliders[actor] = collider;
    ++collisionRevision;
}

void SceneGraph::AdjustColliderAncestors(ActorId id, std::size_t count, bool adding)
{
    for (Actor* actor = Find(id); actor; actor = Find(actor->parent))
    {
        if (adding)
        {
            actor->subtreeColliders += count;
        }
        else
        {
            actor->subtreeColliders -= count;
        }
    }
}

void SceneGraph::RefreshCollisions() const
{
    if (cachedCollisionRevision == collisionRevision)
        return;

    CpuScope scope(CpuMetric::CollisionCache);
    Profiler::Add(PerfCounter::CollisionCacheRebuilds);
    collisionSnapshots.clear();
    collisionSnapshots.reserve(colliders.size());
    std::size_t examined = 0;
    for (const auto& entry : colliders)
    {
        ++examined;
        if (!IsActive(entry.first))
            continue;
        WorldMatrix(entry.first);
        const Actor* actor = Find(entry.first);
        if (!actor->invertible)
            continue;
        const SceneMatrix& inverse = actor->cachedInverse;
        CollisionSnapshot snapshot;
        snapshot.inverse = inverse;
        snapshot.collider = entry.second;
        snapshot.examined = examined;
        snapshot.radiusX = std::sqrt(inverse.m[0] * inverse.m[0] + inverse.m[8] * inverse.m[8]);
        snapshot.radiusZ = std::sqrt(inverse.m[2] * inverse.m[2] + inverse.m[10] * inverse.m[10]);
        collisionSnapshots.push_back(snapshot);
    }
    Profiler::Add(PerfCounter::CollisionCacheEntries, collisionSnapshots.size());
    cachedCollisionRevision = collisionRevision;
}

bool SceneGraph::Blocks(Vec3 position, float radius) const
{
    CpuScope scope(CpuMetric::Collision, true);
    Profiler::Add(PerfCounter::CollisionQueries);
    RefreshCollisions();
    for (const auto& snapshot : collisionSnapshots)
    {
        const SceneMatrix& inverse = snapshot.inverse;
        Vec3 p = inverse.Point(position);
        // Conservative expansion also handles parent nonuniform scale and shear.
        float x = snapshot.collider.halfX + radius * snapshot.radiusX;
        float z = snapshot.collider.halfZ + radius * snapshot.radiusZ;
        if (snapshot.collider.ellipse)
        {
            if (p.x * p.x / (x * x) + p.z * p.z / (z * z) < 1)
            {
                Profiler::Add(PerfCounter::ColliderTests, snapshot.examined);
                return true;
            }
        }
        else if (std::abs(p.x) < x && std::abs(p.z) < z)
        {
            Profiler::Add(PerfCounter::ColliderTests, snapshot.examined);
            return true;
        }
    }
    // Preserve the original candidate-count semantics, including inactive entries.
    Profiler::Add(PerfCounter::ColliderTests, colliders.size());
    return false;
}
} // namespace tutorial
