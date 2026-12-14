#include "stdafx.h"
#include "LegacyDenLayout.h"
#include "SaveSystem.h"
#include "FirstLevel.h"
#include "Profiler.h"
#include <Windows.h>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <locale>
#include <limits>
#include <stdexcept>
#include <algorithm>

namespace tutorial
{
namespace
{
constexpr size_t MaximumBytes = 16 * 1024 * 1024;
constexpr int MaximumRecords = 10000;
constexpr unsigned RandomLakesVersion = 18;
constexpr unsigned NaturalTerrainVersion = 19;
constexpr unsigned SharedBiomeVersion = 20;
constexpr unsigned StreamLakesVersion = 21;
constexpr unsigned VariedLakesVersion = 22;
constexpr unsigned BiomeResourcesVersion = 23;
constexpr unsigned ExclusiveBiomeResourcesVersion = 24;
constexpr unsigned LakeSeaweedVersion = 25;
constexpr unsigned BiomeSceneryVersion = 26;
constexpr unsigned ScatteredResourcesVersion = 27;
constexpr unsigned WiderResourceScatterVersion = 28;
constexpr unsigned DesertOasesVersion = 29;
constexpr unsigned LakeSnailsVersion = 30;
constexpr unsigned CampsiteOnlyVersion = 31;
constexpr unsigned BaseCampVersion = 32;
constexpr unsigned BaseTutorialVersion = 33;
constexpr unsigned BaseDecorVersion = 34;
constexpr unsigned PlanterVersion = 35;
constexpr unsigned RotatedDecorVersion = 36;
constexpr unsigned GateVersion = 37;
constexpr unsigned ShelfDisplayVersion = 38;
constexpr unsigned TutorialSkipVersion = 39;
constexpr unsigned CarrotVersion = 40;
constexpr unsigned LowCabinetVersion = 41;
constexpr unsigned DiningTableVersion = 42;
constexpr unsigned WoodenChairVersion = 43;
constexpr unsigned SofaVersion = 44;
constexpr unsigned SingleBaseTreeVersion = 45;
constexpr unsigned RockingChairVersion = 46;
constexpr unsigned TeaTableVersion = 47;
constexpr unsigned ResidentLifeVersion = 48;
constexpr unsigned WorldSpawnVersion = 49;
constexpr unsigned WorldGrowthVersion = 50;
constexpr unsigned OpenProgressionVersion = 51;
constexpr unsigned SettlementVersion = 52;
constexpr unsigned SeasonalBossVersion = 53;
constexpr unsigned SettlementLayoutVersion = 55;
constexpr unsigned CompactSettlementVersion = 56;
constexpr unsigned SettlementArrivalsVersion = 57;
constexpr unsigned VillageProgressionVersion = 58;
constexpr unsigned SettlementSuppliesVersion = 59;
constexpr unsigned SettlementEquipmentVersion = 60;
constexpr unsigned StreamVillageEconomyVersion = 61;
constexpr unsigned SeparateHerbalistVersion = 62;
constexpr unsigned VillageLooseSupplyVersion = 63;
constexpr unsigned SpacedVillageVersion = 64;
constexpr unsigned VillageToolOrderVersion = 65;
constexpr unsigned VillageRecruitmentVersion = 66;
constexpr unsigned SceneryHarvestVersion = 67;
constexpr unsigned ResidentProfessionStatsVersion = 68;
constexpr unsigned VillageGardenDutyVersion = 69;
constexpr unsigned VacancyRecruitmentVersion = 70;
constexpr unsigned VillageSurvivalVersion = 71;
constexpr unsigned SaveVersion = VillageSurvivalVersion;
constexpr unsigned CampsiteVersion = 17;

void Require(bool condition)
{
    if (!condition)
    {
        throw std::runtime_error("invalid_save_data");
    }
}

class Reader
{
public:
    explicit Reader(std::istream& input) : input(input)
    {
    }

    template <typename T> void Number(T& value, double low, double high)
    {
        Require(bool(input >> value));
        Require(std::isfinite(double(value)) && double(value) >= low && double(value) <= high);
    }

    void Flag(bool& value)
    {
        int integer = 0;
        Number(integer, 0, 1);
        value = integer != 0;
    }

    std::string Text()
    {
        std::string value;
        Require(bool(input >> std::quoted(value)) && value.size() <= 160);
        return value;
    }

    void Tag(const char* expected)
    {
        Require(Text() == expected);
    }

    void Position(Vec3& p)
    {
        Number(p.x, -1000000, 1000000);
        Number(p.y, -10, 10);
        Number(p.z, -1000000, 1000000);
    }

private:
    std::istream& input;
};

void Position(std::ostream& out, Vec3 p)
{
    out << p.x << ' ' << p.y << ' ' << p.z << ' ';
}

const char* ItemId(ResourceItem item)
{
    static const char* ids[] = {
        "banana",      "coconut",       "seaweed",       "snail",          "stone",
        "wood",        "pickaxe",       "axe",           "winter_coat",    "umbrella",
        "ice_bag",     "climate_herb",  "trail_ration",  "fruit_meal",     "herbal_poultice",
        "storage_kit", "cooking_kit",   "warm_meal",     "picnic_wrap",    "coconut_treat",
        "garden_kit",  "torch",         "campfire_kit",  "roasted_banana", "roasted_coconut",
        "winter_fur",  "plant_fiber",   "twig",          "clay",           "mushroom",
        "tree_resin",  "rope",          "fiber_bag",     "clay_pot",       "drying_rack",
        "rain_cover",  "mushroom_soup", "banana_skewer", "field_notebook",
        "honey_drop", "venom_sac", "pillbug_shell", "honey_skewer", "venom_spear", "shell_vest", "owl_cloak", "night_lantern", "night_flower",
        "wood_tile", "marble_tile", "stone_tile", "wood_fence", "stone_fence", "woven_fence", "bed", "tent",
        "sleeping_bag", "bucket", "water_bucket", "night_flower_tea", "honey_night_flower_tea", "resin_torch", "mosaic_tile", "flower_pot", "shell_inlay_tile", "teal_glazed_tile", "wooden_shelf", "wooden_gate", "carrot", "low_cabinet", "wood_dining_table", "marble_dining_table", "pearl_dining_table", "wooden_chair", "single_sofa", "double_sofa", "rocking_chair", "tea_table", "banana_boomerang", "staff", "coconut_bomb", "queen_wax", "antidote", "wax_torch", "empty"};
    static_assert(sizeof(ids) / sizeof(*ids) == size_t(ResourceItem::Count) + 1, "Save item IDs missing");
    Require(item >= ResourceItem::Banana && item <= ResourceItem::Count);
    return ids[static_cast<size_t>(item)];
}

ResourceItem ReadItem(Reader& reader)
{
    const auto id = reader.Text();
    for (int i = 0; i <= int(ResourceItem::Count); ++i)
    {
        if (id == ItemId(static_cast<ResourceItem>(i)))
        {
            return static_cast<ResourceItem>(i);
        }
    }
    throw std::runtime_error("unknown_item_id");
}

std::uint64_t Checksum(const std::string& value)
{
    // Corruption detection only; not a security/authentication mechanism.
    std::uint64_t hash = 14695981039346656037ull;
    for (unsigned char byte : value)
    {
        hash = (hash ^ byte) * 1099511628211ull;
    }
    return hash;
}

ChunkCoordinate ReadStreamId(const std::string& id, std::uint32_t seed, const char* kind)
{
    std::string normalized = id;
    std::replace(normalized.begin(), normalized.end(), '/', ' ');
    std::istringstream input(normalized);
    std::string prefix, recordKind;
    std::uint32_t savedSeed = 0;
    ChunkCoordinate coordinate;
    int local = -1;
    Require(bool(input >> prefix >> savedSeed >> coordinate.x >> coordinate.z >> recordKind >> local));
    Require(prefix == "stream" && savedSeed == seed && recordKind == kind);
    Require(std::abs(double(coordinate.x)) <= 30000 && std::abs(double(coordinate.z)) <= 30000);
    Require(local >= 0 && (local < 64 || (local == 64 && recordKind == "resource")));
    const std::string canonical = "stream/" + std::to_string(seed) + "/" + std::to_string(coordinate.x) +
                                  "/" + std::to_string(coordinate.z) + "/" + kind + "/" +
                                  std::to_string(local);
    Require(canonical == id);
    return coordinate;
}

bool ReadBytes(const std::wstring& path, std::string& bytes)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file)
    {
        return false;
    }
    const auto length = file.tellg();
    if (length <= 0 || length > std::streamoff(MaximumBytes))
    {
        return false;
    }
    bytes.resize(static_cast<size_t>(length));
    file.seekg(0);
    file.read(&bytes[0], static_cast<std::streamsize>(bytes.size()));
    return bool(file);
}
} // namespace

bool SaveSystem::Encode(const World& world, std::string& bytes, std::string& error)
{
    bytes.clear();
    error.clear();
    if (!world.firstLevel || world.firstLevel->deathTimer > 0 || world.firstLevel->stats.health <= 0)
    {
        error = "살아 있는 첫 레벨에서만 저장할 수 있습니다.";
        return false;
    }
    try
    {
        const auto& level = *world.firstLevel;
        const auto& stats = level.stats;
        const auto& inventory = level.inventory;
        const auto& clock = TimeWeatherManager::Instance();
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out << std::setprecision(std::numeric_limits<double>::max_digits10);
        out << "world " << level.seed << ' ';
        if (level.SettlementsEnabled())
        {
            out << level.SettlementLayoutHouseCount() << ' ' << level.UsesCompactSettlementLayout() << ' '
                << level.UsesSpacedSettlementLayout() << ' ';
        }
        Position(out, world.player);
        out << world.yaw << ' ' << world.zoom << ' ' << world.time << ' ' << world.elapsed << ' '
            << world.friendships << '\n';
        if (level.baseExpansion > 0)
        {
            out << "base_expansion " << level.baseExpansion << '\n';
        }
        out << "calendar " << clock.Settings().secondsPerDay << ' ' << clock.Settings().daysPerSeason << ' '
            << clock.CalendarSeconds() << '\n';
        out << "stats " << stats.level << ' ' << stats.experience << ' ' << stats.totalExperience << ' '
            << stats.health << ' ' << stats.gold << ' ' << stats.potions << ' ' << stats.charms << ' '
            << stats.kills << ' ' << stats.animalTraits << ' ' << stats.temperature << ' '
            << stats.thermalTickProgress << ' ' << stats.survival.fullness << ' '
            << stats.survival.healthTickProgress << '\n';
        out << "survival_tick_clock\n";
        out << "inventory " << inventory.selected << ' ' << inventory.worn << ' '
            << inventory.protectionSeconds << ' ' << inventory.climateProtectionSeconds << '\n';
        out << "torch_clock " << inventory.torchSeconds << '\n';
        for (int i = 0; i < Inventory::Capacity; ++i)
        {
            const auto& slot = inventory.items[i];
            out << "slot " << i << ' ' << ItemId(slot.item) << ' ' << slot.count << ' ' << slot.durability
                << ' ' << slot.freshUntil << ' ' << slot.freshSpan << '\n';
        }
        const auto& intro = level.intro;
        out << "tutorial " << intro.survivalMode << ' ' << intro.stage << ' ' << intro.speaking << ' '
            << intro.bananas << ' ' << intro.seaweed << ' ' << intro.wood << ' ' << intro.stone << ' '
            << intro.pickaxe << ' ' << intro.axe << ' ' << intro.coat << ' ' << intro.talked << ' '
            << intro.gifted << ' ' << intro.humanContact << ' ' << intro.resident << ' ' << intro.talkRewarded
            << ' ' << intro.protectedSeconds << '\n';
        const auto& tutorial = level.baseTutorial;
        if (tutorial.stage != BaseTutorialStage::Disabled)
        {
            out << "base_tutorial " << int(tutorial.stage) << ' ' << tutorial.axe << ' ' << tutorial.pickaxe
                << ' ' << tutorial.wood << ' ' << tutorial.stone << ' ' << tutorial.roasted << ' '
                << tutorial.ate << ' ' << tutorial.exploredHarvest << ' ' << tutorial.fruitChoice << '\n';
        }
        out << "quests " << level.errandActive << ' ' << level.errandsCompleted << ' ' << level.guardActive
            << ' ' << level.guardCompleted << ' ' << level.welcomeActive << ' ' << level.welcomeResin << ' '
            << level.welcomeStone << ' ' << level.welcomeRepaired << ' ' << level.welcomeComplete << '\n';
        Position(out, level.welcomeResinPosition);
        Position(out, level.welcomeStonePosition);
        for (bool collected : level.herbsCollected)
        {
            out << collected << ' ';
        }
        out << '\n' << "residents " << level.residents.size() << '\n';
        Require(level.animals.size() == level.residents.size());
        for (size_t i = 0; i < level.animals.size(); ++i)
        {
            const auto& animal = level.animals[i];
            const int originalHouse = animal.recruitedHouse >= 0 ? animal.recruitmentOriginHouse : animal.house;
            out << "resident " << i << ' ' << int(animal.species) << ' ' << originalHouse
                << ' ' << animal.affection << ' ';
            Position(out, level.residents[i].position);
            out << '\n';
        }
        const auto writeHarvest = [&](const HarvestableObject& harvest)
        {
            out << ItemId(harvest.item) << ' ';
            Position(out, harvest.position);
            out << harvest.durability << ' ' << harvest.fruitCount << ' ' << harvest.fruitMask << '\n';
        };
        out << "resources " << level.resources.size() << '\n';
        for (size_t i = 0; i < level.resources.size(); ++i)
        {
            out << "village/" << level.seed << "/resource/" << i << ' ';
            writeHarvest(level.resources[i]);
        }
        out << "stream_resources " << level.infiniteWorld.changed.size() << '\n';
        for (const auto& entry : level.infiniteWorld.changed)
        {
            out << entry.first << ' ';
            writeHarvest(entry.second);
        }
        out << "humans " << level.infiniteWorld.changedHumans.size() << '\n';
        for (const auto& entry : level.infiniteWorld.changedHumans)
        {
            const auto& human = entry.second;
            out << entry.first << ' ' << int(human.role) << ' ' << human.health << ' ' << human.amity << ' '
                << human.rewarded << ' ' << human.fear << ' ' << human.socialCooldown;
            if (level.HasBaseCamp() && level.SettlementsEnabled())
            {
                out << ' ' << human.recruitedRank;
            }
            out << '\n';
        }
        out << "enemies " << level.enemies.size() << '\n';
        for (const auto& enemy : level.enemies)
        {
            out << enemy.level << ' ' << enemy.health << ' ' << enemy.maxHealth << ' ';
            Position(out, enemy.actor.home);
            Position(out, enemy.actor.position);
            out << enemy.actor.yaw << ' ' << enemy.actor.patrolRadius << ' ' << enemy.actor.speed << ' '
                << enemy.actor.waypoint << ' ' << enemy.attackCooldown << '\n';
        }
        out << "loot " << level.nextLootInstance << ' ' << level.loot.size() << '\n';
        for (const auto& bag : level.loot)
        {
            out << bag.instance << ' ';
            Position(out, bag.position);
            out << bag.gold << ' ' << bag.potions << ' ' << bag.charms << ' ' << bag.remainingTime << ' '
                << bag.deathDrop << ' ' << bag.harvestDrop;
            if (level.HasBaseCamp() && level.SettlementsEnabled())
            {
                out << ' ' << bag.residentPickup;
            }
            out << '\n';
            if (bag.deathDrop || bag.harvestDrop)
            {
                for (int i = 0; i < Inventory::Capacity; ++i)
                {
                    const auto& slot = bag.contents.At(i);
                    out << ItemId(slot.item) << ' ' << slot.count << ' ' << slot.durability << ' '
                        << slot.freshUntil << ' ' << slot.freshSpan << '\n';
                }
            }
        }
        out << "home " << level.home.nextId << ' ' << level.home.facilities.size() << '\n';
        for (const auto& facility : level.home.facilities)
        {
            out << facility.id << ' '
                << (facility.kind == FacilityKind::Storage      ? "storage"
                    : facility.kind == FacilityKind::Campfire   ? "campfire"
                    : facility.kind == FacilityKind::DryingRack ? "drying_rack"
                    : facility.kind == FacilityKind::Garden     ? "garden"
                    : facility.kind == FacilityKind::Decoration ? "decor"
                                                                : "cooking")
                << ' ';
            if (facility.kind == FacilityKind::Decoration)
            {
                out << ItemId(facility.decoration) << ' ';
                if (facility.decoration == ResourceItem::FlowerPot)
                {
                    out << ItemId(facility.flower) << ' ';
                }
            }
            Position(out, facility.position);
            if (IsRotatableDecor(facility.decoration))
            {
                out << facility.quarterTurns << ' ';
            }
            if (facility.decoration == ResourceItem::WoodenGate)
            {
                out << facility.gateOpen << ' ';
            }
            out << '\n';
            for (int slot = 0; slot < HomeFacility::StorageCapacity; ++slot)
            {
                const auto& item = facility.storage.At(slot);
                out << ItemId(item.item) << ' ' << item.count << ' ' << item.durability << ' '
                    << item.freshUntil << ' ' << item.freshSpan << '\n';
            }
            if (facility.kind == FacilityKind::Garden || facility.kind == FacilityKind::DryingRack)
            {
                out << ItemId(facility.crop) << ' ' << facility.readyAt << '\n';
            }
            if (facility.kind == FacilityKind::Campfire)
            {
                out << facility.fuelSeconds << ' ' << facility.clayPot << '\n';
            }
        }
        out << "cooking_errand " << CookingErrand::Id() << ' ' << int(level.cookingErrand.stage) << ' '
            << level.cookingErrand.issuer << '\n';
        out << "recipes " << CraftingSystem::Recipes().size() << '\n';
        for (const auto& recipe : CraftingSystem::Recipes())
        {
            out << recipe.id << '\n';
        }
        out << "grizzly " << LegacyDenLayout::Id(level.seed) << ' ' << 0 << '\n';
        out << "exploration " << level.discoveryMask << '\n';
        const int conversationDay = static_cast<int>(clock.State().dayOfYear);
        out << "daily_conversations " << level.animals.size();
        for (const auto& animal : level.animals)
        {
            out << ' ' << (animal.lastConversationDay == conversationDay ? 1 : 0);
        }
        out << '\n';
        out << "resident_rewards " << level.animals.size();
        for (const auto& animal : level.animals)
        {
            out << ' ' << animal.rewardStage;
        }
        out << "\ndeath_markers " << level.loot.size();
        for (const auto& bag : level.loot)
        {
            out << ' ' << (bag.showDeathMarker ? 1 : 0);
        }
        out << "\nfruit_regrowth " << level.resources.size();
        for (const auto& resource : level.resources)
        {
            out << ' ' << resource.fruitReadyAt;
        }
        out << ' ' << level.infiniteWorld.changed.size();
        for (const auto& entry : level.infiniteWorld.changed)
        {
            out << ' ' << entry.second.fruitReadyAt;
        }
        if (std::any_of(level.animals.begin(), level.animals.end(),
                        [](const AnimalNPC& animal) { return animal.visitingBase; }))
        {
            out << "\nbase_visitors " << level.animals.size();
            for (const auto& animal : level.animals)
            {
                out << ' ' << (animal.visitingBase ? 1 : 0);
            }
        }
        if (level.HasBaseCamp())
        {
            out << "\nresident_life " << level.animals.size();
            for (const auto& animal : level.animals)
            {
                out << ' ' << animal.lastWorkDay << ' ' << animal.lastEncounterDay << ' '
                    << (animal.playerHelped && animal.lastEncounterDay >= 0 ? 1 : 0) << ' ' << animal.recoveryUntil;
            }
        }
        out << "\nworld_spawn " << level.animals.size();
        for (const auto& animal : level.animals)
        {
            const bool indoors = animal.schedule == ResidentSchedule::Indoors;
            out << ' ' << animal.hasAppeared << ' ' << indoors << ' ' << (indoors ? animal.returnHouse : -1);
        }
        out << ' ' << level.infiniteWorld.changedHumans.size();
        for (const auto& entry : level.infiniteWorld.changedHumans)
        {
            out << ' ' << entry.second.respawnAt << ' ' << entry.second.spawnGeneration;
        }
        out << "\nworld_growth_v2 " << level.animals.size();
        for (const auto& animal : level.animals)
        {
            out << ' ' << animal.growth.experience << ' ' << animal.vitality << ' '
                << animal.lastForageDay << ' ' << animal.successorAt << ' ' << animal.succession;
            if (level.HasBaseCamp() && level.SettlementsEnabled())
            {
                out << ' ' << static_cast<int>(animal.carriedSupply) << ' ' << static_cast<int>(animal.cargo)
                    << ' ' << animal.lastMealDay << ' ' << animal.hasVillagePickaxe
                    << ' ' << animal.hasVillageWeapon << ' ' << animal.hasVillageArmor << ' ' << animal.hasVillageAxe
                    << ' ' << animal.recruitedHouse << ' ' << animal.recruitedRank;
            }
        }
        out << ' ' << level.infiniteWorld.changedHumans.size();
        for (const auto& entry : level.infiniteWorld.changedHumans)
        {
            out << ' ' << entry.second.growth.experience << ' ' << entry.second.lastForageDay;
        }
        if (level.SettlementsEnabled())
        {
            out << "\nsettlements " << level.settlements.size();
            for (const auto& village : level.settlements)
            {
                out << ' ' << village.anchor << ' ' << village.funds.savedGold << ' '
                    << village.funds.fundedProjects << ' ' << village.funds.experience;
                if (level.HasBaseCamp())
                {
                    out << ' ' << static_cast<int>(village.drying) << ' ' << village.dryingReadyAt
                        << ' ' << village.madeAxe << ' ' << village.madePickaxe;
                    for (const auto* supplies : {&village.stock, &village.display})
                    {
                        for (const int amount : *supplies)
                        {
                            out << ' ' << amount;
                        }
                    }
                }
            }
        }
        if (level.HasBaseCamp() && level.SettlementsEnabled())
        {
            const auto& villages = level.infiniteWorld.villageEconomies;
            out << "\nstream_villages " << villages.size();
            for (const auto& entry : villages)
            {
                const auto& coordinate = entry.first;
                const auto& economy = entry.second;
                out << '\n' << coordinate.x << ' ' << coordinate.z << ' ' << economy.funds.savedGold
                    << ' ' << economy.funds.fundedProjects << ' ' << economy.funds.experience
                    << ' ' << static_cast<int>(economy.drying) << ' ' << economy.dryingReadyAt
                    << ' ' << economy.madeAxe << ' ' << economy.madePickaxe;
                for (const auto* supplies : {&economy.stock, &economy.display})
                {
                    for (const int amount : *supplies)
                    {
                        out << ' ' << amount;
                    }
                }
                out << ' ' << economy.recruits.size();
                for (const auto& id : economy.recruits)
                {
                    out << ' ' << std::quoted(id);
                }
                for (const auto& worker : economy.workers)
                {
                    out << ' ' << static_cast<int>(worker.item) << ' ' << static_cast<int>(worker.cargo)
                        << ' ' << worker.lastMeal << ' ' << worker.lastWork
                        << ' ' << worker.pickaxe << ' ' << worker.weapon << ' ' << worker.armor << ' ' << worker.axe;
                }
            }
        }
        const auto& bosses = level.infiniteWorld.seasonalBosses;
        if (level.SettlementsEnabled() || level.playerVenom.remaining > 0.f ||
            std::any_of(bosses.begin(), bosses.end(), [](const auto& boss) { return boss.cycle >= 0. || boss.kills > 0; }))
        {
            out << "\nseasonal_bosses";
            for (const auto& boss : bosses)
            {
                out << ' ' << boss.cycle << ' ' << boss.day << ' ' << boss.health << ' '
                    << boss.firstWave << ' ' << boss.enragedWave;
            }
            out << ' ' << level.playerVenom.remaining << ' ' << level.playerVenom.untilTick;
            out << "\nboss_arrivals";
            for (const auto& boss : bosses)
                out << ' ' << boss.kills << ' ' << boss.nextAppearance;
        }
        if (level.baseTutorial.explorationStarted)
        {
            out << "\nfirst_exploration_started";
        }
        const bool streamConversationsCurrent = level.streamConversationDay == clock.State().dayOfYear;
        out << "\nstream_daily_conversations "
            << (streamConversationsCurrent ? level.rewardedStreamConversations.size() : 0);
        if (streamConversationsCurrent)
        {
            for (const auto& id : level.rewardedStreamConversations)
            {
                out << ' ' << std::quoted(id);
            }
        }
        if (level.SettlementsEnabled())
        {
            out << "\nvillage_garden_cooldown " << level.settlements.size();
            for (const auto& village : level.settlements)
            {
                out << ' ' << village.gardenReadyAt << ' ' << village.lowPopulationSince;
            }
            out << ' ' << level.infiniteWorld.villageEconomies.size();
            for (const auto& entry : level.infiniteWorld.villageEconomies)
            {
                out << ' ' << entry.second.gardenReadyAt << ' ' << entry.second.lowPopulationSince;
            }
        }
        out << "\nend\n";
        const std::string payload = out.str();
        Require(payload.size() < MaximumBytes - 128);
        std::ostringstream header;
        header.imbue(std::locale::classic());
        unsigned version = CampsiteVersion - 1;
        if (!level.UsesLegacyStart())
        {
            version = level.Terrain() == WorldTerrain::CampsiteOnly          ? CampsiteOnlyVersion
                      : level.Terrain() == WorldTerrain::LakeSnails           ? LakeSnailsVersion
                      : level.Terrain() == WorldTerrain::DesertOases          ? DesertOasesVersion
                      : level.Terrain() == WorldTerrain::WiderResourceScatter ? WiderResourceScatterVersion
                      : level.Terrain() == WorldTerrain::ScatteredResources   ? ScatteredResourcesVersion
                      : level.Terrain() == WorldTerrain::BiomeScenery         ? BiomeSceneryVersion
                      : level.Terrain() == WorldTerrain::LakeSeaweed          ? LakeSeaweedVersion
                      : level.Terrain() == WorldTerrain::ExclusiveBiomeResources
                          ? ExclusiveBiomeResourcesVersion
                      : level.Terrain() == WorldTerrain::BiomeResources ? BiomeResourcesVersion
                      : level.Terrain() == WorldTerrain::VariedLakes    ? VariedLakesVersion
                      : level.Terrain() == WorldTerrain::StreamLakes    ? StreamLakesVersion
                      : level.Terrain() == WorldTerrain::SharedBiome    ? SharedBiomeVersion
                      : level.Terrain() == WorldTerrain::Natural        ? NaturalTerrainVersion
                      : level.Terrain() == WorldTerrain::RingWithLakes  ? RandomLakesVersion
                                                                        : CampsiteVersion;
        }
        if (level.HasBaseCamp())
        {
            version = level.SettlementsEnabled() ? VillageSurvivalVersion : OpenProgressionVersion;
        }
        header << "ANIMAL_VILLAGE_SAVE " << version << ' ' << payload.size() << ' ' << Checksum(payload)
               << '\n';
        bytes = header.str() + payload;
        return true;
    }
    catch (...)
    {
        error = "저장 데이터를 만들 수 없습니다. 현재 상태는 유지됩니다.";
        bytes.clear();
        return false;
    }
}

std::unique_ptr<World> SaveSystem::Decode(const std::string& bytes,
                                          TimeWeatherSettings& settings,
                                          double& calendarSeconds,
                                          std::string& error)
{
    error.clear();
    try
    {
        Require(bytes.size() <= MaximumBytes);
        const size_t newline = bytes.find('\n');
        Require(newline != std::string::npos && newline < 128);
        std::istringstream header(bytes.substr(0, newline));
        header.imbue(std::locale::classic());
        std::string magic;
        unsigned version = 0;
        size_t length = 0;
        std::uint64_t checksum = 0;
        Require(bool(header >> magic >> version >> length >> checksum));
        header >> std::ws;
        Require(header.eof());
        Require(magic == "ANIMAL_VILLAGE_SAVE" && version >= 1 && version <= SaveVersion);
        const std::string payload = bytes.substr(newline + 1);
        Require(length == payload.size() && checksum == Checksum(payload));
        std::istringstream input(payload);
        input.imbue(std::locale::classic());
        Reader reader(input);
        reader.Tag("world");
        std::uint32_t seed = 0;
        reader.Number(seed, 1, 4294967295.0);
        int settlementHouses = FirstLevel::LegacySettlementHouseCount;
        bool compactSettlementLayout = false;
        bool spacedSettlementLayout = false;
        if (version >= SettlementLayoutVersion)
        {
            reader.Number(settlementHouses, FirstLevel::LegacySettlementHouseCount,
                          FirstLevel::SettlementHouseCount);
        }
        if (version >= CompactSettlementVersion)
        {
            reader.Flag(compactSettlementLayout);
        }
        if (version >= SpacedVillageVersion)
        {
            reader.Flag(spacedSettlementLayout);
        }
        auto next = std::make_unique<World>();
        const auto terrain = version >= CampsiteOnlyVersion          ? WorldTerrain::CampsiteOnly
                             : version >= LakeSnailsVersion           ? WorldTerrain::LakeSnails
                             : version >= DesertOasesVersion          ? WorldTerrain::DesertOases
                             : version >= WiderResourceScatterVersion ? WorldTerrain::WiderResourceScatter
                             : version >= ScatteredResourcesVersion   ? WorldTerrain::ScatteredResources
                             : version >= BiomeSceneryVersion         ? WorldTerrain::BiomeScenery
                             : version >= LakeSeaweedVersion          ? WorldTerrain::LakeSeaweed
                             : version >= ExclusiveBiomeResourcesVersion
                                 ? WorldTerrain::ExclusiveBiomeResources
                             : version >= BiomeResourcesVersion ? WorldTerrain::BiomeResources
                             : version >= VariedLakesVersion    ? WorldTerrain::VariedLakes
                             : version >= StreamLakesVersion    ? WorldTerrain::StreamLakes
                             : version >= SharedBiomeVersion    ? WorldTerrain::SharedBiome
                             : version >= NaturalTerrainVersion ? WorldTerrain::Natural
                             : version >= RandomLakesVersion    ? WorldTerrain::RingWithLakes
                                                                : WorldTerrain::Ring;
        next->StartFirstLevel(seed, version < CampsiteVersion, terrain);
        auto& level = *next->firstLevel;
        if (version >= BaseCampVersion)
        {
            level.EnableBaseCamp();
        }
        if (version >= SettlementVersion)
        {
            level.EnableSettlements(settlementHouses, compactSettlementLayout,
                                    version >= SettlementArrivalsVersion, version >= VillageProgressionVersion,
                                    spacedSettlementLayout, version >= SceneryHarvestVersion);
        }
        reader.Position(next->player);
        Require(next->player.y == 0);
        next->camera = next->player;
        reader.Number(next->yaw, -100, 100);
        reader.Number(next->zoom, 1, 1000);
        reader.Number(next->time, 0, 1e9);
        reader.Number(next->elapsed, 0, 1e9);
        reader.Number(next->friendships, 0, 1000000);
        auto calendarTag = reader.Text();
        if (calendarTag == "base_expansion")
        {
            Require(level.HasBaseCamp());
            reader.Number(level.baseExpansion, 1, FirstLevel::MaximumBaseExpansion);
            calendarTag = reader.Text();
        }
        Require(calendarTag == "calendar");
        TimeWeatherSettings savedSettings;
        double savedSeconds = 0;
        reader.Number(savedSettings.secondsPerDay, .01, 86400);
        reader.Number(savedSettings.daysPerSeason, 1, 365);
        reader.Number(savedSeconds, 0, savedSettings.secondsPerDay * savedSettings.daysPerSeason * 4);
        Require(savedSeconds < savedSettings.secondsPerDay * savedSettings.daysPerSeason * 4);
        const auto readFreshness = [&](ItemSlot& slot, double storageScale)
        {
            const double days = Inventory::ShelfLifeDays(slot.item);
            if (version >= 6)
            {
                const double maximumSpan = 518400 * (version >= 7 ? storageScale : 1);
                reader.Number(slot.freshUntil, 0, 1e9 + maximumSpan);
                reader.Number(slot.freshSpan, 0, maximumSpan);
                Require(days > 0 ? slot.freshSpan >= .01 && slot.freshUntil > 0 &&
                                       slot.freshUntil <= double(next->elapsed) + slot.freshSpan + .001
                                 : slot.freshSpan == 0 && slot.freshUntil == 0);
                if (version == 6 && days > 0 && storageScale > 1)
                {
                    slot.freshUntil =
                        next->elapsed + std::max(0.0, slot.freshUntil - next->elapsed) * storageScale;
                    slot.freshSpan *= storageScale;
                }
            }
            else if (days > 0)
            {
                slot.freshSpan = days * savedSettings.secondsPerDay * storageScale;
                slot.freshUntil = next->elapsed + slot.freshSpan;
            }
        };
        reader.Tag("stats");
        auto& stats = level.stats;
        reader.Number(stats.level, 1, StatComponent::LevelStorageLimit);
        reader.Number(stats.experience, 0, static_cast<double>(stats.RequiredExperience() - 1));
        reader.Number(stats.totalExperience, 0,
                      static_cast<double>((std::numeric_limits<std::int64_t>::max)() / 2));
        reader.Number(stats.health, 1, stats.MaxHealth());
        reader.Number(stats.gold, 0, 1000000000);
        reader.Number(stats.potions, 0, 1000000);
        reader.Number(stats.charms, 0, 1000000);
        reader.Number(stats.kills, 0, 1000000000);
        reader.Number(stats.animalTraits, 0, 15);
        reader.Number(stats.temperature, 0, 45);
        reader.Number(stats.thermalTickProgress, 0, 1);
        reader.Number(stats.survival.fullness, 0, 100);
        reader.Number(stats.survival.healthTickProgress, 0, 1);
        Require(stats.thermalTickProgress < 1 && stats.survival.healthTickProgress < 1);
        auto inventoryTag = reader.Text();
        if (inventoryTag == "survival_tick_clock")
        {
            inventoryTag = reader.Text();
        }
        else
        {
            // Legacy saves stored fractional thermal HP and progress through ten-second hunger ticks.
            stats.thermalTickProgress /= 5.0 * SurvivalComponent::DamageInterval;
            if (stats.survival.fullness <= SurvivalComponent::LowFullness)
            {
                stats.survival.healthTickProgress *= 10.0 / SurvivalComponent::DamageInterval;
            }
        }
        Require(inventoryTag == "inventory");
        auto& inventory = level.inventory;
        reader.Number(inventory.selected, -1, Inventory::Capacity - 1);
        reader.Number(inventory.worn, -1, Inventory::Capacity - 1);
        reader.Number(inventory.protectionSeconds, 0, 10);
        reader.Number(inventory.climateProtectionSeconds, 0, 60);
        if (version >= 9)
        {
            reader.Tag("torch_clock");
            reader.Number(inventory.torchSeconds, 0, .99999999);
        }
        for (int i = 0; i < Inventory::Capacity; ++i)
        {
            reader.Tag("slot");
            int index = 0;
            reader.Number(index, i, i);
            auto& slot = inventory.items[i];
            slot.item = ReadItem(reader);
            reader.Number(slot.count,
                          0,
                          Inventory::StackLimit(slot.item) * (Inventory::BulkMaterial(slot.item) ? 2 : 1));
            reader.Number(slot.durability, 0, Inventory::MaxDurability(slot.item));
            Require((slot.item == ResourceItem::Count) == (slot.count == 0));
            Require(slot.count > 0 || slot.durability == 0);
            Require(Inventory::MaxDurability(slot.item) == 0 || slot.durability > 0);
            readFreshness(slot, 1);
        }
        inventory.SetFreshnessContext(next->elapsed, savedSettings.secondsPerDay);
        Require(inventory.selected < 0 || inventory.items[inventory.selected].count > 0);
        if (inventory.worn >= 0)
        {
            const auto item = inventory.items[inventory.worn].item;
            Require(Inventory::EquipmentCategory(item) == 3 || item == ResourceItem::Umbrella);
        }
        reader.Tag("tutorial");
        auto& intro = level.intro;
        intro.survivalMode = false;
        if (version >= 8)
        {
            reader.Flag(intro.survivalMode);
        }
        reader.Number(intro.stage, 0, 8);
        reader.Flag(intro.speaking);
        reader.Number(intro.bananas, 0, 1000000);
        reader.Number(intro.seaweed, 0, 1000000);
        reader.Number(intro.wood, 0, 1000000);
        reader.Number(intro.stone, 0, 1000000);
        reader.Flag(intro.pickaxe);
        reader.Flag(intro.axe);
        reader.Flag(intro.coat);
        reader.Flag(intro.talked);
        reader.Flag(intro.gifted);
        reader.Flag(intro.humanContact);
        reader.Number(intro.resident, -1, int(level.residents.size()) - 1);
        reader.Flag(intro.talkRewarded);
        reader.Number(intro.protectedSeconds, 0, 1e9);
        Require(intro.Active() || !intro.speaking);
        auto questTag = reader.Text();
        Require(version != BaseTutorialVersion || questTag == "base_tutorial");
        if (version >= BaseTutorialVersion && questTag == "base_tutorial")
        {
            auto& tutorial = level.baseTutorial;
            int stage = 0;
            reader.Number(stage, int(BaseTutorialStage::Tools), int(BaseTutorialStage::Complete));
            tutorial.stage = static_cast<BaseTutorialStage>(stage);
            reader.Flag(tutorial.axe);
            reader.Flag(tutorial.pickaxe);
            reader.Flag(tutorial.wood);
            reader.Flag(tutorial.stone);
            reader.Flag(tutorial.roasted);
            reader.Flag(tutorial.ate);
            reader.Flag(tutorial.exploredHarvest);
            const bool choosingFruit = tutorial.stage == BaseTutorialStage::Tools;
            const bool skippedAllowed = version >= TutorialSkipVersion && tutorial.stage == BaseTutorialStage::Complete;
            reader.Number(tutorial.fruitChoice, choosingFruit || skippedAllowed ? 0 : 1, choosingFruit ? 0 : 2);
            questTag = reader.Text();
        }
        Require(questTag == "quests");
        reader.Flag(level.errandActive);
        reader.Number(level.errandsCompleted, 0, 1000000);
        reader.Flag(level.guardActive);
        reader.Flag(level.guardCompleted);
        reader.Flag(level.welcomeActive);
        reader.Flag(level.welcomeResin);
        reader.Flag(level.welcomeStone);
        reader.Flag(level.welcomeRepaired);
        reader.Flag(level.welcomeComplete);
        reader.Position(level.welcomeResinPosition);
        reader.Position(level.welcomeStonePosition);
        for (auto& collected : level.herbsCollected)
        {
            reader.Flag(collected);
        }
        reader.Tag("residents");
        int count = 0;
        reader.Number(count, double(level.residents.size()), double(level.residents.size()));
        for (int i = 0; i < count; ++i)
        {
            reader.Tag("resident");
            int index = 0, species = 0, house = -1;
            reader.Number(index, i, i);
            const auto currentSpecies = level.animals[i].species;
            const auto legacySpecies = currentSpecies == AnimalSpecies::Meerkat ? AnimalSpecies::Fox
                                                                               : currentSpecies;
            reader.Number(species, int(legacySpecies), int(currentSpecies));
            Require(species == int(currentSpecies) || species == int(legacySpecies));
            reader.Number(house, level.animals[i].house, level.animals[i].house);
            reader.Number(level.animals[i].affection, 0, 100);
            reader.Position(level.residents[i].position);
            Biome habitat{};
            if (!level.InBaseCamp(level.residents[i].position) && level.Terrain() == WorldTerrain::CampsiteOnly &&
                level.animals[i].PreferredBiome(habitat))
            {
                const int cell = level.CellIndex(level.residents[i].position);
                if (cell < 0 || level.groundBiomes[cell] != habitat || level.cells[cell] != 0 ||
                    species != int(currentSpecies))
                {
                    level.residents[i].position = level.residents[i].home;
                }
            }
        }
        const auto readHarvest = [&]()
        {
            const auto item = ReadItem(reader);
            Require((item >= ResourceItem::Banana && item <= ResourceItem::Wood) ||
                                        (item >= ResourceItem::PlantFiber && item <= ResourceItem::Resin) ||
                    item == ResourceItem::NightFlower || item == ResourceItem::Carrot);
            Vec3 position;
            reader.Position(position);
            HarvestableObject harvest(item, position);
            reader.Number(harvest.durability, 0, item == ResourceItem::Coconut ? 42 : 28);
            reader.Number(harvest.fruitCount, 1, 2);
            reader.Number(harvest.fruitMask, 0, (1u << harvest.fruitCount) - 1);
            if (harvest.KeepsTree())
            {
                const int remaining = int(harvest.fruitMask & 1u) + int((harvest.fruitMask >> 1) & 1u);
                Require(harvest.durability == remaining);
                if (harvest.fruitCount == 2)
                {
                    harvest.fruitCount = 1;
                    harvest.fruitMask = remaining > 0 ? 1u : 0u;
                    harvest.durability = remaining > 0 ? 1 : 0;
                }
            }
            else
            {
                Require(harvest.fruitCount == 1 && harvest.fruitMask == 1);
            }
            return harvest;
        };
        reader.Tag("resources");
        const int baseResources = level.HasBaseCamp() ? FirstLevel::BaseCampResourceCount : 0;
        const bool legacyBaseFruit = baseResources > 0 && version < SingleBaseTreeVersion;
        const int savedBaseResources = baseResources + (legacyBaseFruit ? 2 : 0);
        reader.Number(count, savedBaseResources, FirstLevel::CellCount + 14 + savedBaseResources);
        const auto generatedResources = level.resources;
        std::vector<HarvestableObject> retiredBaseFruit;
        level.resources.clear();
        for (int i = 0; i < count; ++i)
        {
            reader.Tag(("village/" + std::to_string(seed) + "/resource/" + std::to_string(i)).c_str());
            auto harvest = readHarvest();
            const int baseIndex = i - (count - savedBaseResources);
            if (baseIndex >= 0)
            {
                if (legacyBaseFruit && (baseIndex == 1 || baseIndex == 2))
                {
                    const bool banana = baseIndex == 1;
                    const Vec3 offset = banana ? Vec3{0.f, 0.f, 8.f} : Vec3{6.f, 0.f, 5.f};
                    Require(harvest.Item() == (banana ? ResourceItem::Banana : ResourceItem::Coconut) &&
                            Distance(harvest.position, FirstLevel::BaseCampCenter() + offset) == 0.f);
                    retiredBaseFruit.push_back(harvest);
                    continue;
                }
                const int currentIndex = legacyBaseFruit && baseIndex == 3 ? 1 : baseIndex;
                const auto& expected = generatedResources[generatedResources.size() - baseResources + currentIndex];
                Require(harvest.Item() == expected.Item() && Distance(harvest.position, expected.position) == 0.f);
            }
            else
            {
                Require(!InfiniteWorldManager::OutsideVillageMap(harvest.position));
            }
            harvest.RetireLegacyDropNode();
            level.resources.push_back(harvest);
        }
        if (version < 12)
        {
            for (const auto& resource : generatedResources)
            {
                if (resource.Item() >= ResourceItem::PlantFiber && resource.Item() <= ResourceItem::Resin)
                {
                    const bool occupied = std::any_of(level.resources.begin(),
                                                      level.resources.end(),
                                                      [&](const HarvestableObject& other)
                                                      {
                                                          return level.CellIndex(other.position) ==
                                                                 level.CellIndex(resource.position);
                                                      });
                    if (!occupied)
                    {
                        level.resources.push_back(resource);
                    }
                }
            }
        }
        reader.Tag("stream_resources");
        reader.Number(count, 0, MaximumRecords);
        for (int i = 0; i < count; ++i)
        {
            const auto id = reader.Text();
            const auto coordinate = ReadStreamId(id, seed, "resource");
            auto harvest = readHarvest();
            const auto chunk = level.infiniteWorld.Generate(coordinate, false);
            const auto expected = std::find_if(chunk.resources.begin(),
                                               chunk.resources.end(),
                                               [&](const StreamResource& r)
                                               {
                                                   return r.id == id;
                                               });
            Require(expected != chunk.resources.end());
            Require(expected->harvest.item == harvest.item &&
                    Distance(expected->harvest.position, harvest.position) < .001f &&
                    expected->harvest.position.y == harvest.position.y &&
                    expected->harvest.fruitCount == harvest.fruitCount);
            harvest.RetireLegacyDropNode();
            Require(level.infiniteWorld.changed.emplace(id, harvest).second);
        }
        level.infiniteWorld.SetTutorialGuidance(!intro.survivalMode && intro.Active());
        reader.Tag("humans");
        reader.Number(count, 0, MaximumRecords);
        for (int i = 0; i < count; ++i)
        {
            const auto id = reader.Text();
            const auto chunk = level.infiniteWorld.Generate(ReadStreamId(id, seed, "human"), false);
            const auto expected = std::find_if(chunk.humans.begin(),
                                               chunk.humans.end(),
                                               [&](const HumanNPC& h)
                                               {
                                                   return h.id == id;
                                               });
            Require(expected != chunk.humans.end());
            HumanNPC human = *expected;
            int role = 0;
            reader.Number(role, 0, 1);
            human.role = expected->role;
            reader.Number(human.health, 0, MaxMonsterHealth + (std::numeric_limits<int>::max)() / 2);
            reader.Number(human.amity, 0, 30);
            reader.Flag(human.rewarded);
            reader.Number(human.fear, 0, 8);
            reader.Number(human.socialCooldown, 0, 5);
            if (version >= VacancyRecruitmentVersion)
            {
                reader.Number(human.recruitedRank, -1, 9);
            }
            Require(level.infiniteWorld.changedHumans.emplace(id, human).second);
        }
        reader.Tag("enemies");
        reader.Number(count, 0, 128);
        level.enemies.resize(count);
        for (auto& enemy : level.enemies)
        {
            reader.Number(enemy.level, 1, StatComponent::LevelStorageLimit);
            reader.Number(enemy.health, 0, (std::numeric_limits<int>::max)() / 4);
            reader.Number(enemy.maxHealth, 1, (std::numeric_limits<int>::max)() / 4);
            Require(enemy.health <= enemy.maxHealth);
            reader.Position(enemy.actor.home);
            reader.Position(enemy.actor.position);
            reader.Number(enemy.actor.yaw, -100, 100);
            reader.Number(enemy.actor.patrolRadius, 0, 100);
            reader.Number(enemy.actor.speed, 0, 100);
            reader.Number(enemy.actor.waypoint, 0, 3);
            reader.Number(enemy.attackCooldown, 0, 100);
            enemy.nextWaypoint = enemy.actor.position;
        }
        reader.Tag("loot");
        reader.Number(level.nextLootInstance, 1, 1000000000);
        reader.Number(count, 0, MaximumRecords);
        level.loot.resize(count);
        std::map<std::uint64_t, bool> lootIds;
        for (auto& bag : level.loot)
        {
            reader.Number(bag.instance, 1, double(level.nextLootInstance - 1));
            Require(lootIds.emplace(bag.instance, true).second);
            reader.Position(bag.position);
            reader.Number(bag.gold, 0, version >= 8 ? 1000000000 : 1000000);
            reader.Number(bag.potions, 0, 1000000);
            reader.Number(bag.charms, 0, 1000000);
            reader.Number(bag.remainingTime, version >= 8 ? 0 : .00001, 120);
            if (version >= 8)
            {
                reader.Flag(bag.deathDrop);
            }
            if (version >= 13)
            {
                reader.Flag(bag.harvestDrop);
                Require(!bag.harvestDrop || !bag.deathDrop);
            }
            if (version >= VillageLooseSupplyVersion)
            {
                reader.Flag(bag.residentPickup);
                Require(!bag.residentPickup || bag.deathDrop || bag.harvestDrop);
            }
            Require((bag.deathDrop || bag.harvestDrop) ? bag.remainingTime == 0 : bag.remainingTime > 0);
            if (bag.deathDrop || bag.harvestDrop)
            {
                bag.contents.SetFreshnessContext(next->elapsed, savedSettings.secondsPerDay);
                for (int i = 0; i < Inventory::Capacity; ++i)
                {
                    auto& slot = bag.contents.items[i];
                    slot.item = ReadItem(reader);
                    reader.Number(slot.count,
                                  0,
                                  Inventory::StackLimit(slot.item) *
                                      (Inventory::BulkMaterial(slot.item) ? 2 : 1));
                    reader.Number(slot.durability, 0, Inventory::MaxDurability(slot.item));
                    Require((slot.item == ResourceItem::Count) == (slot.count == 0));
                    Require(slot.count > 0 || slot.durability == 0);
                    Require(Inventory::MaxDurability(slot.item) == 0 || slot.durability > 0);
                    readFreshness(slot, 1);
                }
                Require(!bag.Empty());
            }
        }
        if (version >= 2)
        {
            level.home = HomeBase{};
            reader.Tag("home");
            reader.Number(level.home.nextId, 1, 1000000000);
            reader.Number(count, 0, HomeBase::MaximumFacilities);
            std::map<std::uint64_t, bool> ids;
            for (int i = 0; i < count; ++i)
            {
                HomeFacility facility;
                reader.Number(facility.id, 1, double(level.home.nextId - 1));
                Require(ids.emplace(facility.id, true).second);
                const auto kind = reader.Text();
                Require(kind == "storage" || kind == "cooking" || (version >= 5 && kind == "garden") ||
                        (version >= 9 && kind == "campfire") || (version >= 12 && kind == "drying_rack") || (version >= BaseDecorVersion && kind == "decor"));
                facility.kind = kind == "storage"       ? FacilityKind::Storage
                                : kind == "campfire"    ? FacilityKind::Campfire
                                : kind == "drying_rack" ? FacilityKind::DryingRack
                                : kind == "garden"      ? FacilityKind::Garden
                                : kind == "decor"       ? FacilityKind::Decoration
                                                        : FacilityKind::Cooking;
                if (facility.kind == FacilityKind::Decoration)
                {
                    facility.decoration = ReadItem(reader);
                    Require(IsBaseDecor(facility.decoration));
                    Require(facility.decoration != ResourceItem::LowCabinet || version >= LowCabinetVersion);
                    Require(!IsDiningTable(facility.decoration) || version >= DiningTableVersion);
                    Require(facility.decoration != ResourceItem::WoodenChair || version >= WoodenChairVersion);
                    Require(!IsSofa(facility.decoration) || version >= SofaVersion);
                    Require(facility.decoration != ResourceItem::RockingChair || version >= RockingChairVersion);
                    Require(facility.decoration != ResourceItem::TeaTable || version >= TeaTableVersion);
                    if (facility.decoration == ResourceItem::FlowerPot)
                    {
                        Require(version >= PlanterVersion);
                        facility.flower = ReadItem(reader);
                        Require(facility.flower == ResourceItem::Count || IsPottedFlower(facility.flower));
                    }
                }
                reader.Position(facility.position);
                if (version >= RotatedDecorVersion && IsRotatableDecor(facility.decoration))
                {
                    reader.Number(facility.quarterTurns, 0, 3);
                }
                if (facility.decoration == ResourceItem::WoodenGate)
                {
                    Require(version >= GateVersion);
                    reader.Flag(facility.gateOpen);
                }
                Require(level.CanPlaceFacility(facility.position, next->player, true,
                                               facility.decoration, facility.quarterTurns));
                const double storageScale = facility.HasStorage() ? 2 : 1;
                facility.storage.SetFreshnessContext(next->elapsed, savedSettings.secondsPerDay, facility.HasStorage());
                for (int slot = 0; slot < HomeFacility::StorageCapacity; ++slot)
                {
                    auto& item = facility.storage.items[slot];
                    item.item = ReadItem(reader);
                    reader.Number(item.count,
                                  0,
                                  Inventory::StackLimit(item.item) *
                                      (Inventory::BulkMaterial(item.item) ? 2 : 1));
                    reader.Number(item.durability, 0, Inventory::MaxDurability(item.item));
                    Require((item.item == ResourceItem::Count) == (item.count == 0));
                    Require(item.count > 0 || item.durability == 0);
                    Require(Inventory::MaxDurability(item.item) == 0 || item.durability > 0);
                    const bool display = version >= ShelfDisplayVersion &&
                                         slot < facility.DisplayCapacity() && item.count == 1 &&
                                         !IsFacilityKit(item.item) && facility.AcceptsDisplayItem(item.item);
                    Require(facility.HasStorage() || item.count == 0 || display);
                    readFreshness(item, storageScale);
                }
                if (facility.kind == FacilityKind::Garden)
                {
                    const auto gardens = std::count_if(level.home.facilities.begin(),
                                                       level.home.facilities.end(),
                                                       [](const HomeFacility& other)
                                                       {
                                                           return other.kind == FacilityKind::Garden;
                                                       });
                    Require(gardens < 2);
                    facility.crop = ReadItem(reader);
                    Require(facility.crop == ResourceItem::Count || facility.crop == ResourceItem::Banana ||
                            facility.crop == ResourceItem::Coconut);
                    reader.Number(facility.readyAt, 0, 1e9 + 259200);
                    Require(facility.readyAt <= double(next->elapsed) + 259200);
                    Require(facility.crop != ResourceItem::Count || facility.readyAt == 0);
                    Require(facility.crop == ResourceItem::Count || facility.readyAt > 0);
                }
                if (facility.kind == FacilityKind::DryingRack)
                {
                    facility.crop = ReadItem(reader);
                    Require(facility.crop == ResourceItem::Count || facility.crop == ResourceItem::Banana ||
                            facility.crop == ResourceItem::Mushroom ||
                            facility.crop == ResourceItem::Seaweed);
                    reader.Number(facility.readyAt, 0, double(next->elapsed) + 86400);
                    Require((facility.crop == ResourceItem::Count) == (facility.readyAt == 0));
                }
                if (facility.kind == FacilityKind::Campfire)
                {
                    reader.Number(facility.fuelSeconds, 0, 240);
                    if (version >= 14)
                    {
                        reader.Flag(facility.clayPot);
                    }
                }
                level.home.facilities.push_back(facility);
            }
        }
        if (version >= 3)
        {
            reader.Tag("cooking_errand");
            reader.Tag(CookingErrand::Id());
            int stage = 0;
            reader.Number(stage, 0, 2);
            reader.Number(level.cookingErrand.issuer, -1, int(level.residents.size()) - 1);
            Require(stage == 0 ? level.cookingErrand.issuer == -1
                               : level.cookingErrand.issuer >= 0 &&
                                     level.cookingErrand.issuer == level.CookingResidentIndex());
            level.cookingErrand.stage = static_cast<CookingErrandStage>(stage);
        }
        reader.Tag("recipes");
        const int expectedRecipes = version == 1    ? 8
                                    : version == 2  ? 11
                                    : version == 3  ? 12
                                    : version == 4  ? 13
                                    : version <= 8  ? 14
                                    : version <= 11 ? 16
                                                    : int(CraftingSystem::Recipes().size());
        // Earlier saves store the complete 24-recipe catalogue. New recipes append to that prefix.
        reader.Number(count, version >= 12 ? 24 : expectedRecipes, expectedRecipes);
        Require(version < 12 || count == 24 || count == expectedRecipes);
        for (int i = 0; i < count; ++i)
        {
            reader.Tag(CraftingSystem::Recipes()[i].id);
        }
        if (version >= 11)
        {
            int ignoredDenProgress = 0;
            reader.Tag("grizzly");
            reader.Tag(LegacyDenLayout::Id(level.seed).c_str());
            reader.Number(ignoredDenProgress, 0, 3);
        }
        if (version >= 12)
        {
            reader.Tag("exploration");
            reader.Number(level.discoveryMask, 0, 31);
        }
        auto endTag = reader.Text();
        if (endTag == "daily_conversations")
        {
            reader.Number(count, double(level.animals.size()), double(level.animals.size()));
            const int conversationDay = static_cast<int>(savedSeconds / savedSettings.secondsPerDay);
            for (auto& animal : level.animals)
            {
                bool rewarded = false;
                reader.Flag(rewarded);
                animal.lastConversationDay = rewarded ? conversationDay : -1;
            }
            endTag = reader.Text();
        }
        if (endTag == "resident_rewards")
        {
            reader.Number(count, double(level.animals.size()), double(level.animals.size()));
            for (auto& animal : level.animals)
            {
                reader.Number(animal.rewardStage, 0, 3);
            }
            endTag = reader.Text();
        }
        if (endTag == "death_markers")
        {
            reader.Number(count, double(level.loot.size()), double(level.loot.size()));
            for (auto& bag : level.loot)
            {
                reader.Flag(bag.showDeathMarker);
                Require(!bag.showDeathMarker || bag.deathDrop);
            }
            endTag = reader.Text();
        }
        if (endTag == "fruit_regrowth")
        {
            const auto readRegrowth = [&](HarvestableObject& resource)
            {
                if (resource.Nocturnal())
                {
                    int night = 0;
                    reader.Number(night, -int(4 * savedSettings.daysPerSeason), 0);
                    Require(night == 0 || resource.Depleted());
                    resource.fruitReadyAt = night;
                }
                else
                {
                    reader.Number(resource.fruitReadyAt, 0, double(next->elapsed) + 7 * savedSettings.secondsPerDay + 1);
                    Require(resource.fruitReadyAt == 0 || resource.KeepsTree() ||
                            (resource.Item() == ResourceItem::PlantFiber && resource.Depleted()));
                }
            };
            const double savedResources = double(level.resources.size() + retiredBaseFruit.size());
            reader.Number(count, savedResources, savedResources);
            for (size_t i = 0; i < level.resources.size(); ++i)
            {
                if (i + 1 == level.resources.size())
                {
                    for (auto& retired : retiredBaseFruit)
                    {
                        readRegrowth(retired);
                    }
                }
                readRegrowth(level.resources[i]);
            }
            reader.Number(count, double(level.infiniteWorld.changed.size()), double(level.infiniteWorld.changed.size()));
            for (auto& entry : level.infiniteWorld.changed)
            {
                readRegrowth(entry.second);
            }
            endTag = reader.Text();
        }
        if (version < CarrotVersion)
        {
            for (const auto& resource : generatedResources)
            {
                if (resource.Item() == ResourceItem::Carrot &&
                    std::none_of(level.resources.begin(), level.resources.end(), [&](const HarvestableObject& other)
                    {
                        return level.CellIndex(other.position) == level.CellIndex(resource.position);
                    }))
                {
                    level.resources.insert(level.resources.end() - baseResources, resource);
                }
            }
        }
        if (endTag == "base_visitors")
        {
            Require(level.HasBaseCamp());
            reader.Number(count, double(level.animals.size()), double(level.animals.size()));
            for (auto& animal : level.animals)
            {
                reader.Flag(animal.visitingBase);
            }
            endTag = reader.Text();
        }
        if (version >= ResidentLifeVersion)
        {
            Require(endTag == "resident_life");
            reader.Number(count, double(level.animals.size()), double(level.animals.size()));
            const int lastDay = static_cast<int>(savedSettings.daysPerSeason * 4) - 1;
            for (auto& animal : level.animals)
            {
                reader.Number(animal.lastWorkDay, -1, lastDay);
                reader.Number(animal.lastEncounterDay, -1, lastDay);
                reader.Flag(animal.playerHelped);
                reader.Number(animal.recoveryUntil, 0., double(next->elapsed) + 17.);
                if (animal.recoveryUntil > next->elapsed)
                {
                    animal.encounter = ResidentEncounter::Recovering;
                    animal.vitality = 0;
                }
            }
            endTag = reader.Text();
        }
        if (endTag == "world_spawn")
        {
            reader.Number(count, double(level.animals.size()), double(level.animals.size()));
            for (auto& animal : level.animals)
            {
                bool indoors = false;
                reader.Flag(animal.hasAppeared);
                reader.Flag(indoors);
                reader.Number(animal.returnHouse, -1, static_cast<int>(level.houses.size()) - 1);
                Require(indoors || animal.returnHouse == -1);
                if (indoors)
                {
                    animal.schedule = ResidentSchedule::Indoors;
                }
            }
            reader.Number(count, double(level.infiniteWorld.changedHumans.size()),
                          double(level.infiniteWorld.changedHumans.size()));
            for (auto& entry : level.infiniteWorld.changedHumans)
            {
                auto& npc = entry.second;
                reader.Number(npc.respawnAt, -1., double(next->elapsed) + savedSettings.secondsPerDay);
                reader.Number(npc.spawnGeneration, 0, 1000000000);
                Require(npc.respawnAt < 0. || npc.health == 0);
            }
            endTag = reader.Text();
        }
        else
        {
            Require(version < WorldSpawnVersion);
            for (auto& animal : level.animals)
            {
                animal.hasAppeared = true;
            }
            for (auto& entry : level.infiniteWorld.changedHumans)
            {
                if (entry.second.health == 0)
                {
                    entry.second.respawnAt = double(next->elapsed) + savedSettings.secondsPerDay;
                }
            }
        }
        if (endTag == "world_growth" || endTag == "world_growth_v2")
        {
            constexpr auto maximumExperience = WorldDevelopment::ActorGrowth::ExperienceStorageLimit;
            const int lastDay = static_cast<int>(savedSettings.daysPerSeason * 4) - 1;
            reader.Number(count, double(level.animals.size()), double(level.animals.size()));
            for (auto& animal : level.animals)
            {
                reader.Number(animal.growth.experience, 0, static_cast<double>(maximumExperience));
                if (endTag == "world_growth") animal.growth.ConvertFlatExperience();
                reader.Number(animal.vitality, 0, WorldDevelopment::ScaleResidentStat(animal.MaxVitality(), 130));
                reader.Number(animal.lastForageDay, -1, lastDay);
                reader.Number(animal.successorAt, -1., double(next->elapsed) + 2. * savedSettings.secondsPerDay);
                reader.Number(animal.succession, 0, 1000000000);
                if (version >= SettlementSuppliesVersion)
                {
                    int item = 0;
                    int cargo = 0;
                    reader.Number(item, 0, static_cast<int>(ResourceItem::Count));
                    const auto maxCargo = version >= SettlementEquipmentVersion
                                              ? ResidentCargo::WorkshopWood : ResidentCargo::Prepared;
                    reader.Number(cargo, 0, static_cast<int>(maxCargo));
                    reader.Number(animal.lastMealDay, -1, lastDay);
                    animal.carriedSupply = static_cast<ResourceItem>(item);
                    animal.cargo = static_cast<ResidentCargo>(cargo);
                    if (version >= SettlementEquipmentVersion)
                    {
                        reader.Flag(animal.hasVillagePickaxe);
                        reader.Flag(animal.hasVillageWeapon);
                        reader.Flag(animal.hasVillageArmor);
                        if (version >= VillageToolOrderVersion)
                        {
                            reader.Flag(animal.hasVillageAxe);
                        }
                        if (version >= VillageRecruitmentVersion)
                        {
                            reader.Number(animal.recruitedHouse, -1, static_cast<double>(level.houses.size()) - 1.);
                            reader.Number(animal.recruitedRank, -1, std::max(9., static_cast<double>(level.animals.size()) - 1.));
                            Require((animal.recruitedHouse >= 0) == (animal.recruitedRank >= 0));
                            if (animal.recruitedHouse >= 0)
                            {
                                const size_t index = &animal - level.animals.data();
                                Require(!level.ResidentSettlement(index));
                                animal.recruitmentOriginHouse = animal.house;
                                animal.house = animal.recruitedHouse;
                                const auto* village = level.ResidentSettlement(index);
                                Require(village && village->mayor >= 0 &&
                                        level.animals[village->mayor].species == animal.species);
                                auto& resident = level.residents[index];
                                if (Distance(resident.position, resident.home) < .01f)
                                {
                                    resident.position = level.houses[animal.house].position + Vec3{0, 0, 2.65f};
                                }
                                resident.home = level.houses[animal.house].position + Vec3{0, 0, 2.65f};
                                animal.activityOrigin = resident.home;
                            }
                        }
                    }
                }
                Require(animal.successorAt < 0. || animal.vitality == 0);
                if (animal.successorAt < 0. && animal.vitality == 0 &&
                    animal.recoveryUntil > 0. && animal.recoveryUntil <= next->elapsed)
                {
                    animal.vitality = level.ResidentMaxVitality(&animal - level.animals.data());
                }
                if (animal.succession > 0)
                {
                    const auto index = static_cast<unsigned>(&animal - level.animals.data());
                    animal.appearance = ResidentAppearance::Variant(animal.species, seed + index + animal.succession);
                }
            }
            reader.Number(count, double(level.infiniteWorld.changedHumans.size()),
                          double(level.infiniteWorld.changedHumans.size()));
            for (auto& entry : level.infiniteWorld.changedHumans)
            {
                auto& npc = entry.second;
                reader.Number(npc.growth.experience, 0, static_cast<double>(maximumExperience));
                if (endTag == "world_growth") npc.growth.ConvertFlatExperience();
                reader.Number(npc.lastForageDay, -1, 100000000000.);
                // Streamed residents recover their village slot when the owning chunk loads.
                const int healthLimit = npc.role == HumanRole::Civilian
                    ? WorldDevelopment::ScaleResidentStat(40 + npc.growth.HealthBonus(), 130) : npc.MaxHealth();
                Require(npc.health <= healthLimit);
            }
            endTag = reader.Text();
        }
        else
        {
            Require(version < WorldGrowthVersion);
            for (const auto& entry : level.infiniteWorld.changedHumans)
            {
                Require(entry.second.health <= MaxMonsterHealth);
            }
        }
        if (version >= SettlementVersion)
        {
            Require(endTag == "settlements" && level.SettlementsEnabled());
            reader.Number(count, double(level.settlements.size()), double(level.settlements.size()));
            for (auto& village : level.settlements)
            {
                int anchor = 0;
                reader.Number(anchor, village.anchor, village.anchor);
                reader.Number(village.funds.savedGold, 0, WorldDevelopment::GoldLimit);
                if (version >= VillageProgressionVersion)
                {
                    reader.Number(village.funds.fundedProjects, 0, double((std::numeric_limits<std::int64_t>::max)()));
                    reader.Number(village.funds.experience, 0, double((std::numeric_limits<std::int64_t>::max)()));
                    Require(village.funds.fundedProjects <= village.funds.Level() /
                            WorldDevelopment::VillageFunds::LevelsPerProject);
                }
                else
                {
                    reader.Number(village.funds.fundedProjects, 0, 3);
                    village.funds.experience = std::max<std::int64_t>(
                        0, village.funds.fundedProjects * WorldDevelopment::VillageFunds::LevelsPerProject - 1) *
                        WorldDevelopment::VillageFunds::ExperiencePerLevel + village.funds.savedGold;
                }
                if (version >= SettlementSuppliesVersion)
                {
                    int drying = 0;
                    reader.Number(drying, 0, static_cast<int>(ResourceItem::Count));
                    village.drying = static_cast<ResourceItem>(drying);
                    reader.Number(village.dryingReadyAt, 0., std::numeric_limits<double>::max());
                    if (version >= VillageToolOrderVersion)
                    {
                        reader.Flag(village.madeAxe);
                        reader.Flag(village.madePickaxe);
                    }
                    for (auto* supplies : {&village.stock, &village.display})
                    {
                        for (int& amount : *supplies)
                        {
                            reader.Number(amount, 0, FirstLevel::Settlement::SupplyLimit);
                        }
                    }
                }
            }
            endTag = reader.Text();
        }
        for (size_t i = 0; i < level.residents.size(); ++i)
        {
            auto& animal = level.animals[i];
            auto& resident = level.residents[i];
            if (animal.visitingBase)
            {
                Biome habitat{};
                Require(animal.PreferredBiome(habitat));
                if (!level.InBaseCamp(resident.position) || resident.position.y != 0 ||
                    !level.CanWalk(resident.position))
                {
                    Require(level.FindBaseVisitorPosition(i, resident.position));
                }
                resident.wander = true;
            }
            else if (level.InBaseCamp(resident.position))
            {
                resident.position = resident.home;
            }
        }
        if (version >= StreamVillageEconomyVersion)
        {
            Require(endTag == "stream_villages");
            reader.Number(count, 0, MaximumRecords);
            for (int i = 0; i < count; ++i)
            {
                ChunkCoordinate coordinate;
                reader.Number(coordinate.x, -30000, 30000);
                reader.Number(coordinate.z, -30000, 30000);
                Require(!level.infiniteWorld.Generate(coordinate, false).village.houses.empty());
                StreamVillageEconomy economy;
                reader.Number(economy.funds.savedGold, 0, WorldDevelopment::GoldLimit);
                constexpr auto maximum = static_cast<double>((std::numeric_limits<std::int64_t>::max)());
                reader.Number(economy.funds.fundedProjects, 0, maximum);
                reader.Number(economy.funds.experience, 0, maximum);
                Require(economy.funds.fundedProjects <=
                        economy.funds.Level() / WorldDevelopment::VillageFunds::LevelsPerProject);
                int item = 0;
                reader.Number(item, 0, static_cast<int>(ResourceItem::Count));
                economy.drying = static_cast<ResourceItem>(item);
                reader.Number(economy.dryingReadyAt, 0., std::numeric_limits<double>::max());
                if (version >= VillageToolOrderVersion)
                {
                    reader.Flag(economy.madeAxe);
                    reader.Flag(economy.madePickaxe);
                }
                for (auto* supplies : {&economy.stock, &economy.display})
                {
                    for (int& amount : *supplies)
                    {
                        reader.Number(amount, 0, VillageEconomy::SupplyLimit);
                    }
                }
                if (version >= VillageRecruitmentVersion)
                {
                    int recruits = 0;
                    reader.Number(recruits, 0, StreamVillage::RecruitLimit);
                    for (int recruit = 0; recruit < recruits; ++recruit)
                    {
                        const auto id = reader.Text();
                        const auto origin = ReadStreamId(id, seed, "human");
                        const auto actor = level.infiniteWorld.changedHumans.find(id);
                        Require(actor != level.infiniteWorld.changedHumans.end() &&
                                actor->second.role == HumanRole::Civilian && actor->second.villageSlot < 0 &&
                                InfiniteWorldManager::BiomeForChunk(seed, origin) ==
                                    InfiniteWorldManager::BiomeForChunk(seed, coordinate));
                        Require(level.infiniteWorld.recruitedHunterHomes.emplace(id, coordinate).second);
                        economy.recruits.push_back(id);
                        economy.workers.emplace_back();
                    }
                }
                const size_t workerCount = version >= VillageRecruitmentVersion ? economy.workers.size() :
                                           version >= SeparateHerbalistVersion ? 6 : 5;
                for (size_t workerIndex = 0; workerIndex < workerCount; ++workerIndex)
                {
                    auto& worker = economy.workers[workerIndex];
                    int cargo = 0;
                    reader.Number(item, 0, static_cast<int>(ResourceItem::Count));
                    reader.Number(cargo, 0, static_cast<int>(ResidentCargo::WorkshopWood));
                    worker.item = static_cast<ResourceItem>(item);
                    worker.cargo = static_cast<ResidentCargo>(cargo);
                    reader.Number(worker.lastMeal, -1, 100000000000.);
                    reader.Number(worker.lastWork, -1, 100000000000.);
                    reader.Flag(worker.pickaxe);
                    reader.Flag(worker.weapon);
                    reader.Flag(worker.armor);
                    if (version >= VillageToolOrderVersion)
                    {
                        reader.Flag(worker.axe);
                    }
                }
                Require(level.infiniteWorld.villageEconomies.emplace(coordinate, std::move(economy)).second);
            }
            endTag = reader.Text();
        }
        if (version >= SeasonalBossVersion)
        {
            Require(endTag == "seasonal_bosses");
        }
        if (endTag == "seasonal_bosses")
        {
            for (auto& boss : level.infiniteWorld.seasonalBosses)
            {
                reader.Number(boss.cycle, -1., 1.e12);
                reader.Number(boss.day, 0, (std::numeric_limits<unsigned>::max)());
                reader.Number(boss.health, 0, 240);
                reader.Flag(boss.firstWave);
                reader.Flag(boss.enragedWave);
            }
            reader.Number(level.playerVenom.remaining, 0, 3);
            reader.Number(level.playerVenom.untilTick, 0, 1);
            endTag = reader.Text();
        }
        if (endTag == "boss_arrivals")
        {
            for (auto& boss : level.infiniteWorld.seasonalBosses)
            {
                reader.Number(boss.kills, 0, InfiniteWorldManager::BossArrivalKills);
                reader.Number(boss.nextAppearance, 0., 1.e15);
            }
            endTag = reader.Text();
        }
        if (endTag == "first_exploration_started")
        {
            level.baseTutorial.explorationStarted = true;
            endTag = reader.Text();
        }
        else if (level.baseTutorial.stage == BaseTutorialStage::NightExploration && !level.InBaseCamp(next->player))
        {
            level.baseTutorial.explorationStarted = true;
        }
        if (endTag == "stream_daily_conversations")
        {
            reader.Number(count, 0, MaximumBytes / 4);
            level.streamConversationDay = static_cast<unsigned>(savedSeconds / savedSettings.secondsPerDay);
            for (size_t i = 0; i < count; ++i)
            {
                const auto id = reader.Text();
                Require(!id.empty() && level.rewardedStreamConversations.insert(id).second);
            }
            endTag = reader.Text();
        }
        else
        {
            // Older saves propagated the daily flag across the species without recording the speaker.
            for (auto& animal : level.animals)
            {
                animal.lastConversationDay = -1;
            }
        }
        for (size_t i = 0; i < level.animals.size(); ++i)
        {
            auto& animal = level.animals[i];
            const int maximum = level.ResidentMaxVitality(i);
            if (level.SettlementsEnabled() && version < ResidentProfessionStatsVersion && animal.recruitedHouse < 0)
            {
                animal.vitality = WorldDevelopment::AdjustResidentHealth(
                    animal.vitality, animal.MaxVitality(), maximum);
            }
            animal.vitality = std::min(animal.vitality, maximum);
        }
        if (version >= VillageGardenDutyVersion)
        {
            Require(endTag == "village_garden_cooldown");
            const auto readCooldown = [&](VillageEconomy& village)
            {
                reader.Number(village.gardenReadyAt, 0., double(next->elapsed) + 61.);
                if (version >= VillageSurvivalVersion)
                {
                    reader.Number(village.lowPopulationSince, -1., double(next->elapsed));
                }
            };
            reader.Number(count, double(level.settlements.size()), double(level.settlements.size()));
            for (auto& village : level.settlements)
            {
                readCooldown(village);
            }
            auto& economies = level.infiniteWorld.villageEconomies;
            reader.Number(count, double(economies.size()), double(economies.size()));
            for (auto& entry : economies)
            {
                readCooldown(entry.second);
            }
            endTag = reader.Text();
        }
        level.MergeResidentRelationships();
        Require(endTag == "end");
        input >> std::ws;
        Require(input.eof());
        if (level.SettlementsEnabled() && version < SceneryHarvestVersion)
        {
            level.EnableSceneryHarvest();
        }
        level.invulnerability = 0;
        level.notice.clear();
        level.noticeTimer = 0;
        if (version < 15)
        {
            auto overflow = inventory.UsePlayerLayout(true);
            Require(level.StoreOverflow(std::move(overflow), next->player));
            level.notice = "7칸과 장비 4칸으로 전환했습니다. 초과 물품은 발밑 보관 가방에 유지됩니다.";
            level.noticeTimer = 8;
        }
        if (version == 15)
        {
            const int clothing = Inventory::EquipmentIndex(3);
            const int light = Inventory::EquipmentIndex(1);
            if (inventory.worn == clothing && inventory.At(clothing).item == ResourceItem::Umbrella)
            {
                const ItemSlot torch = inventory.At(light);
                Require(torch.count == 0 || (torch.item == ResourceItem::Torch && torch.count == 1));
                inventory.items[light] = inventory.At(clothing);
                inventory.items[clothing] = {};
                inventory.worn = -1;
                inventory.torchSeconds = 0;
                if (inventory.selected == clothing)
                    inventory.selected = light;
                else if (inventory.selected == light)
                    inventory.selected = -1;
                if (torch.count > 0)
                {
                    int empty = 0;
                    while (empty < inventory.OrdinaryCapacity() && inventory.At(empty).count > 0)
                        ++empty;
                    if (empty < inventory.OrdinaryCapacity())
                    {
                        inventory.items[empty] = torch;
                    }
                    else
                    {
                        Inventory overflow;
                        overflow.items[0] = torch;
                        Require(level.StoreOverflow(std::move(overflow), next->player));
                        level.notice =
                            "우산을 횃불 칸으로 옮겼습니다. 기존 횃불은 발밑 보관 가방에 있습니다.";
                        level.noticeTimer = 8;
                    }
                }
            }
        }
        Require(inventory.ValidPlayerLayout());
        level.inventoryPage = 0;
        if (level.SettlementsEnabled())
        {
            if (version < SettlementArrivalsVersion)
            {
                level.PrepareSettlementArrivals();
            }
            if (version < VillageProgressionVersion)
            {
                level.PrepareLateSettlementArrivals();
            }
            level.RefreshSettlementArrivals();
        }
        next->paused = true;
        next->SynchronizeScene(false);
        const Actor* root = next->scene.Find("actors");
        Require(root != nullptr);
        const auto season = static_cast<Season>(unsigned(savedSeconds / savedSettings.secondsPerDay) /
                                                savedSettings.daysPerSeason);
        if (!level.InBaseCamp(next->player))
        {
            level.infiniteWorld.Update(next->player, next->scene, root->Id(), season, next->elapsed);
        }
        level.UseScene(nullptr);
        const bool insideFurniture = std::any_of(level.home.facilities.begin(), level.home.facilities.end(),
                                                 [&](const HomeFacility& facility)
        {
            const auto furniture = FurnitureSize(facility.decoration);
            const Vec3 halfSize = furniture.HalfSize(facility.quarterTurns);
            const Vec3 delta = next->player - facility.position;
            return furniture.scale != 1.f && std::abs(delta.x) < halfSize.x + .4f &&
                   std::abs(delta.z) < halfSize.z + .4f;
        });
        if (insideFurniture && level.InBaseCamp(next->player) && level.CanWalk(next->player, true) &&
            (!level.CanWalk(next->player) || next->scene.Blocks(next->player)))
        {
            // A save may place the player beside the former, smaller footprint.
            const Vec3 savedPosition = next->player;
            bool found = false;
            for (float radius = .25f; radius <= 6.f && !found; radius += .25f)
            {
                for (int direction = 0; direction < 16; ++direction)
                {
                    const float angle = direction * (6.2831853f / 16.f);
                    const Vec3 point = savedPosition + Vec3{radius * std::cos(angle), 0.f, radius * std::sin(angle)};
                    if (level.InBaseCamp(point) && level.CanWalk(point) && !next->scene.Blocks(point))
                    {
                        next->player = point;
                        found = true;
                        break;
                    }
                }
            }
            if (found)
            {
                next->SynchronizeScene(false);
                level.UseScene(nullptr);
            }
        }
        Require(level.CanWalk(next->player));
        level.UseScene(&next->scene);
        settings = savedSettings;
        calendarSeconds = savedSeconds;
        return next;
    }
    catch (...)
    {
        error = "저장 파일이 손상되었거나 지원하지 않는 버전입니다. 현재 게임은 유지됩니다.";
        return nullptr;
    }
}

std::wstring SaveSystem::DefaultPath()
{
    wchar_t module[32768]{};
    const DWORD length = GetModuleFileNameW(nullptr, module, 32768);
    if (!length || length >= 32768)
    {
        return {};
    }
    std::wstring path(module, length);
    const auto slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos)
    {
        return {};
    }
    return path.substr(0, slash + 1) + L"Saves\\slot-1.sav";
}

void SaveSystem::RebuildScene(World& world, unsigned revision)
{
    world.sceneRevision = revision;
    auto& stream = world.firstLevel->infiniteWorld;
    stream.active.clear();
    world.SynchronizeScene(false);
    const auto* actors = world.scene.Find("actors");
    if (actors && !world.firstLevel->InBaseCamp(world.player))
    {
        stream.Update(world.player, world.scene, actors->Id());
    }
}

bool SaveSystem::WriteFile(const std::wstring& path, const World& world, std::string& error)
{
    CpuScope scope(CpuMetric::SaveGame);
    std::string bytes;
    if (path.empty())
    {
        error = "저장 경로를 확인할 수 없습니다.";
        return false;
    }
    if (!Encode(world, bytes, error))
    {
        return false;
    }
    // Verify our snapshot as well as any old slot before permitting replacement.
    TimeWeatherSettings settings;
    double seconds = 0;
    if (!Decode(bytes, settings, seconds, error))
    {
        return false;
    }
    const DWORD attributes = GetFileAttributesW(path.c_str());
    const DWORD lookupError = attributes == INVALID_FILE_ATTRIBUTES ? GetLastError() : ERROR_SUCCESS;
    if (attributes == INVALID_FILE_ATTRIBUTES && lookupError != ERROR_FILE_NOT_FOUND &&
        lookupError != ERROR_PATH_NOT_FOUND)
    {
        error = "저장 경로를 확인할 수 없습니다.";
        return false;
    }
    const bool exists = attributes != INVALID_FILE_ATTRIBUTES;
    if (exists)
    {
        std::string oldBytes;
        if (!ReadBytes(path, oldBytes) || !Decode(oldBytes, settings, seconds, error))
        {
            error = "기존 저장 파일을 확인할 수 없어 덮어쓰지 않았습니다.";
            return false;
        }
    }
    const auto slash = path.find_last_of(L"\\/");
    if (slash != std::wstring::npos && !CreateDirectoryW(path.substr(0, slash).c_str(), nullptr) &&
        GetLastError() != ERROR_ALREADY_EXISTS)
    {
        error = "저장 폴더를 만들 수 없습니다.";
        return false;
    }
    // CREATE_NEW never overwrites an unfinished temporary file from a previous crash.
    const std::wstring temporary = path + L".tmp";
    HANDLE file =
        CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
    {
        error = "임시 저장 파일을 만들 수 없습니다. 기존 파일은 유지됩니다.";
        return false;
    }
    DWORD written = 0;
    const bool stored =
        ::WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) &&
        written == bytes.size() && FlushFileBuffers(file);
    const bool closed = CloseHandle(file) != 0;
    bool committed = false;
    if (stored && closed)
    {
        const bool backedUp = !exists || CopyFileW(path.c_str(), (path + L".bak").c_str(), FALSE);
        if (backedUp)
        {
            committed = MoveFileExW(temporary.c_str(),
                                    path.c_str(),
                                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
        }
    }
    if (!committed)
    {
        DeleteFileW(temporary.c_str()); // Only this call's exclusively created temporary file.
        error = "저장을 완료하지 못했습니다. 기존 저장 파일은 유지됩니다.";
        return false;
    }
    Profiler::Add(PerfCounter::SaveBytes, bytes.size());
    return true;
}

std::unique_ptr<World> SaveSystem::ReadFile(const std::wstring& path,
                                            TimeWeatherSettings& settings,
                                            double& seconds,
                                            std::string& error)
{
    CpuScope scope(CpuMetric::LoadGame);
    std::string bytes;
    if (!ReadBytes(path, bytes))
    {
        error = "저장 파일이 없거나 읽을 수 없습니다. 현재 게임은 유지됩니다.";
        return nullptr;
    }
    auto result = Decode(bytes, settings, seconds, error);
    if (result)
    {
        Profiler::Add(PerfCounter::LoadBytes, bytes.size());
    }
    return result;
}
} // namespace tutorial
