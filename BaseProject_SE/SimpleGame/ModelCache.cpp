#include "stdafx.h"
#include "ModelCache.h"
#include "Renderer.h"
#include "Profiler.h"
#include <stdexcept>

namespace tutorial
{
namespace
{
void Cylinder(Geometry& mesh, Vec3 bottom, Vec3 top, float radius, Color color)
{
    const int sides = 12;
    for (int i = 0; i < sides; ++i)
    {
        float a = i * 6.2831853f / sides, b = (i + 1) * 6.2831853f / sides;
        Vec3 u{std::cos(a) * radius, 0, std::sin(a) * radius};
        Vec3 v{std::cos(b) * radius, 0, std::sin(b) * radius};
        mesh.Triangle(bottom + u, top + u, top + v, color);
        mesh.Triangle(bottom + u, top + v, bottom + v, color);
        mesh.Triangle(top, top + v, top + u, color);
        mesh.Triangle(bottom, bottom + u, bottom + v, color);
    }
}
} // namespace

std::shared_ptr<const GiraffeModel> ModelFactory::Create(ModelKind kind)
{
    CpuScope scope(CpuMetric::ModelFactory);
    if (kind != ModelKind::BipedGiraffe)
        throw std::invalid_argument("Unknown model kind");
    auto model = std::make_shared<GiraffeModel>();
    auto body = std::make_shared<Geometry>();
    auto leg = std::make_shared<Geometry>();
    auto neck = std::make_shared<Geometry>();
    auto head = std::make_shared<Geometry>();
    Color gold{.94f, .68f, .28f}, spots{.43f, .24f, .10f}, hoof{.24f, .19f, .13f};

    body->Ellipsoid({0, 1.28f, 0}, {.52f, .68f, .34f}, gold);
    body->Box({0, 1.08f, 0}, {.93f, .38f, .61f}, {.26f, .48f, .48f});
    for (int side : {-1, 1})
    {
        Cylinder(*body, {side * .49f, .92f, 0}, {side * .57f, 1.63f, 0}, .12f, gold);
        body->Ellipsoid({side * .22f, 1.64f, .31f}, {.12f, .16f, .04f}, spots, 8, 5);
    }
    Cylinder(*leg, {0, .18f, 0}, {0, .95f, 0}, .14f, gold);
    leg->Box({0, .12f, .07f}, {.3f, .24f, .4f}, hoof);
    Cylinder(*neck, {}, {0, 2.4f, .4f}, .23f, gold);
    for (int i = 0; i < 6; ++i)
    {
        float y = .25f + i * .36f;
        neck->Ellipsoid({i % 2 ? .14f : -.14f, y, y / 6 + .16f}, {.10f, .13f, .065f}, spots, 8, 5);
    }
    head->Ellipsoid({}, {.31f, .28f, .39f}, gold);
    head->Ellipsoid({0, -.09f, .32f}, {.27f, .18f, .30f}, {.91f, .76f, .47f});
    for (int side : {-1, 1})
    {
        head->Ellipsoid({side * .38f, .12f, 0}, {.23f, .08f, .13f}, gold, 10, 6);
        Cylinder(*head, {side * .15f, .18f, 0}, {side * .15f, .52f, 0}, .055f, gold);
        head->Ellipsoid({side * .15f, .53f, 0}, {.08f, .08f, .08f}, spots, 8, 5);
        head->Ellipsoid({side * .25f, .05f, .23f}, {.055f, .07f, .05f}, hoof, 8, 5);
    }
    model->body = body;
    model->leg = leg;
    model->neck = neck;
    model->head = head;
    return model;
}

std::shared_ptr<const GiraffeModel> ModelCache::Get(ModelKind kind)
{
    auto found = models.find(kind);
    if (found != models.end())
    {
        Profiler::Add(PerfCounter::FactoryHits);
        return found->second;
    }
    Profiler::Add(PerfCounter::FactoryMisses);
    auto model = ModelFactory::Create(kind);
    models.emplace(kind, model);
    return model;
}

void ModelCache::Clear()
{
    models.clear();
}
} // namespace tutorial
