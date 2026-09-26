#pragma once
#include <map>
#include <memory>

namespace tutorial
{
class Geometry;
enum class ModelKind
{
    BipedGiraffe
};

struct GiraffeModel
{
    std::shared_ptr<const Geometry> body, leg, neck, head;
};

// Factory creates immutable CPU meshes; the cache owns them for renderer lifetime.
class ModelFactory
{
public:
    static std::shared_ptr<const GiraffeModel> Create(ModelKind kind);
};

class ModelCache
{
public:
    std::shared_ptr<const GiraffeModel> Get(ModelKind kind);
    void Clear();

private:
    std::map<ModelKind, std::shared_ptr<const GiraffeModel>> models;
};
} // namespace tutorial
