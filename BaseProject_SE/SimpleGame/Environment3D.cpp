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

struct LakeRenderVertex
{
    LakeVertex vertex;
    LakeSurface surface;
};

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
    const wchar_t* asset = kind == EnvironmentModel::MenuCloudWest ? L"menu-cloud-west.sgmesh"
                           : kind == EnvironmentModel::MenuCloudEast ? L"menu-cloud-east.sgmesh"
                           : kind == EnvironmentModel::CarrotPlanted ? L"carrot-planted.sgmesh"
                           : kind == EnvironmentModel::CarrotPulled ? L"carrot-pulled.sgmesh"
                           : kind == EnvironmentModel::NightFlowerTea  ? L"night-flower-tea.sgmesh"
                           : kind == EnvironmentModel::NightFlower     ? L"night-flower.sgmesh"
                           : kind == EnvironmentModel::TravelHatch    ? L"travel-hatch.sgmesh"
                           : kind == EnvironmentModel::Campfire      ? L"campfire.sgmesh"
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
                           : kind == EnvironmentModel::Bucket         ? L"bucket.sgmesh"
                           : kind == EnvironmentModel::WaterBucket    ? L"water-bucket.sgmesh"
                           : kind == EnvironmentModel::DecorShellInlayTile ? L"decor-shell-inlay-tile.sgmesh"
                           : kind == EnvironmentModel::DecorTealGlazedTile ? L"decor-teal-glazed-tile.sgmesh"
                           : kind == EnvironmentModel::DecorMosaicTile ? L"decor-mosaic-tile.sgmesh"
                           : kind == EnvironmentModel::DecorFlowerPot  ? L"decor-flower-pot.sgmesh"
                           : kind == EnvironmentModel::DecorWoodenShelf ? L"decor-wooden-shelf.sgmesh"
                           : kind == EnvironmentModel::DecorLowCabinet ? L"decor-low-cabinet.sgmesh"
                           : kind == EnvironmentModel::DecorWoodDiningTable ? L"decor-wood-dining-table.sgmesh"
                           : kind == EnvironmentModel::DecorMarbleDiningTable ? L"decor-marble-dining-table.sgmesh"
                           : kind == EnvironmentModel::DecorPearlDiningTable ? L"decor-pearl-dining-table.sgmesh"
                           : kind == EnvironmentModel::DecorWoodenChair ? L"decor-wooden-chair.sgmesh"
                           : kind == EnvironmentModel::DecorSingleSofa ? L"decor-single-sofa.sgmesh"
                           : kind == EnvironmentModel::DecorDoubleSofa ? L"decor-double-sofa.sgmesh"
                           : kind == EnvironmentModel::DecorRockingChair ? L"decor-rocking-chair.sgmesh"
                           : kind == EnvironmentModel::DecorTeaTable ? L"decor-tea-table.sgmesh"
                           : kind == EnvironmentModel::DecorWoodenGate  ? L"decor-wooden-gate.sgmesh"
                           : kind == EnvironmentModel::DecorWoodenGateOpen ? L"decor-wooden-gate-open.sgmesh"
                           : kind == EnvironmentModel::DecorWoodTile  ? L"decor-wood-tile.sgmesh"
                           : kind == EnvironmentModel::DecorMarbleTile ? L"decor-marble-tile.sgmesh"
                           : kind == EnvironmentModel::DecorStoneTile ? L"decor-stone-tile.sgmesh"
                           : kind == EnvironmentModel::DecorWoodFence ? L"decor-wood-fence.sgmesh"
                           : kind == EnvironmentModel::DecorStoneFence ? L"decor-stone-fence.sgmesh"
                           : kind == EnvironmentModel::DecorWovenFence ? L"decor-woven-fence.sgmesh"
                           : kind == EnvironmentModel::DecorBed       ? L"decor-bed.sgmesh"
                           : kind == EnvironmentModel::DecorTent      ? L"decor-tent.sgmesh"
                           : kind == EnvironmentModel::DecorSleepingBag ? L"decor-sleeping-bag.sgmesh"
                           : kind == EnvironmentModel::BareBroadleaf ? L"broadleaf-winter.sgmesh"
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
        const bool resident = (kind >= EnvironmentModel::ResidentBear &&
                               kind <= EnvironmentModel::ResidentMeerkatCold) ||
                              kind == EnvironmentModel::ResidentOwl;
        const auto bounds = face ? EnvironmentMesh::Bounds::Face : resident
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
    if (data.version == 1 &&
        (kind == EnvironmentModel::Tree || kind == EnvironmentModel::BananaTree ||
         kind == EnvironmentModel::PalmTree))
    {
        for (size_t index = 0; index < data.vertices.size(); index += 3)
        {
            const Color color = data.vertices[index].color;
            if (color.g > color.r && color.g > color.b)
            {
                for (size_t corner = 0; corner < 3; ++corner)
                {
                    data.vertices[index + corner].material = -5.f; // Vertex-colored foliage.
                }
            }
        }
    }
    if (kind == EnvironmentModel::NightFlower)
    {
        for (size_t index = 0; index < data.vertices.size(); index += 3)
        {
            const Color color = data.vertices[index].color;
            if (color.b > color.g * 1.12f || (color.r > .80f && color.g > .60f && color.b < color.g))
            {
                for (size_t corner = 0; corner < 3; ++corner)
                {
                    data.vertices[index + corner].material = -4.f;
                }
            }
        }
    }
    if (kind == EnvironmentModel::MenuCloudWest || kind == EnvironmentModel::MenuCloudEast)
    {
        for (auto& vertex : data.vertices)
        {
            vertex.material = -12.f; // Cloud with soft sky fill.
        }
    }
    if ((kind >= EnvironmentModel::ResidentBear && kind <= EnvironmentModel::ResidentMeerkatCold) || kind == EnvironmentModel::ResidentOwl)
    {
        const bool bear = kind == EnvironmentModel::ResidentBear || kind == EnvironmentModel::ResidentBearCold;
        const bool rabbit = kind == EnvironmentModel::ResidentRabbit || kind == EnvironmentModel::ResidentRabbitCold;
        const bool smile = kind >= EnvironmentModel::ResidentBearSmile && kind <= EnvironmentModel::ResidentMeerkatSmile;
        for (auto& vertex : data.vertices)
        {
            vertex.material = smile ? -15.f : rabbit ? -14.f :
                              bear && vertex.uv[0] > .5f ? -3.f : -16.f;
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

void Environment3D::ApplyDecorFinishes(EnvironmentModel kind, int begin, int end)
{
    // Match the procedural material IDs in EnvironmentShaders.h.
    constexpr float glaze = -6.f, nacre = -7.f, wood = -8.f, stone = -9.f, cloth = -10.f, clay = -11.f;
    float finish = -1.f;
    switch (kind)
    {
    case EnvironmentModel::DecorWoodTile:
    case EnvironmentModel::DecorWoodFence:
    case EnvironmentModel::DecorWoodenGate:
    case EnvironmentModel::DecorWoodenGateOpen:
    case EnvironmentModel::DecorWoodenShelf:
    case EnvironmentModel::DecorLowCabinet:
    case EnvironmentModel::DecorWoodDiningTable:
    case EnvironmentModel::DecorMarbleDiningTable:
    case EnvironmentModel::DecorPearlDiningTable:
    case EnvironmentModel::DecorWoodenChair:
    case EnvironmentModel::DecorSingleSofa:
    case EnvironmentModel::DecorDoubleSofa:
    case EnvironmentModel::DecorRockingChair:
    case EnvironmentModel::DecorTeaTable:
        finish = wood;
        break;
    case EnvironmentModel::DecorMarbleTile:
    case EnvironmentModel::DecorStoneTile:
    case EnvironmentModel::DecorStoneFence:
    case EnvironmentModel::DecorMosaicTile:
        finish = stone;
        break;
    case EnvironmentModel::DecorBed:
    case EnvironmentModel::DecorTent:
    case EnvironmentModel::DecorSleepingBag:
    case EnvironmentModel::DecorWovenFence:
        finish = cloth;
        break;
    case EnvironmentModel::DecorFlowerPot:
        finish = clay;
        break;
    case EnvironmentModel::DecorTealGlazedTile:
    case EnvironmentModel::DecorShellInlayTile:
        finish = stone;
        break;
    default:
        return;
    }

    for (int index = begin; index + 2 < end; index += 3)
    {
        const auto& face = vertices[index];
        const float minHeight = std::min({face.position.y, vertices[index + 1].position.y,
                                          vertices[index + 2].position.y});
        float surface = finish;
        if (kind == EnvironmentModel::DecorTealGlazedTile && minHeight > .08f)
        {
            surface = glaze;
        }
        else if (kind == EnvironmentModel::DecorShellInlayTile && minHeight > .09f && face.color.g > .70f)
        {
            surface = nacre;
        }
        else if (kind == EnvironmentModel::DecorMarbleDiningTable && minHeight > .78f)
        {
            surface = stone;
        }
        else if (kind == EnvironmentModel::DecorPearlDiningTable && minHeight > .88f && face.color.g > .68f)
        {
            surface = nacre;
        }
        else if ((kind == EnvironmentModel::DecorSingleSofa || kind == EnvironmentModel::DecorDoubleSofa) &&
                 face.color.g > face.color.r)
        {
            surface = cloth;
        }
        for (int corner = 0; corner < 3; ++corner)
        {
            auto& vertex = vertices[index + corner];
            if (vertex.material == -1.f)
            {
                vertex.material = surface;
            }
        }
    }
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
        case EnvironmentModel::Bucket:
        case EnvironmentModel::WaterBucket:
        {
            const bool filled = EnvironmentModel(model) == EnvironmentModel::WaterBucket;
            constexpr int sides = 16;
            constexpr float pi = 3.14159265f;
            const Color staveColors[] = {{.53f, .31f, .15f}, {.59f, .36f, .18f}, {.55f, .33f, .17f}};
            const Color inside{.35f, .21f, .11f};
            const Color iron{.34f, .36f, .35f};
            const auto ring = [&](int side, float radius, float y)
            {
                const float angle = 2.f * pi * side / sides;
                return Vec3{radius * std::cos(angle), y, radius * std::sin(angle)};
            };
            const auto strip = [&](int side, float lowerRadius, float low, float upperRadius, float high,
                                   Color color, bool reverse)
            {
                const Vec3 a = ring(side, lowerRadius, low);
                const Vec3 b = ring(side + 1, lowerRadius, low);
                const Vec3 c = ring(side + 1, upperRadius, high);
                const Vec3 d = ring(side, upperRadius, high);
                if (reverse)
                {
                    Triangle(a, b, c, color);
                    Triangle(a, c, d, color);
                }
                else
                {
                    Triangle(a, d, c, color);
                    Triangle(a, c, b, color);
                }
            };
            for (int side = 0; side < sides; ++side)
            {
                strip(side, .29f, 0, .37f, .60f, staveColors[side % 3], false);
                strip(side, .246f, .07f, .322f, .60f, inside, true);
                strip(side, .37f, .60f, .322f, .60f, {.68f, .46f, .24f}, false);
                strip(side, .316f, .12f, .323f, .175f, iron, false);
                strip(side, .358f, .44f, .366f, .50f, iron, false);
                Triangle({0, .07f, 0}, ring(side + 1, .246f, .07f), ring(side, .246f, .07f), inside);
                Triangle({0, 0, 0}, ring(side, .29f, 0), ring(side + 1, .29f, 0), inside);
                if (filled)
                {
                    constexpr float waterHeight = .51f;
                    const Color water = side % 4 == 0 ? Color{.33f, .64f, .67f} : Color{.27f, .56f, .61f};
                    Triangle({0, waterHeight, 0}, ring(side + 1, .310f, waterHeight),
                             ring(side, .310f, waterHeight), water);
                }
            }

            for (float x : {-.373f, .373f})
            {
                Box({x, .52f, 0}, {.058f, .14f, .115f}, iron);
                Box({x * 1.10f, .545f, 0}, {.028f, .049f, .05f}, {.52f, .51f, .43f});
            }
            const auto handle = [&](int segment, int side)
            {
                const float angle = pi * segment / sides;
                const float around = 2.f * pi * side / 8;
                const float width = segment >= 6 && segment <= 10 ? .036f : .018f;
                const float radius = .392f + width * std::cos(around);
                return Vec3{radius * std::cos(angle), .55f + radius * std::sin(angle),
                            width * std::sin(around)};
            };
            for (int segment = 0; segment < sides; ++segment)
            {
                const Color color = segment >= 6 && segment < 10 ? Color{.42f, .24f, .13f} : iron;
                for (int side = 0; side < 8; ++side)
                {
                    const Vec3 a = handle(segment, side);
                    const Vec3 b = handle(segment + 1, side);
                    const Vec3 c = handle(segment + 1, side + 1);
                    const Vec3 d = handle(segment, side + 1);
                    Triangle(a, b, c, color);
                    Triangle(a, c, d, color);
                }
            }
            break;
        }
        case EnvironmentModel::NightFlowerTea:
            Box({0, .12f, 0}, {.44f, .24f, .40f}, {.27f, .39f, .44f});
            Box({0, .245f, 0}, {.37f, .02f, .33f}, {.36f, .22f, .58f});
            Box({.265f, .14f, 0}, {.12f, .10f, .10f}, {.27f, .39f, .44f});
            break;
        case EnvironmentModel::DecorShellInlayTile:
        case EnvironmentModel::DecorTealGlazedTile:
        {
            if (EnvironmentModel(model) == EnvironmentModel::DecorTealGlazedTile)
            {
                Box({0, .021f, 0}, {1.996f, .042f, 1.996f}, {.31f, .355f, .326f});
                const Vec3 outline[] = {{-.84f, 0, -1}, {-1, 0, -.84f}, {-1, 0, .84f}, {-.84f, 0, 1},
                                        {.84f, 0, 1}, {1, 0, .84f}, {1, 0, -.84f}, {.84f, 0, -1}};
                constexpr float heights[] = {.038f, .059f, .084f, .103f, .113f, .117f};
                constexpr float radii[] = {.968f, 1.f, 1.f, .974f, .918f, .49f};
                constexpr float pigment[] = {.54f, .69f, .84f, 1.08f, 1.0f};
                const Color glaze[] = {{.15f, .63f, .586f}, {.19f, .70f, .632f},
                                       {.11f, .56f, .578f}, {.20f, .67f, .605f}};
                int index = 0;
                for (float z : {-.50f, .50f})
                {
                    for (float x : {-.50f, .50f})
                    {
                        const Color base = glaze[index];
                        const auto point = [&](int ring, int side)
                        {
                            const int phase = (side * 3 + index * 5) % 7;
                            const float radius = .485f * radii[ring] + .0018f * (phase - 3);
                            const float rise = ring >= 3 ? .001f * (phase - 3) : 0.f;
                            return Vec3{x + outline[side].x * radius, heights[ring] + rise,
                                        z + outline[side].z * radius};
                        };
                        const auto shade = [&](float brightness)
                        {
                            return Color{base.r * brightness, base.g * brightness, base.b * brightness};
                        };
                        for (int side = 0; side < 8; ++side)
                        {
                            const int next = (side + 1) % 8;
                            const float wash = .018f * (((side + index * 2) % 5) - 2);
                            for (int ring = 0; ring < 5; ++ring)
                            {
                                const auto color = shade(pigment[ring] + wash);
                                const Vec3 a = point(ring, side);
                                const Vec3 b = point(ring, next);
                                const Vec3 c = point(ring + 1, next);
                                const Vec3 d = point(ring + 1, side);
                                Triangle(a, b, c, color);
                                Triangle(a, c, d, color);
                            }
                            Triangle({x, .118f, z}, point(5, side), point(5, next), shade(1.f + wash * .5f));
                        }
                        ++index;
                    }
                }
            }
            else
            {
                const Color brass{.55f, .48f, .35f};
                Box({0, .040f, 0}, {1.992f, .08f, 1.992f}, {.53f, .55f, .53f});
                Box({0, .081f, 0}, {1.82f, .012f, 1.82f}, {.50f, .56f, .56f});
                for (float sign : {-1.f, 1.f})
                {
                    Box({sign * .925f, .087f, 0}, {.032f, .020f, 1.87f}, brass);
                    Box({0, .087f, sign * .925f}, {1.82f, .020f, .032f}, brass);
                }

                const Color pearl[] = {{.88f, .89f, .85f}, {.79f, .85f, .87f}, {.91f, .85f, .76f},
                                       {.83f, .80f, .84f}, {.75f, .83f, .81f}, {.93f, .91f, .86f}};
                constexpr float radius = .15f;
                constexpr float pitch = .16f;
                constexpr float bounds = .899f;
                constexpr int segments = 8;
                for (int row = 0; row < 13; ++row)
                {
                    const float z = -.96f + row * pitch;
                    for (int cell = 0; cell < 7; ++cell)
                    {
                        const float x = -.90f + cell * radius * 2.f + (row % 2) * radius;
                        const float left = std::max(-bounds, x - radius + .0035f);
                        const float right = std::min(bounds, x + radius - .0035f);
                        if (right <= left)
                        {
                            continue;
                        }
                        const int seed = row * 19 + cell * 23 + row * cell * 7;
                        const Color color = pearl[(seed ^ (seed >> 3)) % 6];
                        const auto point = [&](int slice, float across)
                        {
                            const float px = left + (right - left) * slice / segments;
                            const float q = (px - x) / radius;
                            const float lower = z - pitch + radius * (1.f - (1.f - std::abs(q)) *
                                                                                  (1.f - std::abs(q))) + .004f;
                            const float upper = z + radius * (1.f - q * q) - .004f;
                            const float pz = std::max(-bounds, std::min(bounds, lower + (upper - lower) * across));
                            const float dome = .009f * (1.f - q * q) * (1.f - std::abs(2.f * across - 1.f));
                            return Vec3{px, .094f + dome, pz};
                        };
                        for (int slice = 0; slice < segments; ++slice)
                        {
                            const float change = .014f * ((slice * 3 + seed) % 7 - 3);
                            const Color outer{color.r + change, color.g + change, color.b + change};
                            const Color inner{color.r - change * .60f, color.g - change * .60f, color.b};
                            const Vec3 a = point(slice, 0.f);
                            const Vec3 b = point(slice, .54f);
                            const Vec3 c = point(slice, 1.f);
                            const Vec3 d = point(slice + 1, 0.f);
                            const Vec3 e = point(slice + 1, .54f);
                            const Vec3 f = point(slice + 1, 1.f);
                            Triangle(a, b, e, inner);
                            Triangle(a, e, d, inner);
                            Triangle(b, c, f, outer);
                            Triangle(b, f, e, outer);
                        }
                    }
                }
            }
            break;
        }
        case EnvironmentModel::DecorMosaicTile:
        {
            const Color grout{.36f, .33f, .25f};
            const Color border{.40f, .60f, .58f};
            const Color pigments[] = {{.81f, .75f, .57f}, {.24f, .50f, .53f},
                                      {.76f, .46f, .26f}, {.91f, .83f, .64f}};
            Box({0, .045f, 0}, {1.996f, .09f, 1.996f}, grout);
            for (float side : {-1.f, 1.f})
            {
                Box({side * .94f, .087f, 0}, {.095f, .031f, 1.965f}, border);
                Box({0, .087f, side * .94f}, {1.785f, .031f, .095f}, border);
            }
            for (int row = -3; row <= 3; ++row)
            {
                for (int column = -3; column <= 3; ++column)
                {
                    const int distance = std::abs(row) + std::abs(column);
                    const int accent = distance == 3 ? 1 : distance <= 1 ? 2 : (row + column) % 2 == 0 ? 0 : 3;
                    Color color = pigments[accent];
                    const float shade = .012f * ((row * 5 + column * 3 + 24) % 4);
                    color.r -= shade;
                    color.g -= shade;
                    color.b -= shade;
                    Box({column * .25f, .092f, row * .25f}, {.237f, .031f, .237f}, color);
                }
            }
            break;
        }
        case EnvironmentModel::DecorFlowerPot:
        {
            constexpr int sides = 20;
            constexpr float tau = 6.2831853f;
            const float heights[] = {0, .05f, .40f, .43f, .50f, .52f, .52f, .36f};
            const float radii[] = {.245f, .257f, .346f, .391f, .385f, .358f, .315f, .287f};
            const Color clay[] = {{.52f, .24f, .14f}, {.64f, .33f, .19f}, {.70f, .38f, .22f}};
            const Color earth{.28f, .19f, .13f};
            const auto point = [&](int band, int side)
            {
                const float angle = tau * side / sides;
                return Vec3{radii[band] * std::cos(angle), heights[band], radii[band] * std::sin(angle)};
            };
            for (int side = 0; side < sides; ++side)
            {
                for (int band = 0; band < 7; ++band)
                {
                    const Color color = clay[band == 0 || band == 6 ? 0 : band >= 3 ? 2 : 1];
                    Triangle(point(band, side), point(band + 1, side), point(band + 1, side + 1), color);
                    Triangle(point(band, side), point(band + 1, side + 1), point(band, side + 1), color);
                }
                Triangle({0, heights[7], 0}, point(7, side + 1), point(7, side), earth);
                Triangle({0, 0, 0}, point(0, side), point(0, side + 1), clay[0]);
            }
            break;
        }
        case EnvironmentModel::DecorWoodTile:
        case EnvironmentModel::DecorMarbleTile:
        case EnvironmentModel::DecorStoneTile:
        {
            const auto slab = [&](float x, float z, float width, float depth, float bevel, Color color)
            {
                Box({x, .04f, z}, {width, .08f, depth},
                    {color.r * .76f, color.g * .76f, color.b * .76f});
                const Vec3 corners[] = {{-1, 0, -1}, {-1, 0, 1}, {1, 0, 1}, {1, 0, -1}};
                const auto point = [&](int index, float inset, float y)
                {
                    return Vec3{x + corners[index].x * (width * .5f - inset), y,
                                z + corners[index].z * (depth * .5f - inset)};
                };
                for (int edge = 0; edge < 4; ++edge)
                {
                    const int next = (edge + 1) % 4;
                    const Vec3 a = point(edge, 0, .08f);
                    const Vec3 b = point(next, 0, .08f);
                    const Vec3 c = point(next, bevel, .10f);
                    const Vec3 d = point(edge, bevel, .10f);
                    const Color edgeColor{color.r * .90f, color.g * .90f, color.b * .90f};
                    Triangle(a, b, c, edgeColor);
                    Triangle(a, c, d, edgeColor);
                    Triangle({x, .10f, z}, d, c, color);
                }
            };
            const auto streak = [&](Vec3 a, Vec3 b, float width, Color color)
            {
                const Vec3 axis = b - a;
                const float length = std::sqrt(axis.x * axis.x + axis.z * axis.z);
                const Vec3 side{axis.z * width / length, 0, -axis.x * width / length};
                Triangle(a - side, b + side, a + side, color);
                Triangle(a - side, b - side, b + side, color);
            };

            if (EnvironmentModel(model) == EnvironmentModel::DecorWoodTile)
            {
                Box({0, .023f, 0}, {2, .046f, 2}, {.28f, .16f, .085f});
                for (int plank = 0; plank < 4; ++plank)
                {
                    const float x = (plank - 1.5f) * .5f;
                    const float shade = .027f * float((plank * 2) % 3);
                    const float seam = plank % 2 == 0 ? -.34f : .41f;
                    slab(x, (seam - 1.f) * .5f, .49f, seam + .99f, .013f,
                         {.62f + shade, .38f + shade, .20f + shade});
                    slab(x, (seam + 1.f) * .5f, .49f, .99f - seam, .013f,
                         {.58f + shade, .35f + shade, .18f + shade});
                    for (int line = -2; line <= 2; ++line)
                    {
                        const float start = x + line * .076f;
                        const float shift = .025f * (line % 3);
                        const Color grain{.48f + shade, .275f + shade, .134f + shade};
                        streak({start, .102f, -.94f}, {start + shift, .102f, seam - .03f}, .009f, grain);
                        streak({start - shift, .102f, seam + .03f}, {start + shift, .102f, .94f}, .007f, grain);
                    }
                }
            }
            else if (EnvironmentModel(model) == EnvironmentModel::DecorMarbleTile)
            {
                slab(0, 0, 1.992f, 1.992f, .023f, {.88f, .87f, .82f});
                const Vec3 veins[] = {{-.94f, .102f, -.69f}, {-.65f, .102f, -.47f},
                                      {-.42f, .102f, -.49f}, {-.16f, .102f, -.19f},
                                      {.16f, .102f, -.08f}, {.37f, .102f, .23f},
                                      {.60f, .102f, .29f}, {.94f, .102f, .67f}};
                for (int index = 1; index < 8; ++index)
                {
                    streak(veins[index - 1], veins[index], index % 2 ? .030f : .044f, {.73f, .74f, .72f});
                    const Vec3 lift{0, .001f, 0};
                    streak(veins[index - 1] + lift, veins[index] + lift, .009f, {.57f, .60f, .61f});
                }
                streak(veins[3], {.28f, .102f, -.40f}, .015f, {.69f, .71f, .71f});
                streak({.28f, .102f, -.40f}, {.62f, .102f, -.45f}, .011f, {.75f, .76f, .73f});
                streak(veins[5], {.27f, .102f, .80f}, .012f, {.71f, .73f, .72f});
            }
            else
            {
                Box({0, .025f, 0}, {2, .05f, 2}, {.26f, .28f, .27f});
                const Color palette[] = {{.50f, .53f, .51f}, {.43f, .49f, .50f}, {.57f, .56f, .51f}};
                for (int row = 0; row < 3; ++row)
                {
                    const float z = (row - 1) * .666f;
                    const float split = row % 2 == 0 ? -.22f : .27f;
                    slab((split - 1.f) * .5f, z, .979f + split, .644f, .03f, palette[row]);
                    slab((split + 1.f) * .5f, z, .979f - split, .644f, .03f, palette[(row + 2) % 3]);
                    streak({-.78f, .102f, z + .19f}, {-.51f, .102f, z + .05f}, .009f, {.38f, .41f, .39f});
                    streak({.63f, .102f, z - .16f}, {.84f, .102f, z - .05f}, .008f, {.37f, .41f, .41f});
                }
            }
            break;
        }
        case EnvironmentModel::DecorWoodFence:
        case EnvironmentModel::DecorWovenFence:
        case EnvironmentModel::DecorStoneFence:
        {
            const auto block = [&](Vec3 center, Vec3 size, float bevel, Color color)
            {
                const Vec3 half = size * .5f;
                const Vec3 corners[] = {{-1, 0, -1}, {-1, 0, 1}, {1, 0, 1}, {1, 0, -1}};
                const auto point = [&](int index, float y, float inset)
                {
                    return center + Vec3{corners[index].x * (half.x - inset), y,
                                         corners[index].z * (half.z - inset)};
                };
                Box(center, {size.x, size.y - 2.f * bevel, size.z}, color);
                for (int edge = 0; edge < 4; ++edge)
                {
                    const int next = (edge + 1) % 4;
                    const Vec3 a = point(edge, half.y - bevel, 0);
                    const Vec3 b = point(next, half.y - bevel, 0);
                    const Vec3 c = point(next, half.y, bevel);
                    const Vec3 d = point(edge, half.y, bevel);
                    Triangle(a, b, c, color);
                    Triangle(a, c, d, color);
                    Triangle(center + Vec3{0, half.y, 0}, d, c, color);

                    const Vec3 e = point(edge, -half.y + bevel, 0);
                    const Vec3 f = point(next, -half.y + bevel, 0);
                    const Vec3 g = point(next, -half.y, bevel);
                    const Vec3 h = point(edge, -half.y, bevel);
                    Triangle(e, g, f, color);
                    Triangle(e, h, g, color);
                    Triangle(center - Vec3{0, half.y, 0}, g, h, color);
                }
            };
            const auto kind = EnvironmentModel(model);
            if (kind == EnvironmentModel::DecorStoneFence)
            {
                Box({0, .35f, 0}, {1.98f, .70f, .27f}, {.26f, .27f, .26f});
                const float courses[][5] = {{-.99f, -.53f, .02f, .51f, .99f},
                                            {-.99f, -.71f, -.22f, .34f, .99f},
                                            {-.99f, -.40f, .13f, .62f, .99f}};
                const Color stone[] = {{.49f, .50f, .47f}, {.57f, .56f, .51f}, {.43f, .47f, .47f}};
                for (int row = 0; row < 3; ++row)
                {
                    for (int i = 0; i < 4; ++i)
                    {
                        const float left = courses[row][i];
                        const float right = courses[row][i + 1];
                        const float z = .009f * ((row + i) % 3 - 1);
                        block({(left + right) * .5f, .119f + row * .231f, z},
                              {right - left - .017f, .220f, .34f}, .027f, stone[(row + 2 * i) % 3]);
                    }
                }
                for (float x : {-.75f, -.25f, .25f, .75f})
                {
                    block({x, .743f, 0}, {.49f, .082f, .36f}, .017f, {.62f, .60f, .54f});
                }
            }
            else
            {
                const bool woven = kind == EnvironmentModel::DecorWovenFence;
                const Color post{.43f, .27f, .15f};
                for (float x : {-.91f, .91f})
                {
                    block({x, .457f, 0}, {.174f, .914f, .214f}, .024f, post);
                    block({x, .912f, 0}, {.218f, .09f, .258f}, .024f, {.59f, .40f, .22f});
                }
                if (!woven)
                {
                    for (float y : {.29f, .65f})
                    {
                        block({0, y, 0}, {1.78f, .138f, .14f}, .018f, {.59f, .37f, .18f});
                        for (float x : {-.85f, .85f})
                        {
                            for (float side : {-1.f, 1.f})
                            {
                                block({x, y, side * .108f}, {.059f, .052f, .025f}, .007f,
                                      {.32f, .20f, .103f});
                            }
                        }
                        for (float side : {-1.f, 1.f})
                        {
                            Box({-.25f, y + .023f, side * .071f}, {.50f, .008f, .004f},
                                {.46f, .28f, .13f});
                            Box({.36f, y - .024f, side * .071f}, {.40f, .007f, .004f},
                                {.69f, .47f, .25f});
                        }
                    }
                }
                else
                {
                    for (int stake = -3; stake <= 3; ++stake)
                    {
                        block({stake * .225f, .448f, 0}, {.052f, .80f, .077f}, .014f, post);
                    }
                    constexpr int sections = 16;
                    constexpr int sides = 4;
                    const auto point = [&](int section, int side, int row)
                    {
                        const float angle = 6.2831853f * side / sides;
                        const float x = -.88f + 1.76f * section / sections;
                        const float y = .19f + row * .112f + .009f * std::sin(x * 7.f + row);
                        const float z = .065f * std::cos(x * 13.9626f + row * 3.14159265f);
                        return Vec3{x, y + .035f * std::cos(angle), z + .029f * std::sin(angle)};
                    };
                    for (int row = 0; row < 6; ++row)
                    {
                        const float tone = .036f * (row % 3);
                        const Color willow{.66f + tone, .46f + tone, .25f + tone};
                        for (int section = 0; section < sections; ++section)
                        {
                            for (int side = 0; side < sides; ++side)
                            {
                                const Vec3 a = point(section, side, row);
                                const Vec3 b = point(section + 1, side, row);
                                const Vec3 c = point(section + 1, side + 1, row);
                                const Vec3 d = point(section, side + 1, row);
                                Triangle(a, d, c, willow);
                                Triangle(a, c, b, willow);
                            }
                        }
                    }
                }
            }
            break;
        }
        case EnvironmentModel::DecorWoodenGate:
        case EnvironmentModel::DecorWoodenGateOpen:
        {
            const bool open = EnvironmentModel(model) == EnvironmentModel::DecorWoodenGateOpen;
            const auto swing = [&](Vec3 p)
            {
                return open ? Vec3{-.76f - p.z, p.y, p.x + .76f} : p;
            };
            const auto leaf = [&](Vec3 p, Vec3 size, Color color)
            {
                Box(swing(p), open ? Vec3{size.z, size.y, size.x} : size, color);
            };
            const Color post{.43f, .27f, .15f};
            const Color rail{.57f, .35f, .19f};
            const Color brass{.70f, .54f, .29f};
            const Color iron{.27f, .26f, .22f};
            for (float x : {-.90f, .90f})
            {
                Box({x, .45f, 0}, {.174f, .90f, .214f}, post);
                Box({x, .91f, 0}, {.198f, .085f, .25f}, rail);
            }
            for (float y : {.29f, .65f})
            {
                leaf({0, y, 0}, {1.518f, .115f, .103f}, rail);
                leaf({0, y + .04f, .054f}, {1.42f, .026f, .018f}, {.66f, .43f, .24f});
                leaf({-.715f, y, .072f}, {.19f, .053f, .03f}, iron);
                leaf({-.76f, y, .090f}, {.043f, .075f, .038f}, brass);
            }
            for (int i = -3; i <= 3; ++i)
            {
                const float x = i * .208f;
                const float height = i % 2 == 0 ? .552f : .527f;
                const float shade = .019f * (std::abs(i) % 3);
                leaf({x, .462f, -.038f}, {.136f, height, .063f}, {.50f + shade, .31f + shade, .165f + shade});
                leaf({x, .462f + height * .5f, -.038f}, {.110f, .037f, .052f}, rail);
            }
            const Vec3 a = swing({-.69f, .29f, .062f});
            const Vec3 b = swing({.68f, .62f, .062f});
            const Vec3 c = swing({.68f, .69f, .062f});
            const Vec3 d = swing({-.69f, .36f, .062f});
            Triangle(a, b, c, rail);
            Triangle(a, c, d, rail);
            leaf({.66f, .53f, .086f}, {.176f, .066f, .041f}, iron);
            leaf({.63f, .56f, .112f}, {.11f, .027f, .033f}, brass);
            break;
        }
        case EnvironmentModel::DecorSingleSofa:
        case EnvironmentModel::DecorDoubleSofa:
        {
            const float width = EnvironmentModel(model) == EnvironmentModel::DecorDoubleSofa ? 1.70f : .98f;
            const Color fabric{.39f, .51f, .39f};
            Box({0, .19f, 0}, {width, .28f, .79f}, wood);
            Box({0, .36f, .05f}, {width - .28f, .17f, .66f}, fabric);
            Box({0, .63f, -.30f}, {width - .17f, .39f, .19f}, fabric);
            for (float side : {-1.f, 1.f})
            {
                Box({side * (width * .5f - .08f), .40f, 0}, {.16f, .40f, .76f}, fabric);
            }
            break;
        }
        case EnvironmentModel::DecorTeaTable:
            Box({0, .426f, 0}, {1.13f, .083f, .69f}, {.64f, .40f, .22f});
            for (float x : {-.43f, .43f})
            {
                for (float z : {-.245f, .245f})
                {
                    Box({x, .20f, z}, {.104f, .40f, .104f}, wood);
                }
            }
            break;
        case EnvironmentModel::DecorRockingChair:
        case EnvironmentModel::DecorWoodenChair:
            if (EnvironmentModel(model) == EnvironmentModel::DecorRockingChair)
            {
                for (float x : {-.30f, .30f})
                {
                    Box({x, .091f, 0}, {.102f, .075f, .99f}, wood);
                    Box({x, .67f, 0}, {.105f, .075f, .64f}, {.58f, .34f, .17f});
                }
            }
            Box({0, .48f, 0}, {.70f, .085f, .68f}, {.62f, .39f, .22f});
            Box({0, .95f, -.29f}, {.67f, .10f, .08f}, wood);
            for (float x : {-.28f, .28f})
            {
                Box({x, .47f, -.28f}, {.09f, .94f, .09f}, wood);
                Box({x, .225f, .27f}, {.09f, .45f, .09f}, wood);
            }
            break;
        case EnvironmentModel::DecorWoodDiningTable:
        case EnvironmentModel::DecorMarbleDiningTable:
        case EnvironmentModel::DecorPearlDiningTable:
        {
            const auto table = EnvironmentModel(model);
            const Color top = table == EnvironmentModel::DecorMarbleDiningTable ? Color{.86f, .84f, .79f}
                              : table == EnvironmentModel::DecorPearlDiningTable ? Color{.77f, .85f, .83f}
                                                                                : wood;
            Box({0, .86f, 0}, {1.86f, .12f, 1.16f}, top);
            for (float x : {-.73f, .73f})
            {
                for (float z : {-.43f, .43f})
                {
                    Box({x, .41f, z}, {.15f, .82f, .15f}, wood);
                }
            }
            break;
        }
        case EnvironmentModel::DecorLowCabinet:
            Box({0, .32f, 0}, {1.42f, .54f, .63f}, {.49f, .29f, .16f});
            Box({0, .62f, 0}, {1.53f, .11f, .72f}, {.63f, .41f, .23f});
            for (float x : {-.35f, .35f})
            {
                Box({x, .30f, .32f}, {.65f, .44f, .035f}, {.58f, .36f, .20f});
                Box({x * .34f, .35f, .36f}, {.08f, .06f, .045f}, {.69f, .51f, .24f});
            }
            break;
        case EnvironmentModel::DecorWoodenShelf:
        {
            const Color frame{.40f, .24f, .132f};
            const Color edge{.62f, .39f, .219f};
            const Color board[] = {{.54f, .33f, .177f}, {.58f, .37f, .204f}, {.51f, .30f, .16f}};
            for (float x : {-.675f, .675f})
            {
                for (float z : {-.29f, .29f})
                {
                    Box({x, .75f, z}, {.106f, 1.50f, .104f}, frame);
                    Box({x, .095f, z}, {.126f, .184f, .121f}, frame);
                    Box({x, 1.48f, z}, {.131f, .058f, .131f}, edge);
                }
                for (float y : {.24f, .71f, 1.19f})
                {
                    Box({x, y - .049f, 0}, {.098f, .109f, .594f}, frame);
                }
            }
            for (int slat = -2; slat <= 2; ++slat)
            {
                Box({slat * .24f, .794f, -.280f}, {.222f, 1.158f, .051f}, board[(slat + 2) % 3]);
            }
            Box({0, 1.385f, -.282f}, {1.294f, .113f, .092f}, frame);
            Box({0, 1.453f, -.282f}, {1.419f, .049f, .131f}, edge);

            for (float y : {.24f, .71f, 1.19f})
            {
                for (int plank = -1; plank <= 1; ++plank)
                {
                    Box({0, y, plank * .198f}, {1.408f, .074f, .192f}, board[plank + 1]);
                }
                Box({0, y - .006f, .303f}, {1.420f, .082f, .055f}, edge);
                Box({0, y - .029f, .332f}, {1.31f, .011f, .006f}, frame);
                Box({-.205f, y + .039f, .126f}, {.394f, .004f, .010f}, frame);
                Box({.234f, y + .039f, -.101f}, {.394f, .004f, .008f}, edge);
                for (float x : {-.652f, .652f})
                {
                    Box({x, y + .002f, .333f}, {.039f, .033f, .009f}, frame);
                }
            }
            break;
        }
        case EnvironmentModel::DecorBed:
        {
            const Color walnut{.46f, .27f, .15f};
            const Color trim{.61f, .38f, .22f};
            const auto cushion = [&](Vec3 center, Vec3 size, Color color)
            {
                const Vec3 outline[] = {{-.74f, 0, -1}, {-1, 0, -.74f}, {-1, 0, .74f}, {-.74f, 0, 1},
                                        {.74f, 0, 1}, {1, 0, .74f}, {1, 0, -.74f}, {.74f, 0, -1}};
                constexpr float height[] = {-.50f, -.28f, .22f, .46f};
                constexpr float radius[] = {.82f, 1.f, .98f, .76f};
                const auto point = [&](int ring, int index)
                {
                    return center + Vec3{outline[index].x * size.x * .5f * radius[ring],
                                         size.y * height[ring],
                                         outline[index].z * size.z * .5f * radius[ring]};
                };
                for (int edge = 0; edge < 8; ++edge)
                {
                    const int next = (edge + 1) % 8;
                    for (int ring = 0; ring < 3; ++ring)
                    {
                        const Vec3 a = point(ring, edge);
                        const Vec3 b = point(ring, next);
                        const Vec3 c = point(ring + 1, next);
                        const Vec3 d = point(ring + 1, edge);
                        Triangle(a, b, c, color);
                        Triangle(a, c, d, color);
                    }
                    Triangle(center + Vec3{0, size.y * height[3], 0}, point(3, edge), point(3, next), color);
                    Triangle(center + Vec3{0, size.y * height[0], 0}, point(0, next), point(0, edge), color);
                }
            };

            for (float x : {-.53f, .53f})
            {
                Box({x, .47f, -.83f}, {.128f, .94f, .14f}, walnut);
                Box({x, .22f, .81f}, {.138f, .44f, .15f}, walnut);
                Box({x, .94f, -.83f}, {.174f, .071f, .18f}, trim);
                Box({x, .31f, 0}, {.115f, .15f, 1.74f}, walnut);
                Box({x, .384f, 0}, {.132f, .036f, 1.75f}, trim);
            }
            Box({0, .323f, .82f}, {1.16f, .162f, .142f}, walnut);
            Box({0, .409f, .82f}, {1.19f, .044f, .156f}, trim);
            Box({0, .689f, -.84f}, {1.01f, .36f, .105f}, walnut);
            Box({0, .871f, -.84f}, {1.10f, .069f, .137f}, trim);
            for (int board = -2; board <= 2; ++board)
            {
                const float tone = .022f * ((board + 4) % 3);
                Box({board * .177f, .692f, -.778f}, {.160f, .25f, .027f},
                    {.51f + tone, .30f + tone, .168f + tone});
            }

            cushion({0, .467f, -.008f}, {1.10f, .16f, 1.64f}, {.83f, .76f, .62f});
            cushion({0, .59f, -.571f}, {.73f, .143f, .375f}, {.95f, .88f, .72f});
            cushion({0, .552f, .225f}, {1.15f, .116f, 1.22f}, {.31f, .53f, .48f});
            const Color quilt[] = {{.37f, .60f, .52f}, {.31f, .53f, .49f}, {.43f, .63f, .55f}};
            for (int row = 0; row < 3; ++row)
            {
                for (int column = -1; column <= 1; ++column)
                {
                    cushion({column * .30f, .605f, -.151f + row * .285f}, {.294f, .047f, .278f},
                            quilt[(row + column + 3) % 3]);
                }
            }
            cushion({0, .616f, -.294f}, {1.03f, .086f, .16f}, {.68f, .74f, .56f});
            break;
        }
        case EnvironmentModel::DecorTent:
        {
            const auto quad = [&](Vec3 a, Vec3 b, Vec3 c, Vec3 d, Color color)
            {
                Triangle(a, b, c, color);
                Triangle(a, c, d, color);
            };
            const auto cord = [&](Vec3 start, Vec3 end, float radius, Color color)
            {
                const Vec3 axis = end - start;
                const float length = std::sqrt(axis.x * axis.x + axis.y * axis.y);
                const Vec3 across{axis.y * radius / length, -axis.x * radius / length, 0};
                const Vec3 depth{0, 0, radius};
                const Vec3 ring[] = {across, depth, across * -1.f, depth * -1.f};
                for (int side = 0; side < 4; ++side)
                {
                    const Vec3 a = ring[side];
                    const Vec3 b = ring[(side + 1) % 4];
                    quad(start + a, end + a, end + b, start + b, color);
                }
            };

            const Color canvas[] = {{.64f, .54f, .34f}, {.69f, .59f, .38f}, {.66f, .56f, .36f}};
            const Color seam{.47f, .39f, .24f};
            const Color rope{.76f, .66f, .44f};
            const Color wood{.46f, .29f, .16f};
            const Vec3 left[] = {{-.77f, .075f, .86f}, {-.71f, .105f, .36f}, {-.72f, .096f, -.33f},
                                 {-.77f, .075f, -.86f}};
            const Vec3 right[] = {{.77f, .075f, .86f}, {.73f, .095f, .36f}, {.71f, .113f, -.33f},
                                  {.77f, .075f, -.86f}};
            const Vec3 ridge[] = {{0, 1.17f, .86f}, {0, 1.13f, .36f}, {0, 1.125f, -.33f},
                                  {0, 1.17f, -.86f}};
            Box({0, .037f, 0}, {1.52f, .055f, 1.73f}, {.32f, .30f, .20f});
            for (int panel = 0; panel < 3; ++panel)
            {
                quad(left[panel], ridge[panel], ridge[panel + 1], left[panel + 1], canvas[panel]);
                quad(right[panel], right[panel + 1], ridge[panel + 1], ridge[panel], canvas[2 - panel]);
            }
            Triangle(left[3], ridge[3], right[3], {.50f, .44f, .30f});
            Box({0, 1.13f, 0}, {.045f, .048f, 1.87f}, wood);

            const Vec3 doorLeft{-.365f, .07f, .866f};
            const Vec3 doorRight{.365f, .07f, .866f};
            const Vec3 doorTop{0, .93f, .878f};
            const Vec3 apex{0, 1.17f, .867f};
            const Vec3 foldLeft{-.39f, .55f, .908f};
            const Vec3 foldRight{.42f, .52f, .903f};
            Triangle(left[0], doorLeft, foldLeft, {.55f, .46f, .30f});
            Triangle(doorLeft, doorTop, foldLeft, {.73f, .63f, .42f});
            Triangle(left[0], foldLeft, apex, {.66f, .55f, .35f});
            Triangle(foldLeft, doorTop, apex, {.75f, .65f, .45f});
            Triangle(doorRight, right[0], foldRight, {.60f, .50f, .32f});
            Triangle(doorTop, doorRight, foldRight, {.70f, .60f, .40f});
            Triangle(foldRight, right[0], apex, {.65f, .54f, .35f});
            Triangle(doorTop, foldRight, apex, {.74f, .62f, .41f});

            // Set the lining back from the opening so the doorway reads in world space.
            Triangle({-.58f, .066f, .15f}, {.58f, .066f, .15f}, {0, .97f, .15f}, {.19f, .17f, .115f});
            cord(doorLeft, doorTop, .022f, seam);
            cord(doorRight, doorTop, .022f, seam);
            cord({-.015f, .93f, .89f}, {-.015f, 1.165f, .89f}, .017f, rope);
            for (float side : {-1.f, 1.f})
            {
                for (float z : {-.81f, .81f})
                {
                    const Vec3 stake{side * .921f, .065f, z * 1.13f};
                    cord({side * .554f, .39f, z}, stake, .012f, rope);
                    cord({stake.x + side * .025f, .015f, stake.z}, stake + Vec3{0, .063f, 0}, .022f, wood);
                }
            }
            break;
        }
        case EnvironmentModel::DecorSleepingBag:
        {
            const auto quad = [&](Vec3 a, Vec3 b, Vec3 c, Vec3 d, Color color)
            {
                Triangle(a, b, c, color);
                Triangle(a, c, d, color);
            };
            constexpr float pi = 3.14159265f;
            constexpr int arcs = 8;
            struct BagSection
            {
                float z;
                float width;
                float fill;
            };
            const BagSection body[] = {
                {-.475f, .404f, .108f}, {-.417f, .427f, .157f}, {-.31f, .421f, .168f},
                {-.246f, .411f, .137f}, {-.155f, .410f, .183f}, {-.028f, .399f, .175f},
                {.05f, .386f, .146f}, {.153f, .391f, .184f}, {.252f, .373f, .173f},
                {.344f, .359f, .145f}, {.441f, .355f, .176f}, {.548f, .339f, .170f},
                {.612f, .328f, .143f}, {.713f, .306f, .163f}, {.798f, .255f, .132f},
                {.848f, .178f, .054f}};
            const auto point = [&](int row, int side)
            {
                const auto& section = body[row];
                const float angle = pi * side / arcs;
                return Vec3{-section.width * std::cos(angle), .063f + section.fill * std::sin(angle),
                            section.z};
            };
            const Color fabric[] = {{.45f, .57f, .35f}, {.49f, .61f, .39f}, {.42f, .54f, .32f}};
            const Color binding{.25f, .34f, .23f};
            constexpr int last = int(sizeof(body) / sizeof(body[0])) - 1;
            for (int row = 0; row < last; ++row)
            {
                for (int side = 0; side < arcs; ++side)
                {
                    const Color tone = side == 0 || side == arcs - 1 ? binding : fabric[(row / 3) % 3];
                    quad(point(row, side), point(row + 1, side), point(row + 1, side + 1),
                         point(row, side + 1), tone);
                }
                const Vec3 tapeA = point(row, 6) + Vec3{0, .005f, 0};
                const Vec3 tapeB = point(row + 1, 6) + Vec3{0, .005f, 0};
                quad(tapeA - Vec3{.012f, 0, 0}, tapeB - Vec3{.012f, 0, 0},
                     tapeB + Vec3{.012f, 0, 0}, tapeA + Vec3{.012f, 0, 0}, {.66f, .59f, .36f});
            }
            for (int side = 0; side < arcs; ++side)
            {
                Triangle({0, .063f, body[last].z}, point(last, side + 1), point(last, side), binding);
                Triangle({0, .063f, body[0].z}, point(0, side), point(0, side + 1), binding);
            }
            quad(point(0, 0), point(0, arcs), point(last, arcs), point(last, 0), binding);
            const Vec3 pull = point(1, 6) + Vec3{0, .010f, 0};
            Box(pull, {.039f, .018f, .061f}, {.72f, .64f, .42f});

            // The opening is recessed and surrounded by a padded U-shaped hood.
            constexpr float hoodCenter = -.474f;
            constexpr int hoodSteps = 16;
            const auto hoodPoint = [&](int step, float width, float depth, float y)
            {
                const float angle = pi * step / hoodSteps;
                return Vec3{-width * std::cos(angle), y, hoodCenter - depth * std::sin(angle)};
            };
            for (int step = 0; step < hoodSteps; ++step)
            {
                const Vec3 innerA = hoodPoint(step, .281f, .288f, .086f);
                const Vec3 innerB = hoodPoint(step + 1, .281f, .288f, .086f);
                const Vec3 ridgeA = hoodPoint(step, .346f, .370f, .158f);
                const Vec3 ridgeB = hoodPoint(step + 1, .346f, .370f, .158f);
                const Vec3 rimA = hoodPoint(step, .427f, .418f, .061f);
                const Vec3 rimB = hoodPoint(step + 1, .427f, .418f, .061f);
                Triangle({0, .086f, hoodCenter}, innerB, innerA, {.79f, .73f, .52f});
                quad(innerA, innerB, ridgeB, ridgeA, {.73f, .66f, .44f});
                quad(ridgeA, ridgeB, rimB, rimA, {.36f, .47f, .29f});
                const Vec3 drop{0, -.054f, 0};
                quad(rimA, rimB, rimB + drop, rimA + drop, binding);
                Triangle({0, .007f, hoodCenter}, rimA + drop, rimB + drop, binding);
            }
            break;
        }
        case EnvironmentModel::TravelHatch:
            Box({0, .055f, 0}, {2.4f, .11f, 2.65f}, {.26f, .15f, .08f});
            for (int plank = -2; plank <= 2; ++plank)
            {
                const float color = .035f * float((plank + 2) % 3);
                Box({plank * .43f, .13f, 0}, {.41f, .08f, 2.36f},
                    {.44f + color, .25f + color, .12f + color});
            }
            for (float z : {-1.05f, 1.05f})
            {
                Box({0, .195f, z}, {2.21f, .055f, .16f}, {.22f, .13f, .075f});
            }
            Box({0, .205f, -.72f}, {.48f, .075f, .20f}, {.25f, .26f, .24f});
            Box({0, .29f, -.72f}, {.35f, .078f, .075f}, {.70f, .53f, .28f});
            for (float x : {-.15f, .15f})
            {
                Box({x, .245f, -.72f}, {.07f, .10f, .075f}, {.48f, .36f, .19f});
            }
            break;
        case EnvironmentModel::House:
        {
            const Color plaster{.87f, .75f, .56f};
            const Color oak{.42f, .25f, .14f};
            const Color trim{.62f, .40f, .23f};
            const Color mortar{.38f, .36f, .30f};
            const Color stone[] = {{.60f, .55f, .47f}, {.66f, .61f, .54f}, {.53f, .51f, .46f}};
            const Color tile[] = {{.69f, .31f, .19f}, {.76f, .36f, .22f}, {.65f, .27f, .16f},
                                  {.72f, .32f, .17f}};
            Box({0, .27f, 0}, {.70f, .54f, .62f}, plaster);
            Box({0, .048f, 0}, {.713f, .096f, .630f}, mortar);
            for (int course = 0; course < 2; ++course)
            {
                const float y = .025f + .047f * course;
                for (float side : {-1.f, 1.f})
                {
                    for (int block = 0; block < 7; ++block)
                    {
                        const float x = (block - 3) * .098f + (course ? .012f : -.012f);
                        const Color color = stone[(block * 2 + course) % 3];
                        if (side < 0 || std::abs(x) > .14f)
                        {
                            Box({x, y, side * .317f}, {.091f, .041f, .017f}, color);
                        }
                        if (block < 6)
                        {
                            const float z = (block - 2.5f) * .099f + (course ? .009f : -.009f);
                            Box({side * .356f, y, z}, {.018f, .041f, .092f}, color);
                        }
                    }
                }
            }

            for (float z : {-.310f, .310f})
            {
                const Vec3 a{-.35f, .612f, z}, b{.35f, .612f, z}, c{0, .936f, z};
                Triangle(a, z > 0 ? b : c, z > 0 ? c : b, plaster);
                Box({0, .576f, z > 0 ? z - .012f : z + .012f}, {.70f, .072f, .024f}, plaster);
                Box({0, .526f, z}, {.704f, .034f, .028f}, oak);
                Box({0, .653f, z}, {.032f, .238f, .026f}, oak);
                for (float x : {-.335f, .335f})
                {
                    Box({x, .304f, z}, {.038f, .43f, .045f}, oak);
                }
            }

            // Rotate the reusable box geometry onto either roof slope.
            const auto roofBoard = [&](float side, float x, float z, float lift, Vec3 size, Color color)
            {
                const std::size_t firstVertex = vertices.size();
                Box({}, size, color);
                const float sine = side * -.6735f;
                constexpr float cosine = .7392f;
                const auto rotate = [sine, cosine](Vec3 value)
                {
                    return Vec3{cosine * value.x - sine * value.y, sine * value.x + cosine * value.y, value.z};
                };
                const Vec3 center{side * x, .95f - x * (.41f / .45f) + lift, z};
                for (std::size_t vertex = firstVertex; vertex < vertices.size(); ++vertex)
                {
                    auto& row = vertices[vertex];
                    row.position = center + rotate(row.position);
                    row.normal = rotate(row.normal);
                }
            };
            for (float side : {-1.f, 1.f})
            {
                roofBoard(side, .225f, 0, -.012f, {.612f, .036f, .76f}, oak);
                for (float z : {-.378f, .378f})
                {
                    roofBoard(side, .225f, z, .001f, {.627f, .047f, .020f}, trim);
                }
                for (int row = 0; row < 6; ++row)
                {
                    const float offset = row % 2 ? .0475f : 0.f;
                    for (int col = 0; col < 9; ++col)
                    {
                        const float left = std::max(-.369f, -.370f + col * .093f - offset);
                        const float right = std::min(.369f, -.283f + col * .093f - offset);
                        if (right - left > .01f)
                        {
                            roofBoard(side, .0375f + row * .075f, (left + right) * .5f, .013f,
                                      {.099f, .026f, right - left}, tile[(row * 3 + col * 5 + (side > 0)) % 4]);
                        }
                    }
                }
            }
            for (int cap = 0; cap < 8; ++cap)
            {
                Box({0, .961f, (cap - 3.5f) * .095f}, {.081f, .035f, .096f}, tile[cap % 4]);
            }

            Box({0, .171f, .326f}, {.202f, .343f, .035f}, oak);
            for (int plank = -2; plank <= 2; ++plank)
            {
                Box({plank * .033f, .152f, .348f}, {.031f, .296f, .015f}, plank % 2 ? trim : oak);
            }
            for (float x : {-.102f, .102f})
            {
                Box({x, .168f, .348f}, {.028f, .336f, .035f}, trim);
            }
            Box({0, .327f, .348f}, {.236f, .035f, .040f}, trim);
            Box({0, .022f, .351f}, {.244f, .044f, .094f}, stone[1]);
            Box({.052f, .158f, .364f}, {.024f, .024f, .018f}, {.80f, .60f, .26f});

            for (float x : {-.234f, .234f})
            {
                Box({x, .323f, .324f}, {.141f, .159f, .028f}, oak);
                Box({x, .323f, .340f}, {.108f, .126f, .010f}, {.93f, .71f, .35f});
                Box({x, .323f, .350f}, {.013f, .130f, .012f}, trim);
                Box({x, .323f, .350f}, {.114f, .013f, .012f}, trim);
                Box({x, .240f, .343f}, {.161f, .023f, .055f}, trim);
            }
            for (float side : {-1.f, 1.f})
            {
                Box({side * .358f, .339f, 0}, {.026f, .179f, .205f}, oak);
                Box({side * .374f, .339f, 0}, {.010f, .138f, .164f}, {.89f, .63f, .30f});
                Box({side * .383f, .339f, 0}, {.012f, .142f, .015f}, trim);
                Box({side * .383f, .339f, 0}, {.012f, .015f, .170f}, trim);
                Box({side * .374f, .243f, 0}, {.058f, .022f, .225f}, trim);
            }

            Box({.225f, .838f, -.138f}, {.111f, .345f, .128f}, mortar);
            for (int course = 0; course < 6; ++course)
            {
                const float y = .705f + course * .052f;
                Box({.225f, y, -.138f}, {.117f, .044f, .134f}, stone[(course * 2) % 3]);
            }
            Box({.225f, 1.011f, -.138f}, {.145f, .028f, .163f}, stone[0]);
            Box({.225f, 1.026f, -.138f}, {.075f, .006f, .088f}, {.21f, .19f, .17f});
            break;
        }
        case EnvironmentModel::AutumnLeafLitter:
        {
            const Color leaves[] = {{.70f, .39f, .13f}, {.76f, .49f, .18f}, {.61f, .27f, .11f},
                                    {.53f, .32f, .14f}, {.79f, .53f, .24f}};
            for (int index = 0; index < 36; ++index)
            {
                const float angle = 2.399963f * index;
                const float radius = .18f + 1.84f * std::pow(index / 35.f, 1.2f);
                const Vec3 center{std::cos(angle) * radius, .018f + .008f * (index % 3),
                                  std::sin(angle) * radius * .80f};
                const float tilt = angle * 1.79f;
                const Vec3 axis{std::cos(tilt), 0.f, std::sin(tilt)};
                const Vec3 side{axis.z, 0.f, -axis.x};
                const float size = .066f + .010f * (index % 5);
                const Vec3 tip = center + axis * size;
                const Vec3 stem = center - axis * size * .74f;
                const Vec3 ridge = center + Vec3{0.f, .023f, 0.f};
                const Vec3 left = center - side * (size * .55f);
                const Vec3 right = center + side * (size * .60f);
                const Color top = leaves[index % 5];
                const Color underside{top.r * .88f, top.g * .86f, top.b * .82f};
                Triangle(tip, ridge, left, top);
                Triangle(left, ridge, stem, top);
                Triangle(tip, right, ridge, underside);
                Triangle(right, stem, ridge, underside);
            }
            break;
        }
        case EnvironmentModel::Tree:
        case EnvironmentModel::BananaTree:
        case EnvironmentModel::PalmTree:
        {
            Box({0, .34f, 0}, {.09f, .68f, .1f}, wood);
            const size_t crownStart = vertices.size();
            Crown({0, .73f, 0}, {.32f, .29f, .30f}, leaf);
            Crown({-.18f, .61f, .04f}, {.23f, .22f, .23f}, {.38f, .45f, .12f});
            Crown({.19f, .64f, -.04f}, {.23f, .24f, .23f}, {.5f, .56f, .19f});
            for (size_t index = crownStart; index < vertices.size(); ++index)
            {
                vertices[index].material = -5.f;
            }
            break;
        }
        case EnvironmentModel::BareBroadleaf:
        {
            // Derive the shared winter mesh once from the existing trunk and branch faces.
            const auto tree = size_t(EnvironmentModel::Tree);
            const size_t end = first[tree] + count[tree];
            for (size_t index = first[tree]; index < end; index += 3)
            {
                const float material = vertices[index].material;
                if (material == 1.f || material == -5.f)
                {
                    continue;
                }
                for (size_t corner = 0; corner < 3; ++corner)
                {
                    const Vertex vertex = vertices[index + corner];
                    vertices.push_back(vertex);
                }
            }
            break;
        }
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
                const Vec3 bankA = edge(i, .96f, .018f);
                const Vec3 bankB = edge(i + 1, .96f, .018f);
                const Vec3 outerA = edge(i, 1.13f, .026f);
                const Vec3 outerB = edge(i + 1, 1.13f, .026f);
                const size_t begin = vertices.size();
                Triangle({0, .004f, 0}, waterB, waterA, {.23f, .48f, .51f});
                const size_t bankBegin = vertices.size();
                Triangle(waterA, waterB, bankA, {.36f, .32f, .225f});
                Triangle(waterB, bankB, bankA, {.36f, .32f, .225f});
                Triangle(bankA, bankB, outerA, {.51f, .46f, .31f});
                Triangle(bankB, outerB, outerA, {.51f, .46f, .31f});
                for (size_t vertex = begin; vertex < vertices.size(); ++vertex)
                {
                    auto& row = vertices[vertex];
                    row.material = -13.f;
                    row.uv[0] = row.position.y >= .026f ? 0.f : 1.f;
                    row.uv[1] = vertex == begin ? 1.f : vertex < bankBegin ? 0.f : -1.f;
                }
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
            std::vector<LakeSurface> surface;
            const auto mesh = LakeGeometry::Build(cells, 341u + unsigned(shape), &surface);
            for (size_t index = 0; index < mesh.size(); ++index)
            {
                const auto& vertex = mesh[index];
                vertices.push_back({vertex.position + Vec3{0, .08f, 0}, vertex.normal, vertex.color, 0});
                vertices.back().material = -13.f;
                vertices.back().uv[0] = surface[index].opacity;
                vertices.back().uv[1] = surface[index].waterDepth;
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

        const auto kind = EnvironmentModel(model);
        const int end = first[model] + count[model];
        ApplyDecorFinishes(kind, first[model], end);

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
    nightObserverLocation = glGetUniformLocation(program, "nightObserver");
    windLocation = glGetUniformLocation(program, "windSeconds");
    viewDirectionLocation = glGetUniformLocation(program, "viewDirection");
    materialsReadyLocation = glGetUniformLocation(program, "materialsReady");
    seasonalLeavesLocation = glGetUniformLocation(program, "seasonalLeaves");
    surfaceSnowLocation = glGetUniformLocation(program, "surfaceSnow");
    lakeWeatherLocation = glGetUniformLocation(program, "lakeWeather");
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
    glVertexAttribPointer(14, 3, GL_FLOAT, GL_FALSE, sizeof(Instance), reinterpret_cast<void*>(offsetof(Instance, gait)));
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
    std::vector<LakeSurface> surface;
    const auto vertices = LakeGeometry::Build(cells, seed, &surface);
    std::vector<LakeRenderVertex> data;
    data.reserve(vertices.size());
    for (size_t i = 0; i < vertices.size(); ++i)
    {
        data.push_back({vertices[i], surface[i]});
    }
    if (!lakeVao)
        glGenVertexArrays(1, &lakeVao);
    if (!lakeBuffer)
        glGenBuffers(1, &lakeBuffer);
    glBindVertexArray(lakeVao);
    glBindBuffer(GL_ARRAY_BUFFER, lakeBuffer);
    DrawCallCounter::BufferData(GL_ARRAY_BUFFER,
                                data.size() * sizeof(LakeRenderVertex),
                                data.data(),
                                GL_STATIC_DRAW);
    for (int i = 0; i < 3; ++i)
    {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i,
                              3,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(LakeRenderVertex),
                              reinterpret_cast<void*>(i * sizeof(Vec3)));
    }
    glDisableVertexAttribArray(8);
    glEnableVertexAttribArray(9);
    glVertexAttribPointer(9, 2, GL_FLOAT, GL_FALSE, sizeof(LakeRenderVertex),
                          reinterpret_cast<void*>(offsetof(LakeRenderVertex, surface)));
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

void Environment3D::BeginFrame(const float* matrix, Season season)
{
    Clear();
    treeSeason = season;
    if (matrix)
    {
        std::copy(matrix, matrix + viewProjection.size(), viewProjection.begin());
        viewReady = true;
    }
}

void Environment3D::Queue(EnvironmentModel kind,
                          const SceneMatrix& actor,
                          Vec3 position,
                          float scale,
                          Color tint,
                          bool preview, float walkPhase, float walkHip, float motionWeight)
{
    if (kind == EnvironmentModel::Tree && treeSeason == Season::Winter)
    {
        kind = EnvironmentModel::BareBroadleaf;
    }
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
    instance.gait[2] = motionWeight;
    instance.tint[0] = tint.r;
    instance.tint[1] = tint.g;
    instance.tint[2] = tint.b;
    instance.tint[3] = preview ? .6f : 1;
    batches[size_t(kind) + (preview ? ModelCount : 0)].push_back(instance);
    ++queued;
}

void Environment3D::QueueShelfItem(EnvironmentModel kind, const SceneMatrix& matrix, float height, bool preview)
{
    if (!HasModel(kind))
    {
        kind = EnvironmentModel::HeldParcel;
    }
    if (!HasModel(kind))
    {
        return;
    }
    const auto& bounds = modelBounds[size_t(kind)];
    const float dimension = std::max({bounds.half.x, bounds.half.y, bounds.half.z}) * 2.f;
    const float scale = .36f / std::max(.01f, dimension);
    const Vec3 offset = Vec3{0, height, .055f} -
                        Vec3{bounds.center.x, bounds.center.y - bounds.half.y, bounds.center.z} * scale;
    Queue(kind, matrix, matrix.Point(offset), scale, {1, 1, 1}, preview);
}

void Environment3D::Render(const float* matrix, Vec3 light, float daylight, float seconds, Vec3 nightObserver,
                           float snowCover, LakeWeather lakeWeather)
{
    glUseProgram(program);
    glUniform1i(fireCountLocation, fireCount);
    glUniform4fv(fireLightsLocation, fireCount, fireLights[0].data());
    glBindVertexArray(vao);
    glUniformMatrix4fv(matrixLocation, 1, GL_FALSE, matrix);
    glUniform3f(lightLocation, light.x, light.y, light.z);
    glUniform1f(daylightLocation, daylight);
    glUniform3f(nightObserverLocation, nightObserver.x, nightObserver.y, nightObserver.z);
    glUniform1f(windLocation, std::isfinite(seconds) ? std::fmod(std::max(0.f, seconds), 4096.f) : 0.f);
    glBindBufferBase(GL_UNIFORM_BUFFER, 3, boneBuffer);
    glUniform1i(skinLocation, 0);
    glUniform1i(seasonalLeavesLocation, 0);
    glUniform2f(surfaceSnowLocation, 0.f, 0.f);
    glUniform3f(lakeWeatherLocation, lakeWeather.drawdown, lakeWeather.frozen ? 1.f : 0.f,
                lakeWeather.raining ? 1.f : 0.f);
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
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_TRUE);
        glBindVertexArray(lakeVao);
        glVertexAttrib1f(8, 0);
        glVertexAttrib4f(10, 1, 0, 0, 1);
        glVertexAttrib1f(11, -13);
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
        const auto model = static_cast<EnvironmentModel>(i % ModelCount);
        const bool lake = model >= EnvironmentModel::StreamLake && model <= EnvironmentModel::StreamLakeLarge;
        if (preview || lake)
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
        const bool summerTree = treeSeason == Season::Summer &&
                                (model == EnvironmentModel::Tree || model == EnvironmentModel::BananaTree ||
                                 model == EnvironmentModel::PalmTree);
        const bool autumnTree = treeSeason == Season::Autumn && model == EnvironmentModel::Tree;
        const int seasonalLeaves = summerTree ? 2 : autumnTree ? 1 : 0;
        const bool fence = model == EnvironmentModel::DecorWoodFence || model == EnvironmentModel::DecorStoneFence ||
                           model == EnvironmentModel::DecorWovenFence || model == EnvironmentModel::DecorWoodenGate ||
                           model == EnvironmentModel::DecorWoodenGateOpen;
        const bool snowy = snowCover > 0.f && !preview && (model == EnvironmentModel::House || fence);
        if (snowy)
        {
            const float snowLine = fence ? modelBounds[i % ModelCount].center.y : .52f;
            glUniform2f(surfaceSnowLocation, snowCover, snowLine);
        }
        if (seasonalLeaves)
        {
            glUniform1i(seasonalLeavesLocation, seasonalLeaves);
        }
        DrawCallCounter::DrawArraysInstanced(GL_TRIANGLES,
                                             first[i % ModelCount],
                                             count[i % ModelCount],
                                             GLsizei(batches[i].size()));
        if (seasonalLeaves)
        {
            glUniform1i(seasonalLeavesLocation, 0);
        }
        if (snowy)
        {
            glUniform2f(surfaceSnowLocation, 0.f, 0.f);
        }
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
