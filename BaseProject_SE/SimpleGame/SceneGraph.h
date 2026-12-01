#pragma once
#include "SceneTypes.h"
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <memory>
#include <string>
#include <vector>

namespace tutorial
{
using ActorId = std::uint64_t;

struct SceneMatrix
{
    float m[16]{};
    static SceneMatrix Identity();
    static SceneMatrix FromTransform(const Transform& transform, bool screen = false);
    SceneMatrix operator*(const SceneMatrix& other) const;
    Vec3 Point(Vec3 value) const;
    Vec3 Normal(Vec3 value) const;
    bool Inverse(SceneMatrix& result) const;
};

enum class SceneSpace
{
    World,
    Screen
};

struct ActorCollider
{
    float halfX = 1;
    float halfZ = 1;
    bool ellipse = false;
};

// SceneGraph owns actors. Gameplay and rendering keep IDs, never owning raw pointers.
class Actor
{
public:
    Actor() = default;
    Actor(const Actor&) = delete;
    Actor& operator=(const Actor&) = delete;
    ActorId Id() const;
    ActorId Parent() const;
    const std::string& Name() const;
    const Transform& LocalTransform() const;
    void SetLocalTransform(const Transform& value);
    void SetVisible(bool value);
    void SetActive(bool value);
    bool Visible() const;
    bool Active() const;
    SceneSpace Space() const;

private:
    friend class SceneGraph;
    ActorId id = 0;
    ActorId parent = 0;
    std::string name;
    Transform local;
    bool visible = true;
    bool active = true;
    SceneSpace space = SceneSpace::World;
    std::uint64_t localRevision = 1;
    std::uint64_t* collisionRevision = nullptr;
    std::size_t subtreeColliders = 0;
    mutable std::uint64_t cachedRevision = 0;
    mutable std::uint64_t parentRevision = 0;
    mutable std::uint64_t worldRevision = 0;
    mutable SceneMatrix cachedWorld;
    mutable SceneMatrix cachedInverse;
    mutable bool invertible = false;
};

class SceneGraph
{
public:
    SceneGraph() = default;
    SceneGraph(const SceneGraph&) = delete;
    SceneGraph& operator=(const SceneGraph&) = delete;
    Actor& Create(const std::string& name, ActorId parent = 0, SceneSpace space = SceneSpace::World);
    Actor& Ensure(const std::string& name, ActorId parent = 0, Vec3 position = {});
    Actor* Find(ActorId id);
    const Actor* Find(ActorId id) const;
    Actor* Find(const std::string& name);
    const Actor* Find(const std::string& name) const;
    bool Reparent(ActorId child, ActorId parent);
    void Destroy(ActorId id, bool remember = true);
    bool WasDestroyed(const std::string& name) const;
    void Clear();
    SceneMatrix WorldMatrix(ActorId id) const;
    Vec3 WorldPosition(ActorId id) const;
    bool SetWorldPosition(ActorId id, Vec3 position);
    float WorldYaw(ActorId id) const;
    bool SetWorldYaw(ActorId id, float yaw);
    bool IsVisible(ActorId id) const;
    bool IsActive(ActorId id) const;
    void Visit(const std::function<void(const Actor&)>& visitor) const;
    std::size_t Size() const;
    void SetCollider(ActorId actor, ActorCollider collider);
    bool Blocks(Vec3 position, float radius = .4f) const;

private:
    struct CollisionSnapshot
    {
        SceneMatrix inverse;
        ActorCollider collider;
        float radiusX = 0;
        float radiusZ = 0;
        std::size_t examined = 0;
    };

    void AdjustColliderAncestors(ActorId id, std::size_t count, bool adding);
    void RefreshCollisions() const;
    std::uint64_t collisionRevision = 1;
    mutable std::uint64_t cachedCollisionRevision = 0;
    mutable std::vector<CollisionSnapshot> collisionSnapshots;
    mutable std::uint64_t revision = 1;
    ActorId nextId = 1;
    std::map<ActorId, std::unique_ptr<Actor>> actors;
    std::map<std::string, ActorId> names;
    std::map<ActorId, ActorCollider> colliders;
    std::set<std::string> removedNames;
};
} // namespace tutorial
