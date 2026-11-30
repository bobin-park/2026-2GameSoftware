#include "stdafx.h"
#include "Environment3D.h"
#include "InfiniteWorldManager.h"
#include "DrawCallCounter.h"
#include "EnvironmentMaterials.h"
#include "EnvironmentShaders.h"
#include <Windows.h>
#include <algorithm>
#include <cstddef>
#include <iostream>

namespace tutorial
{
namespace
{
static_assert(sizeof(LakeVertex) == 9 * sizeof(float), "Lake vertex must not inherit environment sway");
static_assert(sizeof(EnvironmentMaterialSettings) == 4 * sizeof(float), "Material uniform layout changed");

std::wstring AssetDirectory(const std::wstring& folder)
{
    wchar_t executable[32768]{};
    const DWORD length = GetModuleFileNameW(nullptr, executable, 32768);
    if (!length || length >= 32768)
    {
        return {};
    }
    std::wstring path(executable, length);
    path.resize(path.find_last_of(L"\\/") + 1);
    return path + L"Assets\\Models\\" + folder + L"\\";
}

std::wstring AssetDirectory(int version)
{
    return AssetDirectory(L"Environment_v" + std::to_wstring(version));
}

GLuint Shader(GLenum type, const char* source)
{
    GLuint result = glCreateShader(type);
    glShaderSource(result, 1, &source, nullptr);
    glCompileShader(result);
    GLint ok = 0;
    glGetShaderiv(result, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[2048]{};
        glGetShaderInfoLog(result, sizeof(log), nullptr, log);
        std::cerr << "environment_3d_shader_error: " << log << '\n';
        glDeleteShader(result);
        return 0;
    }
    return result;
}
} // namespace

void Environment3D::Triangle(Vec3 a, Vec3 b, Vec3 c, Color color)
{
    Vec3 u = b - a, v = c - a;
    Vec3 n{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
    const float length = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
    if (length <= .000001f)
        return;
    n = n * (1 / length);
    for (Vec3 p : {a, b, c})
        vertices.push_back({p, n, color, 0});
}

void Environment3D::Box(Vec3 p, Vec3 s, Color color)
{
    const Vec3 h = s * .5f;
    const Vec3 q[] = {p + Vec3{-h.x, -h.y, -h.z},
                      p + Vec3{h.x, -h.y, -h.z},
                      p + Vec3{h.x, h.y, -h.z},
                      p + Vec3{-h.x, h.y, -h.z},
                      p + Vec3{-h.x, -h.y, h.z},
                      p + Vec3{h.x, -h.y, h.z},
                      p + Vec3{h.x, h.y, h.z},
                      p + Vec3{-h.x, h.y, h.z}};
    const int faces[][4] =
        {{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 4, 7, 3}, {1, 2, 6, 5}, {3, 7, 6, 2}, {0, 1, 5, 4}};
    for (const auto& f : faces)
    {
        Triangle(q[f[0]], q[f[1]], q[f[2]], color);
        Triangle(q[f[0]], q[f[2]], q[f[3]], color);
    }
}

void Environment3D::Crown(Vec3 p, Vec3 s, Color color)
{
    const Vec3 ring[] = {p + Vec3{s.x, 0, 0},
                         p + Vec3{0, 0, s.z},
                         p + Vec3{-s.x, 0, 0},
                         p + Vec3{0, 0, -s.z}};
    for (int i = 0; i < 4; ++i)
    {
        Triangle(p + Vec3{0, s.y, 0}, ring[(i + 1) % 4], ring[i], color);
        Triangle(p + Vec3{0, -s.y, 0}, ring[i], ring[(i + 1) % 4], color);
    }
}

bool Environment3D::Import(EnvironmentModel kind)
{
    const wchar_t* weatherFile = kind == EnvironmentModel::UmbrellaDrop   ? L"umbrella.sgmesh"
                                 : kind == EnvironmentModel::IceBagDrop   ? L"ice-bag.sgmesh"
                                 : kind == EnvironmentModel::UmbrellaWorn ? L"umbrella-worn.sgmesh"
                                 : kind == EnvironmentModel::IceBagWorn   ? L"ice-bag-worn.sgmesh"
                                 : kind == EnvironmentModel::UmbrellaGrip ? L"umbrella-grip.sgmesh"
                                                                          : nullptr;
    if (weatherFile)
    {
        EnvironmentMeshData data;
        std::string error;
        if (!EnvironmentMesh::Load(AssetDirectory(L"Weather_v1") + weatherFile, data, error))
        {
            std::cerr << "weather_mesh_fallback model=" << int(kind) << " reason=" << error << '\n';
            return false;
        }
        vertices.insert(vertices.end(), data.vertices.begin(), data.vertices.end());
        ++importedModels;
        importedVertices += data.vertices.size();
        return true;
    }

    const wchar_t* winterFile = kind == EnvironmentModel::FurDrop      ? L"winter-fur.sgmesh"
                                : kind == EnvironmentModel::CoatDrop   ? L"winter-coat.sgmesh"
                                : kind == EnvironmentModel::CoatBody   ? L"coat-body.sgmesh"
                                : kind == EnvironmentModel::CoatUpperL ? L"coat-upper-l.sgmesh"
                                : kind == EnvironmentModel::CoatUpperR ? L"coat-upper-r.sgmesh"
                                : kind == EnvironmentModel::CoatForeL  ? L"coat-fore-l.sgmesh"
                                : kind == EnvironmentModel::CoatForeR  ? L"coat-fore-r.sgmesh"
                                                                       : nullptr;
    if (winterFile)
    {
        EnvironmentMeshData data;
        std::string error;
        if (!EnvironmentMesh::Load(AssetDirectory(L"Winter_v1") + winterFile, data, error))
        {
            std::cerr << "winter_mesh_fallback model=" << int(kind) << " reason=" << error << '\n';
            return false;
        }
        vertices.insert(vertices.end(), data.vertices.begin(), data.vertices.end());
        ++importedModels;
        importedVertices += data.vertices.size();
        return true;
    }
    const wchar_t* mealFiles[] = {L"trail-ration.sgmesh",
                                  L"fruit-meal.sgmesh",
                                  L"warm-meal.sgmesh",
                                  L"picnic-wrap.sgmesh",
                                  L"coconut-treat.sgmesh"};
    const bool newMeal = kind >= EnvironmentModel::TrailRation && kind <= EnvironmentModel::CoconutTreat;
    if (newMeal || kind == EnvironmentModel::HeldCoconut || kind == EnvironmentModel::HeldSnail ||
        kind == EnvironmentModel::BananaFruit || kind == EnvironmentModel::Seaweed ||
        kind == EnvironmentModel::FoodSoup || kind == EnvironmentModel::FoodSkewer ||
        kind == EnvironmentModel::ClayPot)
    {
        EnvironmentMeshData data;
        std::string error;
        const wchar_t* file = newMeal ? mealFiles[int(kind) - int(EnvironmentModel::TrailRation)]
                              : kind == EnvironmentModel::HeldCoconut ? L"coconut.sgmesh"
                              : kind == EnvironmentModel::HeldSnail   ? L"freshwater-snail.sgmesh"
                              : kind == EnvironmentModel::BananaFruit ? L"banana.sgmesh"
                              : kind == EnvironmentModel::Seaweed     ? L"seaweed.sgmesh"
                              : kind == EnvironmentModel::FoodSoup    ? L"mushroom-soup.sgmesh"
                              : kind == EnvironmentModel::FoodSkewer  ? L"banana-skewer.sgmesh"
                                                                      : L"clay-pot.sgmesh";
        const auto folder = kind == EnvironmentModel::ClayPot ? L"Crafting_v1" : L"Food_v1";
        if (!EnvironmentMesh::Load(AssetDirectory(folder) + file, data, error))
        {
            std::cerr << "food_mesh_fallback model=" << int(kind) << " reason=" << error << '\n';
            return false;
        }
        vertices.insert(vertices.end(), data.vertices.begin(), data.vertices.end());
        ++importedModels;
        importedVertices += data.vertices.size();
        return true;
    }
    if (kind == EnvironmentModel::RopeDrop || kind == EnvironmentModel::BagDrop ||
        kind == EnvironmentModel::CoverDrop || kind == EnvironmentModel::DryingRack ||
        (kind >= EnvironmentModel::RackBanana && kind <= EnvironmentModel::CoverHood))
    {
        const wchar_t* file = nullptr;
        switch (kind)
        {
        case EnvironmentModel::RopeDrop:
            file = L"rope.sgmesh";
            break;
        case EnvironmentModel::BagDrop:
            file = L"fiber-bag.sgmesh";
            break;
        case EnvironmentModel::CoverDrop:
            file = L"rain-cover.sgmesh";
            break;
        case EnvironmentModel::DryingRack:
            file = L"drying-rack.sgmesh";
            break;
        case EnvironmentModel::RackBanana:
            file = L"rack-banana.sgmesh";
            break;
        case EnvironmentModel::RackMushroom:
            file = L"rack-mushroom.sgmesh";
            break;
        case EnvironmentModel::RackSeaweed:
            file = L"rack-seaweed.sgmesh";
            break;
        case EnvironmentModel::BagWorn:
            file = L"bag-worn.sgmesh";
            break;
        case EnvironmentModel::CoverBody:
            file = L"cover-body.sgmesh";
            break;
        case EnvironmentModel::CoverHood:
            file = L"cover-hood.sgmesh";
            break;
        default:
            return false;
        }
        EnvironmentMeshData data;
        std::string error;
        if (!EnvironmentMesh::Load(AssetDirectory(L"Crafting_v1") + file, data, error))
        {
            std::cerr << "crafting_mesh_fallback model=" << int(kind) << " reason=" << error << '\n';
            return false;
        }
        vertices.insert(vertices.end(), data.vertices.begin(), data.vertices.end());
        ++importedModels;
        importedVertices += data.vertices.size();
        return true;
    }
    if (kind == EnvironmentModel::FiberPlant || kind == EnvironmentModel::ClayDeposit ||
        kind == EnvironmentModel::MushroomPatch)
    {
        EnvironmentMeshData data;
        std::string error;
        const auto directory = AssetDirectory(L"Gatherables_v1");
        const wchar_t* file = kind == EnvironmentModel::FiberPlant    ? L"plant-fiber.sgmesh"
                              : kind == EnvironmentModel::ClayDeposit ? L"clay.sgmesh"
                                                                      : L"mushroom.sgmesh";
        if (!EnvironmentMesh::Load(directory + file, data, error))
        {
            std::cerr << "gatherable_mesh_fallback model=" << int(kind) << " reason=" << error << '\n';
            return false;
        }
        vertices.insert(vertices.end(), data.vertices.begin(), data.vertices.end());
        ++importedModels;
        importedVertices += data.vertices.size();
        return true;
    }
    if (kind == EnvironmentModel::ResinDrop || kind == EnvironmentModel::TwigDrop)
    {
        EnvironmentMeshData data;
        std::string error;
        const auto directory = AssetDirectory(L"TreeDrops_v1");
        const wchar_t* file = kind == EnvironmentModel::ResinDrop ? L"resin.sgmesh" : L"twig.sgmesh";
        if (!EnvironmentMesh::Load(directory + file, data, error))
        {
            std::cerr << "tree_drop_mesh_fallback reason=" << error << '\n';
            return false;
        }
        vertices.insert(vertices.end(), data.vertices.begin(), data.vertices.end());
        ++importedModels;
        importedVertices += data.vertices.size();
        return true;
    }
    if (kind == EnvironmentModel::Torch || kind == EnvironmentModel::Axe || kind == EnvironmentModel::Pickaxe)
    {
        EnvironmentMeshData data;
        std::string error;
        const auto directory = AssetDirectory(kind == EnvironmentModel::Torch ? L"Torch_v1" : L"Tools_v1");
        const wchar_t* file = kind == EnvironmentModel::Torch ? L"torch.sgmesh"
                              : kind == EnvironmentModel::Axe ? L"axe.sgmesh"
                                                              : L"pickaxe.sgmesh";
        if (!EnvironmentMesh::Load(directory + file, data, error))
        {
            std::cerr << "held_tool_mesh_fallback model=" << int(kind) << " reason=" << error << '\n';
            return false;
        }
        vertices.insert(vertices.end(), data.vertices.begin(), data.vertices.end());
        ++importedModels;
        importedVertices += data.vertices.size();
        return true;
    }
    const wchar_t* asset = kind == EnvironmentModel::Campfire        ? L"campfire.sgmesh"
                           : kind == EnvironmentModel::BeeWingUp     ? L"bee-wing-up.sgmesh"
                           : kind == EnvironmentModel::BeeWingDown   ? L"bee-wing-down.sgmesh"
                           : kind == EnvironmentModel::BeeSting      ? L"bee-sting.sgmesh"
                           : kind == EnvironmentModel::BeeWingMid    ? L"bee-wing-mid.sgmesh"
                           : kind == EnvironmentModel::BeeStingReach ? L"bee-sting-reach.sgmesh"
                           : kind == EnvironmentModel::BeeWindup     ? L"bee-windup.sgmesh"
                           : kind == EnvironmentModel::BeeRecover    ? L"bee-recover.sgmesh"
                           : kind == EnvironmentModel::BeeDead       ? L"bee-dead.sgmesh"
                           : kind == EnvironmentModel::ScorpionIdle  ? L"scorpion-idle.sgmesh"
                           : kind == EnvironmentModel::ScorpionWalkA ? L"scorpion-walk-a.sgmesh"
                           : kind == EnvironmentModel::ScorpionWalkB ? L"scorpion-walk-b.sgmesh"
                           : kind == EnvironmentModel::ScorpionSting ? L"scorpion-sting.sgmesh"
                           : kind == EnvironmentModel::ScorpionWindup ? L"scorpion-windup.sgmesh"
                           : kind == EnvironmentModel::ScorpionRecover ? L"scorpion-recover.sgmesh"
                           : kind == EnvironmentModel::ScorpionStraighten ? L"scorpion-straighten.sgmesh"
                           : kind == EnvironmentModel::ScorpionThrust ? L"scorpion-thrust.sgmesh"
                           : kind == EnvironmentModel::HoneyDrop    ? L"honey-drop.sgmesh"
                           : kind == EnvironmentModel::VenomSac     ? L"venom-sac.sgmesh"
                           : kind == EnvironmentModel::PillbugShell ? L"pillbug-shell.sgmesh"
                           : kind == EnvironmentModel::HoneySkewer  ? L"honey-skewer.sgmesh"
                           : kind == EnvironmentModel::VenomSpear   ? L"venom-spear.sgmesh"
                           : kind == EnvironmentModel::ShellVest    ? L"shell-vest.sgmesh"
                           : kind == EnvironmentModel::PillbugIdle   ? L"pillbug-idle.sgmesh"
                           : kind == EnvironmentModel::PillbugWalkA  ? L"pillbug-walk-a.sgmesh"
                           : kind == EnvironmentModel::PillbugWalkB  ? L"pillbug-walk-b.sgmesh"
                           : kind == EnvironmentModel::PillbugCurlA  ? L"pillbug-curl-a.sgmesh"
                           : kind == EnvironmentModel::PillbugCurlB  ? L"pillbug-curl-b.sgmesh"
                           : kind == EnvironmentModel::PillbugBall   ? L"pillbug-ball.sgmesh"
                           : kind == EnvironmentModel::ResidentOwl ? L"resident-owl.sgmesh"
                           : kind == EnvironmentModel::ResidentBear ? L"resident-bear.sgmesh"
                           : kind == EnvironmentModel::ResidentRabbit ? L"resident-rabbit.sgmesh"
                           : kind == EnvironmentModel::ResidentMeerkat ? L"resident-meerkat.sgmesh"
                           : kind == EnvironmentModel::ResidentBearSmile ? L"resident-bear-smile.sgmesh"
                           : kind == EnvironmentModel::ResidentRabbitSmile ? L"resident-rabbit-smile.sgmesh"
                           : kind == EnvironmentModel::ResidentMeerkatSmile ? L"resident-meerkat-smile.sgmesh"
                           : kind == EnvironmentModel::ResidentBearCold ? L"resident-bear-cold.sgmesh"
                           : kind == EnvironmentModel::ResidentRabbitCold ? L"resident-rabbit-cold.sgmesh"
                           : kind == EnvironmentModel::ResidentMeerkatCold ? L"resident-meerkat-cold.sgmesh"
                           : kind == EnvironmentModel::Chest         ? L"storage-chest.sgmesh"
                           : kind == EnvironmentModel::Cooking       ? L"cooking-station.sgmesh"
                           : kind == EnvironmentModel::Garden        ? L"garden-bed.sgmesh"
                           : kind == EnvironmentModel::HeldParcel    ? L"herbal-poultice.sgmesh"
                           : kind == EnvironmentModel::HeldNotebook  ? L"field-notebook.sgmesh"
                           : kind == EnvironmentModel::BananaTree    ? L"banana.sgmesh"
                           : kind == EnvironmentModel::PalmTree      ? L"palm.sgmesh"
                           : kind == EnvironmentModel::Tree          ? L"broadleaf.sgmesh"
                           : kind == EnvironmentModel::Rock          ? L"moss_rock.sgmesh"
                                                                     : nullptr;
    if (!asset)
    {
        return false;
    }
    EnvironmentMeshData data;
    std::string error;
    bool loaded = false;
    for (int version : {2, 1})
    {
        const auto directory = AssetDirectory(version);
        const bool face = kind >= EnvironmentModel::ResidentBearSmile && kind <= EnvironmentModel::ResidentMeerkatSmile;
        const auto bounds = face ? EnvironmentMesh::Bounds::Face : kind >= EnvironmentModel::ResidentBear
                            ? EnvironmentMesh::Bounds::Resident : EnvironmentMesh::Bounds::GroundProp;
        if (!directory.empty() && EnvironmentMesh::Load(directory + asset, data, error, bounds))
        {
            loaded = true;
            break;
        }
    }
    if (!loaded)
    {
        std::cerr << "environment_mesh_fallback model=" << int(kind) << " reason=" << error << '\n';
        return false;
    }
    if ((kind == EnvironmentModel::Tree || kind == EnvironmentModel::BananaTree ||
         kind == EnvironmentModel::PalmTree) &&
        data.version == 2)
    {
        auto& windClip = windClips[std::size_t(kind)];
        std::wstring skinAsset(asset);
        skinAsset.replace(skinAsset.find_last_of(L'.'), std::wstring::npos, L".sgskin");
        const auto directory = AssetDirectory(L"Environment_Skin_v1");
        if (!directory.empty() && SkeletalAnimation::Load(directory + skinAsset,
                                                          data.checksum,
                                                          std::uint32_t(data.vertices.size()),
                                                          windClip,
                                                          error))
        {
            std::cout << "environment_skin_loaded bones=" << windClip.bones.size()
                      << " vertices=" << windClip.influences.size()
                      << " duration_seconds=" << windClip.duration << '\n';
        }
        else
        {
            std::cerr << "environment_skin_fallback reason=" << error << '\n';
        }
    }
    if ((kind >= EnvironmentModel::ResidentBear && kind <= EnvironmentModel::ResidentMeerkatCold) || kind == EnvironmentModel::ResidentOwl)
    {
        // Resident pigments are baked from Blender. Layer zero is a terrain material.
        for (auto& vertex : data.vertices)
        {
            const bool bear = kind == EnvironmentModel::ResidentBear || kind == EnvironmentModel::ResidentBearCold;
            vertex.material = bear && vertex.uv[0] > .5f ? -3.f : -1.f;
        }
    }
    vertices.insert(vertices.end(), data.vertices.begin(), data.vertices.end());
    ++importedModels;
    importedVertices += data.vertices.size();
    std::cout << "environment_mesh_loaded model=" << int(kind) << " version=" << data.version
              << " vertices=" << data.vertices.size() << '\n';
    return true;
}

bool Environment3D::LoadMaterials()
{
    EnvironmentMaterialData data;
    std::string error;
    const auto directory = AssetDirectory(2);
    if (directory.empty() || !EnvironmentMaterials::Load(directory, data, error))
    {
        std::cerr << "environment_material_fallback reason=" << error << '\n';
        return false;
    }
    GLuint textures[2]{};
    glGenTextures(2, textures);
    bool complete = textures[0] && textures[1];
    std::uint64_t bytes = 0;
    for (int kind = 0; kind < 2 && complete; ++kind)
    {
        glActiveTexture(GL_TEXTURE7 + kind);
        glBindTexture(GL_TEXTURE_2D_ARRAY, textures[kind]);
        glTexImage3D(GL_TEXTURE_2D_ARRAY,
                     0,
                     kind == 0 ? GL_SRGB8_ALPHA8 : GL_RGBA8,
                     data.size,
                     data.size,
                     data.loadedLayers,
                     0,
                     GL_RGBA,
                     GL_UNSIGNED_BYTE,
                     nullptr);
        const auto& layers = kind == 0 ? data.colorRoughness : data.normalHeight;
        for (std::size_t layer = 0; layer < data.loadedLayers; ++layer)
        {
            CpuScope upload(CpuMetric::BufferUpload);
            glTexSubImage3D(GL_TEXTURE_2D_ARRAY,
                            0,
                            0,
                            0,
                            GLint(layer),
                            data.size,
                            data.size,
                            1,
                            GL_RGBA,
                            GL_UNSIGNED_BYTE,
                            layers[layer].data());
            Profiler::Add(PerfCounter::UploadBytes, layers[layer].size());
        }
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
        int level = 0;
        for (std::uint32_t size = data.size; size > 0; size /= 2, ++level)
        {
            GLint width = 0;
            glGetTexLevelParameteriv(GL_TEXTURE_2D_ARRAY, level, GL_TEXTURE_WIDTH, &width);
            complete = complete && width == GLint(size);
            bytes += std::uint64_t(size) * size * 4 * data.loadedLayers;
        }
    }
    glActiveTexture(GL_TEXTURE0);
    if (!complete)
    {
        glDeleteTextures(2, textures);
        std::cerr << "environment_material_fallback reason=texture_allocation\n";
        return false;
    }
    std::copy(textures, textures + 2, materialTextures);
    materialTextureBytes = bytes;
    materialLayers = data.loadedLayers;
    glUniform4fv(materialParamsLocation,
                 data.loadedLayers,
                 reinterpret_cast<const float*>(data.settings.data()));
    std::cout << "environment_material_loaded layers=" << data.loadedLayers << " size=" << data.size
              << " texture_bytes=" << bytes << '\n';
    return true;
}

bool Environment3D::Initialize()
{
    Shutdown();
    const Color wood{.42f, .24f, .1f}, leaf{.43f, .51f, .15f}, cream{.86f, .76f, .5f};
    for (size_t model = 0; model < ModelCount; ++model)
    {
        first[model] = GLint(vertices.size());
        if (Import(EnvironmentModel(model)))
        {
            count[model] = GLsizei(vertices.size()) - first[model];
            continue;
        }
        switch (EnvironmentModel(model))
        {
        case EnvironmentModel::TorchFlame:
        {
            constexpr float radius[] = {.08f, .16f, .135f, .08f, .035f, 0.f};
            constexpr float height[] = {-.05f, .08f, .21f, .34f, .43f, .53f};
            constexpr int sides = 18;
            const auto point = [&](int ring, int side)
            {
                const float angle = 6.2831853f * side / sides;
                const float lobe = std::cos(3.f * angle + .55f * ring);
                const float r = radius[ring] * (1.f + .17f * lobe);
                const float y = height[ring] + (ring == 2 || ring == 3 ? .055f * lobe : 0.f);
                return Vec3{r * std::cos(angle) + .32f * y * y, y, r * std::sin(angle)};
            };
            for (int ring = 0; ring < 5; ++ring)
            {
                for (int side = 0; side < sides; ++side)
                {
                    const Vec3 a = point(ring, side);
                    const Vec3 b = point(ring, side + 1);
                    const Vec3 c = point(ring + 1, side);
                    Triangle(a, c, b, {1, 1, 1});
                    if (ring < 4)
                    {
                        Triangle(b, c, point(ring + 1, side + 1), {1, 1, 1});
                    }
                }
            }
            for (size_t i = first[model]; i < vertices.size(); ++i)
            {
                vertices[i].material = -2.f; // Emissive torch flame.
            }
            break;
        }
        case EnvironmentModel::House:
            Box({0, .27f, 0}, {.7f, .54f, .62f}, cream);
            // A gabled volume roof, not a camera-facing card.
            for (float z : {-.38f, .38f})
            {
                const Vec3 a{-.45f, .54f, z}, b{.45f, .54f, z}, c{0, .95f, z};
                if (z > 0)
                    Triangle(a, b, c, {.67f, .24f, .09f});
                else
                    Triangle(a, c, b, {.67f, .24f, .09f});
            }
            for (float side : {-1.f, 1.f})
            {
                const Vec3 a{side * .45f, .54f, -.38f}, b{side * .45f, .54f, .38f}, c{0, .95f, .38f},
                    d{0, .95f, -.38f};
                if (side < 0)
                {
                    Triangle(a, b, c, {.63f, .23f, .08f});
                    Triangle(a, c, d, {.63f, .23f, .08f});
                }
                else
                {
                    Triangle(a, c, b, {.63f, .23f, .08f});
                    Triangle(a, d, c, {.63f, .23f, .08f});
                }
            }
            Box({0, .17f, .32f}, {.17f, .34f, .025f}, wood);
            Box({-.23f, .32f, .32f}, {.12f, .15f, .03f}, {.9f, .58f, .12f});
            Box({.23f, .32f, .32f}, {.12f, .15f, .03f}, {.9f, .58f, .12f});
            Box({.23f, .81f, -.12f}, {.1f, .43f, .12f}, cream);
            break;
        case EnvironmentModel::Tree:
        case EnvironmentModel::BananaTree:
        case EnvironmentModel::PalmTree:
            Box({0, .34f, 0}, {.09f, .68f, .1f}, wood);
            Crown({0, .73f, 0}, {.32f, .29f, .30f}, leaf);
            Crown({-.18f, .61f, .04f}, {.23f, .22f, .23f}, {.38f, .45f, .12f});
            Crown({.19f, .64f, -.04f}, {.23f, .24f, .23f}, {.5f, .56f, .19f});
            break;
        case EnvironmentModel::LowTree:
            Box({0, .34f, 0}, {.08f, .68f, .08f}, wood);
            Crown({0, .70f, 0}, {.38f, .30f, .35f}, leaf);
            break;
        case EnvironmentModel::Rock:
            Crown({0, .24f, 0}, {.4f, .24f, .35f}, {.43f, .44f, .42f});
            Crown({.15f, .3f, -.08f}, {.24f, .3f, .24f}, {.53f, .52f, .48f});
            Crown({.12f, .48f, -.08f}, {.18f, .035f, .16f}, {.43f, .49f, .24f});
            break;
        case EnvironmentModel::LowRock:
            Crown({0, .25f, 0}, {.43f, .28f, .38f}, {.47f, .47f, .43f});
            break;
        case EnvironmentModel::FiberPlant:
            for (float x : {-.16f, 0.f, .16f})
            {
                Box({x, .22f, 0}, {.035f, .44f, .04f}, leaf);
                Crown({x, .38f, 0}, {.09f, .16f, .065f}, {.56f, .62f, .22f});
            }
            break;
        case EnvironmentModel::TwigDrop:
        case EnvironmentModel::FallenTwig:
            Box({0, .055f, 0}, {.7f, .08f, .07f}, wood);
            Box({.16f, .055f, .13f}, {.06f, .07f, .28f}, wood);
            break;
        case EnvironmentModel::ResinDrop:
            Crown({0, .10f, 0}, {.35f, .12f, .35f}, wood);
            Crown({0, .26f, 0}, {.23f, .20f, .22f}, {.9f, .43f, .04f});
            break;
        case EnvironmentModel::ClayDeposit:
            Crown({0, .10f, 0}, {.42f, .12f, .34f}, {.57f, .31f, .19f});
            Crown({.15f, .16f, -.08f}, {.20f, .10f, .18f}, {.7f, .43f, .28f});
            break;
        case EnvironmentModel::MushroomPatch:
            for (float x : {-.18f, .16f})
            {
                Box({x, .12f, 0}, {.09f, .24f, .09f}, cream);
                Crown({x, .27f, 0}, {.20f, .10f, .18f}, {.55f, .23f, .12f});
            }
            break;
        case EnvironmentModel::ResinTree:
            Box({0, .3f, 0}, {.26f, .6f, .22f}, wood);
            Crown({0, .65f, 0}, {.37f, .32f, .30f}, leaf);
            Crown({.14f, .32f, .12f}, {.07f, .15f, .065f}, {.95f, .53f, .09f});
            break;
        case EnvironmentModel::DryingRack:
            for (float x : {-.38f, .38f})
            {
                Box({x, .45f, 0}, {.09f, .9f, .10f}, wood);
            }
            Box({0, .86f, 0}, {.95f, .08f, .08f}, wood);
            for (float x : {-.24f, 0.f, .24f})
            {
                Box({x, .64f, 0}, {.025f, .40f, .025f}, cream);
                Crown({x, .43f, 0}, {.10f, .12f, .05f}, {.62f, .37f, .14f});
            }
            break;
        case EnvironmentModel::Chest:
            Box({0, .28f, 0}, {.8f, .56f, .5f}, wood);
            Box({0, .49f, 0}, {.84f, .16f, .54f}, {.6f, .36f, .14f});
            for (float x : {-.28f, .28f})
                Box({x, .29f, .26f}, {.055f, .55f, .035f}, {.2f, .17f, .1f});
            Box({0, .32f, .28f}, {.09f, .1f, .03f}, {.82f, .6f, .18f});
            break;
        case EnvironmentModel::Cooking:
            for (float x : {-.32f, .32f})
                for (float z : {-.2f, .2f})
                    Box({x, .25f, z}, {.1f, .5f, .1f}, wood);
            Box({0, .53f, 0}, {.9f, .12f, .65f}, wood);
            Box({-.2f, .63f, 0}, {.3f, .12f, .3f}, {.24f, .23f, .2f});
            Crown({-.2f, .77f, 0}, {.17f, .12f, .17f}, {.49f, .48f, .4f});
            break;
        case EnvironmentModel::Garden:
            Box({0, .035f, 0}, {1, .07f, 1}, {.32f, .2f, .08f});
            for (float x : {-.47f, .47f})
                Box({x, .07f, 0}, {.055f, .12f, 1}, wood);
            for (float z : {-.47f, .47f})
                Box({0, .07f, z}, {1, .12f, .055f}, wood);
            break;
        case EnvironmentModel::Lantern:
            Box({0, .36f, 0}, {.07f, .72f, .07f}, wood);
            Box({0, .77f, 0}, {.24f, .27f, .24f}, {.96f, .7f, .19f});
            Crown({0, .99f, 0}, {.22f, .13f, .22f}, {.4f, .22f, .08f});
            break;
        case EnvironmentModel::Campfire:
            Box({0, .07f, 0}, {.75f, .14f, .65f}, wood);
            break;
        case EnvironmentModel::StreamLake:
        {
            constexpr int sides = 32;
            const auto edge = [sides](int index, float radius, float height)
            {
                const float angle = index * 6.2831853f / sides;
                const float shape = 1.f - .06f * (1.f + std::sin(angle * 3.f));
                return Vec3{std::cos(angle) * shape * radius, height, std::sin(angle) * shape * radius};
            };
            for (int i = 0; i < sides; ++i)
            {
                const Vec3 waterA = edge(i, .86f, .004f);
                const Vec3 waterB = edge(i + 1, .86f, .004f);
                const Vec3 bankA = edge(i, 1.f, .018f);
                const Vec3 bankB = edge(i + 1, 1.f, .018f);
                Triangle({0, .004f, 0}, waterB, waterA, {.23f, .48f, .51f});
                Triangle(waterA, waterB, bankA, {.55f, .50f, .32f});
                Triangle(waterB, bankB, bankA, {.55f, .50f, .32f});
            }
            break;
        }
        case EnvironmentModel::StreamLakeWide:
        case EnvironmentModel::StreamLakeLong:
        case EnvironmentModel::StreamLakeBent:
        case EnvironmentModel::StreamLakeRound:
        case EnvironmentModel::StreamLakeLarge:
        {
            LakeGeometry::Cells cells{};
            constexpr int center = GeneratedWorld::CellCount / 2;
            const int shape = int(model) - int(EnvironmentModel::StreamLakeWide);
            for (Vec3 offset : InfiniteWorldManager::LakeOffsets(shape))
            {
                cells[center + int(offset.z / 4) * GeneratedWorld::Side + int(offset.x / 4)] = 2;
            }
            const auto mesh = LakeGeometry::Build(cells, 341u + unsigned(shape));
            for (const LakeVertex& vertex : mesh)
            {
                vertices.push_back({vertex.position + Vec3{0, .08f, 0}, vertex.normal, vertex.color, 0});
            }
            break;
        }
        case EnvironmentModel::BananaFruit:
            for (float z : {-.12f, 0.f, .12f})
            {
                const Color yellow{.94f, .74f, .10f};
                Crown({0, .10f, z}, {.22f, .09f, .07f}, yellow);
                Crown({-.17f, .16f, z}, {.11f, .11f, .065f}, yellow);
                Crown({.17f, .16f, z}, {.11f, .11f, .065f}, yellow);
            }
            break;
        case EnvironmentModel::Seaweed:
            for (float x : {-.14f, 0.f, .14f})
            {
                Crown({x * .5f, .17f, 0}, {.065f, .17f, .04f}, {.13f, .42f, .20f});
                Crown({x, .38f, x * .3f}, {.08f, .18f, .05f}, {.23f, .55f, .28f});
            }
            break;
        // Temporary shared carry models for foods whose final Blender assets are not authored yet.
        case EnvironmentModel::HeldCoconut:
        case EnvironmentModel::CoconutTreat:
            Crown({0, .25f, 0}, {.25f, .25f, .23f}, {.38f, .23f, .10f});
            for (float x : {-.055f, .055f})
            {
                Crown({x, .40f, .15f}, {.025f, .025f, .02f}, {.12f, .075f, .035f});
            }
            break;
        case EnvironmentModel::HeldSnail:
            Box({0, .045f, .04f}, {.5f, .09f, .18f}, {.51f, .40f, .22f});
            Crown({-.06f, .20f, 0}, {.19f, .19f, .17f}, {.45f, .23f, .085f});
            Crown({-.06f, .23f, .15f}, {.10f, .10f, .025f}, {.66f, .40f, .14f});
            break;
        case EnvironmentModel::HeldParcel:
        case EnvironmentModel::TrailRation:
        case EnvironmentModel::FruitMeal:
        case EnvironmentModel::WarmMeal:
        case EnvironmentModel::PicnicWrap:
            Box({0, .11f, 0}, {.48f, .22f, .34f}, {.53f, .59f, .25f});
            Crown({0, .24f, 0}, {.25f, .10f, .18f}, {.38f, .46f, .18f});
            Box({0, .18f, .18f}, {.03f, .30f, .02f}, cream);
            Box({0, .34f, 0}, {.03f, .02f, .35f}, cream);
            break;
        case EnvironmentModel::HeldNotebook:
            Box({0, .25f, 0}, {.36f, .5f, .09f}, wood);
            Box({.02f, .25f, .035f}, {.30f, .44f, .045f}, cream);
            break;
        // Shared fallback meshes for equipment without a standalone Blender asset.
        case EnvironmentModel::RopeDrop:
            for (float z : {-.12f, 0.f, .12f})
                Box({0, .06f, z}, {.5f, .08f, .07f}, {.65f, .48f, .25f});
            break;
        case EnvironmentModel::BagDrop:
            Box({0, .24f, 0}, {.5f, .48f, .28f}, {.54f, .48f, .24f});
            Box({0, .49f, 0}, {.28f, .08f, .08f}, wood);
            break;
        case EnvironmentModel::CoverDrop:
        case EnvironmentModel::CoatDrop:
        case EnvironmentModel::FurDrop:
            Box({0, .06f, 0},
                {.55f, .12f, .48f},
                EnvironmentModel(model) == EnvironmentModel::CoverDrop ? Color{.34f, .48f, .29f}
                                                                       : Color{.48f, .26f, .16f});
            for (float x : {-.31f, .31f})
                Crown({x, .08f, .08f}, {.14f, .08f, .20f}, wood);
            if (EnvironmentModel(model) != EnvironmentModel::FurDrop)
                Crown({0, .12f, -.20f}, {.18f, .12f, .12f}, cream);
            break;
        case EnvironmentModel::UmbrellaDrop:
            Box({0, .3f, 0}, {.04f, .6f, .04f}, wood);
            Crown({0, .58f, 0}, {.36f, .15f, .36f}, {.3f, .64f, .72f});
            break;
        case EnvironmentModel::UmbrellaShaft:
            Box({0, .5f, 0}, {.055f, 1.f, .055f}, wood);
            break;
        case EnvironmentModel::IceBagDrop:
            Box({0, .20f, 0}, {.36f, .4f, .22f}, {.25f, .63f, .78f});
            Box({0, .43f, 0}, {.16f, .06f, .12f}, cream);
            break;
        case EnvironmentModel::WoodDrop:
            for (float z : {-.12f, .12f})
            {
                Box({0, .06f, z}, {.65f, .12f, .12f}, wood);
                Box({.33f, .06f, z}, {.012f, .095f, .095f}, {.68f, .44f, .20f});
            }
            Box({0, .17f, 0}, {.60f, .10f, .12f}, wood);
            Box({.305f, .17f, 0}, {.012f, .08f, .095f}, {.68f, .44f, .20f});
            break;
        default:
            break;
        }
        count[model] = GLsizei(vertices.size()) - first[model];
    }
    for (size_t model = 0; model < ModelCount; ++model)
    {
        if (count[model] == 0)
        {
            continue;
        }

        Vec3 low = vertices[first[model]].position;
        Vec3 high = low;
        for (int i = first[model]; i < first[model] + count[model]; ++i)
        {
            const auto& v = vertices[i];
            const float sway = std::abs(v.sway);
            low.x = std::min(low.x, v.position.x - .012f * sway);
            low.y = std::min(low.y, v.position.y);
            low.z = std::min(low.z, v.position.z - .006f * sway);
            high.x = std::max(high.x, v.position.x + .012f * sway);
            high.y = std::max(high.y, v.position.y);
            high.z = std::max(high.z, v.position.z + .006f * sway);
        }
        const Vec3 half = (high - low) * .5f;
        // Wind clips bend the canopy beyond its bind-pose bounds.
        const float windMargin = windClips[model].bones.empty() ? 0 : half.y * .5f;
        modelBounds[model] = {(high + low) * .5f, half + Vec3{windMargin, windMargin, windMargin}};
    }

    GLuint v = Shader(GL_VERTEX_SHADER, environment_shaders::Vertex);
    GLuint f = Shader(GL_FRAGMENT_SHADER, environment_shaders::Fragment);
    if (!v || !f)
    {
        glDeleteShader(v);
        glDeleteShader(f);
        Shutdown();
        return false;
    }
    program = glCreateProgram();
    glAttachShader(program, v);
    glAttachShader(program, f);
    glLinkProgram(program);
    glDeleteShader(v);
    glDeleteShader(f);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        char log[2048]{};
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        std::cerr << "environment_3d_link_error: " << log << '\n';
        Shutdown();
        return false;
    }
    matrixLocation = glGetUniformLocation(program, "viewProjection");
    lightLocation = glGetUniformLocation(program, "lightDirection");
    daylightLocation = glGetUniformLocation(program, "daylight");
    windLocation = glGetUniformLocation(program, "windSeconds");
    viewDirectionLocation = glGetUniformLocation(program, "viewDirection");
    materialsReadyLocation = glGetUniformLocation(program, "materialsReady");
    materialParamsLocation = glGetUniformLocation(program, "materialParams[0]");
    skinLocation = glGetUniformLocation(program, "skinningEnabled");
    fireLightsLocation = glGetUniformLocation(program, "fireLights[0]");
    fireCountLocation = glGetUniformLocation(program, "fireCount");
    const auto block = glGetUniformBlockIndex(program, "SkinPalette");
    glUniformBlockBinding(program, block, 3);
    glGenBuffers(1, &boneBuffer);
    glBindBuffer(GL_UNIFORM_BUFFER, boneBuffer);
    std::array<SceneMatrix, SkeletalAnimation::MaximumBones * 4> neutral;
    for (auto& matrix : neutral)
    {
        matrix = SceneMatrix::Identity();
    }
    DrawCallCounter::BufferData(GL_UNIFORM_BUFFER, sizeof(neutral), neutral.data(), GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, 3, boneBuffer);
    glUseProgram(program);
    glUniform1i(glGetUniformLocation(program, "colorRoughness"), 7);
    glUniform1i(glGetUniformLocation(program, "normalHeight"), 8);
    if (std::any_of(vertices.begin(),
                    vertices.end(),
                    [](const Vertex& v)
                    {
                        return v.material >= 0;
                    }))
    {
        LoadMaterials(); // Optional: missing material files leave imported geometry vertex-colored.
    }
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &mesh);
    glBindBuffer(GL_ARRAY_BUFFER, mesh);
    DrawCallCounter::BufferData(GL_ARRAY_BUFFER,
                                vertices.size() * sizeof(Vertex),
                                vertices.data(),
                                GL_STATIC_DRAW);
    for (int i = 0; i < 3; ++i)
    {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i,
                              3,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Vertex),
                              reinterpret_cast<void*>(i * sizeof(Vec3)));
    }
    glEnableVertexAttribArray(8);
    glVertexAttribPointer(8,
                          1,
                          GL_FLOAT,
                          GL_FALSE,
                          sizeof(Vertex),
                          reinterpret_cast<void*>(offsetof(Vertex, sway)));
    glEnableVertexAttribArray(9);
    glVertexAttribPointer(9,
                          2,
                          GL_FLOAT,
                          GL_FALSE,
                          sizeof(Vertex),
                          reinterpret_cast<void*>(offsetof(Vertex, uv)));
    glEnableVertexAttribArray(10);
    glVertexAttribPointer(10,
                          4,
                          GL_FLOAT,
                          GL_FALSE,
                          sizeof(Vertex),
                          reinterpret_cast<void*>(offsetof(Vertex, tangent)));
    glEnableVertexAttribArray(11);
    glVertexAttribPointer(11,
                          1,
                          GL_FLOAT,
                          GL_FALSE,
                          sizeof(Vertex),
                          reinterpret_cast<void*>(offsetof(Vertex, material)));
    if (std::any_of(windClips.begin(),
                    windClips.end(),
                    [](const SkeletalClipData& clip)
                    {
                        return !clip.bones.empty();
                    }))
    {
        std::vector<SkinInfluence> skin(vertices.size());
        for (std::size_t model = 0; model < ModelCount; ++model)
        {
            std::copy(windClips[model].influences.begin(),
                      windClips[model].influences.end(),
                      skin.begin() + first[model]);
        }
        glGenBuffers(1, &skinBuffer);
        glBindBuffer(GL_ARRAY_BUFFER, skinBuffer);
        DrawCallCounter::BufferData(GL_ARRAY_BUFFER,
                                    skin.size() * sizeof(SkinInfluence),
                                    skin.data(),
                                    GL_STATIC_DRAW);
        glEnableVertexAttribArray(12);
        glVertexAttribIPointer(12, 4, GL_UNSIGNED_BYTE, sizeof(SkinInfluence), nullptr);
        glEnableVertexAttribArray(13);
        glVertexAttribPointer(13,
                              4,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(SkinInfluence),
                              reinterpret_cast<void*>(offsetof(SkinInfluence, weights)));
    }
    glGenBuffers(1, &instances);
    glBindBuffer(GL_ARRAY_BUFFER, instances);
    for (int i = 0; i < 5; ++i)
    {
        glEnableVertexAttribArray(3 + i);
        glVertexAttribPointer(3 + i,
                              4,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Instance),
                              reinterpret_cast<void*>(i * 4 * sizeof(float)));
        glVertexAttribDivisor(3 + i, 1);
    }
    glEnableVertexAttribArray(14);
    glVertexAttribPointer(14, 2, GL_FLOAT, GL_FALSE, sizeof(Instance), reinterpret_cast<void*>(offsetof(Instance, gait)));
    glVertexAttribDivisor(14, 1);
    glBindVertexArray(0);
    return true;
}

void Environment3D::SetLake(const LakeGeometry::Cells& cells,
                            std::uint32_t seed,
                            const SceneMatrix& transform)
{
    lakeTransform = transform;
    lakeVisible = true;
    if (lakeReady && lakeSeed == seed && lakeCells == cells)
        return;
    const auto data = LakeGeometry::Build(cells, seed);
    if (!lakeVao)
        glGenVertexArrays(1, &lakeVao);
    if (!lakeBuffer)
        glGenBuffers(1, &lakeBuffer);
    glBindVertexArray(lakeVao);
    glBindBuffer(GL_ARRAY_BUFFER, lakeBuffer);
    DrawCallCounter::BufferData(GL_ARRAY_BUFFER,
                                data.size() * sizeof(LakeVertex),
                                data.data(),
                                GL_STATIC_DRAW);
    for (int i = 0; i < 3; ++i)
    {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i,
                              3,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(LakeVertex),
                              reinterpret_cast<void*>(i * sizeof(Vec3)));
    }
    glDisableVertexAttribArray(8);
    glDisableVertexAttribArray(9);
    glDisableVertexAttribArray(10);
    glDisableVertexAttribArray(11);
    glDisableVertexAttribArray(12);
    glDisableVertexAttribArray(13);
    glBindBuffer(GL_ARRAY_BUFFER, instances);
    for (int i = 0; i < 5; ++i)
    {
        glEnableVertexAttribArray(3 + i);
        glVertexAttribPointer(3 + i,
                              4,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Instance),
                              reinterpret_cast<void*>(i * 4 * sizeof(float)));
        glVertexAttribDivisor(3 + i, 1);
    }
    glBindVertexArray(0);
    lakeVertexCount = GLsizei(data.size());
    lakeCells = cells;
    lakeSeed = seed;
    lakeReady = true;
}

void Environment3D::Clear()
{
    lakeVisible = false;
    for (auto& batch : batches)
        batch.clear();
    queued = 0;
    viewReady = false;
}

void Environment3D::BeginFrame(const float* matrix)
{
    Clear();
    std::copy(matrix, matrix + viewProjection.size(), viewProjection.begin());
    viewReady = true;
}

void Environment3D::Queue(EnvironmentModel kind,
                          const SceneMatrix& actor,
                          Vec3 position,
                          float scale,
                          Color tint,
                          bool preview, float walkPhase, float walkHip)
{
    if (queued >= 8192 || scale <= 0 || !HasModel(kind))
    {
        return;
    }

    if (viewReady)
    {
        if (!EnvironmentBoundsVisible(viewProjection.data(), actor, position, scale, modelBounds[size_t(kind)]))
        {
            Profiler::Add(PerfCounter::EnvironmentLodCulled);
            Profiler::Add(PerfCounter::InstancesCulled);
            return;
        }
        Profiler::Add(PerfCounter::EnvironmentLodHigh);
        Profiler::Add(PerfCounter::InstancesVisible);
    }

    Instance instance{};
    std::copy(actor.m, actor.m + 16, instance.matrix);
    for (int col = 0; col < 3; ++col)
        for (int row = 0; row < 3; ++row)
            instance.matrix[col * 4 + row] *= scale;
    instance.matrix[12] = position.x;
    instance.matrix[13] = position.y;
    instance.matrix[14] = position.z;
    instance.gait[0] = walkPhase;
    instance.gait[1] = walkHip;
    instance.tint[0] = tint.r;
    instance.tint[1] = tint.g;
    instance.tint[2] = tint.b;
    instance.tint[3] = preview ? .6f : 1;
    batches[size_t(kind) + (preview ? ModelCount : 0)].push_back(instance);
    ++queued;
}

void Environment3D::Render(const float* matrix, Vec3 light, float daylight, float seconds)
{
    glUseProgram(program);
    glUniform1i(fireCountLocation, fireCount);
    glUniform4fv(fireLightsLocation, fireCount, fireLights[0].data());
    glBindVertexArray(vao);
    glUniformMatrix4fv(matrixLocation, 1, GL_FALSE, matrix);
    glUniform3f(lightLocation, light.x, light.y, light.z);
    glUniform1f(daylightLocation, daylight);
    glUniform1f(windLocation, std::isfinite(seconds) ? std::fmod(std::max(0.f, seconds), 4096.f) : 0.f);
    glBindBufferBase(GL_UNIFORM_BUFFER, 3, boneBuffer);
    glUniform1i(skinLocation, 0);
    const Vec3 right{matrix[0], matrix[4], matrix[8]}, up{matrix[1], matrix[5], matrix[9]};
    Vec3 view{right.y * up.z - right.z * up.y,
              right.z * up.x - right.x * up.z,
              right.x * up.y - right.y * up.x};
    if (view.x * view.x + view.y * view.y + view.z * view.z < .000001f)
    {
        view = {0, 1, 0};
    }
    glUniform3f(viewDirectionLocation, view.x, view.y, view.z);
    glUniform1i(materialsReadyLocation, GLint(materialLayers));
    for (int i = 0; i < 2; ++i)
    {
        glActiveTexture(GL_TEXTURE7 + i);
        glBindTexture(GL_TEXTURE_2D_ARRAY, materialTextures[i]);
    }
    glActiveTexture(GL_TEXTURE0); // Sprite units 0..6 remain bound and untouched.
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    if (lakeVisible && lakeVertexCount > 0)
    {
        Instance identity{};
        std::copy(lakeTransform.m, lakeTransform.m + 16, identity.matrix);
        for (float& c : identity.tint)
            c = 1;
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
        glBindVertexArray(lakeVao);
        glVertexAttrib1f(8, 0); // Lake has no sway stream; its nine-float buffer stays unchanged.
        glVertexAttrib2f(9, 0, 0);
        glVertexAttrib4f(10, 1, 0, 0, 1);
        glVertexAttrib1f(11, -1); // Never sample tree/rock materials on the lake.
        glVertexAttribI4ui(12, 0, 0, 0, 0);
        glVertexAttrib4f(13, 1, 0, 0, 0);
        glBindBuffer(GL_ARRAY_BUFFER, instances);
        DrawCallCounter::BufferData(GL_ARRAY_BUFFER, sizeof(identity), &identity, GL_STREAM_DRAW);
        DrawCallCounter::DrawArraysInstanced(GL_TRIANGLES, 0, lakeVertexCount, 1);
        glBindVertexArray(vao);
    }
    for (size_t i = 0; i < batches.size(); ++i)
    {
        if (batches[i].empty())
            continue;
        const bool preview = i >= ModelCount;
        if (preview)
        {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
        else
            glDisable(GL_BLEND);
        glDepthMask(preview ? GL_FALSE : GL_TRUE);
        // Reuse one bounded UBO for each species batch, never one palette per Actor/chunk.
        const auto& windClip = windClips[i % ModelCount];
        bool skinReady = skinBuffer && !windClip.bones.empty();
        if (skinReady)
        {
            glBindBuffer(GL_UNIFORM_BUFFER, boneBuffer);
            CpuScope sample(CpuMetric::AnimationSample);
            for (int phase = 0; phase < 4; ++phase)
            {
                SkeletalAnimation::Palette palette;
                const double time = (std::isfinite(seconds) ? std::max(0.f, seconds) : 0.f) +
                                    double(windClip.duration) * phase / 4;
                if (!SkeletalAnimation::Sample(windClip, time, palette))
                {
                    skinReady = false;
                    break;
                }
                DrawCallCounter::BufferSubData(GL_UNIFORM_BUFFER,
                                               phase * SkeletalAnimation::MaximumBones * sizeof(SceneMatrix),
                                               windClip.bones.size() * sizeof(SceneMatrix),
                                               palette[0].m);
                Profiler::Add(PerfCounter::AnimationPalettes);
                Profiler::Add(PerfCounter::AnimationUniformBytes,
                              windClip.bones.size() * sizeof(SceneMatrix));
            }
        }
        glUniform1i(skinLocation, skinReady ? 1 : 0);
        glBindBuffer(GL_ARRAY_BUFFER, instances);
        DrawCallCounter::BufferData(GL_ARRAY_BUFFER,
                                    batches[i].size() * sizeof(Instance),
                                    batches[i].data(),
                                    GL_STREAM_DRAW);
        DrawCallCounter::DrawArraysInstanced(GL_TRIANGLES,
                                             first[i % ModelCount],
                                             count[i % ModelCount],
                                             GLsizei(batches[i].size()));
    }
    Profiler::Set(PerfCounter::ModelCount, ModelCount + (lakeVertexCount > 0 ? 1 : 0));
    Profiler::Set(PerfCounter::StaticVertices, vertices.size() + lakeVertexCount);
    Profiler::Set(PerfCounter::EnvironmentImportedModels, importedModels);
    Profiler::Set(PerfCounter::EnvironmentImportedVertices, importedVertices);
    Profiler::Set(PerfCounter::EnvironmentMaterialLayers, materialLayers);
    Profiler::Set(PerfCounter::EnvironmentTextureBytes, materialTextureBytes);
    std::size_t bones = 0, skinVertices = 0;
    for (const auto& clip : windClips)
    {
        bones += clip.bones.size();
        skinVertices += clip.influences.size();
    }
    Profiler::Set(PerfCounter::SkeletonBones, bones);
    Profiler::Set(PerfCounter::SkeletonVertices, skinVertices);
    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
}

void Environment3D::SetFireLights(const std::array<std::array<float, 4>, 17>& lights, int count)
{
    fireLights = lights;
    fireCount = std::max(0, std::min(17, count));
}

Environment3D::~Environment3D()
{
    Shutdown();
}

void Environment3D::Shutdown()
{
    if (boneBuffer)
    {
        glDeleteBuffers(1, &boneBuffer);
    }
    boneBuffer = 0;
    if (skinBuffer)
    {
        glDeleteBuffers(1, &skinBuffer);
    }
    skinBuffer = 0;
    windClips = {};
    glDeleteTextures(2, materialTextures);
    materialTextures[0] = materialTextures[1] = 0;
    materialTextureBytes = 0;
    materialLayers = 0;
    if (lakeVao)
        glDeleteVertexArrays(1, &lakeVao);
    if (lakeBuffer)
        glDeleteBuffers(1, &lakeBuffer);
    lakeVao = lakeBuffer = 0;
    lakeVertexCount = 0;
    lakeReady = false;
    if (instances)
        glDeleteBuffers(1, &instances);
    if (mesh)
        glDeleteBuffers(1, &mesh);
    if (vao)
        glDeleteVertexArrays(1, &vao);
    if (program)
        glDeleteProgram(program);
    instances = mesh = vao = program = 0;
    vertices.clear();
    importedModels = importedVertices = 0;
    Clear();
}
} // namespace tutorial
